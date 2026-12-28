#include "Shapes/GFDirectionGravityShapeComponent.h"

bool UGFDirectionGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	// The same direction everywhere. There is no surface, so SignedDistance stays at 0.
	OutResult.Direction = GetForwardVector();
	return true;
}
