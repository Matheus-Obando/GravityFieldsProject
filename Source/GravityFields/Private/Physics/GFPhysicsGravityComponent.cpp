#include "Physics/GFPhysicsGravityComponent.h"
#include "Fields/GFGravityField.h"
#include "GFGravitySubsystem.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/BodyInstance.h"

UGFPhysicsGravityComponent::UGFPhysicsGravityComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	// Forces added before physics apply to this frame's simulation.
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UGFPhysicsGravityComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!UpdatedPrimitive)
	{
		UpdatedPrimitive = FindDefaultPrimitive();
	}
}

void UGFPhysicsGravityComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UPrimitiveComponent* Primitive = UpdatedPrimitive;
	if (!bUseGravityFields || !IsValid(Primitive) || !Primitive->IsAnySimulatingPhysics())
	{
		CurrentGravityField = nullptr;
		bHasFieldGravity = false;
		bKeepingGravity = false;
		KeptGravity.Reset();
		bHasLastGravity = false;
		return;
	}

	// The field state and the wake-up check follow the primitive's main body.
	const FVector CenterOfMass = Primitive->GetCenterOfMass();
	UpdateGravityState(CenterOfMass);

	const FVector Gravity = GetGravityAccelerationAt(CenterOfMass);
	if (bWakeOnGravityChange && bHasLastGravity && !Gravity.Equals(LastGravity, WakeTolerance) && !Primitive->RigidBodyIsAwake())
	{
		Primitive->WakeAllRigidBodies();
	}
	LastGravity = Gravity;
	bHasLastGravity = true;

	const FVector WorldGravity = GetWorldGravity();
	if (const USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(Primitive))
	{
		// Each bone gets the gravity at its own location, so a ragdoll draped over a small planet bends around it.
		for (FBodyInstance* Body : SkeletalMesh->Bodies)
		{
			if (Body)
			{
				ApplyGravityToBody(*Body, WorldGravity);
			}
		}
	}
	else if (FBodyInstance* Body = Primitive->GetBodyInstance())
	{
		ApplyGravityToBody(*Body, WorldGravity);
	}
}

void UGFPhysicsGravityComponent::SetUpdatedPrimitive(UPrimitiveComponent* Primitive)
{
	UpdatedPrimitive = Primitive;
	bHasLastGravity = false;
}

void UGFPhysicsGravityComponent::SetGravityField(AGFGravityField* GravityField)
{
	OverrideGravityField = GravityField;
}

void UGFPhysicsGravityComponent::ClearGravityField()
{
	OverrideGravityField = nullptr;
}

void UGFPhysicsGravityComponent::ReleaseKeptGravity()
{
	KeptGravity.Reset();
}

FVector UGFPhysicsGravityComponent::GetGravityDirection() const
{
	if (!UpdatedPrimitive)
	{
		return FVector::DownVector;
	}

	FVector Direction;
	float Strength = 0.f;
	return ResolveFieldGravity(UpdatedPrimitive->GetCenterOfMass(), Direction, Strength) ? Direction : FVector::DownVector;
}

FVector UGFPhysicsGravityComponent::GetGravityAccelerationAt(const FVector& WorldLocation) const
{
	FVector Direction;
	float Strength = 0.f;
	if (ResolveFieldGravity(WorldLocation, Direction, Strength))
	{
		return Direction * (Strength * GravityScale);
	}
	return GetWorldGravity();
}

bool UGFPhysicsGravityComponent::SampleFieldGravity(const FVector& WorldLocation, FGFGravitySample& OutSample) const
{
	return UGFGravitySubsystem::SampleFieldGravity(GetWorld(), WorldLocation, OverrideGravityField, KeptGravity, OutSample);
}

bool UGFPhysicsGravityComponent::ResolveFieldGravity(const FVector& WorldLocation, FVector& OutDirection, float& OutStrength) const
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

void UGFPhysicsGravityComponent::ApplyGravityToBody(FBodyInstance& Body, const FVector& WorldGravity) const
{
	// Kinematic bodies, bodies without gravity and sleeping bodies get nothing.
	// Adding a force wakes a body, so pushing sleeping ones would keep them awake forever.
	if (!Body.IsValidBodyInstance() || !Body.bEnableGravity || !Body.IsNonKinematic() || !Body.IsInstanceAwake())
	{
		return;
	}

	// Chaos already applies the world gravity: add only what turns it into the field gravity.
	const FVector Correction = GetGravityAccelerationAt(Body.GetCOMPosition()) - WorldGravity;
	if (Correction.IsNearlyZero())
	{
		return;
	}

	// An acceleration, so the body's mass does not matter, spread over every physics sub-step of the frame.
	Body.AddForce(Correction, /*bAllowSubstepping*/ true, /*bAccelChange*/ true);
}

void UGFPhysicsGravityComponent::UpdateGravityState(const FVector& WorldLocation)
{
	FGFGravitySample Sample;
	if (SampleFieldGravity(WorldLocation, Sample))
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

UPrimitiveComponent* UGFPhysicsGravityComponent::FindDefaultPrimitive() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	if (UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Owner->GetRootComponent()))
	{
		return RootPrimitive;
	}

	TInlineComponentArray<UPrimitiveComponent*> Primitives(Owner);
	for (UPrimitiveComponent* Primitive : Primitives)
	{
		if (Primitive && Primitive->BodyInstance.bSimulatePhysics)
		{
			return Primitive;
		}
	}

	return nullptr;
}

FVector UGFPhysicsGravityComponent::GetWorldGravity() const
{
	// The gravity Chaos applies to every body: the world's GravityZ, on Z.
	const UWorld* World = GetWorld();
	return FVector(0.0, 0.0, World ? World->GetGravityZ() : 0.0);
}
