#include "Shapes/GFBoxGravityShapeComponent.h"
#include "Engine/CollisionProfile.h"

UGFBoxGravityShapeComponent::UGFBoxGravityShapeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ShapeColor = FColor::Orange;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

bool UGFBoxGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	// Work in the box's space without scale: the scaled extent already holds the size.
	const FTransform& BoxTransform = GetComponentTransform();
	const FVector Extent = GetScaledBoxExtent();
	const FVector Local = BoxTransform.InverseTransformPositionNoScale(WorldLocation);

	// The surface is a rounded box: an inner box grown by EdgeRadius in every direction. Outside the inner box, gravity
	// points at its closest point, so it is perpendicular over the flat part of a face, turns around the inner edge
	// like a cylinder near an edge, and points at the inner corner like a sphere near a corner. It never jumps.
	const double EdgeRadius = FMath::Clamp(EdgeRoundness, 0.f, 1.f) * Extent.GetMin();
	const FVector InnerExtent = Extent - FVector(EdgeRadius);
	const FVector InnerClosest(
		FMath::Clamp(Local.X, -InnerExtent.X, InnerExtent.X),
		FMath::Clamp(Local.Y, -InnerExtent.Y, InnerExtent.Y),
		FMath::Clamp(Local.Z, -InnerExtent.Z, InnerExtent.Z));

	const FVector FromInner = Local - InnerClosest;
	const double DistanceFromInner = FromInner.Size();

	FVector LocalNormal;
	if (DistanceFromInner > UE_KINDA_SMALL_NUMBER)
	{
		// Outside the inner box: the surface lies EdgeRadius further out, along the same direction.
		// Closer than that, the location is inside the body, and the same direction leads out through the nearest surface.
		LocalNormal = FromInner / DistanceFromInner;
		OutResult.SignedDistance = DistanceFromInner - EdgeRadius;
	}
	else
	{
		// Inside the inner box (deep inside the body): the nearest surface is the nearest face.
		const FVector Depth = Extent - Local.GetAbs();
		int32 Axis = 0;
		if (Depth.Y < Depth[Axis]) { Axis = 1; }
		if (Depth.Z < Depth[Axis]) { Axis = 2; }

		LocalNormal = FVector::ZeroVector;
		LocalNormal[Axis] = Local[Axis] >= 0.0 ? 1.0 : -1.0;
		OutResult.SignedDistance = -Depth[Axis];
	}

	// Gravity pulls against the surface's outward normal: straight down on a face, radially around an edge or a corner.
	OutResult.Direction = BoxTransform.TransformVectorNoScale(-LocalNormal);
	return true;
}

FBox UGFBoxGravityShapeComponent::GetReachBounds(double Reach) const
{
	// The component's bounds are kept up to date when it moves, so this stays cheap for every gravity sample.
	return Bounds.GetBox().ExpandBy(FMath::Max(Reach, 0.0));
}
