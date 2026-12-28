#pragma once

#include "CoreMinimal.h"
#include "Components/SplineComponent.h"
#include "Shapes/GFGravityShape.h"
#include "GFSplineGravityShapeComponent.generated.h"

/**
 * A spline that pulls towards its nearest point, to walk around pipes, rings and twisting paths.
 * Edit its points like any spline. The curve has no thickness, so a field without a volume needs a Reach:
 * it then applies in a tube of that radius around the curve.
 * Where it meets other fields of the same Priority, gravity blends by the distance to each one's ground: for a pipe built
 * around the curve, set the field's Surface Inset to minus the pipe's radius.
 */
UCLASS(ClassGroup = (GravityFields), meta = (BlueprintSpawnableComponent, DisplayName = "Spline Gravity Shape"))
class GRAVITYFIELDS_API UGFSplineGravityShapeComponent : public USplineComponent, public IGFGravityShape
{
	GENERATED_BODY()

public:
	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const override;
	virtual bool HasSurface() const override { return true; }
	virtual FBox GetReachBounds(double Reach) const override;
};
