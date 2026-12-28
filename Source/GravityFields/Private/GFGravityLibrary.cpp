#include "GFGravityLibrary.h"
#include "GFGravitySubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

FQuat UGFGravityLibrary::GetWorldToGravityRotation(const FVector& GravityDirection)
{
	const FVector Gravity = GravityDirection.GetSafeNormal();
	if (Gravity.IsNearlyZero() || Gravity.Equals(FVector::DownVector))
	{
		return FQuat::Identity;
	}
	return FQuat::FindBetweenNormals(Gravity, FVector::DownVector);
}

FQuat UGFGravityLibrary::FindRotationBetweenDirections(const FVector& From, const FVector& To, const FVector& FlipAxisHint)
{
	// Closer to opposite than this (about 177.4 degrees) counts as a flip.
	constexpr double FlipDotThreshold = -0.999;

	const FVector FromDirection = From.GetSafeNormal();
	const FVector ToDirection = To.GetSafeNormal();
	if (FromDirection.IsNearlyZero() || ToDirection.IsNearlyZero())
	{
		return FQuat::Identity;
	}

	FQuat Result;
	if (FVector::DotProduct(FromDirection, ToDirection) > FlipDotThreshold)
	{
		Result = FQuat::FindBetweenNormals(FromDirection, ToDirection);
	}
	else
	{
		FVector Axis = FVector::VectorPlaneProject(FlipAxisHint, FromDirection);
		if (!Axis.Normalize())
		{
			Axis = FVector::CrossProduct(FromDirection, FMath::Abs(FromDirection.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
		}

		// Go through a midpoint perpendicular to both the axis and From. Each half is well defined, and the
		// composite maps From exactly onto To while turning around (almost exactly) the hinted axis.
		const FVector Midpoint = FVector::CrossProduct(Axis, FromDirection).GetSafeNormal();
		Result = FQuat::FindBetweenNormals(Midpoint, ToDirection) * FQuat::FindBetweenNormals(FromDirection, Midpoint);
	}

	if (Result.W < 0.0)
	{
		Result = -Result;
	}
	return Result.GetNormalized();
}

FRotator UGFGravityLibrary::GetGravityRelativeRotation(const FRotator& WorldRotation, const FVector& GravityDirection)
{
	return (GetWorldToGravityRotation(GravityDirection) * WorldRotation.Quaternion()).Rotator();
}

FRotator UGFGravityLibrary::GetGravityWorldRotation(const FRotator& RelativeRotation, const FVector& GravityDirection)
{
	return (GetWorldToGravityRotation(GravityDirection).Inverse() * RelativeRotation.Quaternion()).Rotator();
}

void UGFGravityLibrary::GetGravityRelativeMovementDirections(const FRotator& ViewRotation, const FVector& GravityDirection, FVector& OutForward, FVector& OutRight)
{
	FVector Up = -GravityDirection.GetSafeNormal();
	if (Up.IsNearlyZero())
	{
		Up = FVector::UpVector;
	}

	const FQuat ViewQuaternion = ViewRotation.Quaternion();
	const FVector ViewForward = ViewQuaternion.GetForwardVector();

	FVector Forward = FVector::VectorPlaneProject(ViewForward, Up);
	if (!Forward.Normalize())
	{
		// Looking straight along gravity: the top of the screen is forward.
		// Looking straight up, the camera's up vector points backwards, so flip it.
		Forward = FVector::VectorPlaneProject(ViewQuaternion.GetUpVector(), Up);
		if (FVector::DotProduct(ViewForward, Up) > 0.0)
		{
			Forward = -Forward;
		}
		Forward.Normalize();
	}

	// Take right from the screen's right, not from Up x Forward. The two match while the camera is level with
	// gravity, but when gravity is upside down relative to the camera (side-scrolling flips), the cross product
	// would point to screen-left and invert the controls.
	FVector Right = FVector::VectorPlaneProject(ViewQuaternion.GetRightVector(), Up);
	Right -= FVector::DotProduct(Right, Forward) * Forward;
	if (!Right.Normalize())
	{
		Right = FVector::CrossProduct(Up, Forward);
	}

	OutForward = Forward;
	OutRight = Right;
}

FGFGravitySample UGFGravityLibrary::GetGravityAtLocation(const UObject* WorldContextObject, const FVector& WorldLocation)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (const UGFGravitySubsystem* Subsystem = UWorld::GetSubsystem<UGFGravitySubsystem>(World))
	{
		return Subsystem->SampleGravityAtLocation(WorldLocation);
	}
	return FGFGravitySample();
}
