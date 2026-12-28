#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GFGravityTypes.h"
#include "GFPhysicsGravityComponent.generated.h"

class AGFGravityField;
class UPrimitiveComponent;
struct FBodyInstance;

// Chaos applies the world gravity, which always points down Z. Every frame, before physics, this samples the fields
// at each awake body's center of mass and adds the difference between the field gravity and the world gravity as an
// acceleration. The net pull is then the field's, at every physics sub-step of the frame.
//  - Outside every field it adds nothing, so the engine behaves as usual.
//  - Sleeping bodies are left alone, so bodies at rest can sleep. A body is woken when the gravity at its location changes.
//  - Bodies with gravity disabled, such as single bones of a physics asset, are skipped.
//  - Skeletal meshes are handled per body, so each bone of a ragdoll gets the gravity at its own location.
// Gravity is sampled on the game thread once per frame. Bodies on custom Chaos gravity groups are not supported:
// the world gravity is the one cancelled.

/**
 * Makes physics objects (crates, rocks, ragdolls) fall towards gravity fields instead of straight down.
 * Add it to an actor that has Simulate Physics turned on. Outside every field the object falls normally.
 */
UCLASS(ClassGroup = (Physics), meta = (BlueprintSpawnableComponent))
class GRAVITYFIELDS_API UGFPhysicsGravityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGFPhysicsGravityComponent();

	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

	/**
	 * Chooses which component of the actor gets field gravity. By default it is the root component,
	 * or else the first component with Simulate Physics turned on.
	 * @param Primitive The physics-simulating component to drive.
	 */
	UFUNCTION(BlueprintCallable, Category = "Physics: Gravity Fields")
	void SetUpdatedPrimitive(UPrimitiveComponent* Primitive);

	/** The component that gets field gravity. See Set Updated Primitive. */
	UFUNCTION(BlueprintPure, Category = "Physics: Gravity Fields")
	UPrimitiveComponent* GetUpdatedPrimitive() const { return UpdatedPrimitive; }

	/**
	 * Makes the object follow one field, even outside its area of effect, until Clear Gravity Field is called.
	 * Use it for scripted gravity.
	 * @param GravityField The field to follow.
	 */
	UFUNCTION(BlueprintCallable, Category = "Physics: Gravity Fields")
	void SetGravityField(AGFGravityField* GravityField);

	/**
	 * Stops following the field given to Set Gravity Field. The object goes back to the fields around it.
	 * It counts as leaving that field, so its Gravity After Leaving applies.
	 */
	UFUNCTION(BlueprintCallable, Category = "Physics: Gravity Fields")
	void ClearGravityField();

	/** The field whose gravity the object follows right now, or keeps after leaving it. None when the level's normal gravity applies. */
	UFUNCTION(BlueprintPure, Category = "Physics: Gravity Fields")
	AGFGravityField* GetGravityField() const { return CurrentGravityField; }

	/** True while the object follows a gravity field, or the gravity kept from one it left. */
	UFUNCTION(BlueprintPure, Category = "Physics: Gravity Fields")
	bool HasGravityField() const { return CurrentGravityField != nullptr; }

	/** True while the object keeps the gravity of a field it has already left. See Gravity After Leaving on the field. */
	UFUNCTION(BlueprintPure, Category = "Physics: Gravity Fields")
	bool IsKeepingGravity() const { return bKeepingGravity; }

	/**
	 * Lets go of the gravity kept from a field the object has left, so the fields around it, or the level's normal gravity,
	 * take over. Call it when you move the object somewhere else, for example on a teleport or a respawn.
	 */
	UFUNCTION(BlueprintCallable, Category = "Physics: Gravity Fields")
	void ReleaseKeptGravity();

	/** The direction gravity pulls the object towards right now. */
	UFUNCTION(BlueprintPure, Category = "Physics: Gravity Fields")
	FVector GetGravityDirection() const;

	/**
	 * The gravity an object would feel at a point, in cm/s²: the field's, multiplied by Gravity Scale, or the level's normal gravity.
	 * @param WorldLocation The point to test, in world space.
	 * @return Gravity as a vector: its direction is the pull, its length the strength.
	 */
	UFUNCTION(BlueprintPure, Category = "Physics: Gravity Fields")
	FVector GetGravityAccelerationAt(const FVector& WorldLocation) const;

protected:
	/** The override field, the kept gravity or the fields at the location (see UGFGravitySubsystem::SampleFieldGravity). Returns false when no field applies. */
	virtual bool SampleFieldGravity(const FVector& WorldLocation, FGFGravitySample& OutSample) const;

	/**
	 * Field gravity at a location, or the gravity kept from a field that was left.
	 * Returns false when the world gravity applies.
	 */
	bool ResolveFieldGravity(const FVector& WorldLocation, FVector& OutDirection, float& OutStrength) const;

	/** Adds the difference between the field gravity and the world gravity to one awake, dynamic body. */
	void ApplyGravityToBody(FBodyInstance& Body, const FVector& WorldGravity) const;

	/** Records the field at a location, for GetGravityField and the gravity kept after leaving it. */
	void UpdateGravityState(const FVector& WorldLocation);

	/** The root primitive, or else the first primitive set to simulate physics. */
	UPrimitiveComponent* FindDefaultPrimitive() const;

	FVector GetWorldGravity() const;

public:
	/** When on, the object falls towards gravity fields. When off, it falls straight down, as if this component were not there. */
	UPROPERTY(Category = "Physics: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	bool bUseGravityFields = true;

	/** Multiplies the field gravity on this object: 1 is normal, 0.5 is half, 2 is double. Outside fields the level's normal gravity is unchanged. */
	UPROPERTY(Category = "Physics: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	float GravityScale = 1.f;

	/**
	 * Wake the object up when the gravity around it changes, for example when a field is turned on, off or moved.
	 * When off, an object at rest stays still until something touches it.
	 */
	UPROPERTY(Category = "Physics: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	bool bWakeOnGravityChange = true;

protected:
	/** The component that gets field gravity. See Set Updated Primitive. */
	UPROPERTY(Category = "Physics: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	TObjectPtr<UPrimitiveComponent> UpdatedPrimitive;

	/** The field whose gravity the object follows right now, or keeps after leaving it. Empty when the level's normal gravity applies. */
	UPROPERTY(Category = "Physics: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	TObjectPtr<AGFGravityField> CurrentGravityField;

	/** The field given to Set Gravity Field. Empty when none is forced. */
	UPROPERTY(Category = "Physics: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	TObjectPtr<AGFGravityField> OverrideGravityField;

	/** True while the object keeps the gravity of a field it has already left. */
	UPROPERTY(Category = "Physics: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	bool bKeepingGravity = false;

	/** True while the object follows a field's gravity (or keeps the last one). False when the level's normal gravity applies. */
	UPROPERTY(Category = "Physics: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	bool bHasFieldGravity = false;

	/** Strength of the field gravity the object follows, in cm/s². */
	UPROPERTY(Category = "Physics: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	float FieldGravityStrength = 0.f;

	/** Direction of the field gravity the object follows. */
	UPROPERTY(Category = "Physics: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	FVector FieldGravityDirection = FVector::DownVector;

	/** The gravity to keep after leaving the current field, if that field wants it. */
	UPROPERTY(Transient)
	FGFKeptGravity KeptGravity;

private:
	/** Gravity changes smaller than this, in cm/s^2, do not wake sleeping bodies. */
	static constexpr double WakeTolerance = 1.0;

	/** Gravity at the primitive's center of mass in the last update, to detect changes while it sleeps. */
	FVector LastGravity = FVector::ZeroVector;
	bool bHasLastGravity = false;
};
