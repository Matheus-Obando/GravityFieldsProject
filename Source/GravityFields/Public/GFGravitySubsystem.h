#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GFGravityTypes.h"
#include "GFGravitySubsystem.generated.h"

class AGFGravityField;

/** One field's share of the gravity at a location, as SampleFields reports it, for debugging blends. */
struct FGFGravityContribution
{
	const AGFGravityField* Field = nullptr;
	double Weight = 0.0;
};

/**
 * World registry of gravity fields. Resolves the gravity at a location.
 *
 * Fields register themselves on BeginPlay. Movement components ask for gravity at
 * their location every update. The answer depends only on the location and on the
 * fields' state, so client and server reach the same result.
 */
UCLASS()
class GRAVITYFIELDS_API UGFGravitySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterField(AGFGravityField* Field);
	void UnregisterField(AGFGravityField* Field);

	/**
	 * Gravity at a point in the level, from the gravity fields that apply there, or the World Settings gravity when no field does.
	 * Where fields overlap, the highest Priority wins, and fields of equal Priority are blended: each one counts more the closer it is.
	 * @param WorldLocation The point to test, in world space.
	 * @return Direction, strength (cm/s²) and the field that counts most there, if any.
	 */
	UFUNCTION(BlueprintCallable, Category = "Gravity")
	FGFGravitySample SampleGravityAtLocation(const FVector& WorldLocation) const;

	/**
	 * Samples the registered fields at a location (see SampleFields).
	 * Returns false, leaving OutSample untouched, when no field applies.
	 */
	bool SampleFieldGravityAtLocation(const FVector& WorldLocation, FGFGravitySample& OutSample) const;

	/**
	 * Field gravity for a moving object: the override field first, sampled even outside its volume, then the gravity kept from a
	 * field it left (when no field of the same or a higher priority applies), then the fields at the location.
	 * Returns false, leaving OutSample untouched, when no field applies.
	 * Every gravity-aware component resolves gravity through this, so they all agree.
	 */
	static bool SampleFieldGravity(const UWorld* World, const FVector& WorldLocation, const AGFGravityField* OverrideField,
		const FGFKeptGravity& KeptGravity, FGFGravitySample& OutSample);

	/**
	 * The blending rule, for any list of fields sorted with SortFields: the highest Priority that applies at the location wins,
	 * and its fields are blended by their blend weights. Returns false, leaving OutSample untouched, when no field applies.
	 * OutContributions, when given, receives each blended field and its weight. The Gravity Debug Box uses it in the editor,
	 * where fields are not registered.
	 */
	static bool SampleFields(TConstArrayView<TObjectPtr<AGFGravityField>> SortedFields, const FVector& WorldLocation, FGFGravitySample& OutSample,
		TArray<FGFGravityContribution>* OutContributions = nullptr);

	/** Sorts fields the way SampleFields needs: by Priority, highest first, then by name, so every machine blends in the same order. */
	static void SortFields(TArray<TObjectPtr<AGFGravityField>>& InOutFields);

	/**
	 * Finds the gravity field that counts most at a point in the level.
	 * Where fields overlap, the highest Priority wins. Among fields of equal Priority, which are blended, it is the one
	 * that weighs most there, usually the closest.
	 * @param WorldLocation The point to test, in world space.
	 * @return The field that counts most, or none when the World Settings gravity applies.
	 */
	UFUNCTION(BlueprintCallable, Category = "Gravity")
	AGFGravityField* FindDominantField(const FVector& WorldLocation) const;

	/** The normal gravity of the level, set in World Settings, pulling straight down. */
	UFUNCTION(BlueprintPure, Category = "Gravity")
	FGFGravitySample GetDefaultGravity() const;

	/** The registered fields, sorted by Priority, highest first. */
	const TArray<TObjectPtr<AGFGravityField>>& GetFields() const { return Fields; }

private:
	/** Registered fields, kept sorted with SortFields. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AGFGravityField>> Fields;
};
