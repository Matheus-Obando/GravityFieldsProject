#pragma once

#include "CoreMinimal.h"
#include "Characters/GFCharacter.h"
#include "GFThirdPersonCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class USpringArmComponent;
struct FInputActionValue;

/**
 * A ready-to-play third person character for gravity fields: a camera on a spring arm, Enhanced Input
 * for moving, looking and jumping, and movement that stays relative to the current gravity.
 * Make a Blueprint child, set its mesh, animation Blueprint, input actions and mapping contexts,
 * and use it with the GF Player Controller.
 */
UCLASS(Blueprintable)
class GRAVITYFIELDS_API AGFThirdPersonCharacter : public AGFCharacter
{
	GENERATED_BODY()

public:
	AGFThirdPersonCharacter(const FObjectInitializer& ObjectInitializer);

	/** The spring arm that holds the camera behind the character and pulls it in when something is in the way. */
	USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** The camera that follows the character. */
	UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	/**
	 * Moves the character relative to the camera, on the ground plane of the current gravity.
	 * Use it from UI or touch controls; the Move input action already calls it.
	 * @param Right How much to move to the camera's right, from -1 (left) to 1 (right).
	 * @param Forward How much to move away from the camera, from -1 (towards it) to 1 (away from it).
	 */
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoMove(float Right, float Forward);

	/**
	 * Turns the camera. Use it from UI or touch controls; the Look input actions already call it.
	 * @param Yaw How much to turn left (negative) or right (positive).
	 * @param Pitch How much to look up or down.
	 */
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Starts a jump. Use it from UI or touch controls; the Jump input action already calls it. */
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpStart();

	/** Ends a jump early (for a shorter jump). Use it from UI or touch controls; the Jump input action already calls it. */
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpEnd();

protected:
	//~ Begin APawn Interface
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	//~ End APawn Interface

	/** Input mapping contexts added for the player who controls this character. Empty means no input is mapped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;

	/** Input action for jumping (a button). Empty means the character cannot jump from input. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	/** Input action for moving (a 2D axis: X is right, Y is forward). Empty means the character cannot move from input. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	/** Input action for turning the camera with a stick (a 2D axis: X is yaw, Y is pitch). Empty means no stick look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	/** Input action for turning the camera with the mouse (a 2D axis: X is yaw, Y is pitch). Empty means no mouse look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> MouseLookAction;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	/** The spring arm that holds the camera behind the character and pulls it in when something is in the way. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	/** The camera that follows the character. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FollowCamera;
};
