#include "Player/GFPlayerController.h"
#include "Fields/GFGravityField.h"
#include "GFGravityLibrary.h"
#include "GFGravitySubsystem.h"
#include "Movement/GFCharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "IXRCamera.h"
#include "IXRTrackingSystem.h"

void AGFPlayerController::UpdateRotation(float DeltaTime)
{
	const FVector Target = GetTargetViewGravityDirection();
	if (!bHasViewGravity)
	{
		ViewGravityDirection = Target;
		bHasViewGravity = true;
	}
	TargetViewGravityDirection = Target;

	FQuat ViewQuaternion = GetControlRotation().Quaternion();

	// Ease the view gravity towards the target. A flip rolls around the camera's forward, so the view turns within the screen plane.
	const FQuat FullRotation = UGFGravityLibrary::FindRotationBetweenDirections(ViewGravityDirection, Target, ViewQuaternion.GetForwardVector());
	const double Angle = FullRotation.GetAngle();
	if (Angle > UE_KINDA_SMALL_NUMBER)
	{
		double Alpha = 1.0;
		if (ViewGravityInterpSpeed > 0.f)
		{
			Alpha = 1.0 - FMath::Exp(-static_cast<double>(ViewGravityInterpSpeed) * FMath::Max(DeltaTime, 0.f));
		}
		if (ViewGravityRotationRate > 0.f)
		{
			Alpha = FMath::Min(Alpha, FMath::DegreesToRadians(static_cast<double>(ViewGravityRotationRate)) * FMath::Max(DeltaTime, 0.f) / Angle);
		}

		// Finish the last fraction of a degree, so the exponential approach does not crawl forever.
		constexpr double SnapAngle = 1.e-3;
		if (Angle * (1.0 - Alpha) < SnapAngle)
		{
			Alpha = 1.0;
		}

		const FQuat Step = FQuat::Slerp(FQuat::Identity, FullRotation, Alpha);
		ViewGravityDirection = Step.RotateVector(ViewGravityDirection).GetSafeNormal();

		// Turn the view with its gravity, so it keeps its angle to the ground.
		if (bRotateViewWithGravity)
		{
			ViewQuaternion = Step * ViewQuaternion;
		}
	}

	// Apply look input and the camera manager's limits in gravity-relative space.
	// The world <-> gravity rotation can jump when gravity points straight up, but it is the same rotation
	// for both conversions in this frame, so the world-space result stays continuous.
	const FQuat WorldToGravity = UGFGravityLibrary::GetWorldToGravityRotation(ViewGravityDirection);
	FRotator RelativeRotation = (WorldToGravity * ViewQuaternion).Rotator();
	FRotator DeltaRotation(RotationInput);

	if (PlayerCameraManager)
	{
		PlayerCameraManager->ProcessViewRotation(DeltaTime, RelativeRotation, DeltaRotation);
	}

	if (bLevelViewWithGravity)
	{
		RelativeRotation.Roll = 0.f;
	}

	FRotator ViewRotation = (WorldToGravity.Inverse() * RelativeRotation.Quaternion()).Rotator();

	// Same head-mounted display handling as APlayerController::UpdateRotation.
	AActor* ViewTarget = GetViewTarget();
	if (!PlayerCameraManager || !ViewTarget || !ViewTarget->HasActiveCameraComponent() || ViewTarget->HasActivePawnControlCameraComponent())
	{
		if (IsLocalPlayerController() && GEngine->XRSystem.IsValid() && GetWorld() != nullptr && GEngine->XRSystem->IsHeadTrackingAllowedForWorld(*GetWorld()))
		{
			auto XRCamera = GEngine->XRSystem->GetXRCamera();
			if (XRCamera.IsValid())
			{
				XRCamera->ApplyHMDRotation(this, ViewRotation);
			}
		}
	}

	SetControlRotation(ViewRotation);

	if (APawn* const ControlledPawn = GetPawnOrSpectator())
	{
		ControlledPawn->FaceRotation(ViewRotation, DeltaTime);
	}
}

FVector AGFPlayerController::GetTargetViewGravityDirection() const
{
	FVector PawnGravity = FVector::DownVector;
	if (const APawn* ControlledPawn = GetPawnOrSpectator())
	{
		const FVector Gravity = ControlledPawn->GetGravityDirection().GetSafeNormal();
		if (!Gravity.IsNearlyZero())
		{
			PawnGravity = Gravity;
		}
	}

	if (const AGFGravityField* Field = GetPawnGravityField())
	{
		const FVector CurrentTarget = bHasViewGravity ? TargetViewGravityDirection : PawnGravity;
		const FVector FieldViewGravity = Field->GetViewGravityDirection(PawnGravity, CurrentTarget).GetSafeNormal();
		if (!FieldViewGravity.IsNearlyZero())
		{
			return FieldViewGravity;
		}
	}

	return PawnGravity;
}

AGFGravityField* AGFPlayerController::GetPawnGravityField() const
{
	const APawn* ControlledPawn = GetPawnOrSpectator();
	if (!ControlledPawn)
	{
		return nullptr;
	}

	if (const ACharacter* PawnCharacter = Cast<ACharacter>(ControlledPawn))
	{
		if (const UGFCharacterMovementComponent* Movement = Cast<UGFCharacterMovementComponent>(PawnCharacter->GetCharacterMovement()))
		{
			return Movement->GetGravityField();
		}
	}

	if (const UGFGravitySubsystem* Subsystem = UWorld::GetSubsystem<UGFGravitySubsystem>(GetWorld()))
	{
		return Subsystem->FindDominantField(ControlledPawn->GetActorLocation());
	}

	return nullptr;
}
