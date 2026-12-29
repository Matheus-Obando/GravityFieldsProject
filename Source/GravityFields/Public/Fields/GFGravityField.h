#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"
#include "GFGravityTypes.h"
#include "GFGravityField.generated.h"

class IGFGravityShape;
class UBillboardComponent;
class USplineComponent;
struct FGFGravityWavePlane;
class UGFGravityDebugDrawComponent;
class UShapeComponent;
struct FGFGravityShapeResult;

// For a world location, a field answers three questions:
//  - Does it apply here? Inside its volume, if it has one; otherwise inside its gravity shape, grown by Reach.
//    With a volume and a Reach, both must agree.
//  - Which way does gravity pull here? Its gravity shape calculates it. A Blueprint override of GetGravityDirectionAt replaces the shape's direction.
//  - How much does it count here? Its blend weight, used when several fields of the same priority apply.
// Fields register with UGFGravitySubsystem, which keeps the highest priority that applies at a location and blends its fields.
// Movement components query the subsystem. Fields never push state into actors.

/**
 * An area that changes gravity for the characters, projectiles and physics objects in it. Its gravity shape (such as a
 * Sphere Gravity Shape) decides which way gravity pulls and, by default, where the field applies: inside the shape, grown by Reach.
 * An optional volume (a Sphere, Box or Capsule Collision component, or a Cylinder Gravity Shape) gives the field a different area of effect.
 * The ready-made presets are Blueprints of this class. To build your own, create a Blueprint child of it and add the parts.
 * For fully custom gravity, override Get Gravity Direction At.
 */
UCLASS(Blueprintable)
class GRAVITYFIELDS_API AGFGravityField : public AActor
{
	GENERATED_BODY()

public:
	AGFGravityField();

	/**
	 * Samples this field at a location, without testing where the field applies.
	 * Returns false when the direction is undefined there, for example the exact center of a sphere.
	 */
	bool SampleGravity(const FVector& WorldLocation, FGFGravitySample& OutSample) const;

	/**
	 * Samples this field at a location if the field applies there (see IsLocationInside).
	 * Also gives the field's blend weight there: how much it counts against other fields of the same priority.
	 * Returns false outside the field, or where the direction is undefined.
	 */
	bool SampleGravityInInfluence(const FVector& WorldLocation, FGFGravitySample& OutSample, double& OutBlendWeight) const;

	/**
	 * Tells whether a point is inside this field's area of effect: inside its volume, if it has one; otherwise inside
	 * its gravity shape, grown by Reach. With a volume and a Reach, both must agree.
	 * @param WorldLocation The point to test, in world space.
	 * @return True when the field applies at that point.
	 */
	UFUNCTION(BlueprintCallable, Category = "Gravity Field")
	virtual bool IsLocationInside(const FVector& WorldLocation) const;

	/**
	 * The direction gravity pulls towards at a point. By default the gravity shape calculates it.
	 * Override it to replace the shape's direction with your own logic. Where the field applies is still decided by its volume and Reach.
	 * The length of the returned vector does not matter. Invert Gravity Direction is applied afterwards.
	 * @param WorldLocation The point being tested, in world space.
	 * @return The pull direction, or a zero vector where there is no clear direction (the field is then ignored there).
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Gravity Field")
	FVector GetGravityDirectionAt(const FVector& WorldLocation) const;

	/**
	 * Which way is "down" for the camera while the player is in this field. By default it follows View Alignment.
	 * Override it for custom camera behavior.
	 * @param PawnGravity The gravity direction the player feels here.
	 * @param CurrentViewGravity The "down" the camera was turning towards until now.
	 * @return The "down" direction the camera should turn towards.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Gravity Field|View")
	FVector GetViewGravityDirection(const FVector& PawnGravity, const FVector& CurrentViewGravity) const;

	/**
	 * The shape that limits where this field applies: Volume Component, or else the first shape component on the actor
	 * that is not a gravity shape. Empty when the field has no volume.
	 */
	virtual UShapeComponent* GetVolumeComponent() const;

	/**
	 * The component this field's gravity comes from: Gravity Shape Component, or else the first gravity shape on the actor.
	 * It always implements IGFGravityShape. Empty when the field has no gravity shape.
	 */
	virtual USceneComponent* GetGravityShapeComponent() const;

	/**
	 * Resizes the volume to wrap the gravity shape, plus Fit Volume Padding or Reach, whichever is larger.
	 * Works with Sphere, Box, Capsule and Cylinder volumes. Click it after editing the gravity shape, for example the points of a spline.
	 * Does nothing with a Direction Gravity Shape, which has no size, or when the gravity shape is itself the volume.
	 */
	UFUNCTION(CallInEditor, Category = "Gravity Field|Influence")
	void FitVolumeToShape();

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** World-space bounds of the area where this field may apply. The subsystem uses them as a cheap first test. */
	FBoxSphereBounds GetInfluenceBounds() const;

	/** How strong this field's gravity is, in cm/s². It is the Gravity Strength override, or else the World Settings gravity. */
	UFUNCTION(BlueprintPure, Category = "Gravity Field")
	float GetGravityStrength() const;

	/** This field's Priority. Where fields overlap, the highest Priority wins, and fields of equal Priority are blended. */
	UFUNCTION(BlueprintPure, Category = "Gravity Field")
	int32 GetPriority() const { return Priority; }

	/** What happens to an object's gravity after it leaves this field. See Gravity After Leaving. */
	UFUNCTION(BlueprintPure, Category = "Gravity Field")
	EGFGravityAfterLeaving GetGravityAfterLeaving() const { return GravityAfterLeaving; }

	/** Whether this field currently changes gravity. */
	UFUNCTION(BlueprintPure, Category = "Gravity Field")
	bool IsEnabled() const { return bEnabled; }

	/**
	 * Turns this field on or off during play, for example from a switch or a trigger.
	 * @param bInEnabled True to turn the field on, false to turn it off.
	 */
	UFUNCTION(BlueprintCallable, Category = "Gravity Field")
	void SetEnabled(bool bInEnabled) { bEnabled = bInEnabled; }

	/** The color of this field's arrows, in a Gravity Debug Box and with Show Debug Arrows: Debug Color, or else a color picked from the field's name. */
	FColor GetDebugColor() const;

	/**
	 * The value the debug waves follow at a location: it falls the way this field pulls, so rings of equal value move towards
	 * the surface. The distance to the surface (turned around when inverted, and kept from going deeper than Surface Inset),
	 * or, for a shape without a surface, the height against PullDirection. Editor debug drawing only.
	 */
	double CalculateDebugWaveValue(const FVector& WorldLocation, const FVector& PullDirection) const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Sets a shape up as a pure volume: it only describes geometry, so it needs no collision or overlap events. */
	static void SetupVolume(UShapeComponent* Volume);

	/** Exact point-in-volume test for sphere, box, capsule and cylinder components. Other shapes fall back to their bounds. */
	static bool IsPointInsideVolume(const UShapeComponent* Volume, const FVector& WorldLocation);

	/**
	 * How deep a point is inside a volume, in cm: the distance to its nearest side, negative outside.
	 * Exact inside sphere, box, capsule and cylinder components, and an estimate outside them. Other shapes use their bounds.
	 */
	static double GetDepthInsideVolume(const UShapeComponent* Volume, const FVector& WorldLocation);

	/** Root of the field. Move, rotate and scale the field with it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> RootSceneComponent;

	/**
	 * The gravity shape that decides which way gravity pulls, such as a Sphere Gravity Shape (planets), a Box Gravity Shape
	 * (cube worlds), a Cylinder Gravity Shape (cylindrical planets, drums, towers and, inverted, tubes and curved corners), a Disk Gravity Shape (round platforms
	 * and flat worlds), a Torus Gravity Shape (donut planets, flat rings and arches), a Spline Gravity Shape (pipes and
	 * twisting paths) or a Direction Gravity Shape (walls and gravity flips).
	 * Leave it empty to use the first gravity shape on the field.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Field", meta = (UseComponentPicker, AllowedClasses = "/Script/GravityFields.GFGravityShape"))
	FComponentReference GravityShapeComponent;

	/**
	 * Optional. The Sphere, Box or Capsule Collision component that decides where this field applies, instead of its gravity shape.
	 * It is geometry only: the field turns its collision and overlap events off. Leave it empty to use the first shape on the field
	 * that is not a gravity shape; with none, the field applies inside its gravity shape, grown by Reach.
	 * Picking the gravity shape itself also works: the field then applies exactly inside it. A Cylinder Gravity Shape can also be
	 * the volume of another gravity shape, for example a cylindrical area around a spline: then pick it here and pick the other
	 * shape in Gravity Shape Component, since the empty choices cannot tell them apart.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Influence", meta = (UseComponentPicker, AllowedClasses = "/Script/Engine.ShapeComponent"))
	FComponentReference VolumeComponent;

	/**
	 * How far beyond the gravity shape's surface the field reaches, in cm. Inside the shape always counts.
	 * Without a volume, 0 means only inside the shape: a Sphere, Box, Cylinder or Torus Gravity Shape that covers its planet needs nothing else.
	 * A spline curve has no thickness, so give it a Reach: the field then applies in a tube around the curve.
	 * A Disk Gravity Shape is flat too: its Reach is the space above (and below) the platform, and around its rim.
	 * With a volume, the field applies only where both agree, and 0 means the volume alone decides.
	 * A Direction Gravity Shape has no surface, so Reach does not apply to it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field|Influence", meta = (ClampMin = "0.0", Units = "cm"))
	float Reach = 0.f;

	/** Extra space left around the gravity shape when Fit Volume To Shape resizes the volume, in cm. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Influence", meta = (ClampMin = "0.0", Units = "cm"))
	float FitVolumePadding = 200.f;

	/**
	 * Decides which field counts where fields overlap: the highest Priority wins.
	 * Fields of equal Priority are blended: each one counts more the closer it is, so gravity turns smoothly between
	 * neighboring planets. Give a field a higher Priority to make it replace the others, for example a gravity flip
	 * area on a planet.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field")
	int32 Priority = 0;

	/**
	 * What happens to the gravity of a character, projectile or physics object after it leaves this field.
	 * Keep holds this field's gravity until a field of the same or a higher Priority takes over: put it on a small field at the
	 * end of a ramp, and the player stays on the wall. Keep Previous is for the ramp itself: leaving by its side falls back
	 * to the last wall the player stood on. Release lets go at once, so the other fields there take over.
	 * Turning the field off counts as leaving it. Where fields are blended, the one that counts most decides.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field")
	EGFGravityAfterLeaving GravityAfterLeaving = EGFGravityAfterLeaving::UseProjectDefault;

	/**
	 * The gap between the gravity shape and the ground the player walks on, in cm. Blending measures distances from that ground.
	 * Set it when the shape is larger than its object, for example a sphere that covers a planet and its atmosphere: the sphere's
	 * radius minus the planet's radius. Use a negative value when the ground lies outside the shape, for example minus the radius
	 * of a pipe built around a spline curve. 0 means the shape's surface is the ground.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field|Blending", meta = (Units = "cm"))
	float SurfaceInset = 0.f;

	/**
	 * How much this field counts against other fields of the same Priority. 2 counts twice as much at the same distance,
	 * 0 makes the field count only where no other field of its Priority applies. Most fields keep 1.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field|Blending", meta = (ClampMin = "0.0"))
	float BlendWeight = 1.f;

	/**
	 * How far inside the edge of its area of effect this field takes to reach its full weight, in cm. Gravity then turns
	 * gradually when a character enters or leaves this field while another field of the same Priority applies.
	 * Raise it for slower turns between planets. 0 means no fade: the field counts fully right at its edge, so gravity turns at once.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field|Blending", meta = (ClampMin = "0.0", Units = "cm"))
	float BlendFadeDistance = 500.f;

	/** Use Debug Color instead of an automatic color for this field's arrows and waves. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|General", meta = (InlineEditConditionToggle))
	bool bOverrideDebugColor = false;

	/** The color of this field's arrows and waves, and of its arrows in a Gravity Debug Box. When unchecked, each field gets its own automatic color. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|General", meta = (EditCondition = "bOverrideDebugColor"))
	FColor DebugColor = FColor::Cyan;

#if WITH_EDITORONLY_DATA
	/** Spreads the debug arrows and waves along the field's X axis. Turn an axis off to flatten the drawing into a single layer through the middle, for example a plane instead of a volume. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|General")
	bool bDebugAlongX = true;

	/** Spreads the debug arrows and waves along the field's Y axis. Turn an axis off to flatten the drawing into a single layer through the middle. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|General")
	bool bDebugAlongY = true;

	/** Spreads the debug arrows and waves along the field's Z axis. Turn an axis off to flatten the drawing into a single layer through the middle. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|General")
	bool bDebugAlongZ = true;

	/**
	 * Draws this field's own gravity as arrows in its color, wherever the field applies, so the arrows also outline its area of
	 * effect. Other fields, Priority and blending are left out, and the arrows show even while the field is turned off.
	 * To see the gravity that results from all fields together, use a Gravity Debug Box. Not drawn in packaged games.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Arrows")
	bool bShowDebugArrows = false;

	/**
	 * The gap between two arrows, in cm. The field gets as many arrows as fit in its area of effect, so a larger field draws
	 * more arrows. Past 20000 arrows nothing is drawn (see Debug Arrow Status): raise the gap.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Arrows", meta = (EditCondition = "bShowDebugArrows", ClampMin = "1.0", Units = "cm"))
	float DebugArrowSpacing = 200.f;

	/** The length of each arrow, in cm. 0 means three quarters of Debug Arrow Spacing. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Arrows", meta = (EditCondition = "bShowDebugArrows", ClampMin = "0.0", Units = "cm"))
	float DebugArrowLength = 0.f;

	/** Makes the debug arrows slide the way this field pulls, fading in and out. Editor viewports animate only with Realtime on. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Arrows", meta = (EditCondition = "bShowDebugArrows"))
	bool bAnimateDebugArrows = false;

	/** How fast the debug arrows slide, in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Arrows", meta = (EditCondition = "bShowDebugArrows && bAnimateDebugArrows", ClampMin = "1.0", Units = "cm/s"))
	float DebugArrowFlowSpeed = 200.f;

	/** Also draws the arrows while playing in the editor. They are calculated when play starts and move with the field. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Arrows", meta = (EditCondition = "bShowDebugArrows"))
	bool bShowDebugArrowsDuringPlay = false;

	/** How many arrows Show Debug Arrows draws, or why it draws none. */
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Gravity Field|Debug|Arrows")
	FString DebugArrowStatus;

	/**
	 * Draws waves in this field's color: rings that start at the edge of its area of effect and close in on the surface, the
	 * way gravity pulls, like sound waves. They are drawn on three slices through the field. Other fields are left out.
	 * In editor viewports they move only with Realtime on. Not drawn in packaged games.
	 */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Waves")
	bool bShowDebugWaves = false;

	/** How many rings are on their way at the same time. More rings show the shape of the field better. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Waves", meta = (EditCondition = "bShowDebugWaves", ClampMin = "1", ClampMax = "16"))
	int32 DebugWaveCount = 4;

	/** How fast the rings move towards the surface, in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Waves", meta = (EditCondition = "bShowDebugWaves", ClampMin = "1.0", Units = "cm/s"))
	float DebugWaveSpeed = 300.f;

	/** How thick the rings are drawn, in screen pixels. Raise it when the rings are hard to see. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Waves", meta = (EditCondition = "bShowDebugWaves", ClampMin = "0.5", ClampMax = "20.0"))
	float DebugWaveThickness = 8.f;

	/** Also draws the waves while playing in the editor. They are calculated when play starts and move with the field. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field|Debug|Waves", meta = (EditCondition = "bShowDebugWaves"))
	bool bShowDebugWavesDuringPlay = false;

	/** The field's icon in editor viewports, so it is easy to click and select. It exists only in the editor. */
	UPROPERTY()
	TObjectPtr<UBillboardComponent> SpriteComponent;

	/** Draws the arrows of Show Debug Arrows and the waves of Show Debug Waves. It exists only in the editor. */
	UPROPERTY()
	TObjectPtr<UGFGravityDebugDrawComponent> DebugArrowDrawing;
#endif

	/** When off, this field has no effect until it is turned on again (see Set Enabled). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field")
	bool bEnabled = true;

	/** Pushes instead of pulls. Use it, for example, to walk on the inside of a hollow sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field")
	bool bInvertGravityDirection = false;

	/** Use Gravity Strength instead of the World Settings gravity. */
	UPROPERTY(EditAnywhere, Category = "Gravity Field", meta = (InlineEditConditionToggle))
	bool bOverrideGravityStrength = false;

	/** How strong gravity is inside this field, in cm/s². Earth-like gravity is 980. When unchecked, the World Settings gravity is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field", meta = (EditCondition = "bOverrideGravityStrength", ClampMin = "0.0"))
	float GravityStrength = 980.f;

	/**
	 * How the camera turns while the player is in this field (needs the GF Player Controller).
	 * Follow Gravity fits planets, walls and ceilings. In side-scrolling sections where gravity flips
	 * between up and down, use Keep Current or Fixed, so the camera stays still while the character turns.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field|View")
	EGFViewAlignment ViewAlignment = EGFViewAlignment::FollowGravity;

	/** The direction that is "up" on screen while View Alignment is Fixed, in world space. (0, 0, 1) is the level's normal up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gravity Field|View", meta = (EditCondition = "ViewAlignment == EGFViewAlignment::Fixed", EditConditionHides))
	FVector FixedViewUp = FVector::UpVector;

private:
	/**
	 * Shared by SampleGravity and SampleGravityInInfluence. When bTestInfluence is set, returns false outside the field.
	 * When OutBlendWeight is given, it receives the field's blend weight at the location.
	 */
	bool SampleGravityInternal(const FVector& WorldLocation, bool bTestInfluence, FGFGravitySample& OutSample, double* OutBlendWeight) const;

	/**
	 * The blend weight at a location: BlendWeight / distance², where the distance is measured from the walkable ground
	 * (the shape's surface moved in by SurfaceInset), then faded near the edge by BlendFadeDistance.
	 * ShapeResult is null when the shape was not calculated (no shape, or a Blueprint direction with no shape range).
	 */
	double CalculateBlendWeight(const FVector& WorldLocation, const IGFGravityShape* Shape, const FGFGravityShapeResult* ShapeResult,
		const UShapeComponent* Volume, bool bUseShapeRange) const;

	/** The distance used for the blend weight of a field without a surface, such as an arrow or a Blueprint-only direction, in cm. */
	static constexpr double DirectionBlendDistance = 1000.0;

	/** The smallest distance used for blend weights, in cm, so a weight stays finite on the surface itself. */
	static constexpr double MinBlendDistance = 10.0;

	/** The gravity shape interface: the cached one, or else a search, such as in the editor before the cache is filled. */
	const IGFGravityShape* GetGravityShape() const;

	/**
	 * True when the gravity shape's range (its inside plus Reach) limits where the field applies: always without a volume,
	 * and with a volume only when Reach is set. Never for shapes without a surface, such as an arrow.
	 */
	bool UsesShapeRange(const IGFGravityShape* Shape, const UShapeComponent* Volume) const;

	/** Finds the component that implements IGFGravityShape: Gravity Shape Component, or else the first one on the actor. */
	USceneComponent* FindGravityShapeComponent() const;

	/** Finds the volume: Volume Component, or else the first shape component that is not a gravity shape. */
	UShapeComponent* FindVolumeComponent() const;

	/** Finds the volume and the gravity shape again and keeps them for gravity samples. */
	void RefreshCachedParts();

	/**
	 * True while the cached parts are up to date, so an empty one means that the field has no such part, not that nobody
	 * searched yet. False before the first search, and after a component is added to or removed from the field.
	 */
	bool AreCachedPartsCurrent() const { return CachedComponentCount == GetComponents().Num(); }

	/** Like GetInfluenceBounds, but lined up with the axes of Frame (no scale), so a turned field gets a tight box. In Frame's space. */
	FBox GetInfluenceBox(const FTransform& Frame) const;

#if WITH_EDITOR
	/** Samples this field on a grid over its area of effect and hands the arrows to DebugArrowDrawing, or clears them when not wanted. */
	void RefreshDebugArrows();

	/** Samples this field on slices over its area of effect and hands the waves to DebugArrowDrawing, or clears them when not wanted. */
	void RefreshDebugWaves();

	/** Cross-sections along a spline gravity shape, on which its debug waves are drawn. */
	TArray<FGFGravityWavePlane> MakeSplineWavePlanes(const USplineComponent& Spline) const;

	/** The most cross-sections a spline's debug waves use, and how many grid cells each has across. */
	static constexpr int32 MaxSplineWaveSections = 64;
	static constexpr int32 SplineWaveSectionResolution = 24;

	/** True for this field or one of its components: its own arrows depend on nothing else. */
	bool AffectsDebugArrows(const UObject* Object) const;
#endif

	/** Set when a Blueprint overrides GetGravityDirectionAt. Otherwise C++ uses the gravity shape and skips the Blueprint VM. */
	bool bDirectionImplementedInBlueprint = false;

	/** The volume found when the field was built, kept so gravity samples skip the search. */
	UPROPERTY(Transient)
	TObjectPtr<UShapeComponent> CachedVolumeComponent;

	/** The gravity shape component found when the field was built, kept so gravity samples skip the search. */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> CachedGravityShapeComponent;

	/** The interface of CachedGravityShapeComponent, kept so gravity samples skip the interface cast. */
	const IGFGravityShape* CachedGravityShape = nullptr;

	/** How many components the field had when its parts were cached. INDEX_NONE before that. */
	int32 CachedComponentCount = INDEX_NONE;
};
