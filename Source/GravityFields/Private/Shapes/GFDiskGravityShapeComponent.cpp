#include "Shapes/GFDiskGravityShapeComponent.h"
#include "Engine/CollisionProfile.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "PrimitiveDrawingUtils.h"
#include "SceneManagement.h"
#include "SceneView.h"

UGFDiskGravityShapeComponent::UGFDiskGravityShapeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ShapeColor = FColor::Orange;
	bUseEditorCompositing = true;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UGFDiskGravityShapeComponent::GetScaledSize(double Radius, double DiskThickness, const FVector& Scale, double& OutRadius, double& OutThickness)
{
	// The smaller of the X and Y scales keeps the disk round, like the Cylinder Gravity Shape.
	OutRadius = FMath::Max(Radius, 0.0) * FMath::Min(FMath::Abs(Scale.X), FMath::Abs(Scale.Y));
	OutThickness = FMath::Max(DiskThickness, 0.0) * FMath::Abs(Scale.Z);
}

bool UGFDiskGravityShapeComponent::IsInsideSector(const FVector2D& Planar, double PlanarDistance) const
{
	const double ClampedAngle = FMath::Clamp<double>(SectorAngle, 0.0, 360.0);
	if (ClampedAngle >= 360.0)
	{
		// Skip the angle test for the whole disk: the cosine of 180° may round above -1 and cut a sliver off the back.
		return true;
	}

	if (PlanarDistance <= UE_KINDA_SMALL_NUMBER)
	{
		// On the axis the slice's tip is as close as anything else.
		return ClampedAngle > 0.0;
	}

	// The slice is centered on the disk's forward (X): compare the cosine of the angle to X with the slice's half angle.
	const double CosineToForward = Planar.X / PlanarDistance;
	return CosineToForward >= FMath::Cos(FMath::DegreesToRadians(0.5 * ClampedAngle));
}

void UGFDiskGravityShapeComponent::SetDiskSize(float NewRadius, float NewThickness)
{
	DiskRadius = FMath::Max(NewRadius, 0.f);
	Thickness = FMath::Max(NewThickness, 0.f);
	UpdateBounds();
	MarkRenderStateDirty();
}

float UGFDiskGravityShapeComponent::GetScaledDiskRadius() const
{
	double Radius, DiskThickness;
	GetScaledSize(DiskRadius, Thickness, GetComponentTransform().GetScale3D(), Radius, DiskThickness);
	return static_cast<float>(Radius);
}

float UGFDiskGravityShapeComponent::GetScaledDiskThickness() const
{
	double Radius, DiskThickness;
	GetScaledSize(DiskRadius, Thickness, GetComponentTransform().GetScale3D(), Radius, DiskThickness);
	return static_cast<float>(DiskThickness);
}

bool UGFDiskGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	// Work in the disk's space without scale: the scaled radius and thickness already hold the size.
	const FTransform& DiskTransform = GetComponentTransform();
	double Radius, DiskThickness;
	GetScaledSize(DiskRadius, Thickness, DiskTransform.GetScale3D(), Radius, DiskThickness);
	const FVector Local = DiskTransform.InverseTransformPositionNoScale(WorldLocation);

	const double Height = Local.Z;
	const FVector2D Planar(Local.X, Local.Y);
	const double PlanarDistance = Planar.Size();

	// Gravity points at the closest point of the disk: straight across it over the disk, and at the rim past its edge.
	// At the edge both give the same direction, so gravity never jumps. The thickness only moves the surface out: the
	// faces lie half of it from the disk, and the rim is rounded by the same amount, like a coin.
	const bool bOverDisk = PlanarDistance <= Radius;
	FVector LocalNormal;
	double DistanceToDisk;
	if (bOverDisk)
	{
		// Exactly on the disk, pull down, as if from above: a pure function needs one answer everywhere.
		LocalNormal = FVector(0.0, 0.0, Height >= 0.0 ? 1.0 : -1.0);
		DistanceToDisk = FMath::Abs(Height);
	}
	else
	{
		// PlanarDistance is above Radius (never negative), so it is never 0 here, and neither is the distance to the rim.
		const FVector RimPoint(Planar.X * (Radius / PlanarDistance), Planar.Y * (Radius / PlanarDistance), 0.0);
		const FVector FromRim = Local - RimPoint;
		DistanceToDisk = FromRim.Size();
		LocalNormal = FromRim / DistanceToDisk;
	}

	// The distance ignores the cuts below, so the field's area of effect keeps the whole disk's shape; the cuts only take gravity away.
	OutResult.SignedDistance = DistanceToDisk - 0.5 * DiskThickness;
	OutResult.Direction = FVector::ZeroVector;

	// The cuts leave no gravity, so other fields, of this Priority or a lower one, answer there.
	if (!bBothSides && Height < 0.0)
	{
		return false;
	}
	if (!bOverDisk && !bEdgeGravity)
	{
		return false;
	}
	if (!IsInsideSector(Planar, PlanarDistance))
	{
		return false;
	}

	// Gravity pulls against the surface's outward normal: straight at the disk over it, radially around the rim past it.
	OutResult.Direction = DiskTransform.TransformVectorNoScale(-LocalNormal);
	return true;
}

FBox UGFDiskGravityShapeComponent::GetReachBounds(double Reach) const
{
	// The component's bounds are kept up to date when it moves, so this stays cheap for every gravity sample.
	return Bounds.GetBox().ExpandBy(FMath::Max(Reach, 0.0));
}

bool UGFDiskGravityShapeComponent::IsZeroExtent() const
{
	return DiskRadius <= 0.f && Thickness <= 0.f;
}

FBoxSphereBounds UGFDiskGravityShapeComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	double Radius, DiskThickness;
	GetScaledSize(DiskRadius, Thickness, LocalToWorld.GetScale3D(), Radius, DiskThickness);
	const double HalfThickness = 0.5 * DiskThickness;

	// The size already holds the scale, so the box is placed with the rotation and location only.
	FTransform PlacementWithoutScale = LocalToWorld;
	PlacementWithoutScale.SetScale3D(FVector::OneVector);

	const FVector Extent(Radius, Radius, HalfThickness);
	const double SphereRadius = FMath::Sqrt(FMath::Square(Radius) + FMath::Square(HalfThickness));
	return FBoxSphereBounds(FVector::ZeroVector, Extent, SphereRadius).TransformBy(PlacementWithoutScale);
}

FPrimitiveSceneProxy* UGFDiskGravityShapeComponent::CreateSceneProxy()
{
	/** Draws the disk's outline: its faces (or the disk itself when flat), the slice, and arrows on the sides that pull. */
	class FGFDiskGravityShapeSceneProxy final : public FPrimitiveSceneProxy
	{
	public:
		FGFDiskGravityShapeSceneProxy(const UGFDiskGravityShapeComponent* InComponent)
			: FPrimitiveSceneProxy(InComponent)
			, bDrawOnlyIfSelected(InComponent->bDrawOnlyIfSelected)
			, bBothSides(InComponent->bBothSides)
			, DiskRadius(InComponent->DiskRadius)
			, Thickness(InComponent->Thickness)
			, SectorAngle(FMath::Clamp(InComponent->SectorAngle, 0.f, 360.f))
			, OutlineColor(InComponent->ShapeColor)
			, LineThickness(InComponent->LineThickness)
		{
			bWillEverBeLit = false;
		}

		virtual SIZE_T GetTypeHash() const override
		{
			static size_t UniquePointer;
			return reinterpret_cast<size_t>(&UniquePointer);
		}

		virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap, FMeshElementCollector& Collector) const override
		{
			// The scale is read from the render transform, so scaling the component in the editor updates the outline without a new proxy.
			const FMatrix& LocalToWorld = GetLocalToWorld();
			double Radius, DiskThickness;
			GetScaledSize(DiskRadius, Thickness, LocalToWorld.GetScaleVector(), Radius, DiskThickness);
			const double HalfThickness = 0.5 * DiskThickness;

			const FVector Center = LocalToWorld.GetOrigin();
			const FVector AxisX = LocalToWorld.GetUnitAxis(EAxis::X);
			const FVector AxisY = LocalToWorld.GetUnitAxis(EAxis::Y);
			const FVector AxisZ = LocalToWorld.GetUnitAxis(EAxis::Z);

			const bool bWholeDisk = SectorAngle >= 360.f;
			const double HalfAngle = FMath::DegreesToRadians(0.5 * SectorAngle);
			const double StartAngle = bWholeDisk ? 0.0 : -HalfAngle;
			const double SweepAngle = bWholeDisk ? UE_TWO_PI : 2.0 * HalfAngle;
			const int32 ArcSegments = FMath::Max(2, FMath::CeilToInt(OutlineCircleSides * SectorAngle / 360.f));

			const auto GetRimPoint = [&](double Angle, double Height)
			{
				return Center + (AxisX * FMath::Cos(Angle) + AxisY * FMath::Sin(Angle)) * Radius + AxisZ * Height;
			};

			// A flat disk is drawn once; a thick one shows both faces.
			TArray<double, TInlineAllocator<2>> FaceHeights;
			if (HalfThickness > UE_KINDA_SMALL_NUMBER)
			{
				FaceHeights = { HalfThickness, -HalfThickness };
			}
			else
			{
				FaceHeights = { 0.0 };
			}

			const double ArrowLength = FMath::Max(OutlineArrowLengthFraction * Radius, 1.0);
			const double ArrowHeadLength = 0.25 * ArrowLength;

			for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ViewIndex++)
			{
				if (!(VisibilityMap & (1 << ViewIndex)))
				{
					continue;
				}

				const FSceneView* View = Views[ViewIndex];
				const FLinearColor DrawColor = GetViewSelectionColor(OutlineColor, *View, IsSelected(), IsHovered(), false, IsIndividuallySelected());
				FPrimitiveDrawInterface* PDI = Collector.GetPDI(ViewIndex);

				for (const double FaceHeight : FaceHeights)
				{
					FVector Previous = GetRimPoint(StartAngle, FaceHeight);
					for (int32 Segment = 1; Segment <= ArcSegments; Segment++)
					{
						const FVector Next = GetRimPoint(StartAngle + SweepAngle * Segment / ArcSegments, FaceHeight);
						PDI->DrawLine(Previous, Next, DrawColor, SDPG_World, LineThickness);
						Previous = Next;
					}

					if (!bWholeDisk)
					{
						// The two straight edges of the slice.
						const FVector FaceCenter = Center + AxisZ * FaceHeight;
						PDI->DrawLine(FaceCenter, GetRimPoint(-HalfAngle, FaceHeight), DrawColor, SDPG_World, LineThickness);
						PDI->DrawLine(FaceCenter, GetRimPoint(HalfAngle, FaceHeight), DrawColor, SDPG_World, LineThickness);
					}
				}

				if (FaceHeights.Num() > 1)
				{
					// Lines across the thickness along the rim, ending on the slice's edges when it is cut.
					for (int32 LineIndex = 0; LineIndex < OutlineSideLines; LineIndex++)
					{
						const double Angle = bWholeDisk
							? UE_TWO_PI * LineIndex / OutlineSideLines
							: StartAngle + SweepAngle * LineIndex / (OutlineSideLines - 1);
						PDI->DrawLine(GetRimPoint(Angle, -HalfThickness), GetRimPoint(Angle, HalfThickness), DrawColor, SDPG_World, LineThickness);
					}
					if (!bWholeDisk)
					{
						PDI->DrawLine(Center - AxisZ * HalfThickness, Center + AxisZ * HalfThickness, DrawColor, SDPG_World, LineThickness);
					}
				}

				// Arrows pointing at the disk from each side that pulls.
				for (const double Side : { 1.0, -1.0 })
				{
					if (Side < 0.0 && !bBothSides)
					{
						continue;
					}
					const FVector Up = AxisZ * Side;
					const FVector Tip = Center + Up * HalfThickness;
					PDI->DrawLine(Tip + Up * ArrowLength, Tip, DrawColor, SDPG_World, LineThickness);
					PDI->DrawLine(Tip, Tip + (Up + AxisX * 0.5) * ArrowHeadLength, DrawColor, SDPG_World, LineThickness);
					PDI->DrawLine(Tip, Tip + (Up - AxisX * 0.5) * ArrowHeadLength, DrawColor, SDPG_World, LineThickness);
				}
			}
		}

		virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
		{
			// Same rules as the engine's shape components: shown with the component, or with the Collision show flag when it collides.
			const bool bProxyVisible = !bDrawOnlyIfSelected || IsSelected();
			const bool bShowForCollision = View->Family->EngineShowFlags.Collision && IsCollisionEnabled();

			FPrimitiveViewRelevance Result;
			Result.bDrawRelevance = (IsShown(View) && bProxyVisible) || bShowForCollision;
			Result.bDynamicRelevance = true;
			Result.bShadowRelevance = IsShadowCast(View);
			Result.bEditorPrimitiveRelevance = UseEditorCompositing(View);
			return Result;
		}

		virtual uint32 GetMemoryFootprint() const override { return sizeof(*this) + GetAllocatedSize(); }

	private:
		const uint32 bDrawOnlyIfSelected : 1;
		const uint32 bBothSides : 1;
		const float DiskRadius;
		const float Thickness;
		const float SectorAngle;
		const FColor OutlineColor;
		const float LineThickness;
	};

	return new FGFDiskGravityShapeSceneProxy(this);
}
