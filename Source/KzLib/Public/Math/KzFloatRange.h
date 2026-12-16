// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "KzFloatRange.generated.h"

/** A float anywhere between Min and Max, both included. With the two equal, it is a fixed value. */
USTRUCT(BlueprintType)
struct KZLIB_API FKzFloatRange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range")
	float Min = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range")
	float Max = 0.0f;

	FKzFloatRange() = default;
	FKzFloatRange(float InMin, float InMax) : Min(InMin), Max(InMax) {}
	explicit FKzFloatRange(float Value) : Min(Value), Max(Value) {}

	/** A random value between Min and Max. */
	float GetRandom() const { return FMath::FRandRange(Min, Max); }

	/** A random value between Min and Max from Stream, so the same seed gives the same values. */
	float GetRandom(const FRandomStream& Stream) const { return Stream.FRandRange(Min, Max); }
};