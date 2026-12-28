#include "Shapes/GFSplineGravityShapeComponent.h"

bool UGFSplineGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	// The curve is a line with no thickness: its surface is the curve itself, so the distance is never negative.
	const FVector ToCurve = FindLocationClosestToWorldLocation(WorldLocation, ESplineCoordinateSpace::World) - WorldLocation;
	const double DistanceToCurve = ToCurve.Size();
	OutResult.SignedDistance = DistanceToCurve;

	if (DistanceToCurve <= UE_KINDA_SMALL_NUMBER)
	{
		// On the curve itself no direction is better than another: let other fields answer.
		return false;
	}

	OutResult.Direction = ToCurve / DistanceToCurve;
	return true;
}

FBox UGFSplineGravityShapeComponent::GetReachBounds(double Reach) const
{
	// The component's bounds wrap the curve and are kept up to date when it moves or its points change.
	return Bounds.GetBox().ExpandBy(FMath::Max(Reach, 0.0));
}
