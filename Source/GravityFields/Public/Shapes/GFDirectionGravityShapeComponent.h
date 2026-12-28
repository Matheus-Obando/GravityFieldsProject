#pragma once

#include "CoreMinimal.h"
#include "Components/ArrowComponent.h"
#include "Shapes/GFGravityShape.h"
#include "GFDirectionGravityShapeComponent.generated.h"

/**
 * An arrow that gives gravity one fixed direction, for walls, ceilings and gravity-flip zones. Rotate it to change the direction.
 * An arrow has no surface, so the field's Reach does not apply to it: give the field a volume to decide where it applies.
 */
UCLASS(ClassGroup = (GravityFields), meta = (BlueprintSpawnableComponent, DisplayName = "Direction Gravity Shape"))
class GRAVITYFIELDS_API UGFDirectionGravityShapeComponent : public UArrowComponent, public IGFGravityShape
{
	GENERATED_BODY()

public:
	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const override;
	virtual bool HasSurface() const override { return false; }
	virtual FBox GetReachBounds(double Reach) const override { return FBox(ForceInit); }
};
