#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "Shapes/GFGravityShape.h"
#include "GFSphereGravityShapeComponent.generated.h"

/**
 * A sphere that pulls towards its center, for planets. Make it cover the planet and the space around it where its gravity
 * should apply: a field without a volume applies inside the sphere, grown by Reach. The radius does not change the direction.
 * A radius of 0 makes it a single point, which then needs a Reach or a volume.
 * Where planets of the same Priority meet, gravity blends by the distance to each planet's ground: set the field's Surface Inset
 * to the gap between this sphere and the planet's surface.
 * It is geometry only: it has no collision.
 */
UCLASS(ClassGroup = (GravityFields), meta = (BlueprintSpawnableComponent, DisplayName = "Sphere Gravity Shape"))
class GRAVITYFIELDS_API UGFSphereGravityShapeComponent : public USphereComponent, public IGFGravityShape
{
	GENERATED_BODY()

public:
	UGFSphereGravityShapeComponent();

	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const override;
	virtual bool HasSurface() const override { return true; }
	virtual FBox GetReachBounds(double Reach) const override;
};
