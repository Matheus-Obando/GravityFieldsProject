#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "GFGravityTypes.h"
#include "GFCharacterMovementComponent.generated.h"

class AGFGravityField;

// The engine's server correction, plus the gravity the server's character keeps. Kept gravity depends on the path, not only
// on the location, so the client cannot work it out from the corrected location.
struct GRAVITYFIELDS_API FGFCharacterMoveResponseDataContainer : public FCharacterMoveResponseDataContainer
{
	using Super = FCharacterMoveResponseDataContainer;

	virtual void ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment) override;
	virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Archive, UPackageMap* PackageMap) override;

	FGFKeptGravity KeptGravity;
};

// Before every move, it samples the gravity fields at the character's location and feeds the engine's
// native custom gravity (SetGravityDirection and GetGravityZ). Walking, falling, floor checks, step-up,
// root motion and network prediction then all run in the field's gravity space.
// Sampling happens inside the movement update, so it runs the same way on the owning client, on the
// server and when the client replays saved moves. Simulated proxies keep the direction the server
// replicates through ACharacter.
// To use it on a C++ character, construct the character with
// ObjectInitializer.SetDefaultSubobjectClass<UGFCharacterMovementComponent>(ACharacter::CharacterMovementComponentName).

/**
 * Character movement that follows gravity fields, so the character can walk on planets, walls and ceilings.
 * The GF Character already uses it. Its gravity settings are under Character Movement: Gravity Fields.
 */
UCLASS(ClassGroup = (Movement), meta = (BlueprintSpawnableComponent))
class GRAVITYFIELDS_API UGFCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UGFCharacterMovementComponent();

	//~ Begin UCharacterMovementComponent Interface
	virtual float GetGravityZ() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

	// With bAlignToGravity, while walking or falling, only turns yaw, around the capsule's own up axis.
	// AlignComponentToGravity owns the up axis, so the two never fight and a smoothed flip stays smooth.
	// In other movement modes, or with bAlignToGravity off, the engine version runs.
	virtual void PhysicsRotation(float DeltaTime) override;

	// With bUseFootSphereForFloorChecks and a GF Character, floor checks sweep the character's foot sphere instead of
	// the capsule. The sphere's lowest point is placed where the capsule's lowest point is, so floor distances keep
	// their meaning; only the width of the ground contact changes. Movement sweeps still use the capsule.
	virtual bool FloorSweepTest(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel TraceChannel,
		const FCollisionShape& CollisionShape, const FCollisionQueryParams& Params, const FCollisionResponseParams& ResponseParam) const override;

	// Takes the gravity the server kept from a correction.
	virtual void ClientHandleMoveResponse(const FCharacterMoveResponseDataContainer& MoveResponse) override;
	//~ End UCharacterMovementComponent Interface

	/**
	 * Makes the character follow one field, even outside its area of effect, until Clear Gravity Field is called.
	 * Use it for scripted gravity, such as a cutscene or a launcher that sends the character to a planet.
	 * @param GravityField The field to follow.
	 */
	UFUNCTION(BlueprintCallable, Category = "Character Movement: Gravity Fields")
	void SetGravityField(AGFGravityField* GravityField);

	/**
	 * Stops following the field given to Set Gravity Field. The character goes back to the fields around it.
	 * It counts as leaving that field, so its Gravity After Leaving applies.
	 */
	UFUNCTION(BlueprintCallable, Category = "Character Movement: Gravity Fields")
	void ClearGravityField();

	/** The field whose gravity the character follows right now, or keeps after leaving it. None when the level's normal gravity applies. */
	UFUNCTION(BlueprintPure, Category = "Character Movement: Gravity Fields")
	AGFGravityField* GetGravityField() const { return CurrentGravityField; }

	/** True while the character follows a gravity field, or the gravity kept from one it left. */
	UFUNCTION(BlueprintPure, Category = "Character Movement: Gravity Fields")
	bool HasGravityField() const { return CurrentGravityField != nullptr; }

	/** True while the character keeps the gravity of a field it has already left. See Gravity After Leaving on the field. */
	UFUNCTION(BlueprintPure, Category = "Character Movement: Gravity Fields")
	bool IsKeepingGravity() const { return bKeepingGravity; }

	/**
	 * Lets go of the gravity kept from a field the character has left, so the fields around it, or the level's normal gravity,
	 * take over. Call it when you move the character somewhere else, for example on a teleport or a respawn.
	 */
	UFUNCTION(BlueprintCallable, Category = "Character Movement: Gravity Fields")
	void ReleaseKeptGravity();

	/**
	 * Gives the forward and right directions to feed into Add Movement Input, so movement input follows the camera
	 * on walls, ceilings and planets. Use it instead of building directions from the control rotation's yaw.
	 * @param ViewRotation The camera or control rotation.
	 * @param OutForward Direction for the forward/backward input, along the ground.
	 * @param OutRight Direction for the right/left input, along the ground.
	 */
	UFUNCTION(BlueprintPure, Category = "Character Movement: Gravity Fields")
	void GetGravityRelativeMovementDirections(const FRotator& ViewRotation, FVector& OutForward, FVector& OutRight) const;

	/** Samples the fields and applies the result. Runs before every move. */
	void UpdateGravityFromFields(float DeltaSeconds);

protected:
	/** The override field, the kept gravity or the fields at the location (see UGFGravitySubsystem::SampleFieldGravity). Returns false when no field applies. */
	virtual bool SampleFieldGravity(const FVector& WorldLocation, FGFGravitySample& OutSample) const;

	/** Turns gravity towards the target (limited by MaxGravityRotationRate), rotates velocity and aligns the capsule. */
	virtual void ApplyGravityDirection(const FVector& TargetDirection, float DeltaSeconds);

	/**
	 * Rotates the updated component so its up axis matches the gravity up, keeping its facing.
	 * In the air, the turn is limited by AirAlignmentRotationRate. On the ground it is instant.
	 */
	virtual void AlignComponentToGravity(float DeltaSeconds);

	/** Axis to turn around when gravity flips, from GravityFlipAxis. */
	FVector GetFlipAxisHint() const;

	/** Radius of the owner's foot sphere for floor checks, in cm. 0 when floor checks use the capsule. */
	float GetFootSphereRadius() const;

public:
	/** When on, the character follows gravity fields. When off, it uses the level's normal gravity, like a standard character. */
	UPROPERTY(Category = "Character Movement: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	bool bUseGravityFields = true;

	/**
	 * How fast gravity may change direction, in degrees per second. 0 changes it at once.
	 * Higher values smooth the switch between fields. On small planets keep it at 0 or high, or gravity lags behind the ground.
	 */
	UPROPERTY(Category = "Character Movement: Gravity Fields", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float MaxGravityRotationRate = 0.f;

	/** Keeps the character standing upright on the ground under it, whatever the gravity direction. Leave it on for walking on planets and walls. */
	UPROPERTY(Category = "Character Movement: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	bool bAlignToGravity = true;

	/**
	 * In the air, how fast the character turns to stand upright on the new gravity, in degrees per second. 0 turns at once.
	 * Lower values make gravity flips a slower, smoother turn. On the ground the character always turns at once.
	 */
	UPROPERTY(Category = "Character Movement: Gravity Fields", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0", EditCondition = "bAlignToGravity"))
	float AirAlignmentRotationRate = 540.f;

	/**
	 * How the character turns when gravity flips upside down.
	 * Forward rolls sideways and keeps facing the same way. Right somersaults, which looks best in side-scrolling sections.
	 */
	UPROPERTY(Category = "Character Movement: Gravity Fields", EditAnywhere, BlueprintReadWrite, meta = (EditCondition = "bAlignToGravity"))
	EGFGravityFlipAxis GravityFlipAxis = EGFGravityFlipAxis::Forward;

	/** In the air, turn the jump together with gravity, so jumps follow the curve of a planet instead of flying off it. */
	UPROPERTY(Category = "Character Movement: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	bool bRotateVelocityWithGravity = true;

	/**
	 * The largest sudden gravity change, in degrees, that still turns the jump with it.
	 * Bigger changes, such as jumping into another field, keep the jump's direction.
	 */
	UPROPERTY(Category = "Character Movement: Gravity Fields", EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0", ClampMax = "180.0", EditCondition = "bRotateVelocityWithGravity"))
	float MaxVelocityRotationAngle = 30.f;

	/**
	 * Uses the character's Foot Sphere, instead of the bottom of the capsule, to find the ground.
	 * A foot sphere smaller than the capsule keeps a steadier footing on bumpy ground, small planets and ledges.
	 * Walls and ceilings still collide with the capsule. Only works on a GF Character.
	 */
	UPROPERTY(Category = "Character Movement: Gravity Fields", EditAnywhere, BlueprintReadWrite)
	bool bUseFootSphereForFloorChecks = true;

protected:
	/** The field whose gravity the character follows right now, or keeps after leaving it. Empty when the level's normal gravity applies. */
	UPROPERTY(Category = "Character Movement: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	TObjectPtr<AGFGravityField> CurrentGravityField;

	/** The field given to Set Gravity Field. Empty when none is forced. */
	UPROPERTY(Category = "Character Movement: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	TObjectPtr<AGFGravityField> OverrideGravityField;

	/** True while the character keeps the gravity of a field it has already left. */
	UPROPERTY(Category = "Character Movement: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	bool bKeepingGravity = false;

	/** True while the character follows a field's gravity (or keeps the last one). False when the level's normal gravity applies. */
	UPROPERTY(Category = "Character Movement: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	bool bHasFieldGravity = false;

	/** Strength of the field gravity the character follows, in cm/s². */
	UPROPERTY(Category = "Character Movement: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	float FieldGravityStrength = 0.f;

	/** Direction of the field gravity the character follows. */
	UPROPERTY(Category = "Character Movement: Gravity Fields", Transient, VisibleInstanceOnly, BlueprintReadOnly)
	FVector FieldGravityDirection = FVector::DownVector;

	/** The gravity to keep after leaving the current field, if that field wants it. */
	UPROPERTY(Transient)
	FGFKeptGravity KeptGravity;

private:
	friend FGFCharacterMoveResponseDataContainer;

	/** The server's answer to this character's moves, kept gravity included. */
	FGFCharacterMoveResponseDataContainer GravityMoveResponseDataContainer;

	/** Up axes closer than ~0.08 degrees count as aligned. */
	static constexpr double AlignedDotThreshold = 1.0 - 1.e-6;

	/** Angle, in radians, between two normalized directions. */
	static double AngleBetweenNormals(const FVector& FirstNormal, const FVector& SecondNormal);
};
