#include "GFGravitySubsystem.h"
#include "Fields/GFGravityField.h"
#include "Algo/Sort.h"
#include "Engine/World.h"

void UGFGravitySubsystem::RegisterField(AGFGravityField* Field)
{
	if (!IsValid(Field) || Fields.Contains(Field))
	{
		return;
	}

	Fields.RemoveAll([](const TObjectPtr<AGFGravityField>& Existing) { return !IsValid(Existing); });
	Fields.Add(Field);

	// A field's Priority cannot change during play, so the order stays valid until the next registration.
	SortFields(Fields);
}

void UGFGravitySubsystem::UnregisterField(AGFGravityField* Field)
{
	Fields.Remove(Field);
}

void UGFGravitySubsystem::SortFields(TArray<TObjectPtr<AGFGravityField>>& InOutFields)
{
	// By Priority so sampling can stop at the first lower Priority, and by name so every machine sums the blended
	// fields in the same order.
	Algo::Sort(InOutFields, [](const TObjectPtr<AGFGravityField>& First, const TObjectPtr<AGFGravityField>& Second)
	{
		if (First->GetPriority() != Second->GetPriority())
		{
			return First->GetPriority() > Second->GetPriority();
		}
		return First->GetFName().LexicalLess(Second->GetFName());
	});
}

FGFGravitySample UGFGravitySubsystem::SampleGravityAtLocation(const FVector& WorldLocation) const
{
	FGFGravitySample Sample = GetDefaultGravity();
	SampleFieldGravityAtLocation(WorldLocation, Sample);
	return Sample;
}

bool UGFGravitySubsystem::SampleFieldGravityAtLocation(const FVector& WorldLocation, FGFGravitySample& OutSample) const
{
	return SampleFields(Fields, WorldLocation, OutSample);
}

bool UGFGravitySubsystem::SampleFields(TConstArrayView<TObjectPtr<AGFGravityField>> SortedFields, const FVector& WorldLocation, FGFGravitySample& OutSample,
	TArray<FGFGravityContribution>* OutContributions)
{
	if (OutContributions)
	{
		OutContributions->Reset();
	}

	// The first field that applies sets the Priority that counts here. The other fields of that Priority that apply are
	// blended with it by their blend weights, and lower Priorities are ignored.
	int32 ContributorCount = 0;
	int32 ContributingPriority = 0;
	FVector DirectionSum = FVector::ZeroVector;
	double StrengthSum = 0.0;
	double WeightSum = 0.0;
	FGFGravitySample DominantSample;
	double DominantWeight = -1.0;

	for (const AGFGravityField* Field : SortedFields)
	{
		if (!IsValid(Field) || !Field->IsEnabled())
		{
			continue;
		}

		if (ContributorCount > 0 && Field->GetPriority() < ContributingPriority)
		{
			break;
		}

		// Cheap first test before any geometry.
		if (!Field->GetInfluenceBounds().GetBox().IsInsideOrOn(WorldLocation))
		{
			continue;
		}

		FGFGravitySample Sample;
		double Weight = 0.0;
		if (!Field->SampleGravityInInfluence(WorldLocation, Sample, Weight))
		{
			// Outside the field, or direction undefined here (for example the exact center of a sphere): let other fields answer.
			continue;
		}

		ContributingPriority = Field->GetPriority();
		++ContributorCount;
		DirectionSum += Sample.Direction * Weight;
		StrengthSum += Sample.Strength * Weight;
		WeightSum += Weight;

		if (Weight > DominantWeight)
		{
			DominantWeight = Weight;
			DominantSample = Sample;
		}

		if (OutContributions)
		{
			OutContributions->Add({ Field, Weight });
		}
	}

	if (ContributorCount == 0)
	{
		return false;
	}

	OutSample = DominantSample;

	// One field, or fields that all weigh nothing here (faded out at their edges): the dominant field answers alone.
	if (ContributorCount == 1 || WeightSum <= 0.0)
	{
		return true;
	}

	// Weights fall with the square of the distance and get very small far from the surfaces, so the sums are divided by the
	// total weight before normalizing. Directions that cancel out, such as halfway between two equal planets, keep the
	// dominant field's direction.
	FVector Direction = DirectionSum / WeightSum;
	if (Direction.Normalize())
	{
		OutSample.Direction = Direction;
	}
	OutSample.Strength = static_cast<float>(StrengthSum / WeightSum);
	return true;
}

bool UGFGravitySubsystem::SampleFieldGravity(const UWorld* World, const FVector& WorldLocation, const AGFGravityField* OverrideField,
	const FGFKeptGravity& KeptGravity, FGFGravitySample& OutSample)
{
	if (IsValid(OverrideField) && OverrideField->IsEnabled() && OverrideField->SampleGravity(WorldLocation, OutSample))
	{
		return true;
	}

	FGFGravitySample FieldSample;
	const UGFGravitySubsystem* Subsystem = UWorld::GetSubsystem<UGFGravitySubsystem>(World);
	const bool bFieldApplies = Subsystem && Subsystem->SampleFieldGravityAtLocation(WorldLocation, FieldSample);

	if (KeptGravity.AppliesInsteadOf(bFieldApplies ? FieldSample.Field.Get() : nullptr))
	{
		OutSample = KeptGravity.GetSample();
		if (!IsValid(OutSample.Field))
		{
			// The field was destroyed after the object left it. Its gravity is still kept.
			OutSample.Field = nullptr;
		}
		return true;
	}

	if (bFieldApplies)
	{
		OutSample = FieldSample;
	}
	return bFieldApplies;
}

AGFGravityField* UGFGravitySubsystem::FindDominantField(const FVector& WorldLocation) const
{
	FGFGravitySample Sample;
	return SampleFieldGravityAtLocation(WorldLocation, Sample) ? Sample.Field.Get() : nullptr;
}

FGFGravitySample UGFGravitySubsystem::GetDefaultGravity() const
{
	FGFGravitySample Sample;
	Sample.Direction = FVector::DownVector;
	if (const UWorld* World = GetWorld())
	{
		Sample.Strength = FMath::Abs(World->GetGravityZ());
	}
	return Sample;
}
