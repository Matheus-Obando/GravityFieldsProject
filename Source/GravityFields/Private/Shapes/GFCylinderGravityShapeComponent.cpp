#include "Shapes/GFCylinderGravityShapeComponent.h"
#include "Engine/CollisionProfile.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "PrimitiveDrawingUtils.h"
#include "SceneManagement.h"
#include "SceneView.h"

UGFCylinderGravityShapeComponent::UGFCylinderGravityShapeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ShapeColor = FColor::Orange;
	bUseEditorCompositing = true;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UGFCylinderGravityShapeComponent::GetScaledSize(double Radius, double HalfHeight, const FVector& Scale, double& OutRadius, double& OutHalfHeight)
{
	// The smaller of the X and Y scales keeps the cylinder round, like the engine's capsule and sphere keep their shape.
	OutRadius = FMath::Max(Radius, 0.0) * FMath::Min(FMath::Abs(Scale.X), FMath::Abs(Scale.Y));
	OutHalfHeight = FMath::Max(HalfHeight, 0.0) * FMath::Abs(Scale.Z);
}

bool UGFCylinderGravityShapeComponent::IsInsideSector(const FVector2D& Radial, double RadialDistance) const
{
	const double ClampedAngle = FMath::Clamp<double>(SectorAngle, 0.0, 360.0);
	if (ClampedAngle >= 360.0)
	{
		// Skip the angle test for the whole cylinder: the cosine of 180° may round above -1 and cut a sliver off the back.
		return true;
	}

	if (RadialDistance <= UE_KINDA_SMALL_NUMBER)
	{
		// On the axis the slice's edge is as close as anything else.
		return ClampedAngle > 0.0;
	}

	// The slice is centered on the cylinder's forward (X): compare the cosine of the angle to X with the slice's half angle.
	const double CosineToForward = Radial.X / RadialDistance;
	return CosineToForward >= FMath::Cos(FMath::DegreesToRadians(0.5 * ClampedAngle));
}

void UGFCylinderGravityShapeComponent::SetCylinderSize(float NewRadius, float NewHalfHeight)
{
	CylinderRadius = FMath::Max(NewRadius, 0.f);
	CylinderHalfHeight = FMath::Max(NewHalfHeight, 0.f);
	UpdateBounds();
	MarkRenderStateDirty();
}

float UGFCylinderGravityShapeComponent::GetScaledCylinderRadius() const
{
	double Radius, HalfHeight;
	GetScaledSize(CylinderRadius, CylinderHalfHeight, GetComponentTransform().GetScale3D(), Radius, HalfHeight);
	return static_cast<float>(Radius);
}

float UGFCylinderGravityShapeComponent::GetScaledCylinderHalfHeight() const
{
	double Radius, HalfHeight;
	GetScaledSize(CylinderRadius, CylinderHalfHeight, GetComponentTransform().GetScale3D(), Radius, HalfHeight);
	return static_cast<float>(HalfHeight);
}

bool UGFCylinderGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	// Work in the cylinder's space without scale: the scaled radius and half height already hold the size.
	const FTransform& CylinderTransform = GetComponentTransform();
	double Radius, HalfHeight;
	GetScaledSize(CylinderRadius, CylinderHalfHeight, CylinderTransform.GetScale3D(), Radius, HalfHeight);
	const FVector Local = CylinderTransform.InverseTransformPositionNoScale(WorldLocation);

	// The surface is a rounded cylinder: an inner cylinder grown by EdgeRadius in every direction. Only the rims of the ends
	// that pull are rounded: an open end keeps a sharp rim, so gravity never turns towards it.
	const double EdgeRadius = FMath::Clamp(EdgeRoundness, 0.f, 1.f) * FMath::Min(Radius, HalfHeight);
	const double TopEdgeRadius = bTopEndGravity ? EdgeRadius : 0.0;
	const double BottomEdgeRadius = bBottomEndGravity ? EdgeRadius : 0.0;

	const FVector2D Radial(Local.X, Local.Y);
	const double RadialDistance = Radial.Size();

	// Distance to the whole cylinder, open ends and slice included, so the field's area of effect keeps the cylinder's shape and
	// ends at an open end; the cuts below only take gravity away. It is the distance to a rectangle with rounded corners in the
	// plane through the axis (radial distance, height), each half using the rounding of its own end.
	const double CornerRadius = Local.Z >= 0.0 ? TopEdgeRadius : BottomEdgeRadius;
	const double FromCornerRadial = RadialDistance - Radius + CornerRadius;
	const double FromCornerHeight = FMath::Abs(Local.Z) - HalfHeight + CornerRadius;
	const double OutsideCornerDistance = FVector2D(FMath::Max(FromCornerRadial, 0.0), FMath::Max(FromCornerHeight, 0.0)).Size();
	OutResult.SignedDistance = OutsideCornerDistance + FMath::Min(FMath::Max(FromCornerRadial, FromCornerHeight), 0.0) - CornerRadius;
	OutResult.Direction = FVector::ZeroVector;

	// The cuts leave no gravity, so other fields, of this Priority or a lower one, answer there.
	if ((!bTopEndGravity && Local.Z > HalfHeight) || (!bBottomEndGravity && Local.Z < -HalfHeight))
	{
		return false;
	}
	if (!IsInsideSector(Radial, RadialDistance))
	{
		return false;
	}

	// Outside the inner cylinder, gravity points at its closest point: at the axis over the round side, straight down over a
	// closed end, and around the inner rim like a torus in between, so it never jumps. Past the cuts above, an open end's height
	// is never beyond the inner cylinder, so gravity there points straight at the axis.
	const double InnerRadius = Radius - EdgeRadius;
	const double InnerTop = HalfHeight - TopEdgeRadius;
	const double InnerBottom = -(HalfHeight - BottomEdgeRadius);
	// RadialDistance is above InnerRadius (never negative) in the division, so it is never 0 there.
	const FVector2D InnerClosestRadial = RadialDistance > InnerRadius ? Radial * (InnerRadius / RadialDistance) : Radial;
	const FVector InnerClosest(InnerClosestRadial.X, InnerClosestRadial.Y, FMath::Clamp(Local.Z, InnerBottom, InnerTop));

	const FVector FromInner = Local - InnerClosest;
	const double DistanceFromInner = FromInner.Size();

	FVector LocalNormal;
	if (DistanceFromInner > UE_KINDA_SMALL_NUMBER)
	{
		// Outside the inner cylinder: the surface lies EdgeRadius further out, along the same direction.
		// Closer than that, the location is inside the body, and the same direction leads out through the nearest surface.
		LocalNormal = FromInner / DistanceFromInner;
	}
	else
	{
		// Inside the inner cylinder (deep inside the body): the nearest surface is the round side or the nearer closed end.
		// An open end is not a surface, so near it gravity keeps pointing at the axis.
		const double SideDepth = Radius - RadialDistance;
		const double TopDepth = bTopEndGravity ? HalfHeight - Local.Z : TNumericLimits<double>::Max();
		const double BottomDepth = bBottomEndGravity ? HalfHeight + Local.Z : TNumericLimits<double>::Max();
		if (FMath::Min(TopDepth, BottomDepth) <= SideDepth)
		{
			LocalNormal = FVector(0.0, 0.0, TopDepth <= BottomDepth ? 1.0 : -1.0);
		}
		else
		{
			if (RadialDistance <= UE_KINDA_SMALL_NUMBER)
			{
				// On the axis every sideways direction leads out as fast as any other: let other fields answer.
				return false;
			}
			LocalNormal = FVector(Radial.X / RadialDistance, Radial.Y / RadialDistance, 0.0);
		}
	}

	// Gravity pulls against the surface's outward normal: towards the axis on the side, straight down on an end, radially around the rim.
	OutResult.Direction = CylinderTransform.TransformVectorNoScale(-LocalNormal);
	return true;
}

double UGFCylinderGravityShapeComponent::GetDepthInside(const FVector& WorldLocation) const
{
	// The volume test uses the sharp cylinder, like the box volume uses the sharp box: rounding only bends gravity.
	const FTransform& CylinderTransform = GetComponentTransform();
	double Radius, HalfHeight;
	GetScaledSize(CylinderRadius, CylinderHalfHeight, CylinderTransform.GetScale3D(), Radius, HalfHeight);
	const FVector Local = CylinderTransform.InverseTransformPositionNoScale(WorldLocation);
	return FMath::Min(Radius - FVector2D(Local.X, Local.Y).Size(), HalfHeight - FMath::Abs(Local.Z));
}

FBox UGFCylinderGravityShapeComponent::GetReachBounds(double Reach) const
{
	// The component's bounds are kept up to date when it moves, so this stays cheap for every gravity sample.
	return Bounds.GetBox().ExpandBy(FMath::Max(Reach, 0.0));
}

bool UGFCylinderGravityShapeComponent::IsZeroExtent() const
{
	return CylinderRadius <= 0.f && CylinderHalfHeight <= 0.f;
}

FBoxSphereBounds UGFCylinderGravityShapeComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	double Radius, HalfHeight;
	GetScaledSize(CylinderRadius, CylinderHalfHeight, LocalToWorld.GetScale3D(), Radius, HalfHeight);

	// The size already holds the scale, so the box is placed with the rotation and location only.
	FTransform PlacementWithoutScale = LocalToWorld;
	PlacementWithoutScale.SetScale3D(FVector::OneVector);

	const FVector Extent(Radius, Radius, HalfHeight);
	const double SphereRadius = FMath::Sqrt(FMath::Square(Radius) + FMath::Square(HalfHeight));
	return FBoxSphereBounds(FVector::ZeroVector, Extent, SphereRadius).TransformBy(PlacementWithoutScale);
}

FPrimitiveSceneProxy* UGFCylinderGravityShapeComponent::CreateSceneProxy()
{
	/**
	 * Draws the cylinder's outline: the rim of each flat end, a few lines along the round side, spokes across each end that
	 * pulls (an open end shows its rim only), and the cut faces of a slice.
	 */
	class FGFCylinderGravityShapeSceneProxy final : public FPrimitiveSceneProxy
	{
	public:
		FGFCylinderGravityShapeSceneProxy(const UGFCylinderGravityShapeComponent* InComponent)
			: FPrimitiveSceneProxy(InComponent)
			, bDrawOnlyIfSelected(InComponent->bDrawOnlyIfSelected)
			, bTopEndGravity(InComponent->bTopEndGravity)
			, bBottomEndGravity(InComponent->bBottomEndGravity)
			, SectorAngle(FMath::Clamp(InComponent->SectorAngle, 0.f, 360.f))
			, CylinderRadius(InComponent->CylinderRadius)
			, CylinderHalfHeight(InComponent->CylinderHalfHeight)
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
			double Radius, HalfHeight;
			GetScaledSize(CylinderRadius, CylinderHalfHeight, LocalToWorld.GetScaleVector(), Radius, HalfHeight);

			const FVector Center = LocalToWorld.GetOrigin();
			const FVector AxisX = LocalToWorld.GetUnitAxis(EAxis::X);
			const FVector AxisY = LocalToWorld.GetUnitAxis(EAxis::Y);
			const FVector AxisZ = LocalToWorld.GetUnitAxis(EAxis::Z);
			const bool bWholeCylinder = SectorAngle >= 360.f;
			const double HalfAngle = FMath::DegreesToRadians(0.5 * SectorAngle);
			const double StartAngle = bWholeCylinder ? 0.0 : -HalfAngle;
			const double SweepAngle = bWholeCylinder ? UE_TWO_PI : 2.0 * HalfAngle;
			const int32 ArcSegments = FMath::Max(2, FMath::CeilToInt(OutlineCircleSides * SectorAngle / 360.f));

			// Side lines: evenly spaced around the whole cylinder; across a slice, from one edge to the other, both edges included.
			TArray<double, TInlineAllocator<OutlineSideLines + 1>> SideLineAngles;
			if (bWholeCylinder)
			{
				for (int32 LineIndex = 0; LineIndex < OutlineSideLines; LineIndex++)
				{
					SideLineAngles.Add(UE_TWO_PI * LineIndex / OutlineSideLines);
				}
			}
			else
			{
				const int32 Intervals = FMath::Max(2, FMath::CeilToInt(OutlineSideLines * SectorAngle / 360.f));
				for (int32 LineIndex = 0; LineIndex <= Intervals; LineIndex++)
				{
					SideLineAngles.Add(StartAngle + SweepAngle * LineIndex / Intervals);
				}
			}

			const auto GetRimPoint = [&](double Angle, double Height)
			{
				return Center + (AxisX * FMath::Cos(Angle) + AxisY * FMath::Sin(Angle)) * Radius + AxisZ * Height;
			};

			for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ViewIndex++)
			{
				if (!(VisibilityMap & (1 << ViewIndex)))
				{
					continue;
				}

				const FSceneView* View = Views[ViewIndex];
				const FLinearColor DrawColor = GetViewSelectionColor(OutlineColor, *View, IsSelected(), IsHovered(), false, IsIndividuallySelected());
				FPrimitiveDrawInterface* PDI = Collector.GetPDI(ViewIndex);

				for (const double Side : { 1.0, -1.0 })
				{
					const double EndHeight = Side * HalfHeight;
					const FVector EndCenter = Center + AxisZ * EndHeight;

					// The end's rim, over the slice when it is cut.
					FVector Previous = GetRimPoint(StartAngle, EndHeight);
					for (int32 Segment = 1; Segment <= ArcSegments; Segment++)
					{
						const FVector Next = GetRimPoint(StartAngle + SweepAngle * Segment / ArcSegments, EndHeight);
						PDI->DrawLine(Previous, Next, DrawColor, SDPG_World, LineThickness);
						Previous = Next;
					}

					// Spokes across an end that pulls, at the side lines' angles; a slice's edges belong to its cut faces, drawn below.
					const bool bEndPulls = Side > 0.0 ? bTopEndGravity : bBottomEndGravity;
					if (bEndPulls)
					{
						const int32 FirstSpoke = bWholeCylinder ? 0 : 1;
						const int32 SpokeEnd = bWholeCylinder ? SideLineAngles.Num() : SideLineAngles.Num() - 1;
						for (int32 SpokeIndex = FirstSpoke; SpokeIndex < SpokeEnd; SpokeIndex++)
						{
							PDI->DrawLine(EndCenter, GetRimPoint(SideLineAngles[SpokeIndex], EndHeight), DrawColor, SDPG_World, LineThickness);
						}
					}

					if (!bWholeCylinder)
					{
						// The ends of the slice's two cut faces.
						PDI->DrawLine(EndCenter, GetRimPoint(-HalfAngle, EndHeight), DrawColor, SDPG_World, LineThickness);
						PDI->DrawLine(EndCenter, GetRimPoint(HalfAngle, EndHeight), DrawColor, SDPG_World, LineThickness);
					}
				}

				for (const double Angle : SideLineAngles)
				{
					PDI->DrawLine(GetRimPoint(Angle, -HalfHeight), GetRimPoint(Angle, HalfHeight), DrawColor, SDPG_World, LineThickness);
				}
				if (!bWholeCylinder)
				{
					// The axis, where the slice's two cut faces meet.
					PDI->DrawLine(Center - AxisZ * HalfHeight, Center + AxisZ * HalfHeight, DrawColor, SDPG_World, LineThickness);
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
		const uint32 bTopEndGravity : 1;
		const uint32 bBottomEndGravity : 1;
		const float SectorAngle;
		const float CylinderRadius;
		const float CylinderHalfHeight;
		const FColor OutlineColor;
		const float LineThickness;
	};

	return new FGFCylinderGravityShapeSceneProxy(this);
}
