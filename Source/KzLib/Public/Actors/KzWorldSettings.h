// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/WorldSettings.h"
#include "GameplayTagContainer.h"
#include "KzWorldSettings.generated.h"

/** World Settings with what a map takes for granted. Pick it in Project Settings -> Engine -> General -> World Settings Class. */
UCLASS()
class KZLIB_API AKzWorldSettings : public AWorldSettings
{
	GENERATED_BODY()

public:
	/** The point of the story the map starts at, such as in a test map: each fact is raised to its count before any actor begins play. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Facts", meta = (ForceInlineRow))
	TMap<FGameplayTag, int32> Facts;

	virtual void NotifyBeginPlay() override;
};