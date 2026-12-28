#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GFPlayerController.generated.h"

class AGFGravityField;

// Look input and the camera manager's pitch limits are applied in gravity-relative space. The result is a normal
// world-space control rotation, so a spring arm with bUsePawnControlRotation follows it with no extra setup.
// The view aligns to a "view gravity" that eases towards a target: the pawn's gravity (APawn::GetGravityDirection),
// adjusted by the ViewAlignment of the pawn's current field. A flip rolls the camera within the screen plane.

/**
 * Player controller whose camera turns with gravity, so the view stays level with the ground on planets, walls and ceilings.
 * Use it as the parent class of your player controller Blueprint, together with the GF Character.
 * Each gravity field's View Alignment can change how the camera behaves inside it.
 */
UCLASS()
class GRAVITYFIELDS_API AGFPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void UpdateRotation(float DeltaTime) override;

	/** The "down" direction the camera is lined up with right now. */
	UFUNCTION(BlueprintPure, Category = "Gravity")
	FVector GetViewGravityDirection() const { return ViewGravityDirection; }

protected:
	/** Gravity the view eases towards: the pawn's gravity, adjusted by its field's ViewAlignment. */
	virtual FVector GetTargetViewGravityDirection() const;

	/** Field the pawn is in, read from UGFCharacterMovementComponent when present, otherwise from the subsystem. */
	virtual AGFGravityField* GetPawnGravityField() const;

	/** Turn the camera along with gravity, so it keeps the same angle to the ground, for example while walking around a planet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity")
	bool bRotateViewWithGravity = true;

	/** Keep the horizon level with the ground under the player: the camera never tilts sideways. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity")
	bool bLevelViewWithGravity = true;

	/**
	 * How quickly the camera turns to match a new gravity. Higher is snappier. 0 turns at once.
	 * The turn starts fast and then settles, so switching fields and flipping gravity never look abrupt.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity", meta = (ClampMin = "0.0"))
	float ViewGravityInterpSpeed = 6.f;

	/** The fastest the camera may turn to match a new gravity, in degrees per second. 0 means no limit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gravity", meta = (ClampMin = "0.0"))
	float ViewGravityRotationRate = 0.f;

	/** The "down" direction the camera is lined up with right now. */
	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Gravity")
	FVector ViewGravityDirection = FVector::DownVector;

	/** The "down" direction the camera is turning towards. */
	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Gravity")
	FVector TargetViewGravityDirection = FVector::DownVector;

private:
	bool bHasViewGravity = false;
};
