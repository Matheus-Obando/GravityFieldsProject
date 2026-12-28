#include "Movement/GFProjectileMovementComponent.h"
#include "Fields/GFGravityField.h"
#include "GFGravitySubsystem.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

void UGFProjectileMovementComponent::InitializeComponent()
{
	Super::InitializeComponent();

	UpdateGravityState();

	// The engine set the initial rotation upright relative to world Z. Redo it relative to gravity.
	if (bAlignRotationToGravity && bUseGravityFields && bRotationFollowsVelocity && UpdatedComponent && Velocity.SizeSquared() > 0.f)
	{
		UpdatedComponent->SetWorldRotation(MakeGravityAlignedRotation(Velocity, UpdatedComponent->GetComponentQuat()));
	}
}

void UGFProjectileMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateGravityState();
}

FVector UGFProjectileMovementComponent::ComputeAcceleration(const FVector& InVelocity, float DeltaTime) const
{
	if (!UpdatedComponent)
	{
		return Super::ComputeAcceleration(InVelocity, DeltaTime);
	}

	// Same terms as the engine version, with gravity sampled at the projectile's current location instead of fixed on Z.
	// The engine calls this at the start and at the end of each sub-step, so the arc follows gravity as it changes.
	FVector Acceleration = GetGravityAccelerationAt(UpdatedComponent->GetComponentLocation());

	Acceleration += PendingForceThisUpdate;

	if (bIsHomingProjectile && HomingTargetComponent.IsValid())
	{
		Acceleration += ComputeHomingAcceleration(InVelocity, DeltaTime);
	}

	return Acceleration;
}

float UGFProjectileMovementComponent::GetGravityZ() const
{
	if (UpdatedComponent)
	{
		FVector Direction;
		float Strength = 0.f;
		if (ResolveFieldGravity(UpdatedComponent->GetComponentLocation(), Direction, Strength))
		{
			return ShouldApplyGravity() ? -Strength * ProjectileGravityScale : 0.f;
		}
	}
	return Super::GetGravityZ();
}

void UGFProjectileMovementComponent::SetGravityField(AGFGravityField* GravityField)
{
	OverrideGravityField = GravityField;
	UpdateGravityState();
}

void UGFProjectileMovementComponent::ClearGravityField()
{
	OverrideGravityField = nullptr;
	UpdateGravityState();
}

void UGFProjectileMovementComponent::ReleaseKeptGravity()
{
	KeptGravity.Reset();
	UpdateGravityState();
}

FVector UGFProjectileMovementComponent::GetGravityDirection() const
{
	return UpdatedComponent ? GetGravityDirectionAt(UpdatedComponent->GetComponentLocation()) : FVector::DownVector;
}

FVector UGFProjectileMovementComponent::GetGravityAccelerationAt(const FVector& WorldLocation) const
{
	if (!ShouldApplyGravity())
	{
		return FVector::ZeroVector;
	}

	FVector Direction;
	float Strength = 0.f;
	if (ResolveFieldGravity(WorldLocation, Direction, Strength))
	{
		return Direction * (Strength * ProjectileGravityScale);
	}

	// Engine gravity: the physics volume's gravity on Z, scaled by ProjectileGravityScale.
	return FVector(0.0, 0.0, Super::GetGravityZ());
}

bool UGFProjectileMovementComponent::MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit, ETeleportType Teleport)
{
	FQuat Rotation = NewRotation;

	// The engine builds rotation from velocity relative to world Z. Rebuild it relative to gravity.
	if (bAlignRotationToGravity && bUseGravityFields && bRotationFollowsVelocity && UpdatedComponent)
	{
		Rotation = MakeGravityAlignedRotation(Velocity, UpdatedComponent->GetComponentQuat());
	}

	return Super::MoveUpdatedComponentImpl(Delta, Rotation, bSweep, OutHit, Teleport);
}

bool UGFProjectileMovementComponent::SampleFieldGravity(const FVector& WorldLocation, FGFGravitySample& OutSample) const
{
	return UGFGravitySubsystem::SampleFieldGravity(GetWorld(), WorldLocation, OverrideGravityField, KeptGravity, OutSample);
}

bool UGFProjectileMovementComponent::ResolveFieldGravity(const FVector& WorldLocation, FVector& OutDirection, float& OutStrength) const
{
	if (!bUseGravityFields)
	{
		return false;
	}

	FGFGravitySample Sample;
	if (SampleFieldGravity(WorldLocation, Sample))
	{
		OutDirection = Sample.Direction;
		OutStrength = Sample.Strength;
		return true;
	}

	return false;
}

FVector UGFProjectileMovementComponent::GetGravityDirectionAt(const FVector& WorldLocation) const
{
	FVector Direction;
	float Strength = 0.f;
	return ResolveFieldGravity(WorldLocation, Direction, Strength) ? Direction : FVector::DownVector;
}

FQuat UGFProjectileMovementComponent::MakeGravityAlignedRotation(const FVector& Direction, const FQuat& CurrentRotation) const
{
	const FVector Up = -GetGravityDirection();

	auto Flatten = [this, &Up](const FVector& Vector)
	{
		return bRotationRemainsVertical ? FVector::VectorPlaneProject(Vector, Up) : Vector;
	};

	FVector Forward = Flatten(Direction).GetSafeNormal(UE_KINDA_SMALL_NUMBER);
	if (Forward.IsNearlyZero())
	{
		Forward = Flatten(CurrentRotation.GetForwardVector()).GetSafeNormal(UE_KINDA_SMALL_NUMBER);
	}
	if (Forward.IsNearlyZero())
	{
		// Upright while facing straight along gravity has no defined heading: only bring the up axis onto the gravity up.
		return FQuat::FindBetweenNormals(CurrentRotation.GetUpVector(), Up) * CurrentRotation;
	}

	// The up hint must not be parallel to forward. Flying straight along gravity, keep the current up instead.
	constexpr double ParallelThreshold = 0.999;
	const FVector UpHint = FMath::Abs(FVector::DotProduct(Forward, Up)) < ParallelThreshold ? Up : CurrentRotation.GetUpVector();
	if (FMath::Abs(FVector::DotProduct(Forward, UpHint)) >= ParallelThreshold)
	{
		return FRotationMatrix::MakeFromX(Forward).ToQuat();
	}

	return FRotationMatrix::MakeFromXZ(Forward, UpHint).ToQuat();
}

void UGFProjectileMovementComponent::UpdateGravityState()
{
	if (!bUseGravityFields || !UpdatedComponent)
	{
		CurrentGravityField = nullptr;
		bHasFieldGravity = false;
		bKeepingGravity = false;
		KeptGravity.Reset();
		return;
	}

	FGFGravitySample Sample;
	if (SampleFieldGravity(UpdatedComponent->GetComponentLocation(), Sample))
	{
		CurrentGravityField = Sample.Field;
		FieldGravityStrength = Sample.Strength;
		FieldGravityDirection = Sample.Direction;
		bHasFieldGravity = true;
		bKeepingGravity = Sample.bKept;
		KeptGravity.Follow(Sample);
	}
	else
	{
		CurrentGravityField = nullptr;
		bHasFieldGravity = false;
		bKeepingGravity = false;
	}
}
