#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GFCharacterAnimInstance.generated.h"

class ACharacter;
class UCharacterMovementComponent;

/**
 * Animation Blueprint parent for characters on gravity fields.
 * Speeds are measured against the character's own gravity, not the world's Z, so walk, run and fall
 * animations stay correct on walls, ceilings and planets. Use these variables instead of
 * reading the character's velocity directly.
 */
UCLASS(Blueprintable, Transient)
class GRAVITYFIELDS_API UGFCharacterAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	//~ Begin UAnimInstance Interface
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	//~ End UAnimInstance Interface

protected:
	/** The character that owns this animation. Empty in the animation editor preview. */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity Animation")
	TObjectPtr<ACharacter> Character;

	/** The character's movement component. Empty in the animation editor preview. */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity Animation")
	TObjectPtr<UCharacterMovementComponent> MovementComponent;

	/**
	 * The character's velocity relative to its gravity, in cm/s: X and Y run along the ground, Z points up against gravity.
	 * Animation Blueprints made for normal gravity can keep reading it (for example the XY length for ground speed,
	 * or Z to tell a jump from a fall). For the world-space velocity, read the movement component's Velocity.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity Animation")
	FVector Velocity = FVector::ZeroVector;

	/** Speed along the ground, ignoring movement up or down relative to gravity, in cm/s. Use it for walk and run blends. */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity Animation")
	float GroundSpeed = 0.f;

	/** Speed up (positive) or down (negative) relative to gravity, in cm/s. Use it to pick jump or fall poses. */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity Animation")
	float VerticalSpeed = 0.f;

	/** True while the character is in the air. */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity Animation")
	bool bIsFalling = false;

	/** True while the character moves along the ground on purpose (speed above Min Moving Speed and input held). */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity Animation")
	bool bShouldMove = false;

	/** The direction gravity pulls the character, in world space (unit length). */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity Animation")
	FVector GravityDirection = FVector::DownVector;

	/** Ground speed below which the character counts as standing still, in cm/s. Raise it if idle animations flicker. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gravity Animation", meta = (ClampMin = "0.0", Units = "cm/s"))
	float MinMovingSpeed = 3.f;
};
