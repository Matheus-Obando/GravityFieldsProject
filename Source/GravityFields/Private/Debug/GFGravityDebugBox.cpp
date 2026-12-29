#include "Debug/GFGravityDebugBox.h"
#include "Debug/GFGravityDebugDrawComponent.h"
#include "Fields/GFGravityField.h"
#include "GFGravitySubsystem.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

AGFGravityDebugBox::AGFGravityDebugBox()
{
	PrimaryActorTick.bCanEverTick = false;

	// Left out of packaged games. IsEditorOnlyLoadedInPIE keeps it in play-in-editor.
	bIsEditorOnlyActor = true;

	DebugArea = CreateDefaultSubobject<UBoxComponent>(TEXT("DebugArea"));
	DebugArea->InitBoxExtent(FVector(1000.0));
	DebugArea->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	DebugArea->SetGenerateOverlapEvents(false);
	DebugArea->ShapeColor = FColor::Silver;
	SetRootComponent(DebugArea);

	// The arrows show the gravity at fixed places in the world, so they stay put while the box is dragged and are
	// calculated again when the drag ends: the drawing sits at the world origin instead of following the box.
	ArrowDrawing = CreateDefaultSubobject<UGFGravityDebugDrawComponent>(TEXT("ArrowDrawing"));
	ArrowDrawing->SetupAttachment(DebugArea);
	ArrowDrawing->SetUsingAbsoluteLocation(true);
	ArrowDrawing->SetUsingAbsoluteRotation(true);
	ArrowDrawing->SetUsingAbsoluteScale(true);
	ArrowDrawing->OnRefreshArrows.BindUObject(this, &AGFGravityDebugBox::RefreshNow);
#if WITH_EDITOR
	ArrowDrawing->AffectsArrows.BindUObject(this, &AGFGravityDebugBox::AffectsArrows);
#endif
}

void AGFGravityDebugBox::Refresh()
{
	RefreshNow();
}

void AGFGravityDebugBox::RequestRefresh()
{
	if (ArrowDrawing)
	{
		ArrowDrawing->RequestRefresh();
	}
}

void AGFGravityDebugBox::BeginPlay()
{
	Super::BeginPlay();

	if (!bShowDuringPlay)
	{
		return;
	}

	// Next frame, so every gravity field has begun play first.
	RequestRefresh();

	if (PlayRefreshInterval > 0.f)
	{
		GetWorldTimerManager().SetTimer(PlayRefreshTimerHandle, this, &AGFGravityDebugBox::RefreshNow, PlayRefreshInterval, true);
	}
}

void AGFGravityDebugBox::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PlayRefreshTimerHandle);

	Super::EndPlay(EndPlayReason);
}

void AGFGravityDebugBox::RefreshNow()
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown || !DebugArea || !ArrowDrawing)
	{
		return;
	}

	// The grid follows the box's location and rotation. A negative scale, such as while a scale drag passes through zero,
	// only mirrors the box, so its size is taken as positive.
	const FTransform GridToWorld(DebugArea->GetComponentQuat(), DebugArea->GetComponentLocation());
	const FVector Extent = DebugArea->GetScaledBoxExtent().GetAbs();
	const FBox AreaBounds = FBox(-Extent, Extent).TransformBy(GridToWorld);

	// Only the fields that can reach the box are tested at each point. Fields do not register outside play, so they are gathered here.
	TArray<TObjectPtr<AGFGravityField>> Fields;
	for (TActorIterator<AGFGravityField> FieldIterator(World); FieldIterator; ++FieldIterator)
	{
		AGFGravityField* Field = *FieldIterator;
		if (IsValid(Field) && Field->IsEnabled() && Field->GetInfluenceBounds().GetBox().Intersect(AreaBounds))
		{
			Fields.Add(Field);
		}
	}
	UGFGravitySubsystem::SortFields(Fields);

	RefreshArrows(GridToWorld, Extent, Fields);
	RefreshWaves(GridToWorld, Extent, Fields);
}

void AGFGravityDebugBox::RefreshArrows(const FTransform& GridToWorld, const FVector& Extent, const TArray<TObjectPtr<AGFGravityField>>& Fields)
{
	ArrowDrawing->SetArrowFlow(bAnimateArrows, ArrowFlowSpeed);

	if (!bShowArrows)
	{
		ArrowDrawing->ClearArrows();
		ArrowStatus.Reset();
		SetOutlineColor(FColor::Silver);
		return;
	}

	TArray<FGFGravityContribution> Contributions;
	const int64 GridPointCount = ArrowDrawing->DrawArrowGrid(GridToWorld, FBox(-Extent, Extent), ArrowSpacing, ArrowLength,
		[this, &Fields, &Contributions](const FVector& Point, FVector& OutDirection, FColor& OutColor)
		{
			// Without a field the sample keeps its default: straight down, as the World Settings gravity pulls.
			FGFGravitySample Sample;
			if (UGFGravitySubsystem::SampleFields(Fields, Point, Sample, &Contributions))
			{
				OutColor = BlendFieldColors(Contributions, Sample);
			}
			else if (bShowWorldGravity)
			{
				OutColor = FColor::Silver;
			}
			else
			{
				return false;
			}
			OutDirection = Sample.Direction;
			return true;
		}, UGFGravityDebugDrawComponent::MakeGridAxes(bShowAlongX, bShowAlongY, bShowAlongZ));

	ArrowStatus = UGFGravityDebugDrawComponent::DescribeArrows(GridPointCount, ArrowDrawing->GetArrowCount());

	// A red outline tells why the box went empty.
	SetOutlineColor(GridPointCount > UGFGravityDebugDrawComponent::MaxGridPoints ? FColor::Red : FColor::Silver);
}

void AGFGravityDebugBox::SetOutlineColor(const FColor& NewOutlineColor)
{
	if (DebugArea->ShapeColor != NewOutlineColor)
	{
		DebugArea->ShapeColor = NewOutlineColor;
		DebugArea->MarkRenderStateDirty();
	}
}

void AGFGravityDebugBox::RefreshWaves(const FTransform& GridToWorld, const FVector& Extent, const TArray<TObjectPtr<AGFGravityField>>& Fields)
{
	if (!bShowWaves)
	{
		ArrowDrawing->ClearWaves();
		return;
	}

	// The combined gravity has no single surface, so the value is blended like the gravity: each contributing field's own
	// wave value, weighted as SampleFields weighs it. Near one field the rings match that field's waves; between fields of
	// the same priority they bend from one shape to the other.
	TArray<FGFGravityContribution> Contributions;
	ArrowDrawing->DrawWaveSlices(GridToWorld, FBox(-Extent, Extent), -UE_DOUBLE_BIG_NUMBER, WaveCount, WaveSpeed, WaveThickness, WaveColor,
		[&Fields, &Contributions](const FVector& Point, double& OutValue)
		{
			FGFGravitySample Sample;
			if (!UGFGravitySubsystem::SampleFields(Fields, Point, Sample, &Contributions))
			{
				return false;
			}

			double TotalWeight = 0.0;
			double WeightedValue = 0.0;
			for (const FGFGravityContribution& Contribution : Contributions)
			{
				if (Contribution.Field)
				{
					TotalWeight += Contribution.Weight;
					WeightedValue += Contribution.Weight * Contribution.Field->CalculateDebugWaveValue(Point, Sample.Direction);
				}
			}

			// Contributors that all weigh 0 (or a single one) leave the dominant field in charge, as in SampleFields.
			if (TotalWeight > UE_SMALL_NUMBER)
			{
				OutValue = WeightedValue / TotalWeight;
			}
			else if (Sample.Field)
			{
				OutValue = Sample.Field->CalculateDebugWaveValue(Point, Sample.Direction);
			}
			else
			{
				return false;
			}
			return true;
		}, UGFGravityDebugDrawComponent::MakeGridAxes(bShowAlongX, bShowAlongY, bShowAlongZ));
}

FColor AGFGravityDebugBox::BlendFieldColors(const TArray<FGFGravityContribution>& Contributions, const FGFGravitySample& Sample)
{
	double TotalWeight = 0.0;
	for (const FGFGravityContribution& Contribution : Contributions)
	{
		TotalWeight += Contribution.Weight;
	}

	if (TotalWeight <= 0.0)
	{
		return Sample.Field ? Sample.Field->GetDebugColor() : FColor::Silver;
	}

	// Mixed in linear space, each field by its share, so blend zones show a gradient between the fields' colors.
	FLinearColor MixedColor(0.f, 0.f, 0.f, 0.f);
	for (const FGFGravityContribution& Contribution : Contributions)
	{
		MixedColor += FLinearColor(Contribution.Field->GetDebugColor()) * static_cast<float>(Contribution.Weight / TotalWeight);
	}
	return MixedColor.ToFColor(true);
}

#if WITH_EDITOR

bool AGFGravityDebugBox::AffectsArrows(const UObject* Object) const
{
	// With Auto Refresh off, nothing recalculates the arrows but Refresh, not even changes to the box.
	if (!bAutoRefresh)
	{
		return false;
	}

	const AActor* Actor = Cast<AActor>(Object);
	if (!Actor)
	{
		if (const UActorComponent* Component = Cast<UActorComponent>(Object))
		{
			Actor = Component->GetOwner();
		}
	}

	return Actor && Actor->GetWorld() == GetWorld() && (Actor == this || Actor->IsA<AGFGravityField>());
}

#endif
