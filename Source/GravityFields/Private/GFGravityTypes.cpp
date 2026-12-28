#include "GFGravityTypes.h"
#include "Fields/GFGravityField.h"
#include "GFGravitySettings.h"

void FGFKeptGravity::Follow(const FGFGravitySample& FollowedSample)
{
	// Kept gravity is already here: following it changes nothing.
	if (FollowedSample.bKept)
	{
		return;
	}

	const AGFGravityField* Field = FollowedSample.Field;
	const EGFGravityAfterLeaving AfterLeaving = Field ? Field->GetGravityAfterLeaving() : EGFGravityAfterLeaving::Release;

	// The object only passes through this field: what it kept before waits until it leaves.
	if (AfterLeaving == EGFGravityAfterLeaving::KeepPrevious)
	{
		return;
	}

	Reset();

	if (!Field)
	{
		return;
	}

	const bool bKeepByProjectDefault = AfterLeaving == EGFGravityAfterLeaving::UseProjectDefault
		&& GetDefault<UGFGravitySettings>()->bKeepLastGravityOutsideFields;

	bActive = AfterLeaving == EGFGravityAfterLeaving::Keep || bKeepByProjectDefault;
	if (bActive)
	{
		Sample = FollowedSample;
		Sample.bKept = true;
		Priority = Field->GetPriority();

		// The project default never beats a field: otherwise turning it on would hold a character on the gravity of one
		// planet inside another planet of lower priority.
		bBeatsLowerPriorities = !bKeepByProjectDefault;
	}
}

bool FGFKeptGravity::AppliesInsteadOf(const AGFGravityField* FieldAtLocation) const
{
	if (!bActive)
	{
		return false;
	}
	return !FieldAtLocation || (bBeatsLowerPriorities && FieldAtLocation->GetPriority() < Priority);
}

void FGFKeptGravity::NetSerialize(FArchive& Archive)
{
	Archive.SerializeBits(&bActive, 1);
	if (!bActive)
	{
		if (Archive.IsLoading())
		{
			Reset();
		}
		return;
	}

	Archive.SerializeBits(&bBeatsLowerPriorities, 1);
	Archive << Priority;
	Archive << Sample.Direction;
	Archive << Sample.Strength;

	// A field placed in the level resolves on the client by name. One the client does not know arrives empty, which only
	// loses the field's camera settings: direction, strength and priority are sent on their own.
	UObject* FieldObject = Sample.Field;
	Archive << FieldObject;
	if (Archive.IsLoading())
	{
		Sample.Field = Cast<AGFGravityField>(FieldObject);
		Sample.bKept = true;
	}
}
