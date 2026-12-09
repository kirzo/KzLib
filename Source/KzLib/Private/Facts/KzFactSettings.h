// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "KzFactSettings.generated.h"

/** Fact settings, under Project Settings -> Plugins -> Kz Facts. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Kz Facts"))
class UKzFactSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	static const UKzFactSettings* Get() { return GetDefault<UKzFactSettings>(); }

	/** The facts under these belong to the profile, not to a game: a new game keeps them. Such as an intro seen once, or unlocks. */
	UPROPERTY(Config, EditAnywhere, Category = "Profile")
	FGameplayTagContainer ProfileFactRoots;

	/**
	 * The facts under these tell what is going on right now, such as being in combat: never saved, and gone with the world that set
	 * them. They win over Profile Fact Roots.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Transient")
	FGameplayTagContainer TransientFactRoots;
};