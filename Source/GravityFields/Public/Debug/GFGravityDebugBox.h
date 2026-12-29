#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "GFGravityDebugBox.generated.h"

class UBoxComponent;
class UGFGravityDebugDrawComponent;
struct FGFGravityContribution;
struct FGFGravitySample;
class AGFGravityField;

/**
 * Shows the gravity that results from every gravity field inside a box, as arrows, in the editor and, if asked, while playing
 * in the editor. Place it over the fields you want to check. Each arrow points the way gravity pulls there and takes the color
 * of its field; where fields of the same Priority blend, the colors mix. Gray arrows mark places where no field applies.
 * To see one field on its own, use Show Debug Arrows on that field instead.
 * With Auto Refresh, the arrows update when a change to a gravity field or to the box is finished. The box is left out of packaged games.
 */
UCLASS(ClassGroup = (GravityFields), meta = (DisplayName = "Gravity Debug Box"), HideCategories = (Collision, Physics, Input, Replication, Networking, LOD, HLOD))
class GRAVITYFIELDS_API AGFGravityDebugBox : public AActor
{
	GENERATED_BODY()

public:
	AGFGravityDebugBox();

	/**
	 * Calculates the arrows again. Use it when Auto Refresh is off, or after a change the box does not follow,
	 * such as a recompiled gravity field Blueprint.
	 */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gravity Debug")
	void Refresh();

	/** Asks this box to calculate its arrows on the next frame. Several requests in one frame give a single update. */
	void RequestRefresh();

	// Editor-only actors are normally left out of play too; this one stays in play-in-editor, World Partition levels included.
	virtual bool IsEditorOnlyLoadedInPIE() const override { return true; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The area where gravity is shown. Resize it with Box Extent or the actor's scale, and rotate it freely. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> DebugArea;

	/** Draws the arrows. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UGFGravityDebugDrawComponent> ArrowDrawing;

	/** Spreads the arrows and waves along the box's X axis. Turn an axis off to flatten the drawing into a single layer through the middle, for example a plane instead of a volume. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|General")
	bool bShowAlongX = true;

	/** Spreads the arrows and waves along the box's Y axis. Turn an axis off to flatten the drawing into a single layer through the middle. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|General")
	bool bShowAlongY = true;

	/** Spreads the arrows and waves along the box's Z axis. Turn an axis off to flatten the drawing into a single layer through the middle. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|General")
	bool bShowAlongZ = true;

	/**
	 * Calculates the arrows and waves again when a change to a gravity field or to this box is finished: after a drag or a typed value,
	 * not during it. Turn it off to keep them as they are while you work, and use Refresh when you want them updated.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|General")
	bool bAutoRefresh = true;

	/** Also draws the arrows and waves while playing in the editor. They are calculated when play starts; see Play Refresh Interval. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|General")
	bool bShowDuringPlay = false;

	/** While playing, how often the arrows and waves are calculated again, in seconds, to follow moving or switched fields. 0 means only once, when play starts. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|General", meta = (EditCondition = "bShowDuringPlay", ClampMin = "0.0", Units = "s"))
	float PlayRefreshInterval = 0.f;

	/** Draws the arrows. Turn it off to see only the waves (see Show Waves). */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Arrows")
	bool bShowArrows = true;

	/**
	 * The gap between two arrows, in cm, along each axis of the box. The box gets as many arrows as fit, so a larger box draws
	 * more arrows. A box thinner than the gap on one axis shows a single slice through its middle.
	 * Past 20000 arrows nothing is drawn and the box outline turns red: raise the gap or make the box smaller.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Arrows", meta = (EditCondition = "bShowArrows", ClampMin = "1.0", Units = "cm"))
	float ArrowSpacing = 200.f;

	/** The length of each arrow, in cm. 0 means three quarters of Arrow Spacing. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Arrows", meta = (EditCondition = "bShowArrows", ClampMin = "0.0", Units = "cm"))
	float ArrowLength = 0.f;

	/**
	 * Makes the arrows slide the way gravity pulls, fading in and out, so the combined gravity (blends and priorities
	 * included) reads as a current. Editor viewports animate only with Realtime on.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Arrows", meta = (EditCondition = "bShowArrows"))
	bool bAnimateArrows = false;

	/** How fast the arrows slide, in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Arrows", meta = (EditCondition = "bShowArrows && bAnimateArrows", ClampMin = "1.0", Units = "cm/s"))
	float ArrowFlowSpeed = 200.f;

	/** Also draws gray arrows where no gravity field applies, pointing along the World Settings gravity. Useful to find gaps between fields. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Arrows", meta = (EditCondition = "bShowArrows"))
	bool bShowWorldGravity = false;

	/** How many arrows the box draws, or why it draws none. Empty while Show Arrows is off. */
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Gravity Debug|Arrows")
	FString ArrowStatus;

	/**
	 * Draws waves on three slices through the box: rings that close in on the surfaces the way the combined gravity pulls.
	 * Where fields of the same priority blend, the rings bend smoothly from one shape to the other; where a higher priority
	 * takes over they step, as gravity does. Nothing is drawn where no field applies. Editor viewports animate only with
	 * Realtime on.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Waves")
	bool bShowWaves = false;

	/** How many rings are on their way at the same time. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Waves", meta = (EditCondition = "bShowWaves", ClampMin = "1", ClampMax = "16"))
	int32 WaveCount = 4;

	/** How fast the rings move towards the surfaces, in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Waves", meta = (EditCondition = "bShowWaves", ClampMin = "1.0", Units = "cm/s"))
	float WaveSpeed = 300.f;

	/** How thick the rings are drawn, in screen pixels. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Waves", meta = (EditCondition = "bShowWaves", ClampMin = "0.5", ClampMax = "20.0"))
	float WaveThickness = 8.f;

	/** The color of the rings. */
	UPROPERTY(EditAnywhere, Category = "Gravity Debug|Waves", meta = (EditCondition = "bShowWaves"))
	FColor WaveColor = FColor::White;

private:
	/** Calculates the arrows and waves again, from the fields that reach the box. */
	void RefreshNow();

	/** Samples gravity on a grid inside the box and hands the arrows of Show Arrows to ArrowDrawing, or clears them. */
	void RefreshArrows(const FTransform& GridToWorld, const FVector& Extent, const TArray<TObjectPtr<AGFGravityField>>& Fields);

	/** Draws the waves of Show Waves over the box, from the fields that reach it, or clears them. */
	void RefreshWaves(const FTransform& GridToWorld, const FVector& Extent, const TArray<TObjectPtr<AGFGravityField>>& Fields);

	/** Changes the color of the box outline, drawing it again only when the color is new. */
	void SetOutlineColor(const FColor& NewOutlineColor);

	/** The arrow color at a point: the colors of the blended fields, mixed by their weights. */
	static FColor BlendFieldColors(const TArray<FGFGravityContribution>& Contributions, const FGFGravitySample& Sample);

#if WITH_EDITOR
	/** True, with Auto Refresh on, for this box, a gravity field of the same world, or a component of either. */
	bool AffectsArrows(const UObject* Object) const;
#endif

	/** Repeats the refresh during play when Play Refresh Interval is set. */
	FTimerHandle PlayRefreshTimerHandle;
};
