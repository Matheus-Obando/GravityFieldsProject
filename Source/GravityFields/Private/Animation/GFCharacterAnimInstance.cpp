#include "Animation/GFCharacterAnimInstance.h"
#include "GFGravityLibrary.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

void UGFCharacterAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	Character = Cast<ACharacter>(TryGetPawnOwner());
	MovementComponent = Character ? Character->GetCharacterMovement() : nullptr;
}

void UGFCharacterAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!Character || !MovementComponent)
	{
		return;
	}

	GravityDirection = MovementComponent->GetGravityDirection();

	// Express the velocity in gravity space (gravity along -Z), so animation logic written for world Z keeps working.
	Velocity = UGFGravityLibrary::GetWorldToGravityRotation(GravityDirection).RotateVector(MovementComponent->Velocity);
	VerticalSpeed = static_cast<float>(Velocity.Z);
	GroundSpeed = static_cast<float>(Velocity.Size2D());

	bIsFalling = MovementComponent->IsFalling();
	bShouldMove = GroundSpeed > MinMovingSpeed && !MovementComponent->GetCurrentAcceleration().IsNearlyZero();
}
