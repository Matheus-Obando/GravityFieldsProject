#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Shapes/GFGravityShape.h"
#include "GFBoxGravityShapeComponent.generated.h"

/**
 * A box that pulls towards its core, such as a cube planet. Make it cover the walkable mesh and the space around it where its
 * gravity should apply: a field without a volume applies inside the box, grown by Reach.
 * Gravity is straight down over the middle of each face and turns radially, like on a sphere, near edges and corners
 * (see Edge Roundness). Deep inside the box it pulls through the nearest face.
 * Where it meets other fields of the same Priority, gravity blends by the distance to each one's ground: set the field's
 * Surface Inset to the gap between this box and the walkable mesh.
 * It is geometry only: it has no collision.
 */
UCLASS(ClassGroup = (GravityFields), meta = (BlueprintSpawnableComponent, DisplayName = "Box Gravity Shape"))
class GRAVITYFIELDS_API UGFBoxGravityShapeComponent : public UBoxComponent, public IGFGravityShape
{
	GENERATED_BODY()

public:
	UGFBoxGravityShapeComponent();

	virtual bool CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const override;
	virtual bool HasSurface() const override { return true; }
	virtual FBox GetReachBounds(double Reach) const override;

	/**
	 * How round the box's edges and corners are for gravity, from 0 to 1, as a fraction of the box's smallest half-size.
	 * Near an edge or a corner gravity turns radially, like on a sphere, starting this far from the box's edge, so walking over an edge feels smooth.
	 * 0 keeps sharp edges: gravity stays straight down until the character passes the edge, then turns all at once.
	 * 1 makes a cube feel like a sphere: gravity turns everywhere, even on the middle of a face. The default 0.5 keeps the middle half of each face flat.
	 * When the box is larger than the walkable mesh, keep this rounding at least as wide as the gap between them, or objects lying near
	 * an edge of the mesh are pulled sideways before they reach it. It only changes gravity, not the walkable mesh.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity Shape", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float EdgeRoundness = 0.5f;
};
