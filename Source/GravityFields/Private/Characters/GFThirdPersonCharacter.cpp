#include "Characters/GFThirdPersonCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "Movement/GFCharacterMovementComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogGFThirdPersonCharacter, Log, All);

AGFThirdPersonCharacter::AGFThirdPersonCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Sized for the engine's third person mannequin.
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	GetFootSphere()->InitSphereRadius(30.f);
	UpdateFootSpherePlacement();

	// The controller turns the camera; the character turns towards where it moves.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 500.f, 0.f);
	Movement->JumpZVelocity = 500.f;
	Movement->AirControl = 0.35f;
	Movement->MaxWalkSpeed = 500.f;
	Movement->MinAnalogWalkSpeed = 20.f;
	Movement->BrakingDecelerationWalking = 2000.f;
	Movement->BrakingDecelerationFalling = 1500.f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// The mesh, animation Blueprint and input assets are set in the Blueprint child, so C++ holds no content references.
}

void AGFThirdPersonCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// The character brings its own mapping contexts, so any player controller works with it.
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!InputSubsystem)
	{
		return;
	}

	for (const UInputMappingContext* MappingContext : DefaultMappingContexts)
	{
		if (MappingContext && !InputSubsystem->HasMappingContext(MappingContext))
		{
			InputSubsystem->AddMappingContext(MappingContext, 0);
		}
	}
}

void AGFThirdPersonCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInputComponent)
	{
		UE_LOG(LogGFThirdPersonCharacter, Error, TEXT("'%s' needs an Enhanced Input component. Set the default input component class to EnhancedInputComponent in the project settings."), *GetNameSafe(this));
		return;
	}

	if (JumpAction)
	{
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AGFThirdPersonCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AGFThirdPersonCharacter::DoJumpEnd);
	}
	if (MoveAction)
	{
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AGFThirdPersonCharacter::Move);
	}
	if (LookAction)
	{
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AGFThirdPersonCharacter::Look);
	}
	if (MouseLookAction)
	{
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AGFThirdPersonCharacter::Look);
	}
}

void AGFThirdPersonCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D MovementVector = Value.Get<FVector2D>();
	DoMove(MovementVector.X, MovementVector.Y);
}

void AGFThirdPersonCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AGFThirdPersonCharacter::DoMove(float Right, float Forward)
{
	const AController* CurrentController = GetController();
	const UGFCharacterMovementComponent* GravityMovement = GetGravityMovementComponent();
	if (!CurrentController || !GravityMovement)
	{
		return;
	}

	// Camera-relative directions on the plane perpendicular to the current gravity.
	FVector ForwardDirection;
	FVector RightDirection;
	GravityMovement->GetGravityRelativeMovementDirections(CurrentController->GetControlRotation(), ForwardDirection, RightDirection);

	AddMovementInput(ForwardDirection, Forward);
	AddMovementInput(RightDirection, Right);
}

void AGFThirdPersonCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController())
	{
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AGFThirdPersonCharacter::DoJumpStart()
{
	Jump();
}

void AGFThirdPersonCharacter::DoJumpEnd()
{
	StopJumping();
}
