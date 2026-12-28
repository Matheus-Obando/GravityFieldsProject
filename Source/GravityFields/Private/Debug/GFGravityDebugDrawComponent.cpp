#include "Debug/GFGravityDebugDrawComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "PrimitiveDrawingUtils.h"
#include "PrimitiveViewRelevance.h"
#include "SceneManagement.h"

#if WITH_EDITOR
#include "Engine/Engine.h"
#endif

/** Renders the arrows, kept in the component's space, in every view where the component is shown: editor viewports and play. */
class FGFGravityDebugSceneProxy final : public FDebugRenderSceneProxy
{
public:
	FGFGravityDebugSceneProxy(const UPrimitiveComponent* InComponent, const TArray<FArrowLine>& InLocalArrows, const FGFGravityWaves& InLocalWaves,
		double InArrowFlowSpeed, double InArrowFlowDistance)
		: FDebugRenderSceneProxy(InComponent)
		, LocalArrows(InLocalArrows)
		, LocalWaves(InLocalWaves)
		, ArrowFlowSpeed(InArrowFlowSpeed)
		, ArrowFlowDistance(InArrowFlowDistance)
	{
	}

	virtual SIZE_T GetTypeHash() const override
	{
		static size_t UniquePointer;
		return reinterpret_cast<size_t>(&UniquePointer);
	}

	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
	{
		// The base debug proxy declares no relevance of its own, and engine debug proxies usually wait for the Game show flag,
		// which editor viewports leave off. These arrows follow only the component's visibility.
		FPrimitiveViewRelevance Result;
		Result.bDrawRelevance = IsShown(View);
		Result.bDynamicRelevance = true;
		Result.bSeparateTranslucency = Result.bNormalTranslucency = IsShown(View);
		return Result;
	}

	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap, FMeshElementCollector& Collector) const override
	{
		// The arrows are placed with the current render transform, so they follow the component when it moves, without being
		// calculated again. The engine's own arrow lines are always in world space, so they are drawn here instead.
		const FMatrix& ArrowSpaceToWorld = GetLocalToWorld();
		const double TimeSeconds = ViewFamily.Time.GetRealTimeSeconds();
		const bool bFlowing = ArrowFlowSpeed > 0.0 && ArrowFlowDistance > UE_KINDA_SMALL_NUMBER;
		for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ++ViewIndex)
		{
			if ((VisibilityMap & (1u << ViewIndex)) == 0)
			{
				continue;
			}

			FPrimitiveDrawInterface* PDI = Collector.GetPDI(ViewIndex);
			PDI->AddReserveLines(SDPG_World, 5 * LocalArrows.Num(), false, false);
			for (const FArrowLine& Arrow : LocalArrows)
			{
				const FVector Start = ArrowSpaceToWorld.TransformPosition(Arrow.Start);
				FVector Direction = ArrowSpaceToWorld.TransformPosition(Arrow.End) - Start;
				const double Length = Direction.Size();
				if (Length <= UE_KINDA_SMALL_NUMBER)
				{
					continue;
				}
				Direction /= Length;

				FVector YAxis;
				FVector ZAxis;
				Direction.FindBestAxisVectors(YAxis, ZAxis);
				if (!bFlowing)
				{
					DrawDirectionalArrow(PDI, FMatrix(Direction, YAxis, ZAxis, Start), Arrow.Color, static_cast<float>(Length), Arrow.Mag, SDPG_World);
					continue;
				}

				// The arrow slides from half a gap behind its point to half a gap ahead, then starts again. The phase comes from
				// its position along its own direction, so arrows lined up along the flow pass one another like a current
				// instead of all jumping back at the same moment. It fades in and out, so the jump back is not seen.
				const double Travel = TimeSeconds * ArrowFlowSpeed + FVector::DotProduct(Start, Direction);
				const double Fraction = FMath::Fmod(FMath::Fmod(Travel, ArrowFlowDistance) + ArrowFlowDistance, ArrowFlowDistance) / ArrowFlowDistance;
				const FVector SlidStart = Start + Direction * ((Fraction - 0.5) * ArrowFlowDistance);
				const float Brightness = FMath::Lerp(MinimumFlowBrightness, 1.f, static_cast<float>(FMath::Sin(UE_DOUBLE_PI * Fraction)));
				const FColor FadedColor = (FLinearColor(Arrow.Color) * Brightness).ToFColor(true);
				DrawDirectionalArrow(PDI, FMatrix(Direction, YAxis, ZAxis, SlidStart), FadedColor, static_cast<float>(Length), Arrow.Mag, SDPG_World);
			}

			DrawWaves(PDI, ArrowSpaceToWorld, TimeSeconds);
		}
	}

	virtual uint32 GetMemoryFootprint() const override
	{
		SIZE_T WaveSize = LocalWaves.Slices.GetAllocatedSize();
		for (const FGFGravityWaveSlice& Slice : LocalWaves.Slices)
		{
			WaveSize += Slice.Values.GetAllocatedSize();
		}
		return sizeof(*this) + GetAllocatedSize() + LocalArrows.GetAllocatedSize() + WaveSize;
	}

private:
	/**
	 * Draws WaveCount rings of equal value on every slice. The rings start at the highest value (the edge of the area of
	 * effect) and move to the lowest at Speed, fading in and out, so they look like a wave closing in on the surface. The
	 * level of each ring comes from the view's time, so it animates in editor viewports (with Realtime on) and in play.
	 */
	void DrawWaves(FPrimitiveDrawInterface* PDI, const FMatrix& ArrowSpaceToWorld, double TimeSeconds) const
	{
		if (LocalWaves.IsEmpty())
		{
			return;
		}

		const double Range = LocalWaves.Highest - LocalWaves.Lowest;
		const double Gap = Range / LocalWaves.WaveCount;
		const double Travel = FMath::Fmod(TimeSeconds * LocalWaves.Speed, Range);
		const FLinearColor BaseColor(LocalWaves.Color);

		for (int32 WaveIndex = 0; WaveIndex < LocalWaves.WaveCount; ++WaveIndex)
		{
			const double Offset = FMath::Fmod(Travel + WaveIndex * Gap, Range);
			const double Level = LocalWaves.Highest - Offset;

			// Brightest halfway, faded at both ends, so rings appear and vanish smoothly.
			const double Fraction = Offset / Range;
			const float Brightness = static_cast<float>(FMath::Sin(UE_DOUBLE_PI * Fraction));
			const FLinearColor RingColor = BaseColor * FMath::Lerp(MinimumWaveBrightness, 1.f, Brightness);

			for (const FGFGravityWaveSlice& Slice : LocalWaves.Slices)
			{
				DrawRing(PDI, ArrowSpaceToWorld, Slice, static_cast<float>(Level), RingColor, LocalWaves.Thickness);
			}
		}
	}

	/** Marching squares: draws the line where the slice's values cross Level, inside cells whose four corners are valid. */
	static void DrawRing(FPrimitiveDrawInterface* PDI, const FMatrix& LocalToWorld, const FGFGravityWaveSlice& Slice, float Level, const FLinearColor& Color, float Thickness)
	{
		const FVector WorldOrigin = LocalToWorld.TransformPosition(Slice.Origin);
		const FVector WorldStepU = LocalToWorld.TransformVector(Slice.StepU);
		const FVector WorldStepV = LocalToWorld.TransformVector(Slice.StepV);

		for (int32 IndexV = 0; IndexV + 1 < Slice.CountV; ++IndexV)
		{
			for (int32 IndexU = 0; IndexU + 1 < Slice.CountU; ++IndexU)
			{
				// Corners counterclockwise: (u, v), (u+1, v), (u+1, v+1), (u, v+1).
				const float Corner[4] = {
					Slice.Values[IndexV * Slice.CountU + IndexU],
					Slice.Values[IndexV * Slice.CountU + IndexU + 1],
					Slice.Values[(IndexV + 1) * Slice.CountU + IndexU + 1],
					Slice.Values[(IndexV + 1) * Slice.CountU + IndexU] };
				if (FMath::IsNaN(Corner[0]) || FMath::IsNaN(Corner[1]) || FMath::IsNaN(Corner[2]) || FMath::IsNaN(Corner[3]))
				{
					continue;
				}

				static const FVector2D CornerPosition[4] = { {0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0} };

				// Where the level crosses each edge (edge N joins corner N and corner N+1).
				FVector2D Crossings[4];
				int32 CrossingCount = 0;
				for (int32 Edge = 0; Edge < 4; ++Edge)
				{
					const float From = Corner[Edge];
					const float To = Corner[(Edge + 1) % 4];
					if ((From < Level) != (To < Level))
					{
						const double Alpha = (Level - From) / (To - From);
						Crossings[CrossingCount++] = FMath::Lerp(CornerPosition[Edge], CornerPosition[(Edge + 1) % 4], Alpha);
					}
				}

				// Two or four crossings. Four is a saddle: pairing neighbors is a fine guess at this size.
				const FVector CellOrigin = WorldOrigin + WorldStepU * IndexU + WorldStepV * IndexV;
				for (int32 Pair = 0; Pair + 1 < CrossingCount; Pair += 2)
				{
					const FVector Start = CellOrigin + WorldStepU * Crossings[Pair].X + WorldStepV * Crossings[Pair].Y;
					const FVector End = CellOrigin + WorldStepU * Crossings[Pair + 1].X + WorldStepV * Crossings[Pair + 1].Y;
					PDI->DrawLine(Start, End, Color, SDPG_World, Thickness);
				}
			}
		}
	}

	TArray<FArrowLine> LocalArrows;
	FGFGravityWaves LocalWaves;
	double ArrowFlowSpeed;
	double ArrowFlowDistance;

	/** How bright a sliding arrow is when it starts and ends its run, as a fraction of its color. */
	static constexpr float MinimumFlowBrightness = 0.1f;

	/** How bright a ring is when it appears and vanishes, as a fraction of its color. */
	static constexpr float MinimumWaveBrightness = 0.15f;
};

UGFGravityDebugDrawComponent::UGFGravityDebugDrawComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	CastShadow = false;
}

void UGFGravityDebugDrawComponent::RequestRefresh()
{
	if (RefreshTickerHandle.IsValid())
	{
		return;
	}

	// The core ticker runs once per frame on the game thread, in the editor and in play, so many changes in one frame
	// (a drag, a level load, an undo) cost a single update. It survives unregistering, which construction scripts do.
	RefreshTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		RefreshTickerHandle.Reset();
		bHasBeenRefreshed = true;
		OnRefreshArrows.ExecuteIfBound();
		return false;
	}));
}

int64 UGFGravityDebugDrawComponent::DrawArrowGrid(const FTransform& GridToWorld, const FBox& GridBox, double Spacing, double ArrowLength,
	TFunctionRef<bool(const FVector& WorldPoint, FVector& OutDirection, FColor& OutColor)> SampleArrow, uint8 GridAxes)
{
	if (!GridBox.IsValid || Spacing <= 0.0)
	{
		ClearArrows();
		return 0;
	}

	// As many points as whole gaps fit across each axis, at least one, so a box thinner than the spacing gives a single slice
	// through its middle. The grid is centered, which leaves about half a gap between the outer points and the sides.
	// The count is checked in floating point first, so a tiny spacing on a huge box cannot overflow.
	const FVector Center = GridBox.GetCenter();
	const FVector Extent = GridBox.GetExtent();
	FVector PointsPerAxis;
	double PointCount = 1.0;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		// A left-out axis keeps a single layer through the middle.
		const bool bAxisUsed = (GridAxes & (1 << Axis)) != 0;
		PointsPerAxis[Axis] = bAxisUsed ? FMath::Max(1.0, FMath::FloorToDouble(2.0 * Extent[Axis] / Spacing + UE_KINDA_SMALL_NUMBER)) : 1.0;
		PointCount *= PointsPerAxis[Axis];
	}

	if (PointCount > static_cast<double>(MaxGridPoints))
	{
		ClearArrows();
		return static_cast<int64>(FMath::Min(PointCount, 1.0e15));
	}

	const FIntVector Counts(static_cast<int32>(PointsPerAxis.X), static_cast<int32>(PointsPerAxis.Y), static_cast<int32>(PointsPerAxis.Z));
	const FVector FirstPoint = Center - 0.5 * Spacing * (PointsPerAxis - FVector::OneVector);
	const double Length = ArrowLength > 0.0 ? ArrowLength : AutomaticArrowLengthFraction * Spacing;
	const double HalfLength = 0.5 * Length;
	const float HeadSize = static_cast<float>(ArrowHeadFraction * Length);
	ArrowFlowDistance = Spacing;

	// Arrows are kept in this component's space, so they move with it.
	const FTransform& ArrowSpaceToWorld = GetComponentTransform();

	TArray<FDebugRenderSceneProxy::FArrowLine> NewArrows;
	NewArrows.Reserve(Counts.X * Counts.Y * Counts.Z);
	FBox NewArrowBounds(ForceInit);

	for (int32 IndexX = 0; IndexX < Counts.X; ++IndexX)
	{
		for (int32 IndexY = 0; IndexY < Counts.Y; ++IndexY)
		{
			for (int32 IndexZ = 0; IndexZ < Counts.Z; ++IndexZ)
			{
				const FVector GridIndex(static_cast<double>(IndexX), static_cast<double>(IndexY), static_cast<double>(IndexZ));
				const FVector GridPoint = FirstPoint + Spacing * GridIndex;
				const FVector WorldPoint = GridToWorld.TransformPosition(GridPoint);

				FVector Direction = FVector::ZeroVector;
				FColor Color = FColor::White;
				if (!SampleArrow(WorldPoint, Direction, Color))
				{
					continue;
				}

				// Centered on its point, so neighboring arrows never overlap.
				const FVector HalfArrow = Direction * HalfLength;
				const FVector Start = ArrowSpaceToWorld.InverseTransformPosition(WorldPoint - HalfArrow);
				const FVector End = ArrowSpaceToWorld.InverseTransformPosition(WorldPoint + HalfArrow);
				NewArrows.Emplace(Start, End, Color, HeadSize);
				NewArrowBounds += Start;
				NewArrowBounds += End;
			}
		}
	}

	SetArrows(MoveTemp(NewArrows), NewArrowBounds);
	return static_cast<int64>(PointCount);
}

TArray<FGFGravityWavePlane> UGFGravityDebugDrawComponent::MakeSlicePlanes(const FTransform& GridToWorld, const FBox& GridBox, uint8 GridAxes)
{
	TArray<FGFGravityWavePlane> Planes;
	const FVector Center = GridBox.GetCenter();
	const FVector Size = GridBox.GetSize();
	const double CellSize = GridBox.IsValid ? Size.GetMax() / WaveSliceResolution : 0.0;
	if (CellSize <= UE_KINDA_SMALL_NUMBER)
	{
		return Planes;
	}

	// One slice across each pair of used grid axes, through the middle of the box.
	static constexpr int32 SliceAxes[3][2] = { {0, 1}, {0, 2}, {1, 2} };
	for (const auto& Axes : SliceAxes)
	{
		const int32 AxisU = Axes[0];
		const int32 AxisV = Axes[1];
		if ((GridAxes & (1 << AxisU)) == 0 || (GridAxes & (1 << AxisV)) == 0)
		{
			continue;
		}

		FGFGravityWavePlane& Plane = Planes.AddDefaulted_GetRef();
		Plane.CountU = FMath::Max(2, FMath::CeilToInt32(Size[AxisU] / CellSize) + 1);
		Plane.CountV = FMath::Max(2, FMath::CeilToInt32(Size[AxisV] / CellSize) + 1);

		FVector GridStepU = FVector::ZeroVector;
		FVector GridStepV = FVector::ZeroVector;
		GridStepU[AxisU] = Size[AxisU] / (Plane.CountU - 1);
		GridStepV[AxisV] = Size[AxisV] / (Plane.CountV - 1);
		FVector GridOrigin = Center;
		GridOrigin[AxisU] = GridBox.Min[AxisU];
		GridOrigin[AxisV] = GridBox.Min[AxisV];

		Plane.WorldOrigin = GridToWorld.TransformPosition(GridOrigin);
		Plane.WorldStepU = GridToWorld.TransformVector(GridStepU);
		Plane.WorldStepV = GridToWorld.TransformVector(GridStepV);
	}

	return Planes;
}

void UGFGravityDebugDrawComponent::DrawWaveSlices(const FTransform& GridToWorld, const FBox& GridBox, double Lowest, int32 WaveCount, double Speed,
	float Thickness, FColor Color, TFunctionRef<bool(const FVector& WorldPoint, double& OutValue)> SampleValue, uint8 GridAxes)
{
	DrawWavePlanes(MakeSlicePlanes(GridToWorld, GridBox, GridAxes), Lowest, WaveCount, Speed, Thickness, Color, SampleValue);
}

void UGFGravityDebugDrawComponent::DrawWavePlanes(const TArray<FGFGravityWavePlane>& Planes, double Lowest, int32 WaveCount, double Speed,
	float Thickness, FColor Color, TFunctionRef<bool(const FVector& WorldPoint, double& OutValue)> SampleValue)
{
	if (Planes.IsEmpty() || WaveCount <= 0 || Speed <= 0.0)
	{
		ClearWaves();
		return;
	}

	// Kept in this component's space, like the arrows, so they move with it.
	const FTransform& WaveSpaceToWorld = GetComponentTransform();

	FGFGravityWaves NewWaves;
	NewWaves.Highest = -UE_DOUBLE_BIG_NUMBER;
	NewWaves.WaveCount = WaveCount;
	NewWaves.Speed = Speed;
	NewWaves.Thickness = Thickness;
	NewWaves.Color = Color;
	double LowestFound = UE_DOUBLE_BIG_NUMBER;
	FBox NewWaveBounds(ForceInit);

	for (const FGFGravityWavePlane& Plane : Planes)
	{
		if (Plane.CountU < 2 || Plane.CountV < 2)
		{
			continue;
		}

		FGFGravityWaveSlice& Slice = NewWaves.Slices.AddDefaulted_GetRef();
		Slice.CountU = Plane.CountU;
		Slice.CountV = Plane.CountV;
		Slice.Origin = WaveSpaceToWorld.InverseTransformPosition(Plane.WorldOrigin);
		Slice.StepU = WaveSpaceToWorld.InverseTransformPosition(Plane.WorldOrigin + Plane.WorldStepU) - Slice.Origin;
		Slice.StepV = WaveSpaceToWorld.InverseTransformPosition(Plane.WorldOrigin + Plane.WorldStepV) - Slice.Origin;

		Slice.Values.SetNumUninitialized(Slice.CountU * Slice.CountV);
		for (int32 IndexV = 0; IndexV < Slice.CountV; ++IndexV)
		{
			for (int32 IndexU = 0; IndexU < Slice.CountU; ++IndexU)
			{
				const FVector WorldPoint = Plane.WorldOrigin + Plane.WorldStepU * IndexU + Plane.WorldStepV * IndexV;
				double Value = 0.0;
				float& Stored = Slice.Values[IndexV * Slice.CountU + IndexU];
				if (!SampleValue(WorldPoint, Value))
				{
					Stored = NAN;
					continue;
				}
				Stored = static_cast<float>(Value);
				NewWaves.Highest = FMath::Max(NewWaves.Highest, Value);
				LowestFound = FMath::Min(LowestFound, Value);
			}
		}

		NewWaveBounds += Slice.Origin;
		NewWaveBounds += Slice.Origin + Slice.StepU * (Slice.CountU - 1);
		NewWaveBounds += Slice.Origin + Slice.StepV * (Slice.CountV - 1);
		NewWaveBounds += Slice.Origin + Slice.StepU * (Slice.CountU - 1) + Slice.StepV * (Slice.CountV - 1);
	}

	NewWaves.Lowest = FMath::Max(Lowest, LowestFound);
	if (NewWaves.IsEmpty())
	{
		ClearWaves();
		return;
	}

	Waves = MoveTemp(NewWaves);
	WaveBounds = NewWaveBounds;
	UpdateBounds();
	MarkRenderStateDirty();
}

void UGFGravityDebugDrawComponent::ClearWaves()
{
	if (Waves.Slices.IsEmpty())
	{
		return;
	}
	Waves = FGFGravityWaves();
	WaveBounds = FBox(ForceInit);
	UpdateBounds();
	MarkRenderStateDirty();
}

void UGFGravityDebugDrawComponent::SetArrowFlow(bool bInFlowArrows, float InFlowSpeed)
{
	if (bFlowArrows == bInFlowArrows && ArrowFlowSpeed == InFlowSpeed)
	{
		return;
	}
	bFlowArrows = bInFlowArrows;
	ArrowFlowSpeed = InFlowSpeed;
	MarkRenderStateDirty();
}

void UGFGravityDebugDrawComponent::ClearArrows()
{
	if (Arrows.IsEmpty())
	{
		return;
	}
	SetArrows({}, FBox(ForceInit));
}

FString UGFGravityDebugDrawComponent::DescribeArrows(int64 GridPointCount, int32 ArrowCount)
{
	if (GridPointCount > MaxGridPoints)
	{
		return FString::Printf(TEXT("Nothing drawn: this spacing needs %s arrows, and the limit is %s. Raise the spacing or make the area smaller."),
			*FText::AsNumber(GridPointCount).ToString(), *FText::AsNumber(MaxGridPoints).ToString());
	}
	return FString::Printf(TEXT("%s arrows"), *FText::AsNumber(ArrowCount).ToString());
}

void UGFGravityDebugDrawComponent::SetArrows(TArray<FDebugRenderSceneProxy::FArrowLine>&& InArrows, const FBox& InArrowBounds)
{
	Arrows = MoveTemp(InArrows);
	ArrowBounds = InArrowBounds;

	// The render state is rebuilt once at the end of the frame, however many times this is called.
	UpdateBounds();
	MarkRenderStateDirty();
}

void UGFGravityDebugDrawComponent::OnRegister()
{
	Super::OnRegister();

	// In the editor the arrows are drawn when the component first registers (a level load, a placed actor), then on the
	// changes the owner cares about. During play the owner asks for them from BeginPlay instead.
	const UWorld* World = GetWorld();
	if (World && !World->IsGameWorld())
	{
#if WITH_EDITOR
		StartFollowingEditorChanges();
#endif
		if (!bHasBeenRefreshed)
		{
			RequestRefresh();
		}
	}
}

void UGFGravityDebugDrawComponent::OnUnregister()
{
#if WITH_EDITOR
	StopFollowingEditorChanges();
#endif

	Super::OnUnregister();
}

void UGFGravityDebugDrawComponent::BeginDestroy()
{
	FTSTicker::RemoveTicker(RefreshTickerHandle);
	RefreshTickerHandle.Reset();
#if WITH_EDITOR
	StopFollowingEditorChanges();
#endif

	Super::BeginDestroy();
}

FDebugRenderSceneProxy* UGFGravityDebugDrawComponent::CreateDebugSceneProxy()
{
	return Arrows.IsEmpty() && Waves.IsEmpty() ? nullptr : new FGFGravityDebugSceneProxy(this, Arrows, Waves,
		bFlowArrows ? ArrowFlowSpeed : 0.0, ArrowFlowDistance);
}

FBoxSphereBounds UGFGravityDebugDrawComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	FBox DrawnBounds = ArrowBounds;
	if (WaveBounds.IsValid)
	{
		DrawnBounds += WaveBounds;
	}
	if (DrawnBounds.IsValid)
	{
		return FBoxSphereBounds(DrawnBounds).TransformBy(LocalToWorld);
	}
	return FBoxSphereBounds(LocalToWorld.GetLocation(), FVector::ZeroVector, 0.0);
}

#if WITH_EDITOR

void UGFGravityDebugDrawComponent::StartFollowingEditorChanges()
{
	if (bFollowingEditorChanges || !GEngine)
	{
		return;
	}
	bFollowingEditorChanges = true;

	// Property edits on actors and components, including undo and redo, which report a property change too. Moves count
	// once the drag ends (OnActorMoved), never during it, so dragging or resizing never recalculates every frame.
	FCoreUObjectDelegates::OnObjectPropertyChanged.AddUObject(this, &UGFGravityDebugDrawComponent::HandleObjectPropertyChanged);
	GEngine->OnActorMoved().AddUObject(this, &UGFGravityDebugDrawComponent::HandleActorChanged);
	GEngine->OnLevelActorAdded().AddUObject(this, &UGFGravityDebugDrawComponent::HandleActorChanged);
	GEngine->OnLevelActorDeleted().AddUObject(this, &UGFGravityDebugDrawComponent::HandleActorChanged);
}

void UGFGravityDebugDrawComponent::StopFollowingEditorChanges()
{
	if (!bFollowingEditorChanges)
	{
		return;
	}
	bFollowingEditorChanges = false;

	FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
	if (GEngine)
	{
		GEngine->OnActorMoved().RemoveAll(this);
		GEngine->OnLevelActorAdded().RemoveAll(this);
		GEngine->OnLevelActorDeleted().RemoveAll(this);
	}
}

void UGFGravityDebugDrawComponent::HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& PropertyChangedEvent)
{
	// While a value is being dragged with the mouse, wait for the drag to end.
	const bool bStillDragging = (PropertyChangedEvent.ChangeType & EPropertyChangeType::Interactive) != 0;
	if (!bStillDragging && AffectsArrows.IsBound() && AffectsArrows.Execute(Object))
	{
		RequestRefresh();
	}
}

void UGFGravityDebugDrawComponent::HandleActorChanged(AActor* Actor)
{
	// A deleted actor still exists here; the refresh runs next frame, when it is gone.
	if (AffectsArrows.IsBound() && AffectsArrows.Execute(Actor))
	{
		RequestRefresh();
	}
}

#endif
