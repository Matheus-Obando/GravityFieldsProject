#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GFGravityTypes.h"
#include "GFGravityLibrary.generated.h"

/**
 * Gravity-relative math shared by the movement components, the player controller and Blueprints.
 *
 * "Gravity-relative space" is world space rotated so that the gravity direction points down (-Z).
 * In it, pitch and roll are measured against the plane perpendicular to gravity, so code written
 * for normal gravity (pitch limits, yaw input, level horizons) works unchanged.
 */
UCLASS()
class GRAVITYFIELDS_API UGFGravityLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Rotation that takes world space into gravity-relative space. Identity for normal (down) gravity. */
	static FQuat GetWorldToGravityRotation(const FVector& GravityDirection);

	/**
	 * Rotation that takes direction From onto To. The result has W >= 0, so its angle is at most 180 degrees.
	 * FQuat::FindBetweenNormals picks an arbitrary axis when the two are opposite. Here, when they are close
	 * to opposite (a flip), the rotation goes around FlipAxisHint, made perpendicular to From. For example,
	 * pass the camera's forward to make the view roll within the screen plane.
	 */
	static FQuat FindRotationBetweenDirections(const FVector& From, const FVector& To, const FVector& FlipAxisHint);

	/**
	 * Converts a world rotation into a rotation relative to gravity, where "down" is the gravity direction.
	 * Pitch and roll then read as they would on flat ground with normal gravity.
	 * @param WorldRotation The rotation in world space.
	 * @param GravityDirection The direction gravity pulls towards.
	 * @return The same rotation, measured relative to gravity.
	 */
	UFUNCTION(BlueprintPure, Category = "Gravity")
	static FRotator GetGravityRelativeRotation(const FRotator& WorldRotation, const FVector& GravityDirection);

	/**
	 * Converts a rotation relative to gravity back into a world rotation. The opposite of Get Gravity Relative Rotation.
	 * @param RelativeRotation The rotation measured relative to gravity.
	 * @param GravityDirection The direction gravity pulls towards.
	 * @return The same rotation, in world space.
	 */
	UFUNCTION(BlueprintPure, Category = "Gravity")
	static FRotator GetGravityWorldRotation(const FRotator& RelativeRotation, const FVector& GravityDirection);

	/**
	 * Gives the forward and right directions to feed into Add Movement Input, so movement input follows the camera
	 * on walls, ceilings and planets. Right always matches the right of the screen, even when gravity is upside down.
	 * @param ViewRotation The camera or control rotation.
	 * @param GravityDirection The direction gravity pulls towards.
	 * @param OutForward Direction for the forward/backward input, along the ground.
	 * @param OutRight Direction for the right/left input, along the ground.
	 */
	UFUNCTION(BlueprintPure, Category = "Gravity")
	static void GetGravityRelativeMovementDirections(const FRotator& ViewRotation, const FVector& GravityDirection, FVector& OutForward, FVector& OutRight);

	/**
	 * Gravity at a point in the level: the gravity field that applies there, or the World Settings gravity when no field does.
	 * @param WorldLocation The point to test, in world space.
	 * @return Direction, strength (cm/s²) and the field that applies, if any.
	 */
	UFUNCTION(BlueprintPure, Category = "Gravity", meta = (WorldContext = "WorldContextObject"))
	static FGFGravitySample GetGravityAtLocation(const UObject* WorldContextObject, const FVector& WorldLocation);
};
