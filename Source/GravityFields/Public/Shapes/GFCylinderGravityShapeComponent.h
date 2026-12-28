#pragma once

#include "CoreMinimal.h"
#include "Components/ShapeComponent.h"
#include "Shapes/GFGravityShape.h"
#include "GFCylinderGravityShapeComponent.generated.h"

/**
 * A cylinder that pulls towards its core, such as a cylindrical planet, a drum or a tower. Its axis is the component's up (Z).
 * Make it cover the walkable mesh and the space around it where its gravity should apply: a field without a volume applies
 * inside the cylinder, grown by Reach.
 * Gravity points at the axis on the round side, straight down on the flat ends, and turns smoothly around the rim between
 * them (see Edge Roundness). Deep inside the cylinder it pulls through the nearest surface.
 * Each flat end can be left open (Top End Gravity, Bottom End Gravity), like the mouth of a tube, and Sector Angle keeps only
 * a slice around the axis. Inverted on its field, a slice with open ends makes a curved corner between a floor and a wall.
 * Scale on X and Y changes the radius (the smaller of the two is used, so it stays round), and scale on Z changes the height.
 * Where it meets other fields of the same Priority, gravity blends by the distance to each one's ground: set the field's
 * Surface Inset to the gap between this cylinder and the walkable mesh.
 * It is geometry only: it has no collision.
 */
UCLASS(ClassGroup = (GravityFields), meta = (BlueprintSpawnableComponent, DisplayName = "Cylinder Gravity Shape"))
class GRAVITYFIELDS_API UGFCylinderGravityShapeComponent : public UShapeComponent, public IGFGravityShape
{
	GENERATED_BODY()

public:
	UGFCylinderGravityShapeComponent();

	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const override;
	virtual bool HasSurface() const override { return true; }
	virtual FBox GetReachBounds(double Reach) const override;

	/**
	 * Changes the size of the cylinder and updates its outline.
	 * @param NewRadius Radius of the round side, in cm, before scale.
	 * @param NewHalfHeight Distance from the center to each flat end, in cm, before scale.
	 */
	UFUNCTION(BlueprintCallable, Category = "Components|Cylinder Gravity Shape")
	void SetCylinderSize(float NewRadius, float NewHalfHeight);

	/**
	 * The radius of the cylinder in the world, in cm: Cylinder Radius times the smaller of the X and Y scales.
	 * @return The scaled radius, in cm.
	 */
	UFUNCTION(BlueprintPure, Category = "Components|Cylinder Gravity Shape")
	float GetScaledCylinderRadius() const;

	/**
	 * The distance from the center to each flat end in the world, in cm: Cylinder Half Height times the Z scale.
	 * @return The scaled half height, in cm.
	 */
	UFUNCTION(BlueprintPure, Category = "Components|Cylinder Gravity Shape")
	float GetScaledCylinderHalfHeight() const;

	/**
	 * How deep a world location is inside the whole cylinder with sharp edges, in cm. Negative outside.
	 * Edge Roundness, open ends and Sector Angle do not change it.
	 */
	double GetDepthInside(const FVector& WorldLocation) const;

	//~ Begin UPrimitiveComponent Interface.
	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual bool IsZeroExtent() const override;
	//~ End UPrimitiveComponent Interface.

	//~ Begin USceneComponent Interface.
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
	//~ End USceneComponent Interface.

	//~ Begin UShapeComponent Interface.
	virtual class UBodySetup* GetBodySetup() override { return nullptr; }
	virtual void UpdateBodySetup() override {}
	//~ End UShapeComponent Interface.

	/** Radius of the round side, in cm, before scale. Scale on X and Y multiplies it (the smaller of the two). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "cm"))
	float CylinderRadius = 32.f;

	/** Distance from the center to each flat end, in cm, before scale, so the cylinder is twice as tall. Scale on Z multiplies it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "cm"))
	float CylinderHalfHeight = 32.f;

	/**
	 * How round the rim between the round side and the flat ends is for gravity, from 0 to 1, as a fraction of the smaller of
	 * the radius and the half height. Near the rim gravity turns gradually, starting this far from it, so walking from the side
	 * onto an end feels smooth.
	 * 0 keeps a sharp rim: gravity stays the same until the character passes the rim, then turns all at once.
	 * 1 turns gravity everywhere: a squat cylinder then feels like a sphere, and a tall one like a capsule. The default 0.5 keeps
	 * the middle of the side and of each end flat.
	 * When the cylinder is larger than the walkable mesh, keep this rounding at least as wide as the gap between them, or objects
	 * lying near the rim of the mesh are pulled sideways before they reach it. It only changes gravity, not the walkable mesh.
	 * Only the rims of the ends that pull are rounded: with both ends open it changes nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float EdgeRoundness = 0.5f;

	/**
	 * Whether the top end (the flat end on the component's up, Z) pulls. Turn it off to leave that end open, like the mouth of
	 * a tube: up to it gravity keeps pointing at the axis, that rim is not rounded, and past it the cylinder gives no gravity,
	 * so other fields, or the world gravity, take over there.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape")
	bool bTopEndGravity = true;

	/**
	 * Whether the bottom end (the flat end on the component's down, -Z) pulls. Turn it off to leave that end open, like the
	 * mouth of a tube: up to it gravity keeps pointing at the axis, that rim is not rounded, and past it the cylinder gives no
	 * gravity, so other fields, or the world gravity, take over there.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape")
	bool bBottomEndGravity = true;

	/**
	 * How much of the cylinder pulls, in degrees: a slice around the axis, centered on the component's forward (X). 360 is the
	 * whole cylinder, 180 the front half. Outside the slice the cylinder gives no gravity, so other fields take over there.
	 * For a curved corner between a floor and a wall, use 90 with both ends open, point X at the middle of the curve, turn on
	 * Invert Gravity Direction on the field so gravity pushes away from the axis onto the curve, and give the field a higher
	 * Priority than the floor's and the wall's fields.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape", meta = (ClampMin = "1.0", ClampMax = "360.0", UIMin = "1.0", UIMax = "360.0", Units = "degrees"))
	float SectorAngle = 360.f;

private:
	/** A radius and a half height scaled by a transform's scale, as the cylinder uses them. */
	static void GetScaledSize(double Radius, double HalfHeight, const FVector& Scale, double& OutRadius, double& OutHalfHeight);

	/** Whether a direction across the axis, in the cylinder's space, lies in the slice set by Sector Angle. The axis belongs to every slice. */
	bool IsInsideSector(const FVector2D& Radial, double RadialDistance) const;

	/** Number of segments of a full circle in the outline. */
	static constexpr int32 OutlineCircleSides = 32;

	/** Number of lines drawn along the round side of the whole cylinder in the outline. A slice gets fewer, its edges included. */
	static constexpr int32 OutlineSideLines = 4;
};
