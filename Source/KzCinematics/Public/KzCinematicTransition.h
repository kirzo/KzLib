// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "KzCinematicTransition.generated.h"

/** How the picture goes from gameplay to a cinematic, or back. */
UENUM(BlueprintType)
enum class EKzCinematicTransitionType : uint8
{
	/** At once. */
	Cut,
	/** The camera travels from one view to the other. */
	Blend,
	/** To black, and back from it. */
	Fade
};

USTRUCT(BlueprintType)
struct KZCINEMATICS_API FKzCinematicTransition
{
	GENERATED_BODY()

	FKzCinematicTransition() = default;
	FKzCinematicTransition(EKzCinematicTransitionType InType, float InSeconds) : Type(InType), Seconds(InSeconds) {}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition")
	EKzCinematicTransitionType Type = EKzCinematicTransitionType::Blend;

	/** How long the camera travels, or each half of a fade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition", meta = (ClampMin = "0", Units = "Seconds", EditCondition = "Type != EKzCinematicTransitionType::Cut", EditConditionHides))
	float Seconds = 1.0f;

	/** Seconds the camera travels; 0 unless it is a Blend. */
	float GetBlendTime() const { return Type == EKzCinematicTransitionType::Blend ? FMath::Max(Seconds, 0.0f) : 0.0f; }

	/** Seconds to black, and seconds back; 0 unless it is a Fade. */
	float GetFadeTime() const { return Type == EKzCinematicTransitionType::Fade ? FMath::Max(Seconds, 0.0f) : 0.0f; }
};