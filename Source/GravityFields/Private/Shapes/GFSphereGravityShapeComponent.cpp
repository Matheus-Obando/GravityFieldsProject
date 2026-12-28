#include "Shapes/GFSphereGravityShapeComponent.h"
#include "Engine/CollisionProfile.h"

UGFSphereGravityShapeComponent::UGFSphereGravityShapeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ShapeColor = FColor::Orange;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

bool UGFSphereGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	const FVector ToCenter = GetComponentLocation() - WorldLocation;
	const double DistanceToCenter = ToCenter.Size();
	OutResult.SignedDistance = DistanceToCenter - GetScaledSphereRadius();

	if (DistanceToCenter <= UE_KINDA_SMALL_NUMBER)
	{
		// At the exact center no direction is better than another: let other fields answer.
		return false;
	}

	OutResult.Direction = ToCenter / DistanceToCenter;
	return true;
}

FBox UGFSphereGravityShapeComponent::GetReachBounds(double Reach) const
{
	return FBox::BuildAABB(GetComponentLocation(), FVector(GetScaledSphereRadius() + FMath::Max(Reach, 0.0)));
}
