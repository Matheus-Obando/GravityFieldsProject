#include "Shapes/GFTorusGravityShapeComponent.h"
#include "Engine/CollisionProfile.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "PrimitiveDrawingUtils.h"
#include "SceneManagement.h"
#include "SceneView.h"

UGFTorusGravityShapeComponent::UGFTorusGravityShapeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ShapeColor = FColor::Orange;
	bUseEditorCompositing = true;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UGFTorusGravityShapeComponent::GetScaledSize(double UnscaledTorusRadius, double UnscaledRingWidth, double UnscaledTubeRadius, const FVector& Scale,
	double& OutTorusRadius, double& OutRingWidth, double& OutTubeRadius)
{
	// The smaller of the X and Y scales keeps the ring round, like the Cylinder and Disk Gravity Shapes.
	const double PlanarScale = FMath::Min(FMath::Abs(Scale.X), FMath::Abs(Scale.Y));
	OutTorusRadius = FMath::Max(UnscaledTorusRadius, 0.0) * PlanarScale;
	OutRingWidth = FMath::Max(UnscaledRingWidth, 0.0) * PlanarScale;
	OutTubeRadius = FMath::Max(UnscaledTubeRadius, 0.0) * FMath::Abs(Scale.Z);
}

bool UGFTorusGravityShapeComponent::IsInsideSector(const FVector2D& Planar, double PlanarDistance) const
{
	const double ClampedAngle = FMath::Clamp<double>(SectorAngle, 0.0, 360.0);
	if (ClampedAngle >= 360.0)
	{
		// Skip the angle test for the whole ring: the cosine of 180° may round above -1 and cut a sliver off the back.
		return true;
	}

	if (PlanarDistance <= UE_KINDA_SMALL_NUMBER)
	{
		// On the axis the slice's tip is as close as anything else.
		return ClampedAngle > 0.0;
	}

	// The slice is centered on the ring's forward (X): compare the cosine of the angle to X with the slice's half angle.
	const double CosineToForward = Planar.X / PlanarDistance;
	return CosineToForward >= FMath::Cos(FMath::DegreesToRadians(0.5 * ClampedAngle));
}

void UGFTorusGravityShapeComponent::SetTorusSize(float NewTorusRadius, float NewRingWidth, float NewTubeRadius)
{
	TorusRadius = FMath::Max(NewTorusRadius, 0.f);
	RingWidth = FMath::Max(NewRingWidth, 0.f);
	TubeRadius = FMath::Max(NewTubeRadius, 0.f);
	UpdateBounds();
	MarkRenderStateDirty();
}

float UGFTorusGravityShapeComponent::GetScaledTorusRadius() const
{
	double Radius, Width, Tube;
	GetScaledSize(TorusRadius, RingWidth, TubeRadius, GetComponentTransform().GetScale3D(), Radius, Width, Tube);
	return static_cast<float>(Radius);
}

float UGFTorusGravityShapeComponent::GetScaledRingWidth() const
{
	double Radius, Width, Tube;
	GetScaledSize(TorusRadius, RingWidth, TubeRadius, GetComponentTransform().GetScale3D(), Radius, Width, Tube);
	return static_cast<float>(Width);
}

float UGFTorusGravityShapeComponent::GetScaledTubeRadius() const
{
	double Radius, Width, Tube;
	GetScaledSize(TorusRadius, RingWidth, TubeRadius, GetComponentTransform().GetScale3D(), Radius, Width, Tube);
	return static_cast<float>(Tube);
}

bool UGFTorusGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	// Work in the ring's space without scale: the scaled sizes already hold the scale.
	const FTransform& TorusTransform = GetComponentTransform();
	double Radius, Width, Tube;
	GetScaledSize(TorusRadius, RingWidth, TubeRadius, TorusTransform.GetScale3D(), Radius, Width, Tube);
	const FVector Local = TorusTransform.InverseTransformPositionNoScale(WorldLocation);

	// The core is a flat band around the axis, between these radii; with no width it is a circle.
	const double InnerRadius = FMath::Max(Radius - 0.5 * Width, 0.0);
	const double OuterRadius = Radius + 0.5 * Width;

	const double Height = Local.Z;
	const FVector2D Planar(Local.X, Local.Y);
	const double PlanarDistance = Planar.Size();

	// Gravity points at the closest point of the core: straight across the band over it, at the inner edge in the hole and at
	// the outer edge past it. The directions agree where the regions meet, so gravity never jumps. On a donut this is the
	// closest point of the tube's center circle. The surface lies Tube further out, along the same direction.
	const bool bInHole = PlanarDistance < InnerRadius;
	const bool bPastOuterEdge = PlanarDistance > OuterRadius;
	bool bDirectionDefined = true;
	FVector LocalNormal = FVector::ZAxisVector;
	double DistanceToCore;
	if (!bInHole && !bPastOuterEdge)
	{
		// Exactly on the band, pull down, as if from above: a pure function needs one answer everywhere.
		LocalNormal = FVector(0.0, 0.0, Height >= 0.0 ? 1.0 : -1.0);
		DistanceToCore = FMath::Abs(Height);
	}
	else if (PlanarDistance <= UE_KINDA_SMALL_NUMBER)
	{
		// The middle of the hole: the inner edge is as close in every direction.
		bDirectionDefined = false;
		DistanceToCore = FMath::Sqrt(FMath::Square(InnerRadius) + FMath::Square(Height));
	}
	else
	{
		// In the hole or past the outer edge, so the location is off the core across the ring and the distance is never 0.
		const double EdgeRadius = bInHole ? InnerRadius : OuterRadius;
		const FVector EdgePoint(Planar.X * (EdgeRadius / PlanarDistance), Planar.Y * (EdgeRadius / PlanarDistance), 0.0);
		const FVector FromEdge = Local - EdgePoint;
		DistanceToCore = FromEdge.Size();
		LocalNormal = FromEdge / DistanceToCore;
	}

	// The distance ignores the cuts below, so the field's area of effect keeps the whole ring's shape; the cuts only take gravity away.
	OutResult.SignedDistance = DistanceToCore - Tube;
	OutResult.Direction = FVector::ZeroVector;

	// The cuts leave no gravity, so other fields, of this Priority or a lower one, answer there.
	if (!bBothSides && Height < 0.0)
	{
		return false;
	}
	if ((bInHole && !bInnerEdgeGravity) || (bPastOuterEdge && !bOuterEdgeGravity))
	{
		return false;
	}
	if (!bDirectionDefined || !IsInsideSector(Planar, PlanarDistance))
	{
		return false;
	}

	// Gravity pulls against the surface's outward normal: towards the core.
	OutResult.Direction = TorusTransform.TransformVectorNoScale(-LocalNormal);
	return true;
}

FBox UGFTorusGravityShapeComponent::GetReachBounds(double Reach) const
{
	// The component's bounds are kept up to date when it moves, so this stays cheap for every gravity sample.
	return Bounds.GetBox().ExpandBy(FMath::Max(Reach, 0.0));
}

bool UGFTorusGravityShapeComponent::IsZeroExtent() const
{
	return TorusRadius <= 0.f && RingWidth <= 0.f && TubeRadius <= 0.f;
}

FBoxSphereBounds UGFTorusGravityShapeComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	double Radius, Width, Tube;
	GetScaledSize(TorusRadius, RingWidth, TubeRadius, LocalToWorld.GetScale3D(), Radius, Width, Tube);
	const double OuterExtent = Radius + 0.5 * Width + Tube;

	// The sizes already hold the scale, so the box is placed with the rotation and location only.
	FTransform PlacementWithoutScale = LocalToWorld;
	PlacementWithoutScale.SetScale3D(FVector::OneVector);

	const FVector Extent(OuterExtent, OuterExtent, Tube);
	const double SphereRadius = FMath::Sqrt(FMath::Square(OuterExtent) + FMath::Square(Tube));
	return FBoxSphereBounds(FVector::ZeroVector, Extent, SphereRadius).TransformBy(PlacementWithoutScale);
}

FPrimitiveSceneProxy* UGFTorusGravityShapeComponent::CreateSceneProxy()
{
	/** Draws the ring's outline: circles around the axis, a few cross-sections of the tube, and arrows on the sides and edges that pull. */
	class FGFTorusGravityShapeSceneProxy final : public FPrimitiveSceneProxy
	{
	public:
		FGFTorusGravityShapeSceneProxy(const UGFTorusGravityShapeComponent* InComponent)
			: FPrimitiveSceneProxy(InComponent)
			, bDrawOnlyIfSelected(InComponent->bDrawOnlyIfSelected)
			, bBothSides(InComponent->bBothSides)
			, bInnerEdgeGravity(InComponent->bInnerEdgeGravity)
			, bOuterEdgeGravity(InComponent->bOuterEdgeGravity)
			, TorusRadius(InComponent->TorusRadius)
			, RingWidth(InComponent->RingWidth)
			, TubeRadius(InComponent->TubeRadius)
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
			double Radius, Width, Tube;
			GetScaledSize(TorusRadius, RingWidth, TubeRadius, LocalToWorld.GetScaleVector(), Radius, Width, Tube);
			const double InnerRadius = FMath::Max(Radius - 0.5 * Width, 0.0);
			const double OuterRadius = Radius + 0.5 * Width;
			const bool bHasTube = Tube > UE_KINDA_SMALL_NUMBER;
			const bool bHasBand = OuterRadius - InnerRadius > UE_KINDA_SMALL_NUMBER;

			const FVector Center = LocalToWorld.GetOrigin();
			const FVector AxisX = LocalToWorld.GetUnitAxis(EAxis::X);
			const FVector AxisY = LocalToWorld.GetUnitAxis(EAxis::Y);
			const FVector AxisZ = LocalToWorld.GetUnitAxis(EAxis::Z);

			const bool bWholeRing = SectorAngle >= 360.f;
			const double HalfAngle = FMath::DegreesToRadians(0.5 * SectorAngle);
			const double StartAngle = bWholeRing ? 0.0 : -HalfAngle;
			const double SweepAngle = bWholeRing ? UE_TWO_PI : 2.0 * HalfAngle;
			const int32 ArcSegments = FMath::Max(2, FMath::CeilToInt(OutlineCircleSides * SectorAngle / 360.f));

			// A point at an angle around the axis, a distance from the axis and a height. A negative distance lands on the
			// opposite side, which is where a fat tube's cross-section crosses the axis.
			const auto GetPoint = [&](double Angle, double RadialDistance, double Height)
			{
				return Center + (AxisX * FMath::Cos(Angle) + AxisY * FMath::Sin(Angle)) * RadialDistance + AxisZ * Height;
			};

			// Circles around the axis, as (distance from the axis, height): the outermost and innermost lines of the tube, and
			// the edges of the flat top and bottom.
			TArray<FVector2D, TInlineAllocator<6>> Circles;
			if (bHasTube)
			{
				Circles.Add(FVector2D(OuterRadius + Tube, 0.0));
				if (InnerRadius - Tube > UE_KINDA_SMALL_NUMBER)
				{
					Circles.Add(FVector2D(InnerRadius - Tube, 0.0));
				}
				Circles.Add(FVector2D(OuterRadius, Tube));
				Circles.Add(FVector2D(OuterRadius, -Tube));
				if (bHasBand)
				{
					Circles.Add(FVector2D(InnerRadius, Tube));
					Circles.Add(FVector2D(InnerRadius, -Tube));
				}
			}
			else
			{
				Circles.Add(FVector2D(OuterRadius, 0.0));
				if (bHasBand && InnerRadius > UE_KINDA_SMALL_NUMBER)
				{
					Circles.Add(FVector2D(InnerRadius, 0.0));
				}
			}

			const double ArrowLength = FMath::Max(OutlineArrowLengthFraction * Radius, 1.0);

			// The inner edge's arrow starts in the hole and ends on the tube. When the tube leaves too little room in the hole, it
			// ends on the core instead, so it stays visible. It never crosses the axis.
			const double HoleRadius = InnerRadius - Tube;
			const double InnerTipRadius = HoleRadius >= 0.5 * ArrowLength ? HoleRadius : InnerRadius;
			const double InnerArrowLength = FMath::Min(ArrowLength, InnerTipRadius);

			for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ViewIndex++)
			{
				if (!(VisibilityMap & (1 << ViewIndex)))
				{
					continue;
				}

				const FSceneView* View = Views[ViewIndex];
				const FLinearColor DrawColor = GetViewSelectionColor(OutlineColor, *View, IsSelected(), IsHovered(), false, IsIndividuallySelected());
				FPrimitiveDrawInterface* PDI = Collector.GetPDI(ViewIndex);

				for (const FVector2D& Circle : Circles)
				{
					FVector Previous = GetPoint(StartAngle, Circle.X, Circle.Y);
					for (int32 Segment = 1; Segment <= ArcSegments; Segment++)
					{
						const FVector Next = GetPoint(StartAngle + SweepAngle * Segment / ArcSegments, Circle.X, Circle.Y);
						PDI->DrawLine(Previous, Next, DrawColor, SDPG_World, LineThickness);
						Previous = Next;
					}
				}

				// Cross-sections of the tube, on the slice's edges when it is cut: the band's top and bottom, closed by a half
				// circle around each edge.
				for (int32 SectionIndex = 0; SectionIndex < OutlineSections; SectionIndex++)
				{
					const double Angle = bWholeRing
						? UE_TWO_PI * SectionIndex / OutlineSections
						: StartAngle + SweepAngle * SectionIndex / (OutlineSections - 1);

					if (!bHasTube)
					{
						if (bHasBand)
						{
							PDI->DrawLine(GetPoint(Angle, InnerRadius, 0.0), GetPoint(Angle, OuterRadius, 0.0), DrawColor, SDPG_World, LineThickness);
						}
						continue;
					}

					if (bHasBand)
					{
						PDI->DrawLine(GetPoint(Angle, InnerRadius, Tube), GetPoint(Angle, OuterRadius, Tube), DrawColor, SDPG_World, LineThickness);
						PDI->DrawLine(GetPoint(Angle, InnerRadius, -Tube), GetPoint(Angle, OuterRadius, -Tube), DrawColor, SDPG_World, LineThickness);
					}

					for (const bool bOuterHalf : { true, false })
					{
						// From the top to the bottom, around the outside of the outer edge or the inside of the inner edge.
						const double EdgeRadius = bOuterHalf ? OuterRadius : InnerRadius;
						const double FirstSectionAngle = UE_HALF_PI;
						const double SectionSweep = bOuterHalf ? -UE_PI : UE_PI;
						FVector Previous = GetPoint(Angle, EdgeRadius + Tube * FMath::Cos(FirstSectionAngle), Tube * FMath::Sin(FirstSectionAngle));
						for (int32 Segment = 1; Segment <= OutlineSectionArcSides; Segment++)
						{
							const double SectionAngle = FirstSectionAngle + SectionSweep * Segment / OutlineSectionArcSides;
							const FVector Next = GetPoint(Angle, EdgeRadius + Tube * FMath::Cos(SectionAngle), Tube * FMath::Sin(SectionAngle));
							PDI->DrawLine(Previous, Next, DrawColor, SDPG_World, LineThickness);
							Previous = Next;
						}
					}
				}

				// An arrow that ends at Tip and comes from the Away side. HeadSide is the axis its head opens along.
				const auto DrawArrow = [&](const FVector& Tip, const FVector& Away, const FVector& HeadSide, double Length)
				{
					const double HeadLength = 0.25 * Length;
					PDI->DrawLine(Tip + Away * Length, Tip, DrawColor, SDPG_World, LineThickness);
					PDI->DrawLine(Tip, Tip + (Away + HeadSide * 0.5) * HeadLength, DrawColor, SDPG_World, LineThickness);
					PDI->DrawLine(Tip, Tip + (Away - HeadSide * 0.5) * HeadLength, DrawColor, SDPG_World, LineThickness);
				};

				// Arrows pointing at the ring from each side and each edge that pulls, on its forward (X).
				for (const double Side : { 1.0, -1.0 })
				{
					if (Side < 0.0 && !bBothSides)
					{
						continue;
					}
					DrawArrow(GetPoint(0.0, Radius, Side * Tube), AxisZ * Side, AxisX, ArrowLength);
				}
				if (bOuterEdgeGravity)
				{
					DrawArrow(GetPoint(0.0, OuterRadius + Tube, 0.0), AxisX, AxisZ, ArrowLength);
				}
				if (bInnerEdgeGravity && InnerRadius > UE_KINDA_SMALL_NUMBER)
				{
					// A band that reaches the axis has no hole, so it has no inner edge to show.
					DrawArrow(GetPoint(0.0, InnerTipRadius, 0.0), -AxisX, AxisZ, InnerArrowLength);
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
		const uint32 bInnerEdgeGravity : 1;
		const uint32 bOuterEdgeGravity : 1;
		const float TorusRadius;
		const float RingWidth;
		const float TubeRadius;
		const float SectorAngle;
		const FColor OutlineColor;
		const float LineThickness;
	};

	return new FGFTorusGravityShapeSceneProxy(this);
}
