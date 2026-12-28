#pragma once

#include "CoreMinimal.h"
#include "GFGravityTypes.generated.h"

class AGFGravityField;

/** How the camera turns while the player is inside a gravity field. */
UENUM(BlueprintType)
enum class EGFViewAlignment : uint8
{
	/** The camera turns with the field's gravity. For planets, walls and ceilings. */
	FollowGravity,

	/** The camera keeps the angle it had before entering the field. For gravity flips in side-scrolling sections. */
	KeepCurrent,

	/** The camera's up is always the field's Fixed View Up. */
	Fixed,
};

/** How a character turns when gravity flips upside down. */
UENUM(BlueprintType)
enum class EGFGravityFlipAxis : uint8
{
	/** Rolls sideways and keeps facing the same way. */
	Forward,

	/** Somersaults forwards. Seen from the side, the turn stays flat on the screen: best for side-scrolling sections. */
	Right,
};

/** What happens to the gravity of a character, projectile or physics object after it leaves a gravity field. */
UENUM(BlueprintType)
enum class EGFGravityAfterLeaving : uint8
{
	/**
	 * Follows Keep Last Gravity Outside Fields in Project Settings > Plugins > Gravity Fields.
	 * Even when that is on, any other field the object enters takes over.
	 */
	UseProjectDefault,

	/**
	 * Keeps this field's gravity until the object enters a field of the same or a higher Priority. Fields of a lower Priority,
	 * such as one that covers a whole room, do not take over. For a ramp that leaves the player standing on a wall.
	 */
	Keep,

	/** Lets go of this field's gravity at once: the other fields there, or the level's normal gravity, take over. */
	Release,

	/**
	 * Keeps the gravity the object was already keeping when it entered this field, instead of this field's own. With nothing
	 * kept, it is the same as Release.
	 * For a ramp between two walls: a player who leaves by its side falls back to the last wall they stood on.
	 */
	KeepPrevious,
};

/** The gravity at a point in the level: which way it pulls, how strong it is and which field counts most there. */
USTRUCT(BlueprintType)
struct GRAVITYFIELDS_API FGFGravitySample
{
	GENERATED_BODY()

	/** The direction gravity pulls towards, in world space. */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity")
	FVector Direction = FVector::DownVector;

	/** How strong gravity is, in cm/s². Earth-like gravity is 980. */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity")
	float Strength = 980.f;

	/**
	 * The field that counts most here. Where fields of the same Priority are blended, it is the one that weighs most, usually
	 * the closest. Empty when it is the level's normal gravity.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity")
	TObjectPtr<AGFGravityField> Field = nullptr;

	/** True when this gravity is kept from a field the object has already left. See Gravity After Leaving on the field. */
	UPROPERTY(BlueprintReadOnly, Category = "Gravity")
	bool bKept = false;

	FVector GetGravityVector() const { return Direction * Strength; }
	FVector GetUpDirection() const { return -Direction; }
	bool HasField() const { return Field != nullptr; }
};

// The memory of one moving object: the gravity it takes along after leaving a field, decided by the field's
// GravityAfterLeaving and the project default. Every gravity-aware component owns one, resolves gravity with it through
// UGFGravitySubsystem::SampleFieldGravity, and then calls Follow with the result.
// Following the same sample twice from the same state gives the same state, so the character's combined moves are safe.
USTRUCT()
struct GRAVITYFIELDS_API FGFKeptGravity
{
	GENERATED_BODY()

	/**
	 * Records the gravity the object follows now. A field's sample replaces what was kept, except in a field that keeps
	 * the previous one. Kept gravity leaves it as it is.
	 */
	void Follow(const FGFGravitySample& FollowedSample);

	/** Whether the kept gravity applies instead of the field at the object's location. Pass null when no field applies there. */
	bool AppliesInsteadOf(const AGFGravityField* FieldAtLocation) const;

	/** Forgets the kept gravity. */
	void Reset() { *this = FGFKeptGravity(); }

	/** Sends it with a server correction, so the client replays its moves from the server's state. */
	void NetSerialize(FArchive& Archive);

	const FGFGravitySample& GetSample() const { return Sample; }

private:
	UPROPERTY()
	FGFGravitySample Sample;

	/** Priority of the field the gravity comes from. */
	UPROPERTY()
	int32 Priority = 0;

	/** True when there is gravity to keep. */
	UPROPERTY()
	bool bActive = false;

	/** True when it also wins over fields of a lower priority, not only where no field applies. */
	UPROPERTY()
	bool bBeatsLowerPriorities = false;
};
