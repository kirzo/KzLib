// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Class.h"
#include "UObject/Object.h"
#include "KzEditorFacts.generated.h"

USTRUCT()
struct FKzEditorFact
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Count = 1;

	/** Off, it stays in the list without being applied. */
	UPROPERTY()
	bool bEnabled = true;
};

/** The facts a developer starts any map with, edited in the level editor's toolbar and kept in their own editor. Only the editor uses them. */
UCLASS(Config = EditorPerProjectUserSettings)
class KZLIB_API UKzEditorFacts : public UObject
{
	GENERATED_BODY()

public:
	/** Off, none is applied. */
	UPROPERTY(Config)
	bool bEnabled = true;

	UPROPERTY(Config)
	TMap<FGameplayTag, FKzEditorFact> Facts;

	static UKzEditorFacts* Get() { return GetMutableDefault<UKzEditorFacts>(); }

	/** The facts that are on. */
	TMap<FGameplayTag, int32> GetActive() const
	{
		TMap<FGameplayTag, int32> Active;
		if (bEnabled)
		{
			for (const TPair<FGameplayTag, FKzEditorFact>& Pair : Facts)
			{
				if (Pair.Value.bEnabled && Pair.Key.IsValid())
				{
					Active.Add(Pair.Key, Pair.Value.Count);
				}
			}
		}
		return Active;
	}
};