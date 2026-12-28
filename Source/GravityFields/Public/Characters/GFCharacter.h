#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GFCharacter.generated.h"

class UGFCharacterMovementComponent;
class USphereComponent;

/**
 * A character that walks on gravity fields: on planets, walls and ceilings.
 * Use it as the parent class of your character Blueprint, together with the GF Player Controller.
 * The capsule is the body; the Foot Sphere at its bottom is what touches the ground.
 */
UCLASS()
class GRAVITYFIELDS_API AGFCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AGFCharacter(const FObjectInitializer& ObjectInitializer);

	/** Name of the foot sphere component, for subclasses that want to replace its class. */
	static const FName FootSphereComponentName;

	/** The character's movement component, with its gravity field settings and functions. */
	UFUNCTION(BlueprintPure, Category = "Gravity")
	UGFCharacterMovementComponent* GetGravityMovementComponent() const;

	/** The sphere at the bottom of the capsule that finds the ground. */
	UFUNCTION(BlueprintPure, Category = "Gravity|Foot Sphere")
	USphereComponent* GetFootSphere() const { return FootSphere; }

	/**
	 * Moves the Foot Sphere so its lowest point touches the bottom of the capsule.
	 * Call it after changing the capsule size or the sphere radius during play; the editor does it automatically.
	 */
	UFUNCTION(BlueprintCallable, Category = "Gravity|Foot Sphere")
	void UpdateFootSpherePlacement();

	//~ Begin AActor Interface
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostInitializeComponents() override;
	//~ End AActor Interface

	// Like APawn::FaceRotation, but copies the controller's yaw, pitch and roll in gravity-relative space.
	virtual void FaceRotation(FRotator NewControlRotation, float DeltaTime = 0.f) override;

private:
	/**
	 * The sphere that touches the ground. Set its Sphere Radius (cm) to change how wide the footing is:
	 * smaller than the capsule radius keeps steadier footing on bumpy ground, small planets and ledges.
	 * It never collides by itself: the movement component uses its size to find the floor, so leave its Collision Presets on NoCollision.
	 * The floor is found with the capsule's collision settings: keep the capsule blocking the world (the Pawn preset),
	 * or the character falls through the ground. Only the capsule stops the character's movement.
	 * Turn this off with Use Foot Sphere For Floor Checks on the movement component.
	 */
	UPROPERTY(Category = "Gravity|Foot Sphere", VisibleAnywhere, BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USphereComponent> FootSphere;
};
