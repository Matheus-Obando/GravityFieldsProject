#include "Fields/GFGravityField.h"
#include "Debug/GFGravityDebugDrawComponent.h"
#include "GFGravitySubsystem.h"
#include "Shapes/GFGravityShape.h"
#include "Shapes/GFCylinderGravityShapeComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"

#if WITH_EDITORONLY_DATA
#include "Components/BillboardComponent.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"
#endif

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "GFGravityField"

AGFGravityField::AGFGravityField()
{
	PrimaryActorTick.bCanEverTick = false;

	RootSceneComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRootComponent"));
	SetRootComponent(RootSceneComponent);

#if WITH_EDITORONLY_DATA
	// An icon at the field's origin: the shapes and volumes are only outlines, which are hard to click.
	SpriteComponent = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (SpriteComponent && !IsRunningCommandlet())
	{
		static ConstructorHelpers::FObjectFinderOptional<UTexture2D> FieldIcon(TEXT("/Engine/EditorResources/S_RadForce"));
		SpriteComponent->Sprite = FieldIcon.Get();
		SpriteComponent->SetupAttachment(RootSceneComponent);
		SpriteComponent->bIsScreenSizeScaled = true;
		SpriteComponent->SpriteInfo.Category = TEXT("Physics");
		SpriteComponent->SpriteInfo.DisplayName = NSLOCTEXT("GFGravityField", "SpriteCategory", "Physics");
	}

	// Only created in the editor. It follows the field's location and rotation but never its scale, so the arrows, kept in its
	// space, move and turn with the field without being calculated again, and keep their shape.
	DebugArrowDrawing = CreateEditorOnlyDefaultSubobject<UGFGravityDebugDrawComponent>(TEXT("DebugArrowDrawing"));
	if (DebugArrowDrawing)
	{
		DebugArrowDrawing->SetupAttachment(RootSceneComponent);
		DebugArrowDrawing->SetUsingAbsoluteScale(true);
#if WITH_EDITOR
		DebugArrowDrawing->OnRefreshArrows.BindUObject(this, &AGFGravityField::RefreshDebugArrows);
		DebugArrowDrawing->AffectsArrows.BindUObject(this, &AGFGravityField::AffectsDebugArrows);
#endif
	}
#endif
}

void AGFGravityField::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Runs after the Blueprint components exist, in the editor and at spawn. The designer may have changed
	// the volume or the gravity shape, so find them again.
	RefreshCachedParts();

	// Whatever shape is the volume becomes pure geometry, so it never blocks, overlaps or triggers anything.
	if (UShapeComponent* Volume = GetVolumeComponent())
	{
		SetupVolume(Volume);
	}
}

void AGFGravityField::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	RefreshCachedParts();
}

void AGFGravityField::RefreshCachedParts()
{
	// Also done here, not only at play, so the editor's Gravity Debug Box sees Blueprint directions too.
	bDirectionImplementedInBlueprint = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(AGFGravityField, GetGravityDirectionAt));

	// Clear first, so the getters search instead of returning the old cache.
	CachedVolumeComponent = nullptr;
	CachedGravityShapeComponent = nullptr;
	CachedGravityShape = nullptr;
	CachedComponentCount = INDEX_NONE;

	CachedVolumeComponent = GetVolumeComponent();
	CachedGravityShapeComponent = GetGravityShapeComponent();
	CachedGravityShape = Cast<IGFGravityShape>(CachedGravityShapeComponent);
	CachedComponentCount = GetComponents().Num();
}

double AGFGravityField::CalculateDebugWaveValue(const FVector& WorldLocation, const FVector& PullDirection) const
{
	// With a surface: the distance to it. Inverted gravity pushes away from the surface, so the value is turned around.
	// Without one (an arrow): the height against the pull, which gives flat fronts. PullDirection already includes the inversion.
	const IGFGravityShape* Shape = GetGravityShape();
	if (Shape && Shape->HasSurface())
	{
		FGFGravityShapeResult ShapeResult;
		Shape->CalculateShapeGravity(WorldLocation, ShapeResult);
		const double Value = bInvertGravityDirection ? -ShapeResult.SignedDistance : ShapeResult.SignedDistance;
		return SurfaceInset > 0.f && !bInvertGravityDirection ? FMath::Max(Value, -static_cast<double>(SurfaceInset)) : Value;
	}
	return -FVector::DotProduct(WorldLocation - GetActorLocation(), PullDirection);
}

FColor AGFGravityField::GetDebugColor() const
{
	if (bOverrideDebugColor)
	{
		return DebugColor;
	}

	// The name gives each field a stable color across editor sessions and in play, since play copies keep the name.
	return FLinearColor::IntToDistinctColor(static_cast<int32>(GetTypeHash(GetFName()) & 0xFFFF), 0.75f, 1.f).ToFColor(true);
}

void AGFGravityField::BeginPlay()
{
	Super::BeginPlay();

	if (UGFGravitySubsystem* Subsystem = UWorld::GetSubsystem<UGFGravitySubsystem>(GetWorld()))
	{
		Subsystem->RegisterField(this);
	}

#if WITH_EDITOR
	if (DebugArrowDrawing && ((bShowDebugArrows && bShowDebugArrowsDuringPlay) || (bShowDebugWaves && bShowDebugWavesDuringPlay)))
	{
		DebugArrowDrawing->RequestRefresh();
	}
#endif
}

void AGFGravityField::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGFGravitySubsystem* Subsystem = UWorld::GetSubsystem<UGFGravitySubsystem>(GetWorld()))
	{
		Subsystem->UnregisterField(this);
	}

	Super::EndPlay(EndPlayReason);
}

bool AGFGravityField::SampleGravity(const FVector& WorldLocation, FGFGravitySample& OutSample) const
{
	return SampleGravityInternal(WorldLocation, false, OutSample, nullptr);
}

bool AGFGravityField::SampleGravityInInfluence(const FVector& WorldLocation, FGFGravitySample& OutSample, double& OutBlendWeight) const
{
	return SampleGravityInternal(WorldLocation, true, OutSample, &OutBlendWeight);
}

bool AGFGravityField::SampleGravityInternal(const FVector& WorldLocation, bool bTestInfluence, FGFGravitySample& OutSample, double* OutBlendWeight) const
{
	const IGFGravityShape* Shape = GetGravityShape();
	const UShapeComponent* Volume = bTestInfluence ? GetVolumeComponent() : nullptr;
	const bool bUseShapeRange = bTestInfluence && UsesShapeRange(Shape, Volume);

	if (bTestInfluence)
	{
		// The volume test is cheap, so it runs before the shape. Without a volume the shape's own range decides;
		// a field with neither applies nowhere.
		if (Volume ? !IsPointInsideVolume(Volume, WorldLocation) : !bUseShapeRange)
		{
			return false;
		}
	}

	// The shape gives the direction, unless a Blueprint replaces it, and the distance that its range and the blend weight use.
	FGFGravityShapeResult ShapeResult;
	bool bShapeCalculated = false;
	bool bShapeHasDirection = false;
	if (Shape && (bUseShapeRange || OutBlendWeight || !bDirectionImplementedInBlueprint))
	{
		bShapeHasDirection = Shape->CalculateShapeGravity(WorldLocation, ShapeResult);
		bShapeCalculated = true;
	}

	// Inside the shape the distance is negative, so it always counts. Reach adds a layer around the surface.
	if (bUseShapeRange && ShapeResult.SignedDistance > Reach)
	{
		return false;
	}

	FVector Direction = FVector::ZeroVector;
	if (bDirectionImplementedInBlueprint)
	{
		Direction = GetGravityDirectionAt(WorldLocation);
	}
	else if (bShapeHasDirection)
	{
		Direction = ShapeResult.Direction;
	}

	if (!Direction.Normalize())
	{
		// No clear direction here, for example the exact center of a sphere: let other fields answer.
		return false;
	}

	OutSample.Direction = bInvertGravityDirection ? -Direction : Direction;
	OutSample.Strength = GetGravityStrength();
	OutSample.Field = const_cast<AGFGravityField*>(this);

	if (OutBlendWeight)
	{
		*OutBlendWeight = CalculateBlendWeight(WorldLocation, Shape, bShapeCalculated ? &ShapeResult : nullptr, Volume, bUseShapeRange);
	}
	return true;
}

double AGFGravityField::CalculateBlendWeight(const FVector& WorldLocation, const IGFGravityShape* Shape, const FGFGravityShapeResult* ShapeResult, const UShapeComponent* Volume, bool bUseShapeRange) const
{
	// Like the pull of a body, a field counts more the closer the location is to its walkable surface: the weight falls with
	// the square of that distance. The walkable surface lies Surface Inset inside the shape's surface. A shape without a surface
	// (an arrow) and a Blueprint field without a shape count as if they were DirectionBlendDistance away.
	double SurfaceDistance = DirectionBlendDistance;
	if (Shape && ShapeResult && Shape->HasSurface())
	{
		SurfaceDistance = FMath::Max(ShapeResult->SignedDistance + SurfaceInset, 0.0);
	}
	double Weight = BlendWeight / FMath::Square(FMath::Max(SurfaceDistance, MinBlendDistance));

	if (BlendFadeDistance > 0.f)
	{
		// Fade out near the edge of the area of effect, so the field hands over smoothly to a neighbor of the same Priority.
		double EdgeDistance = TNumericLimits<double>::Max();
		if (Volume)
		{
			EdgeDistance = GetDepthInsideVolume(Volume, WorldLocation);
		}
		if (bUseShapeRange && ShapeResult)
		{
			EdgeDistance = FMath::Min(EdgeDistance, Reach - ShapeResult->SignedDistance);
		}
		if (EdgeDistance < TNumericLimits<double>::Max())
		{
			Weight *= FMath::SmoothStep(0.0, static_cast<double>(BlendFadeDistance), EdgeDistance);
		}
	}

	return Weight;
}

bool AGFGravityField::IsLocationInside(const FVector& WorldLocation) const
{
	const IGFGravityShape* Shape = GetGravityShape();
	const UShapeComponent* Volume = GetVolumeComponent();
	const bool bUseShapeRange = UsesShapeRange(Shape, Volume);

	if (Volume ? !IsPointInsideVolume(Volume, WorldLocation) : !bUseShapeRange)
	{
		return false;
	}

	if (!bUseShapeRange)
	{
		return true;
	}

	// The distance is filled in even where the direction is undefined, such as the exact center of a sphere.
	FGFGravityShapeResult ShapeResult;
	Shape->CalculateShapeGravity(WorldLocation, ShapeResult);
	return ShapeResult.SignedDistance <= Reach;
}

const IGFGravityShape* AGFGravityField::GetGravityShape() const
{
	return CachedGravityShape ? CachedGravityShape : Cast<IGFGravityShape>(GetGravityShapeComponent());
}

bool AGFGravityField::UsesShapeRange(const IGFGravityShape* Shape, const UShapeComponent* Volume) const
{
	// Without a volume the shape's inside, grown by Reach, is the whole area of effect. With a volume, Reach is an extra
	// limit only when set. A shape without a surface (an arrow) has no inside and nothing to measure Reach from.
	return Shape && Shape->HasSurface() && (!Volume || Reach > 0.f);
}

USceneComponent* AGFGravityField::GetGravityShapeComponent() const
{
	// Gravity samples use the cached component. The search only runs while the cache is not up to date, such as in the editor.
	// A field without a gravity shape (a Blueprint direction) also has a cached answer: none.
	return CachedGravityShapeComponent || AreCachedPartsCurrent() ? CachedGravityShapeComponent.Get() : FindGravityShapeComponent();
}

USceneComponent* AGFGravityField::FindGravityShapeComponent() const
{
	AGFGravityField* MutableThis = const_cast<AGFGravityField*>(this);

	if (USceneComponent* Picked = Cast<USceneComponent>(GravityShapeComponent.GetComponent(MutableThis)))
	{
		if (Cast<IGFGravityShape>(Picked))
		{
			return Picked;
		}
	}

	TInlineComponentArray<USceneComponent*> SceneComponents(MutableThis);
	for (USceneComponent* Component : SceneComponents)
	{
		if (Cast<IGFGravityShape>(Component))
		{
			return Component;
		}
	}

	return nullptr;
}

UShapeComponent* AGFGravityField::GetVolumeComponent() const
{
	// Gravity samples use the cached volume. The search only runs while the cache is not up to date, such as in the editor.
	// Many fields have no volume, and the subsystem asks every field on every sample, so "none" must be a cached answer too.
	return CachedVolumeComponent || AreCachedPartsCurrent() ? CachedVolumeComponent.Get() : FindVolumeComponent();
}

UShapeComponent* AGFGravityField::FindVolumeComponent() const
{
	AGFGravityField* MutableThis = const_cast<AGFGravityField*>(this);

	if (UShapeComponent* Picked = Cast<UShapeComponent>(VolumeComponent.GetComponent(MutableThis)))
	{
		return Picked;
	}

	// Skip shapes that are gravity shapes, such as a Box Gravity Shape: they are what gravity pulls towards, not the area of effect.
	TInlineComponentArray<UShapeComponent*> Shapes(MutableThis);
	for (UShapeComponent* Shape : Shapes)
	{
		if (!Cast<IGFGravityShape>(Shape))
		{
			return Shape;
		}
	}

	return nullptr;
}

#if WITH_EDITOR
EDataValidationResult AGFGravityField::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	// The parts are components added in the Blueprint, so they only exist on placed or spawned fields, not on class defaults.
	if (HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		return Result;
	}

	const FText FieldName = FText::FromString(GetActorNameOrLabel());
	const USceneComponent* ShapeComponent = GetGravityShapeComponent();
	const IGFGravityShape* Shape = Cast<IGFGravityShape>(ShapeComponent);
	const bool bDirectionOverridden = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(AGFGravityField, GetGravityDirectionAt));

	if (!Shape && !bDirectionOverridden)
	{
		Context.AddWarning(FText::Format(LOCTEXT("MissingShape", "{0}: the field has no gravity shape, so it changes no gravity. Add one, such as a Sphere Gravity Shape."),
			FieldName));
		Result = EDataValidationResult::Invalid;
	}

	const UShapeComponent* Volume = GetVolumeComponent();

	if (Reach > 0.f && Shape && !Shape->HasSurface())
	{
		Context.AddWarning(FText::Format(LOCTEXT("ReachWithoutSurface", "{0}: Reach does nothing with {1}, which has no surface. Use a volume to decide where the field applies."),
			FieldName, FText::FromString(ShapeComponent->GetName())));
	}
	else if (Reach > 0.f && Volume && Volume == ShapeComponent)
	{
		Context.AddWarning(FText::Format(LOCTEXT("ReachOnShapeVolume", "{0}: Reach does nothing while the gravity shape {1} is also the volume. Leave Volume Component empty to use the shape plus Reach."),
			FieldName, FText::FromString(ShapeComponent->GetName())));
	}

	if (!Volume && !UsesShapeRange(Shape, Volume))
	{
		Context.AddWarning(FText::Format(LOCTEXT("MissingInfluence", "{0}: nothing decides where the field applies, so it applies nowhere. Add a Sphere, Box or Capsule Collision component as its volume."),
			FieldName));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

void AGFGravityField::FitVolumeToShape()
{
	USceneComponent* ShapeComponent = GetGravityShapeComponent();
	const IGFGravityShape* Shape = Cast<IGFGravityShape>(ShapeComponent);
	UShapeComponent* Volume = GetVolumeComponent();
	if (!Shape || !Shape->HasSurface() || !Volume)
	{
		return;
	}

	if (Volume == ShapeComponent)
	{
		// The gravity shape is its own volume: resizing it to wrap itself would only grow it on every click.
		return;
	}

	// Bounds of the gravity shape in the space of the volume's parent, so the volume keeps following the actor's rotation.
	const USceneComponent* VolumeParent = Volume->GetAttachParent();
	const FTransform ParentTransform = VolumeParent ? VolumeParent->GetComponentTransform() : GetActorTransform();
	const FTransform ShapeToParent = ShapeComponent->GetComponentTransform().GetRelativeTransform(ParentTransform);
	const FBoxSphereBounds Bounds = ShapeComponent->CalcBounds(ShapeToParent);
	const double Padding = FMath::Max(FitVolumePadding, Reach);

	Modify();
	Volume->Modify();

	if (UBoxComponent* Box = Cast<UBoxComponent>(Volume))
	{
		Box->SetRelativeLocationAndRotation(Bounds.Origin, FRotator::ZeroRotator);
		Box->SetBoxExtent(Bounds.BoxExtent + FVector(Padding));
	}
	else if (USphereComponent* Sphere = Cast<USphereComponent>(Volume))
	{
		Sphere->SetRelativeLocation(Bounds.Origin);
		Sphere->SetSphereRadius(Bounds.SphereRadius + Padding);
	}
	else if (UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(Volume))
	{
		const double Radius = FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) + Padding;
		const double HalfHeight = FMath::Max(Bounds.BoxExtent.Z + Padding, Radius);
		Capsule->SetRelativeLocationAndRotation(Bounds.Origin, FRotator::ZeroRotator);
		Capsule->SetCapsuleSize(Radius, HalfHeight);
	}
	else if (UGFCylinderGravityShapeComponent* Cylinder = Cast<UGFCylinderGravityShapeComponent>(Volume))
	{
		// Like the capsule: lined up with the volume's parent, with a radius that covers the wider side of the bounds.
		Cylinder->SetRelativeLocationAndRotation(Bounds.Origin, FRotator::ZeroRotator);
		Cylinder->SetCylinderSize(FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) + Padding, Bounds.BoxExtent.Z + Padding);
	}
}

FVector AGFGravityField::GetGravityDirectionAt_Implementation(const FVector& WorldLocation) const
{
	// Lets a Blueprint override call the parent to get the gravity shape's answer.
	const IGFGravityShape* Shape = GetGravityShape();
	FGFGravityShapeResult ShapeResult;
	return Shape && Shape->CalculateShapeGravity(WorldLocation, ShapeResult) ? ShapeResult.Direction : FVector::ZeroVector;
}

FVector AGFGravityField::GetViewGravityDirection_Implementation(const FVector& PawnGravity, const FVector& CurrentViewGravity) const
{
	switch (ViewAlignment)
	{
	case EGFViewAlignment::KeepCurrent:
		return CurrentViewGravity;

	case EGFViewAlignment::Fixed:
	{
		const FVector Up = FixedViewUp.GetSafeNormal();
		return Up.IsNearlyZero() ? PawnGravity : -Up;
	}

	case EGFViewAlignment::FollowGravity:
	default:
		return PawnGravity;
	}
}

FBoxSphereBounds AGFGravityField::GetInfluenceBounds() const
{
	const UShapeComponent* Volume = GetVolumeComponent();
	const IGFGravityShape* Shape = GetGravityShape();

	// The field applies inside its volume and within the shape's range, so the bounds are the overlap of both.
	FBox InfluenceBox(ForceInit);
	if (Volume)
	{
		InfluenceBox = Volume->Bounds.GetBox();
	}
	if (UsesShapeRange(Shape, Volume))
	{
		const FBox ReachBox = Shape->GetReachBounds(Reach);
		InfluenceBox = Volume ? InfluenceBox.Overlap(ReachBox) : ReachBox;
	}

	return InfluenceBox.IsValid ? FBoxSphereBounds(InfluenceBox) : FBoxSphereBounds(GetActorLocation(), FVector::ZeroVector, 0.0);
}

FBox AGFGravityField::GetInfluenceBox(const FTransform& Frame) const
{
	// Each part's bounds are calculated in Frame's space, so a turned field is not wrapped in a larger world-aligned box.
	const UShapeComponent* Volume = GetVolumeComponent();
	const IGFGravityShape* Shape = GetGravityShape();

	FBox InfluenceBox(ForceInit);
	if (Volume)
	{
		InfluenceBox = Volume->CalcBounds(Volume->GetComponentTransform().GetRelativeTransform(Frame)).GetBox();
	}
	if (UsesShapeRange(Shape, Volume))
	{
		const USceneComponent* ShapeComponent = GetGravityShapeComponent();
		const FBox ReachBox = ShapeComponent->CalcBounds(ShapeComponent->GetComponentTransform().GetRelativeTransform(Frame)).GetBox()
			.ExpandBy(FMath::Max(static_cast<double>(Reach), 0.0));
		InfluenceBox = Volume ? InfluenceBox.Overlap(ReachBox) : ReachBox;
	}
	return InfluenceBox;
}

#if WITH_EDITOR

void AGFGravityField::RefreshDebugArrows()
{
	if (!DebugArrowDrawing)
	{
		return;
	}

	RefreshDebugWaves();
	DebugArrowDrawing->SetArrowFlow(bAnimateDebugArrows, DebugArrowFlowSpeed);

	const UWorld* World = GetWorld();
	const bool bWanted = bShowDebugArrows && World && !World->bIsTearingDown && (!World->IsGameWorld() || bShowDebugArrowsDuringPlay);
	if (!bWanted)
	{
		DebugArrowDrawing->ClearArrows();
		DebugArrowStatus.Reset();
		return;
	}

	// The grid is lined up with the field, so its points stay where they are relative to the field when it moves or turns.
	const USceneComponent* Root = GetRootComponent();
	const FTransform GridToWorld(Root->GetComponentQuat(), Root->GetComponentLocation());
	const FColor Color = GetDebugColor();

	// The same test the subsystem uses, so arrows appear exactly where this field applies.
	const int64 GridPointCount = DebugArrowDrawing->DrawArrowGrid(GridToWorld, GetInfluenceBox(GridToWorld), DebugArrowSpacing, DebugArrowLength,
		[this, Color](const FVector& Point, FVector& OutDirection, FColor& OutColor)
		{
			FGFGravitySample Sample;
			double BlendWeightHere = 0.0;
			if (!SampleGravityInInfluence(Point, Sample, BlendWeightHere))
			{
				return false;
			}
			OutDirection = Sample.Direction;
			OutColor = Color;
			return true;
		}, UGFGravityDebugDrawComponent::MakeGridAxes(bDebugAlongX, bDebugAlongY, bDebugAlongZ));

	DebugArrowStatus = UGFGravityDebugDrawComponent::DescribeArrows(GridPointCount, DebugArrowDrawing->GetArrowCount());
}

void AGFGravityField::RefreshDebugWaves()
{
	const UWorld* World = GetWorld();
	const IGFGravityShape* Shape = GetGravityShape();
	const bool bWanted = bShowDebugWaves && Shape && World && !World->bIsTearingDown && (!World->IsGameWorld() || bShowDebugWavesDuringPlay);
	if (!bWanted)
	{
		DebugArrowDrawing->ClearWaves();
		return;
	}

	const auto SampleWaveValue = [this](const FVector& Point, double& OutValue)
	{
		FGFGravitySample Sample;
		double BlendWeightHere = 0.0;
		if (!SampleGravityInInfluence(Point, Sample, BlendWeightHere))
		{
			return false;
		}
		OutValue = CalculateDebugWaveValue(Point, Sample.Direction);
		return true;
	};

	// The slices are lined up with the gravity shape and pass through its middle, so they cut it across its own axes: a
	// cylinder or corner shows rings around its axis, whatever way the shape is turned inside the field.
	// A Surface Inset stops the rings at the ground instead of letting them run on to the core (see CalculateDebugWaveValue).
	const USceneComponent* ShapeComponent = GetGravityShapeComponent();
	const FTransform GridToWorld(ShapeComponent->GetComponentQuat(), ShapeComponent->GetComponentLocation());
	TArray<FGFGravityWavePlane> Planes = UGFGravityDebugDrawComponent::MakeSlicePlanes(GridToWorld, GetInfluenceBox(GridToWorld),
		UGFGravityDebugDrawComponent::MakeGridAxes(bDebugAlongX, bDebugAlongY, bDebugAlongZ));

	// A curve in space rarely lies in those slices, so a spline also gets cross-sections along the curve: each shows rings
	// closing in on the curve, like waves around a wire.
	if (const USplineComponent* Spline = Cast<USplineComponent>(ShapeComponent))
	{
		Planes.Append(MakeSplineWavePlanes(*Spline));
	}

	DebugArrowDrawing->DrawWavePlanes(Planes, -UE_DOUBLE_BIG_NUMBER, DebugWaveCount, DebugWaveSpeed, DebugWaveThickness, GetDebugColor(), SampleWaveValue);
}

TArray<FGFGravityWavePlane> AGFGravityField::MakeSplineWavePlanes(const USplineComponent& Spline) const
{
	// Each cross-section is a square across the curve, as wide as the tube (Reach), or as the area of effect when only a
	// volume limits the field. Sections are a tube radius apart, but never more than MaxSplineWaveSections.
	const FTransform Frame(Spline.GetComponentQuat(), Spline.GetComponentLocation());
	const double HalfSize = Reach > 0.f ? static_cast<double>(Reach) : 0.5 * GetInfluenceBox(Frame).GetSize().GetMax();
	const double SplineLength = Spline.GetSplineLength();
	TArray<FGFGravityWavePlane> Planes;
	if (HalfSize <= UE_KINDA_SMALL_NUMBER || SplineLength <= UE_KINDA_SMALL_NUMBER)
	{
		return Planes;
	}

	const int32 SectionCount = FMath::Clamp(FMath::CeilToInt32(SplineLength / HalfSize), 1, MaxSplineWaveSections);
	const double CellSize = 2.0 * HalfSize / SplineWaveSectionResolution;
	for (int32 SectionIndex = 0; SectionIndex <= SectionCount; ++SectionIndex)
	{
		const double Distance = SplineLength * SectionIndex / SectionCount;
		const FVector Center = Spline.GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		const FVector Right = Spline.GetRightVectorAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		const FVector Up = Spline.GetUpVectorAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);

		FGFGravityWavePlane& Plane = Planes.AddDefaulted_GetRef();
		Plane.CountU = SplineWaveSectionResolution + 1;
		Plane.CountV = SplineWaveSectionResolution + 1;
		Plane.WorldStepU = Right * CellSize;
		Plane.WorldStepV = Up * CellSize;
		Plane.WorldOrigin = Center - (Right + Up) * HalfSize;
	}
	return Planes;
}

bool AGFGravityField::AffectsDebugArrows(const UObject* Object) const
{
	// Moves count too: the arrows follow the field on their own, but scaling it changes its shapes.
	const AActor* Actor = Cast<AActor>(Object);
	if (!Actor)
	{
		if (const UActorComponent* Component = Cast<UActorComponent>(Object))
		{
			Actor = Component->GetOwner();
		}
	}
	return Actor == this;
}

#endif

float AGFGravityField::GetGravityStrength() const
{
	if (bOverrideGravityStrength)
	{
		return GravityStrength;
	}

	const UWorld* World = GetWorld();
	return World ? FMath::Abs(World->GetGravityZ()) : GravityStrength;
}

void AGFGravityField::SetupVolume(UShapeComponent* Volume)
{
	Volume->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Volume->SetGenerateOverlapEvents(false);
	Volume->SetCanEverAffectNavigation(false);
}

bool AGFGravityField::IsPointInsideVolume(const UShapeComponent* Volume, const FVector& WorldLocation)
{
	return Volume && GetDepthInsideVolume(Volume, WorldLocation) >= 0.0;
}

double AGFGravityField::GetDepthInsideVolume(const UShapeComponent* Volume, const FVector& WorldLocation)
{
	if (const USphereComponent* Sphere = Cast<USphereComponent>(Volume))
	{
		return Sphere->GetScaledSphereRadius() - FVector::Dist(WorldLocation, Sphere->GetComponentLocation());
	}

	if (const UBoxComponent* Box = Cast<UBoxComponent>(Volume))
	{
		const FVector Local = Box->GetComponentTransform().InverseTransformPositionNoScale(WorldLocation);
		return (Box->GetScaledBoxExtent() - Local.GetAbs()).GetMin();
	}

	if (const UCapsuleComponent* Capsule = Cast<UCapsuleComponent>(Volume))
	{
		const FVector Local = Capsule->GetComponentTransform().InverseTransformPositionNoScale(WorldLocation);
		const double SegmentHalfHeight = Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere();
		const FVector ClosestOnSegment(0.0, 0.0, FMath::Clamp<double>(Local.Z, -SegmentHalfHeight, SegmentHalfHeight));
		return Capsule->GetScaledCapsuleRadius() - FVector::Dist(Local, ClosestOnSegment);
	}

	if (const UGFCylinderGravityShapeComponent* Cylinder = Cast<UGFCylinderGravityShapeComponent>(Volume))
	{
		return Cylinder->GetDepthInside(WorldLocation);
	}

	// Other shapes have no exact test: use their world bounds.
	const FBoxSphereBounds& Bounds = Volume->Bounds;
	return (Bounds.BoxExtent - (WorldLocation - Bounds.Origin).GetAbs()).GetMin();
}

#undef LOCTEXT_NAMESPACE
