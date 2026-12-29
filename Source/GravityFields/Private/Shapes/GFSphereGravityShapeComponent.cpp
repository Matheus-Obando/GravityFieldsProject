#include "Shapes/GFSphereGravityShapeComponent.h"
#include "Engine/CollisionProfile.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "PrimitiveDrawingUtils.h"
#include "SceneManagement.h"
#include "SceneView.h"

UGFSphereGravityShapeComponent::UGFSphereGravityShapeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ShapeColor = FColor::Orange;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

bool UGFSphereGravityShapeComponent::IsInsideSector(const FVector& FromCenter, double DistanceToCenter) const
{
	const double ClampedAngle = FMath::Clamp<double>(SectorAngle, 0.0, 360.0);
	if (ClampedAngle >= 360.0)
	{
		// Skip the angle test for the whole sphere: it is the common case, and rounding must not cut a sliver off the bottom.
		return true;
	}

	// The cone opens around the sphere's up (Z), which a negative Z scale mirrors, like the outline.
	const FTransform& SphereTransform = GetComponentTransform();
	const FVector Up = SphereTransform.GetUnitAxis(EAxis::Z) * (SphereTransform.GetScale3D().Z < 0.0 ? -1.0 : 1.0);

	// Compare the cosine of the angle to the up axis with the cone's half angle. The tolerance keeps the cut itself in, past
	// the rounding of a turned component's axes, so a half sphere pulls exactly on its flat side whatever way it is turned.
	const double CosineToUp = FVector::DotProduct(FromCenter, Up) / DistanceToCenter;
	return CosineToUp >= FMath::Cos(FMath::DegreesToRadians(0.5 * ClampedAngle)) - SectorTolerance;
}

bool UGFSphereGravityShapeComponent::CalculateShapeGravity(const FVector& WorldLocation, FGFGravityShapeResult& OutResult) const
{
	const FVector ToCenter = GetComponentLocation() - WorldLocation;
	const double DistanceToCenter = ToCenter.Size();

	// The distance ignores the cut below, so the field's area of effect keeps the whole sphere's shape; the cut only takes gravity away.
	OutResult.SignedDistance = DistanceToCenter - GetScaledSphereRadius();

	if (DistanceToCenter <= UE_KINDA_SMALL_NUMBER)
	{
		// At the exact center no direction is better than another: let other fields answer.
		return false;
	}
	if (!IsInsideSector(-ToCenter, DistanceToCenter))
	{
		// The cut leaves no gravity, so other fields, of this Priority or a lower one, answer there.
		return false;
	}

	OutResult.Direction = ToCenter / DistanceToCenter;
	return true;
}

FBox UGFSphereGravityShapeComponent::GetReachBounds(double Reach) const
{
	return FBox::BuildAABB(GetComponentLocation(), FVector(GetScaledSphereRadius() + FMath::Max(Reach, 0.0)));
}

FPrimitiveSceneProxy* UGFSphereGravityShapeComponent::CreateSceneProxy()
{
	if (SectorAngle >= 360.f)
	{
		// The whole sphere looks like any Sphere Collision component.
		return Super::CreateSceneProxy();
	}

	/** Draws the outline of a cut sphere: two arcs over the cap, the circle where it is cut, and the cone's sides down to the center. */
	class FGFSphereSectorSceneProxy final : public FPrimitiveSceneProxy
	{
	public:
		FGFSphereSectorSceneProxy(const UGFSphereGravityShapeComponent* InComponent)
			: FPrimitiveSceneProxy(InComponent)
			, bDrawOnlyIfSelected(InComponent->bDrawOnlyIfSelected)
			, SphereRadius(InComponent->GetUnscaledSphereRadius())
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
			// The smallest scale counts, like in the engine's sphere.
			const FMatrix& LocalToWorld = GetLocalToWorld();
			const double Radius = SphereRadius * LocalToWorld.GetScaleVector().GetMin();

			const FVector Center = LocalToWorld.GetOrigin();
			const FVector AxisX = LocalToWorld.GetUnitAxis(EAxis::X);
			const FVector AxisY = LocalToWorld.GetUnitAxis(EAxis::Y);
			const FVector AxisZ = LocalToWorld.GetUnitAxis(EAxis::Z);

			// The cut is a circle around the up axis: at the middle's height for a half sphere, above it for a smaller cap.
			const double HalfAngle = FMath::DegreesToRadians(0.5 * SectorAngle);
			const FVector CutCenter = Center + AxisZ * (Radius * FMath::Cos(HalfAngle));
			const double CutRadius = Radius * FMath::Sin(HalfAngle);
			const int32 CapArcSegments = FMath::Max(2, FMath::CeilToInt32(OutlineCircleSides * SectorAngle / 360.f));

			for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ViewIndex++)
			{
				if (!(VisibilityMap & (1 << ViewIndex)))
				{
					continue;
				}

				const FSceneView* View = Views[ViewIndex];
				const FLinearColor DrawColor = GetViewSelectionColor(OutlineColor, *View, IsSelected(), IsHovered(), false, IsIndividuallySelected());
				FPrimitiveDrawInterface* PDI = Collector.GetPDI(ViewIndex);

				DrawCircle(PDI, CutCenter, AxisX, AxisY, DrawColor, CutRadius, OutlineCircleSides, SDPG_World, LineThickness);
				if (SectorAngle > 180.f)
				{
					// More than half: the sphere's widest circle is part of it too.
					DrawCircle(PDI, Center, AxisX, AxisY, DrawColor, Radius, OutlineCircleSides, SDPG_World, LineThickness);
				}

				for (const FVector& Side : { AxisX, AxisY })
				{
					// An arc over the cap, from one side of the cut to the other.
					FVector Previous = Center + (AxisZ * FMath::Cos(HalfAngle) - Side * FMath::Sin(HalfAngle)) * Radius;
					PDI->DrawLine(Center, Previous, DrawColor, SDPG_World, LineThickness);
					for (int32 Segment = 1; Segment <= CapArcSegments; Segment++)
					{
						const double Angle = HalfAngle * (2.0 * Segment / CapArcSegments - 1.0);
						const FVector Next = Center + (AxisZ * FMath::Cos(Angle) + Side * FMath::Sin(Angle)) * Radius;
						PDI->DrawLine(Previous, Next, DrawColor, SDPG_World, LineThickness);
						Previous = Next;
					}
					PDI->DrawLine(Center, Previous, DrawColor, SDPG_World, LineThickness);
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
		const float SphereRadius;
		const float SectorAngle;
		const FColor OutlineColor;
		const float LineThickness;
	};

	return new FGFSphereSectorSceneProxy(this);
}
