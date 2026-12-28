#include "Characters/GFCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/CollisionProfile.h"
#include "GFGravityLibrary.h"
#include "Movement/GFCharacterMovementComponent.h"

const FName AGFCharacter::FootSphereComponentName(TEXT("FootSphere"));

AGFCharacter::AGFCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UGFCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	FootSphere = CreateDefaultSubobject<USphereComponent>(FootSphereComponentName);
	FootSphere->SetupAttachment(GetCapsuleComponent());
	FootSphere->InitSphereRadius(25.f);
	// The capsule stays the only collider (the movement component sweeps only its root); the sphere is a floor probe.
	FootSphere->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	FootSphere->SetGenerateOverlapEvents(false);
	FootSphere->SetCanEverAffectNavigation(false);
	FootSphere->ShapeColor = FColor(255, 160, 0);
	UpdateFootSpherePlacement();
}

UGFCharacterMovementComponent* AGFCharacter::GetGravityMovementComponent() const
{
	return Cast<UGFCharacterMovementComponent>(GetCharacterMovement());
}

void AGFCharacter::UpdateFootSpherePlacement()
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!FootSphere || !Capsule)
	{
		return;
	}

	// Relative to the unscaled capsule, so divide the scaled distance by the capsule's Z scale.
	const float CapsuleScaleZ = FMath::Max(UE_SMALL_NUMBER, static_cast<float>(Capsule->GetComponentScale().Z));
	const float SphereRadius = FMath::Min(FootSphere->GetScaledSphereRadius(), Capsule->GetScaledCapsuleRadius());
	const float DistanceBelowCenter = FMath::Max(0.f, Capsule->GetScaledCapsuleHalfHeight() - SphereRadius);
	FootSphere->SetRelativeLocation(FVector(0.f, 0.f, -DistanceBelowCenter / CapsuleScaleZ));
}

void AGFCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateFootSpherePlacement();
}

void AGFCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	UpdateFootSpherePlacement();
}

void AGFCharacter::FaceRotation(FRotator NewControlRotation, float DeltaTime)
{
	if (!(bUseControllerRotationPitch || bUseControllerRotationYaw || bUseControllerRotationRoll))
	{
		return;
	}

	const FQuat WorldToGravity = UGFGravityLibrary::GetWorldToGravityRotation(GetGravityDirection());
	FRotator Desired = (WorldToGravity * NewControlRotation.Quaternion()).Rotator();
	const FRotator Current = (WorldToGravity * GetActorQuat()).Rotator();

	if (!bUseControllerRotationPitch)
	{
		Desired.Pitch = Current.Pitch;
	}
	if (!bUseControllerRotationYaw)
	{
		Desired.Yaw = Current.Yaw;
	}
	if (!bUseControllerRotationRoll)
	{
		Desired.Roll = Current.Roll;
	}

	SetActorRotation(WorldToGravity.Inverse() * Desired.Quaternion());
}
