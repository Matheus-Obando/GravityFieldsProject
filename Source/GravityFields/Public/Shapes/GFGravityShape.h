#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GFGravityShape.generated.h"

// A gravity shape is the geometry a field's gravity comes from, together with the rule that turns it into gravity:
// a sphere pulls towards its center, a box through its nearest face, a spline towards its curve, an arrow along itself.
// It also measures how far a location is from its surface, so the field can limit its reach.
//
// Shapes are components, so they keep a transform, a gizmo and their drawing in the viewport.
// The interface is native only: it runs for every gravity sample, so it stays out of the Blueprint VM.
// A new shape is a component that implements this interface. Its answer must depend only on the location and on the
// component's own state (transform and settings): no time, no randomness and nothing kept between calls, because
// character movement replays moves, and client and server must reach the same gravity for the same location.

/** What a gravity shape says about a location. */
struct FGFGravityShapeResult
{
	/** The direction gravity pulls towards, with a length of 1. */
	FVector Direction = FVector::ZeroVector;

	/** Distance from the shape's surface in cm: positive outside, negative inside. Left at 0 by shapes without a surface. */
	double SignedDistance = 0.0;
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UGFGravityShape : public UInterface
{
	GENERATED_BODY()
};

class GRAVITYFIELDS_API IGFGravityShape
{
	GENERATED_BODY()

public:
	/**
	 * Calculates the gravity this shape gives at a location. Returns false where the direction is undefined, such as
	 * the exact center of a sphere: other fields answer there. SignedDistance is filled in even when it returns false.
	 */
	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const = 0;

	/** True when the shape has a surface to measure distances from. A direction arrow has none, so a field's Reach cannot apply to it. */
	virtual bool HasSurface() const = 0;

	/** World-space box that holds every location within Reach (cm) of the shape's surface. Shapes without a surface return an invalid box. */
	virtual FBox GetReachBounds(double Reach) const = 0;
};
