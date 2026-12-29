#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "Shapes/GFGravityShape.h"
#include "GFSphereGravityShapeComponent.generated.h"

/**
 * A sphere that pulls towards its center, for planets. Make it cover the planet and the space around it where its gravity
 * should apply: a field without a volume applies inside the sphere, grown by Reach. The radius does not change the direction.
 * A radius of 0 makes it a single point, which then needs a Reach or a volume.
 * Sector Angle cuts it into a half sphere or a smaller cap, for domes. Where the cut leaves no gravity, other fields, or the
 * world gravity, take over.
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

	//~ Begin UPrimitiveComponent Interface.
	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	//~ End UPrimitiveComponent Interface.

	/**
	 * How much of the sphere pulls, in degrees: a cone that opens from the center around the component's up (Z). 360 is the whole
	 * sphere, 180 the upper half (a half sphere, for domes), and smaller values a smaller cap. Outside the cone, at any distance,
	 * the sphere gives no gravity: other fields, or the world gravity, take over. Rotate the component to turn the cone.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape", meta = (ClampMin = "1.0", ClampMax = "360.0", UIMin = "1.0", UIMax = "360.0", Units = "degrees"))
	float SectorAngle = 360.f;

private:
	/** Whether a location lies in the cone set by Sector Angle. FromCenter goes from the sphere's center to it, and is DistanceToCenter long (above 0). */
	bool IsInsideSector(const FVector& FromCenter, double DistanceToCenter) const;

	/** How far past the cut a location still counts as on it, as a difference between cosines: well under a thousandth of a degree for a half sphere. */
	static constexpr double SectorTolerance = 1.e-6;

	/** Number of segments of a full circle in the outline of a cut sphere. */
	static constexpr int32 OutlineCircleSides = 48;
};
