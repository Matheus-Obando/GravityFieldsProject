#include "Movement/GFCharacterMovementComponent.h"
#include "Characters/GFCharacter.h"
#include "Components/SphereComponent.h"
#include "Fields/GFGravityField.h"
#include "GFGravityLibrary.h"
#include "GFGravitySubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"

void FGFCharacterMoveResponseDataContainer::ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment)
{
	Super::ServerFillResponseData(CharacterMovement, PendingAdjustment);

	const UGFCharacterMovementComponent* GravityMovement = Cast<UGFCharacterMovementComponent>(&CharacterMovement);
	KeptGravity = GravityMovement ? GravityMovement->KeptGravity : FGFKeptGravity();
}

bool FGFCharacterMoveResponseDataContainer::Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Archive, UPackageMap* PackageMap)
{
	if (!Super::Serialize(CharacterMovement, Archive, PackageMap))
	{
		return false;
	}

	// Moves the server accepted need nothing: both sides went through the same fields.
	if (IsCorrection())
	{
		KeptGravity.NetSerialize(Archive);
	}
	return !Archive.IsError();
}

UGFCharacterMovementComponent::UGFCharacterMovementComponent()
{
	SetMoveResponseDataContainer(GravityMoveResponseDataContainer);
}

void UGFCharacterMovementComponent::ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& MoveResponse)
{
	// Set before the engine applies the correction, so the moves the client replays start from the gravity the server kept.
	if (MoveResponse.IsCorrection() && &MoveResponse == &GravityMoveResponseDataContainer)
	{
		KeptGravity = GravityMoveResponseDataContainer.KeptGravity;
	}

	Super::ClientHandleMoveResponse(MoveResponse);
}

float UGFCharacterMovementComponent::GetGravityZ() const
{
	if (bUseGravityFields && bHasFieldGravity)
	{
		// The engine applies gravity as -GravityDirection * GetGravityZ(), so a negative value pulls along GravityDirection.
		return -FieldGravityStrength * GravityScale;
	}
	return Super::GetGravityZ();
}

void UGFCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	UpdateGravityFromFields(DeltaSeconds);
}

void UGFCharacterMovementComponent::SetGravityField(AGFGravityField* GravityField)
{
	OverrideGravityField = GravityField;
}

void UGFCharacterMovementComponent::ClearGravityField()
{
	OverrideGravityField = nullptr;
}

void UGFCharacterMovementComponent::ReleaseKeptGravity()
{
	KeptGravity.Reset();
}

void UGFCharacterMovementComponent::GetGravityRelativeMovementDirections(const FRotator& ViewRotation, FVector& OutForward, FVector& OutRight) const
{
	UGFGravityLibrary::GetGravityRelativeMovementDirections(ViewRotation, GetGravityDirection(), OutForward, OutRight);
}

void UGFCharacterMovementComponent::UpdateGravityFromFields(float DeltaSeconds)
{
	if (!bUseGravityFields || !HasValidData())
	{
		bKeepingGravity = false;
		KeptGravity.Reset();
		return;
	}

	FGFGravitySample Sample;
	bHasFieldGravity = SampleFieldGravity(UpdatedComponent->GetComponentLocation(), Sample);
	bKeepingGravity = bHasFieldGravity && Sample.bKept;

	if (bHasFieldGravity)
	{
		CurrentGravityField = Sample.Field;
		FieldGravityStrength = Sample.Strength;
		FieldGravityDirection = Sample.Direction;
		KeptGravity.Follow(Sample);
	}
	else
	{
		CurrentGravityField = nullptr;
	}

	// Simulated proxies take direction and rotation from the server through replication.
	// They still track the field and its strength above, for cosmetics and falling extrapolation.
	if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
	{
		return;
	}

	ApplyGravityDirection(bHasFieldGravity ? FieldGravityDirection : DefaultGravityDirection, DeltaSeconds);
}

bool UGFCharacterMovementComponent::SampleFieldGravity(const FVector& WorldLocation, FGFGravitySample& OutSample) const
{
	return UGFGravitySubsystem::SampleFieldGravity(GetWorld(), WorldLocation, OverrideGravityField, KeptGravity, OutSample);
}

void UGFCharacterMovementComponent::ApplyGravityDirection(const FVector& TargetDirection, float DeltaSeconds)
{
	const FVector OldDirection = GetGravityDirection();
	FVector NewDirection = TargetDirection.GetSafeNormal();
	if (NewDirection.IsNearlyZero())
	{
		return;
	}

	if (MaxGravityRotationRate > 0.f)
	{
		const double Angle = AngleBetweenNormals(OldDirection, NewDirection);
		const double MaxStep = FMath::DegreesToRadians(MaxGravityRotationRate) * FMath::Max(DeltaSeconds, 0.f);
		if (Angle > MaxStep)
		{
			const FQuat FullRotation = UGFGravityLibrary::FindRotationBetweenDirections(OldDirection, NewDirection, GetFlipAxisHint());
			NewDirection = FQuat::Slerp(FQuat::Identity, FullRotation, MaxStep / Angle).RotateVector(OldDirection);
		}
	}

	if (!NewDirection.Equals(OldDirection))
	{
		SetGravityDirection(NewDirection);
		const FVector AppliedDirection = GetGravityDirection();

		if (bRotateVelocityWithGravity && IsFalling())
		{
			const double StepAngle = FMath::RadiansToDegrees(AngleBetweenNormals(OldDirection, AppliedDirection));
			if (StepAngle <= MaxVelocityRotationAngle)
			{
				Velocity = FQuat::FindBetweenNormals(OldDirection, AppliedDirection).RotateVector(Velocity);
			}
		}
	}

	if (bAlignToGravity && ShouldRemainVertical())
	{
		AlignComponentToGravity(DeltaSeconds);
	}
}

void UGFCharacterMovementComponent::AlignComponentToGravity(float DeltaSeconds)
{
	const FQuat CurrentRotation = UpdatedComponent->GetComponentQuat();
	const FVector CurrentUp = CurrentRotation.GetUpVector();
	const FVector TargetUp = -GetGravityDirection();

	if (FVector::DotProduct(CurrentUp, TargetUp) >= AlignedDotThreshold)
	{
		return;
	}

	// Smallest rotation that brings up onto the gravity up, so the character keeps facing the same way.
	// A flip turns around the GravityFlipAxis instead of an arbitrary axis.
	FQuat Delta = UGFGravityLibrary::FindRotationBetweenDirections(CurrentUp, TargetUp, GetFlipAxisHint());

	// In the air, turn at a limited rate. On the ground, align at once: floor checks need an upright capsule.
	if (IsFalling() && AirAlignmentRotationRate > 0.f)
	{
		const double Angle = Delta.GetAngle();
		const double MaxStep = FMath::DegreesToRadians(AirAlignmentRotationRate) * FMath::Max(DeltaSeconds, 0.f);
		if (Angle > MaxStep)
		{
			Delta = FQuat::Slerp(FQuat::Identity, Delta, MaxStep / Angle);
		}
	}

	// Like the engine's PhysicsRotation, this rotates in place without a sweep; the next move resolves any penetration.
	MoveUpdatedComponent(FVector::ZeroVector, Delta * CurrentRotation, /*bSweep*/ false);
}

double UGFCharacterMovementComponent::AngleBetweenNormals(const FVector& FirstNormal, const FVector& SecondNormal)
{
	return FMath::Acos(FMath::Clamp(FVector::DotProduct(FirstNormal, SecondNormal), -1.0, 1.0));
}

FVector UGFCharacterMovementComponent::GetFlipAxisHint() const
{
	if (!UpdatedComponent)
	{
		return FVector::ForwardVector;
	}
	return GravityFlipAxis == EGFGravityFlipAxis::Right ? UpdatedComponent->GetRightVector() : UpdatedComponent->GetForwardVector();
}

float UGFCharacterMovementComponent::GetFootSphereRadius() const
{
	if (!bUseFootSphereForFloorChecks)
	{
		return 0.f;
	}

	const AGFCharacter* GravityCharacter = Cast<AGFCharacter>(CharacterOwner);
	const USphereComponent* FootSphere = GravityCharacter ? GravityCharacter->GetFootSphere() : nullptr;
	return FootSphere ? FootSphere->GetScaledSphereRadius() : 0.f;
}

bool UGFCharacterMovementComponent::FloorSweepTest(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel TraceChannel,
	const FCollisionShape& CollisionShape, const FCollisionQueryParams& Params, const FCollisionResponseParams& ResponseParam) const
{
	const float FootSphereRadius = GetFootSphereRadius();
	if (FootSphereRadius <= 0.f || !CollisionShape.IsCapsule())
	{
		return Super::FloorSweepTest(OutHit, Start, End, TraceChannel, CollisionShape, Params, ResponseParam);
	}

	// ComputeFloorDist passes a capsule (sometimes shrunk in height or radius). The sphere never gets wider than that
	// capsule, and its lowest point sits on the capsule's lowest point, so the floor distance the engine derives from
	// the hit time stays correct.
	const float SphereRadius = FMath::Min(FootSphereRadius, CollisionShape.GetCapsuleRadius());
	const FVector SphereOffset = GetGravityDirection() * FMath::Max(0.f, CollisionShape.GetCapsuleHalfHeight() - SphereRadius);

	const bool bBlockingHit = GetWorld()->SweepSingleByChannel(OutHit, Start + SphereOffset, End + SphereOffset, FQuat::Identity,
		TraceChannel, FCollisionShape::MakeSphere(SphereRadius), Params, ResponseParam);

	// The engine reads Location and TraceStart as the capsule's center (perch and edge checks), so move them back.
	if (bBlockingHit)
	{
		OutHit.Location -= SphereOffset;
		OutHit.TraceStart -= SphereOffset;
		OutHit.TraceEnd -= SphereOffset;
	}
	return bBlockingHit;
}

void UGFCharacterMovementComponent::PhysicsRotation(float DeltaTime)
{
	if (!bAlignToGravity || !ShouldRemainVertical())
	{
		Super::PhysicsRotation(DeltaTime);
		return;
	}

	// Same early-outs and desired-rotation sources as UCharacterMovementComponent::PhysicsRotation.
	if (!(bOrientRotationToMovement || bUseControllerDesiredRotation))
	{
		return;
	}

	if (!HasValidData() || (!CharacterOwner->GetController() && !bRunPhysicsWithNoController))
	{
		return;
	}

	const FQuat CurrentRotation = UpdatedComponent->GetComponentQuat();
	FRotator DeltaRotation = GetDeltaRotation(DeltaTime);
	FRotator DesiredRotation;

	if (bOrientRotationToMovement)
	{
		DesiredRotation = ComputeOrientToMovementRotation(CurrentRotation.Rotator(), DeltaTime, DeltaRotation);
	}
	else if (CharacterOwner->GetController() && bUseControllerDesiredRotation)
	{
		DesiredRotation = CharacterOwner->GetController()->GetDesiredRotation();
	}
	else if (const AController* ControllerOwner = Cast<AController>(CharacterOwner->GetOwner()); !CharacterOwner->GetController() && bRunPhysicsWithNoController && bUseControllerDesiredRotation && ControllerOwner)
	{
		DesiredRotation = ControllerOwner->GetDesiredRotation();
	}
	else
	{
		return;
	}

	// Turn around the capsule's own up axis, towards the desired facing projected onto the capsule's plane.
	const FVector Up = CurrentRotation.GetUpVector();
	const FVector CurrentForward = CurrentRotation.GetForwardVector();
	const FVector DesiredForward = FVector::VectorPlaneProject(DesiredRotation.Vector(), Up).GetSafeNormal();
	if (DesiredForward.IsNearlyZero())
	{
		return;
	}

	const double YawAngle = FMath::Atan2(FVector::DotProduct(FVector::CrossProduct(CurrentForward, DesiredForward), Up), FVector::DotProduct(CurrentForward, DesiredForward));
	if (FMath::Abs(YawAngle) < UE_KINDA_SMALL_NUMBER)
	{
		return;
	}

	// GetDeltaRotation gives 360 for an unlimited (negative) rotation rate.
	const double MaxStep = FMath::DegreesToRadians(static_cast<double>(DeltaRotation.Yaw));
	const double Step = DeltaRotation.Yaw >= 360.0 ? YawAngle : FMath::Clamp(YawAngle, -MaxStep, MaxStep);

	MoveUpdatedComponent(FVector::ZeroVector, FQuat(Up, Step) * CurrentRotation, /*bSweep*/ false);
}
