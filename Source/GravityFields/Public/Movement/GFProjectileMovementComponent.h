#pragma once

#include "CoreMinimal.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GFGravityTypes.h"
#include "GFProjectileMovementComponent.generated.h"

class AGFGravityField;

// The engine version always pulls along -Z. This one samples the gravity fields at the projectile's location
// every time it computes acceleration. Bounces, sliding, homing, sub-stepping and interpolation work as in the engine.
// With bAlignRotationToGravity, rotation that follows velocity keeps its up on the gravity up instead of world Z,
// and bRotationRemainsVertical means upright relative to gravity.

/**
 * Projectile movement that follows gravity fields: thrown and fired objects curve towards planets,
 * and a fast enough projectile can orbit one. Its gravity settings are under Projectile: Gravity Fields.
 */
UCLASS(ClassGroup = (Movement), meta = (BlueprintSpawnableComponent))
class GRAVITYFIELDS_API UGFProjectileMovementComponent : public UProjectileMovementComponent
{
	GENERATED_BODY()

public:
	//~ Begin UProjectileMovementComponent Interface
	virtual void InitializeComponent() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual FVector ComputeAcceleration(const FVector& InVelocity, float DeltaTime) const override;

	// Signed strength along the current gravity direction, ProjectileGravityScale included. Negative pulls along GetGravityDirection.
	virtual float GetGravityZ() const override;
	//~ End UProjectileMovementComponent Interface

	/**
	 * Makes the projectile follow one field, even outside its area of effect, until Clear Gravity Field is called.
	 * Use it for scripted gravity.
	 * @param GravityField The field to follow.
	 */
	UFUNCTION(BlueprintCallable, Category = "Projectile: Gravity Fields")
	void SetGravityField(AGFGravityField* GravityField);

	/**
	 * Stops following the field given to Set Gravity Field. The projectile goes back to the fields around it.
	 * It counts as leaving that field, so its Gravity After Leaving applies.
	 */
	UFUNCTION(BlueprintCallable, Category = "Projectile: Gravity Fields")
	void ClearGravityField();

	/** The field whose gravity the projectile follows right now, or keeps after leaving it. None when the level's normal gravity applies. */
	UFUNCTION(BlueprintPure, Category = "Projectile: Gravity Fields")
	AGFGravityField* GetGravityField() const { return CurrentGravityField; }

	/** True while the projectile follows a gravity field, or the gravity kept from one it left. */
	UFUNCTION(BlueprintPure, Category = "Projectile: Gravity Fields")
	bool HasGravityField() const { return CurrentGravityField != nullptr; }

	/** True while the projectile keeps the gravity of a field it has already left. See Gravity After Leaving on the field. */
	UFUNCTION(BlueprintPure, Category = "Projectile: Gravity Fields")
	bool IsKeepingGravity() const { return bKeepingGravity; }

	/**
	 * Lets go of the gravity kept from a field the projectile has left, so the fields around it, or the level's normal gravity,
	 * take over. Call it when you move the projectile somewhere else, for example on a teleport or a respawn.
	 */
	UFUNCTION(BlueprintCallable, Category = "Projectile: Gravity Fields")
	void ReleaseKeptGravity();

	/** The direction gravity pulls the projectile towards right now. Projectile Gravity Scale does not change it. */
	UFUNCTION(BlueprintPure, Category = "Projectile: Gravity Fields")
	FVector GetGravityDirection() const;

	/**
	 * The gravity this projectile would feel at a point, in cm/s², Projectile Gravity Scale included.
	 * Use it to predict and draw trajectories through gravity fields.
	 * @param WorldLocation The point to test, in world space.
	 * @return Gravity as a vector: its direction is the pull, its length the strength.
	 */
	UFUNCTION(BlueprintPure, Category = "Projectile: Gravity Fields")
	FVector GetGravityAccelerationAt(const FVector& WorldLocation) const;

protected:
	//~ Begin UMovementComponent Interface
	/** Every move of the updated component goes through here, so this is where rotation is aligned to gravity. */
	virtual bool MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& NewRotation, bool bSweep, FHitResult* OutHit = nullptr, ETeleportType Teleport = ETeleportType::None) override;
	//~ End UMovementComponent Interface

	/** The override field, the kept gravity or the fields at the location (see UGFGravitySubsystem::SampleFieldGravity). Returns false when no field applies. */
	virtual bool SampleFieldGravity(const FVector& WorldLocation, FGFGravitySample& OutSample) const;

	/**
	 * Field gravity at a location, or the gravity kept from a field that was left.
	 * Returns false when the engine's gravity applies.
	 */
	bool ResolveFieldGravity(const FVector& WorldLocation, FVector& OutDirection, float& OutStrength) const;

	/** Gravity direction at a location, ignoring ProjectileGravityScale. */
	FVector GetGravityDirectionAt(const FVector& WorldLocation) const;

	/**
	 * Rotation facing along Direction with its up on the gravity up at the projectile's location.
	 * With bRotationRemainsVertical, Direction is flattened onto the gravity plane first.
	 * Falls back to the current rotation's forward where Direction is unusable.
	 */
	FQuat MakeGravityAlignedRotation(const FVector& Direction, const FQuat& CurrentRotation) const;

	/** Records the field at the projectile's location, for GetGravityField and the gravity kept after leaving it. */
	void UpdateGravityState();

public:
	/** When on, the projectile follows gravity fields. When off, it falls straight down like a standard projectile. */
	UPROPERTY(Category = "Projectile: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	bool bUseGravityFields = true;

	/**
	 * When the projectile turns to face where it flies (Rotation Follows Velocity), keep its top pointing away from gravity
	 * instead of towards the level's up. With Rotation Remains Vertical as well, it stays upright relative to gravity.
	 */
	UPROPERTY(Category = "Projectile: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	bool bAlignRotationToGravity = true;

protected:
	/** The field whose gravity the projectile follows right now, or keeps after leaving it. Empty when the level's normal gravity applies. */
	UPROPERTY(Category = "Projectile: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	TObjectPtr<AGFGravityField> CurrentGravityField;

	/** The field given to Set Gravity Field. Empty when none is forced. */
	UPROPERTY(Category = "Projectile: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	TObjectPtr<AGFGravityField> OverrideGravityField;

	/** True while the projectile keeps the gravity of a field it has already left. */
	UPROPERTY(Category = "Projectile: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	bool bKeepingGravity = false;

	/** True while the projectile follows a field's gravity (or keeps the last one). False when the level's normal gravity applies. */
	UPROPERTY(Category = "Projectile: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	bool bHasFieldGravity = false;

	/** Strength of the field gravity the projectile follows, in cm/s². */
	UPROPERTY(Category = "Projectile: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	float FieldGravityStrength = 0.f;

	/** Direction of the field gravity the projectile follows. */
	UPROPERTY(Category = "Projectile: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	FVector FieldGravityDirection = FVector::DownVector;

	/** The gravity to keep after leaving the current field, if that field wants it. */
	UPROPERTY(Transient)
	FGFKeptGravity KeptGravity;
};
