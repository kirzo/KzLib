// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "KzFactTypes.generated.h"

UENUM(BlueprintType)
enum class EKzFactSetMode : uint8
{
	/** Each count is added to the fact's. */
	Add,

	/** Each fact is left with its count; 0 removes it. */
	Set,

	/** Each fact is raised to its count; none is lowered or removed. */
	Raise
};

/** Several facts applied at once, such as the story state of a chapter. */
USTRUCT(BlueprintType)
struct KZLIB_API FKzFactSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Facts")
	EKzFactSetMode Mode = EKzFactSetMode::Set;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Facts", meta = (ForceInlineRow))
	TMap<FGameplayTag, int32> Facts;
};

/** A story state to put the game in without playing up to it, such as when jumping to a checkpoint while developing. */
UCLASS(BlueprintType)
class KZLIB_API UKzFactPreset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facts", meta = (ShowOnlyInnerProperties))
	FKzFactSet Facts;
};

/** The facts of one save scope, as they are written. */
USTRUCT()
struct FKzFactsSaveData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TMap<FGameplayTag, int32> Facts;
};