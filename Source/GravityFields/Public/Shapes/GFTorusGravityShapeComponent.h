#pragma once

#include "CoreMinimal.h"
#include "Components/ShapeComponent.h"
#include "Shapes/GFGravityShape.h"
#include "GFTorusGravityShapeComponent.generated.h"

/**
 * A ring that pulls towards its core, for donut planets, flat rings and arches. It lies across the component's up (Z).
 * Its core is a flat band around the up axis, Ring Width wide, centered on Torus Radius; 0 width makes it a circle.
 * Gravity pulls at the closest point of that core: towards the circle in the tube of a donut; straight at the band over a
 * flat ring, turning around its inner and outer edges past it. Tube Radius is the distance from the core to the surface.
 * Make it cover the walkable mesh and the space around it where its gravity should apply: a field without a volume applies
 * inside the torus, grown by Reach. The cuts (Both Sides, edge gravity, Sector Angle) leave no gravity where they apply, so
 * other fields, or the world gravity, take over there.
 * Scale on X and Y changes Torus Radius and Ring Width (the smaller of the two is used, so it stays round), and scale on Z
 * changes Tube Radius.
 * It is geometry only: it has no collision.
 */
UCLASS(ClassGroup = (GravityFields), meta = (BlueprintSpawnableComponent, DisplayName = "Torus Gravity Shape"))
class GRAVITYFIELDS_API UGFTorusGravityShapeComponent : public UShapeComponent, public IGFGravityShape
{
	GENERATED_BODY()

public:
	UGFTorusGravityShapeComponent();

	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const override;
	virtual bool HasSurface() const override { return true; }
	virtual FBox GetReachBounds(double Reach) const override;

	/**
	 * Changes the size of the torus and updates its outline.
	 * @param NewTorusRadius Distance from the center to the middle of the ring, in cm, before scale.
	 * @param NewRingWidth Width of the ring's flat band, in cm, before scale. 0 makes a round tube.
	 * @param NewTubeRadius Distance from the ring's core to its surface, in cm, before scale.
	 */
	UFUNCTION(BlueprintCallable, Category = "Components|Torus Gravity Shape")
	void SetTorusSize(float NewTorusRadius, float NewRingWidth, float NewTubeRadius);

	/**
	 * The distance from the center to the middle of the ring in the world, in cm: Torus Radius times the smaller of the X and Y scales.
	 * @return The scaled torus radius, in cm.
	 */
	UFUNCTION(BlueprintPure, Category = "Components|Torus Gravity Shape")
	float GetScaledTorusRadius() const;

	/**
	 * The width of the ring's flat band in the world, in cm: Ring Width times the smaller of the X and Y scales.
	 * @return The scaled ring width, in cm.
	 */
	UFUNCTION(BlueprintPure, Category = "Components|Torus Gravity Shape")
	float GetScaledRingWidth() const;

	/**
	 * The distance from the ring's core to its surface in the world, in cm: Tube Radius times the Z scale.
	 * @return The scaled tube radius, in cm.
	 */
	UFUNCTION(BlueprintPure, Category = "Components|Torus Gravity Shape")
	float GetScaledTubeRadius() const;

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

	/** Distance from the center to the middle of the ring, in cm, before scale. Scale on X and Y multiplies it (the smaller of the two). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "cm"))
	float TorusRadius = 64.f;

	/**
	 * Width of the ring's flat band, in cm, before scale, centered on Torus Radius. Over the band gravity pulls straight at it,
	 * like on a disk. 0 makes a round tube, for a donut. Scale on X and Y multiplies it (the smaller of the two).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "cm"))
	float RingWidth = 0.f;

	/**
	 * Distance from the ring's core to its surface, in cm, before scale: the tube's radius for a donut, half the thickness for
	 * a flat ring. Make the torus cover the walkable mesh and the space where its gravity applies. The gravity's direction does
	 * not depend on it. Scale on Z multiplies it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "cm"))
	float TubeRadius = 16.f;

	/**
	 * Whether the ring also pulls from below. Turn it off for a ring with no gravity underneath: below the ring's middle,
	 * other fields, or the world gravity, take over.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape")
	bool bBothSides = true;

	/**
	 * Whether gravity turns around the ring's inner edge, in the hole. On a donut (Ring Width 0) it is the inner half of the
	 * tube. Turn it off when another field fills the hole: there the ring then gives no gravity.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape")
	bool bInnerEdgeGravity = true;

	/**
	 * Whether gravity turns around the ring's outer edge, past it. On a donut (Ring Width 0) it is the outer half of the tube.
	 * Turn it off when another field takes over past the ring: there the ring then gives no gravity.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape")
	bool bOuterEdgeGravity = true;

	/**
	 * How much of the ring pulls, in degrees: a slice around its up (Z), centered on its forward (X). 360 is the whole ring,
	 * 180 the front half, for an arch. Outside the slice, at any height, the ring gives no gravity, so pieces can fit together.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape", meta = (ClampMin = "1.0", ClampMax = "360.0", UIMin = "1.0", UIMax = "360.0", Units = "degrees"))
	float SectorAngle = 360.f;

private:
	/** The sizes scaled by a transform's scale, as the torus uses them. */
	static void GetScaledSize(double UnscaledTorusRadius, double UnscaledRingWidth, double UnscaledTubeRadius, const FVector& Scale,
		double& OutTorusRadius, double& OutRingWidth, double& OutTubeRadius);

	/** Whether a direction across the ring, in the ring's space, lies in the slice set by Sector Angle. The axis belongs to every slice. */
	bool IsInsideSector(const FVector2D& Planar, double PlanarDistance) const;

	/** Number of segments of a full circle in the outline. */
	static constexpr int32 OutlineCircleSides = 48;

	/** Number of cross-sections of the tube drawn in the outline. */
	static constexpr int32 OutlineSections = 4;

	/** Number of segments of each half circle of a cross-section in the outline. */
	static constexpr int32 OutlineSectionArcSides = 8;

	/** Length of the arrows that show which sides and edges pull, as a fraction of the torus radius. */
	static constexpr double OutlineArrowLengthFraction = 0.3;
};
