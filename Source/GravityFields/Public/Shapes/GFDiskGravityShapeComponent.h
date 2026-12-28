#pragma once

#include "CoreMinimal.h"
#include "Components/ShapeComponent.h"
#include "Shapes/GFGravityShape.h"
#include "GFDiskGravityShapeComponent.generated.h"

/**
 * A flat disk that pulls towards itself, for round platforms, flat worlds and coins. It lies across the component's up (Z).
 * Over the disk gravity pulls straight towards it, from above and, with Both Sides, from below. Past its edge it pulls
 * towards the rim, so walking off the edge carries the character around it to the other side (see Edge Gravity).
 * Sector Angle cuts it into a slice. Where a cut leaves no gravity, other fields, or the world gravity, take over.
 * A flat disk has no room inside to be an area of effect: give its field a Reach (a zone that follows the disk at that
 * distance) or a volume. Reach and blending measure from the disk's faces, so set Thickness to the platform's thickness.
 * Scale on X and Y changes the radius (the smaller of the two is used, so it stays round), and scale on Z changes the thickness.
 * It is geometry only: it has no collision.
 */
UCLASS(ClassGroup = (GravityFields), meta = (BlueprintSpawnableComponent, DisplayName = "Disk Gravity Shape"))
class GRAVITYFIELDS_API UGFDiskGravityShapeComponent : public UShapeComponent, public IGFGravityShape
{
	GENERATED_BODY()

public:
	UGFDiskGravityShapeComponent();

	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const override;
	virtual bool HasSurface() const override { return true; }
	virtual FBox GetReachBounds(double Reach) const override;

	/**
	 * Changes the size of the disk and updates its outline.
	 * @param NewRadius Radius of the disk, in cm, before scale.
	 * @param NewThickness Thickness of the platform the disk stands for, in cm, before scale. 0 makes a flat disk.
	 */
	UFUNCTION(BlueprintCallable, Category = "Components|Disk Gravity Shape")
	void SetDiskSize(float NewRadius, float NewThickness);

	/**
	 * The radius of the disk in the world, in cm: Disk Radius times the smaller of the X and Y scales.
	 * @return The scaled radius, in cm.
	 */
	UFUNCTION(BlueprintPure, Category = "Components|Disk Gravity Shape")
	float GetScaledDiskRadius() const;

	/**
	 * The thickness of the disk in the world, in cm: Thickness times the Z scale.
	 * @return The scaled thickness, in cm.
	 */
	UFUNCTION(BlueprintPure, Category = "Components|Disk Gravity Shape")
	float GetScaledDiskThickness() const;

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

	/** Radius of the disk, in cm, before scale: the radius of the platform. Gravity starts turning around the rim there. Scale on X and Y multiplies it (the smaller of the two). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "cm"))
	float DiskRadius = 32.f;

	/**
	 * Thickness of the platform the disk stands for, in cm, before scale. The disk lies in the middle of it.
	 * The field's Reach and its blending then measure from the platform's faces, so Reach is the space above the platform.
	 * 0 makes a flat disk: distances are measured from the disk itself. Scale on Z multiplies it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "cm"))
	float Thickness = 0.f;

	/**
	 * Whether the disk also pulls from below. Turn it off for a platform with no gravity underneath: below the disk's middle,
	 * other fields, or the world gravity, take over. With Edge Gravity on, a character walking off the edge is still carried
	 * around the rim down to the disk's middle, then let go.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape")
	bool bBothSides = true;

	/**
	 * Whether gravity turns around the rim past the disk's edge, so walking off the edge carries the character around it
	 * to the other side. Turn it off when another field takes over past the edge, for example a disk that caps a cylinder:
	 * past the edge the disk then gives no gravity.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape")
	bool bEdgeGravity = true;

	/**
	 * How much of the disk pulls, in degrees: a slice centered on the component's forward (X). 360 is the whole disk, 180 the
	 * front half. Outside the slice, at any height, the disk gives no gravity, so slices of different fields can fit together.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape", meta = (ClampMin = "1.0", ClampMax = "360.0", UIMin = "1.0", UIMax = "360.0", Units = "degrees"))
	float SectorAngle = 360.f;

private:
	/** A radius and a thickness scaled by a transform's scale, as the disk uses them. */
	static void GetScaledSize(double Radius, double DiskThickness, const FVector& Scale, double& OutRadius, double& OutThickness);

	/** Whether a direction across the disk, in the disk's space, lies in the slice set by Sector Angle. The center belongs to every slice. */
	bool IsInsideSector(const FVector2D& Planar, double PlanarDistance) const;

	/** Number of segments of a full circle in the outline. */
	static constexpr int32 OutlineCircleSides = 32;

	/** Number of lines drawn across the thickness in the outline. */
	static constexpr int32 OutlineSideLines = 4;

	/** Length of the arrows that show which sides pull, as a fraction of the radius. */
	static constexpr double OutlineArrowLengthFraction = 0.3;
};
