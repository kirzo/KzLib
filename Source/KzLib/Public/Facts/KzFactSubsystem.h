// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Facts/KzFactTypes.h"
#include "Save/KzSaveParticipant.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KzFactSubsystem.generated.h"

struct FActorsInitializedParams;

KZLIB_API DECLARE_LOG_CATEGORY_EXTERN(LogKzFacts, Log, All);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FKzFactChangedSignature, FGameplayTag, Fact, int32, OldCount, int32, NewCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKzFactsReloadedSignature);

/** A change to a fact, kept for the debugger. */
struct FKzFactChange
{
	FGameplayTag Fact;
	int32 OldCount = 0;
	int32 NewCount = 0;
	FString Instigator;
	double Time = 0.0;
};

/**
 * What has happened in the game: gameplay tag -> count, there while its count is above 0. The game, ScriptableFramework and dialogue
 * read and write it, and it is saved with the game. Facts under the Profile Fact Roots of Project Settings -> Kz Facts belong to the
 * profile and outlive a new game; those under the Transient Fact Roots are never saved and go when the world does. LogKzFacts tells
 * each change; kz.Facts.List shows them all.
 */
UCLASS()
class KZLIB_API UKzFactSubsystem : public UGameInstanceSubsystem, public IKzSaveParticipant
{
	GENERATED_BODY()

public:
	static UKzFactSubsystem* Get(const UObject* WorldContextObject);

	/** Adds Count to the fact's count. Instigator is only for the debugger. */
	UFUNCTION(BlueprintCallable, Category = "Facts", meta = (DefaultToSelf = "Instigator", HidePin = "Instigator"))
	void AddFact(FGameplayTag Fact, int32 Count = 1, const UObject* Instigator = nullptr);

	/** Leaves the fact with Count; 0 removes it. */
	UFUNCTION(BlueprintCallable, Category = "Facts", meta = (DefaultToSelf = "Instigator", HidePin = "Instigator"))
	void SetFactCount(FGameplayTag Fact, int32 Count, const UObject* Instigator = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Facts", meta = (DefaultToSelf = "Instigator", HidePin = "Instigator"))
	void RemoveFact(FGameplayTag Fact, const UObject* Instigator = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Facts", meta = (DefaultToSelf = "Instigator", HidePin = "Instigator"))
	void ApplyFactSet(const FKzFactSet& Set, const UObject* Instigator = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Facts", meta = (DefaultToSelf = "Instigator", HidePin = "Instigator"))
	void ApplyFactPreset(const UKzFactPreset* Preset, const UObject* Instigator = nullptr);

	/** 0 when it isn't there. */
	UFUNCTION(BlueprintPure, Category = "Facts")
	int32 GetFactCount(FGameplayTag Fact) const;

	/** This very fact: Quest.Bridge isn't there because Quest.Bridge.Done is. For that, Matches Query. */
	UFUNCTION(BlueprintPure, Category = "Facts")
	bool HasFact(FGameplayTag Fact) const { return GetFactCount(Fact) > 0; }

	/** Whether the facts there match Query, with their parents: Quest.Bridge matches Quest.Bridge.Done. */
	UFUNCTION(BlueprintPure, Category = "Facts")
	bool MatchesQuery(const FGameplayTagQuery& Query) const;

	UFUNCTION(BlueprintPure, Category = "Facts", meta = (DisplayName = "Get Facts"))
	TMap<FGameplayTag, int32> GetAllFacts() const { return Facts; }

	const TMap<FGameplayTag, int32>& GetFacts() const { return Facts; }

	/** Whether Fact belongs to the profile, by the Profile Fact Roots of Project Settings -> Kz Facts. */
	UFUNCTION(BlueprintPure, Category = "Facts")
	static bool IsProfileFact(FGameplayTag Fact);

	/** Whether Fact is never saved, by the Transient Fact Roots of Project Settings -> Kz Facts. */
	UFUNCTION(BlueprintPure, Category = "Facts")
	static bool IsTransientFact(FGameplayTag Fact);

	UPROPERTY(BlueprintAssignable, Category = "Facts")
	FKzFactChangedSignature OnFactChanged;

	/** A game was loaded or a new one started, and the facts may all be others: whoever listens checks them again. */
	UPROPERTY(BlueprintAssignable, Category = "Facts")
	FKzFactsReloadedSignature OnFactsReloaded;

	/** The latest changes, oldest first. */
	const TArray<FKzFactChange>& GetHistory() const { return History; }

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual bool SaveState(EKzSaveScope Scope, FKzSerializedData& OutData) override;
	virtual void LoadState(EKzSaveScope Scope, FKzSerializedData& Data, int32 SaveVersion) override;
	virtual void ResetState(EKzSaveScope Scope) override;

private:
	TMap<FGameplayTag, int32> Facts;

	/** The facts there, for queries. */
	FGameplayTagContainer FactTags;

	TArray<FKzFactChange> History;

	void Change(FGameplayTag Fact, int32 Count, const UObject* Instigator);

	/** Removes the facts of Scope, without telling anyone. Transient facts are of no scope. */
	void Clear(EKzSaveScope Scope);

	/** A map is about to begin: raises the facts of its World Settings and, in the editor, the developer's own, which win over them. */
	void HandleActorsInitialized(const FActorsInitializedParams& Params);

	/** The game's world goes: its transient facts go with it, without telling anyone, since whoever set them is going too. */
	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);
};