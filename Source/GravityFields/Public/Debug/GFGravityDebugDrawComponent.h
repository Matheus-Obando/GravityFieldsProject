#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Debug/DebugDrawComponent.h"
#include "Templates/Function.h"
#include "GFGravityDebugDrawComponent.generated.h"

/** One flat grid of values for the debug waves, in the draw component's space. Invalid points hold NaN. */
struct FGFGravityWaveSlice
{
	/** The first grid point. */
	FVector Origin = FVector::ZeroVector;

	/** The step from one grid point to the next along each of the two grid axes. */
	FVector StepU = FVector::ZeroVector;
	FVector StepV = FVector::ZeroVector;

	/** How many grid points along each axis. */
	int32 CountU = 0;
	int32 CountV = 0;

	/** CountU * CountV values, row by row along U. */
	TArray<float> Values;
};

/** A flat grid, in world space, on which debug waves are drawn: CountU by CountV points, WorldStepU and WorldStepV apart. */
struct FGFGravityWavePlane
{
	FVector WorldOrigin = FVector::ZeroVector;
	FVector WorldStepU = FVector::ZeroVector;
	FVector WorldStepV = FVector::ZeroVector;
	int32 CountU = 0;
	int32 CountV = 0;
};

/** The debug waves of a field: lines of equal value on a few slices, moving from the highest value to the lowest. */
struct FGFGravityWaves
{
	TArray<FGFGravityWaveSlice> Slices;
	double Highest = 0.0;
	double Lowest = 0.0;
	int32 WaveCount = 0;
	double Speed = 0.0;
	float Thickness = 8.f;
	FColor Color = FColor::White;

	bool IsEmpty() const { return Slices.IsEmpty() || WaveCount <= 0 || Highest - Lowest <= UE_KINDA_SMALL_NUMBER; }
};

/** Calculates the arrows of a UGFGravityDebugDrawComponent again. Its owner binds it. */
DECLARE_DELEGATE(FGFRefreshGravityArrows);

/** Tells whether a change to an object, made in the editor, calls for new arrows. Its owner binds it. */
DECLARE_DELEGATE_RetVal_OneParam(bool, FGFAffectsGravityArrows, const UObject* /* ChangedObject */);

/**
 * Draws gravity arrows for a Gravity Debug Box or a gravity field. The owner calculates them with DrawArrowGrid. This component
 * keeps them in its own space, so they move with it, renders them in the editor and while playing in the editor, and asks the
 * owner for new ones when a finished editor change calls for it.
 */
UCLASS(ClassGroup = (GravityFields))
class GRAVITYFIELDS_API UGFGravityDebugDrawComponent : public UDebugDrawComponent
{
	GENERATED_BODY()

public:
	UGFGravityDebugDrawComponent();

	/** Called on the frame after RequestRefresh, and once when the component first registers in an editor world. */
	FGFRefreshGravityArrows OnRefreshArrows;

	/**
	 * In editor worlds, decides which finished changes call RequestRefresh: property edits and undo, the end of a move,
	 * and added or deleted actors. Unbound means none.
	 */
	FGFAffectsGravityArrows AffectsArrows;

	/** Asks for new arrows on the next frame. Several requests in one frame give a single update. */
	void RequestRefresh();

	/**
	 * Replaces the arrows with a grid of points Spacing cm apart along the axes of GridToWorld, centered in GridBox (given in
	 * grid space): as many points as whole gaps fit across the box, and at least one per axis. SampleArrow gives the gravity
	 * direction (unit length) and the arrow color at a world point, or false to leave that point empty. Each arrow is centered
	 * on its point and ArrowLength cm long; 0 picks three quarters of Spacing.
	 * @return The number of grid points. Past MaxGridPoints nothing is sampled and the arrows are cleared.
	 */
	int64 DrawArrowGrid(const FTransform& GridToWorld, const FBox& GridBox, double Spacing, double ArrowLength,
		TFunctionRef<bool(const FVector& WorldPoint, FVector& OutDirection, FColor& OutColor)> SampleArrow, uint8 GridAxes = AllGridAxes);

	/** Removes every arrow. */
	void ClearArrows();

	/**
	 * Makes every arrow slide along its own direction, one grid gap at a time, fading in and out, so the grid reads as a
	 * current. Speed is in cm/s. Editor viewports animate only with Realtime on.
	 */
	void SetArrowFlow(bool bInFlowArrows, float InFlowSpeed);

	/**
	 * Replaces the waves with three slices through the middle of GridBox (given in grid space), one across each pair of grid
	 * axes. SampleValue gives the value at a world point, or false where nothing is drawn. Rings of equal value then run from
	 * the highest value found to Lowest (or the lowest found, when higher), WaveCount at a time, at Speed cm/s, drawn Thickness wide.
	 */
	void DrawWaveSlices(const FTransform& GridToWorld, const FBox& GridBox, double Lowest, int32 WaveCount, double Speed, float Thickness, FColor Color,
		TFunctionRef<bool(const FVector& WorldPoint, double& OutValue)> SampleValue, uint8 GridAxes = AllGridAxes);

	/** The grids DrawWaveSlices draws on: one slice through the middle of GridBox across each pair of used grid axes. */
	static TArray<FGFGravityWavePlane> MakeSlicePlanes(const FTransform& GridToWorld, const FBox& GridBox, uint8 GridAxes = AllGridAxes);

	/** Like DrawWaveSlices, on grids the owner lays out itself, for example cross-sections along a curve. */
	void DrawWavePlanes(const TArray<FGFGravityWavePlane>& Planes, double Lowest, int32 WaveCount, double Speed, float Thickness, FColor Color,
		TFunctionRef<bool(const FVector& WorldPoint, double& OutValue)> SampleValue);

	/** How many grid cells a wave slice has along its longest side. */
	static constexpr int32 WaveSliceResolution = 64;

	/** Removes the waves. */
	void ClearWaves();

	/** How many arrows are drawn. */
	int32 GetArrowCount() const { return Arrows.Num(); }

	/** A line for a Details panel: how many arrows are drawn, or, when a grid had too many points, why none are. */
	static FString DescribeArrows(int64 GridPointCount, int32 ArrowCount);

	/**
	 * Which grid axes the debug drawing spreads along, as bits: 1 = X, 2 = Y, 4 = Z. Along a left-out axis the arrows keep a
	 * single layer through the middle, and only the wave slices across two used axes are drawn, so a volume becomes a plane.
	 */
	static constexpr uint8 GridAxisX = 1;
	static constexpr uint8 GridAxisY = 2;
	static constexpr uint8 GridAxisZ = 4;
	static constexpr uint8 AllGridAxes = GridAxisX | GridAxisY | GridAxisZ;

	/** Turns three axis switches into GridAxes bits. */
	static uint8 MakeGridAxes(bool bAlongX, bool bAlongY, bool bAlongZ)
	{
		return (bAlongX ? GridAxisX : 0) | (bAlongY ? GridAxisY : 0) | (bAlongZ ? GridAxisZ : 0);
	}

	/** The most points one grid may sample, so the editor stays responsive. */
	static constexpr int64 MaxGridPoints = 20000;

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;
	virtual void BeginDestroy() override;
	virtual FDebugRenderSceneProxy* CreateDebugSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	/** Keeps new arrows, given in this component's space, with the box around them, and has them rendered. */
	void SetArrows(TArray<FDebugRenderSceneProxy::FArrowLine>&& InArrows, const FBox& InArrowBounds);

#if WITH_EDITOR
	/** Follows editor changes (properties, undo, moves, added or deleted actors) and passes them to AffectsArrows. */
	void StartFollowingEditorChanges();
	void StopFollowingEditorChanges();
	void HandleObjectPropertyChanged(UObject* Object, struct FPropertyChangedEvent& PropertyChangedEvent);
	void HandleActorChanged(AActor* Actor);

	bool bFollowingEditorChanges = false;
#endif

	/** Whether the arrows slide along their direction, and how fast, in cm/s. */
	bool bFlowArrows = false;
	float ArrowFlowSpeed = 200.f;

	/** The grid gap of the last DrawArrowGrid, in cm: how far a sliding arrow travels before it starts again. */
	double ArrowFlowDistance = 0.0;

	/** The waves to draw, in this component's space. */
	FGFGravityWaves Waves;

	/** The box around the wave slices, in this component's space. */
	FBox WaveBounds = FBox(ForceInit);

	/** The arrows to draw, in this component's space. */
	TArray<FDebugRenderSceneProxy::FArrowLine> Arrows;

	/** The box around every arrow, in this component's space, used for the component's bounds. */
	FBox ArrowBounds = FBox(ForceInit);

	/** Set by the first refresh, so registering again (for example after a construction script) does not recalculate. */
	bool bHasBeenRefreshed = false;

	/** The pending next-frame refresh, if any. */
	FTSTicker::FDelegateHandle RefreshTickerHandle;

	/** The automatic arrow length, as a fraction of the spacing. */
	static constexpr double AutomaticArrowLengthFraction = 0.75;

	/** The arrow head size, as a fraction of the arrow length. */
	static constexpr double ArrowHeadFraction = 0.25;
};
