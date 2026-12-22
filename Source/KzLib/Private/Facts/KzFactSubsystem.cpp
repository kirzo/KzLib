// Copyright 2026 kirzo

#include "Facts/KzFactSubsystem.h"
#include "Actors/KzWorldSettings.h"
#include "Facts/KzEditorFacts.h"
#include "Facts/KzFactSettings.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogKzFacts);

namespace
{
	constexpr int32 MaxHistory = 32;

	FString DescribeInstigator(const UObject* Instigator)
	{
		if (!Instigator)
		{
			return TEXT("none");
		}
		if (Instigator->HasAnyFlags(RF_ClassDefaultObject))
		{
			return Instigator->GetClass()->GetName();
		}
#if WITH_EDITOR
		if (const AActor* Actor = Cast<AActor>(Instigator))
		{
			return Actor->GetActorLabel();
		}
#endif
		return Instigator->GetName();
	}

	UKzFactSubsystem* FromWorld(UWorld* World)
	{
		UKzFactSubsystem* Subsystem = UKzFactSubsystem::Get(World);
		if (!Subsystem)
		{
			UE_LOG(LogKzFacts, Warning, TEXT("No game instance to keep facts in."));
		}
		return Subsystem;
	}

	void ListFacts(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const UKzFactSubsystem* Subsystem = FromWorld(World);
		if (!Subsystem)
		{
			return;
		}

		const FString Filter = Args.IsEmpty() ? FString() : Args[0];
		TArray<FGameplayTag> Tags;
		Subsystem->GetFacts().GetKeys(Tags);
		Tags.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return A.ToString() < B.ToString(); });

		int32 Shown = 0;
		for (const FGameplayTag& Tag : Tags)
		{
			if (Filter.IsEmpty() || Tag.ToString().Contains(Filter))
			{
				const TCHAR* Kind = UKzFactSubsystem::IsTransientFact(Tag) ? TEXT(" (transient)") : UKzFactSubsystem::IsProfileFact(Tag) ? TEXT(" (profile)") : TEXT("");
				Ar.Logf(TEXT("%s = %d%s"), *Tag.ToString(), Subsystem->GetFactCount(Tag), Kind);
				++Shown;
			}
		}
		Ar.Logf(TEXT("%d of %d facts."), Shown, Tags.Num());
	}

	void SetFact(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UKzFactSubsystem* Subsystem = FromWorld(World);
		const FGameplayTag Tag = Args.IsEmpty() ? FGameplayTag() : FGameplayTag::RequestGameplayTag(*Args[0], false);
		if (!Subsystem || !Tag.IsValid())
		{
			Ar.Logf(TEXT("kz.Facts.Set <tag> [count]: the tag must exist."));
			return;
		}
		Subsystem->SetFactCount(Tag, Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1, nullptr);
	}

	void RemoveFact(const TArray<FString>& Args, UWorld* World)
	{
		UKzFactSubsystem* Subsystem = FromWorld(World);
		const FGameplayTag Tag = Args.IsEmpty() ? FGameplayTag() : FGameplayTag::RequestGameplayTag(*Args[0], false);
		if (Subsystem && Tag.IsValid())
		{
			Subsystem->RemoveFact(Tag, nullptr);
		}
	}

	void ApplyPreset(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UKzFactSubsystem* Subsystem = FromWorld(World);
		if (!Subsystem || Args.IsEmpty())
		{
			return;
		}

		TArray<FAssetData> Presets;
		IAssetRegistry::GetChecked().GetAssetsByClass(UKzFactPreset::StaticClass()->GetClassPathName(), Presets);
		const FAssetData* Found = Presets.FindByPredicate([&Args](const FAssetData& Asset) { return Asset.AssetName.ToString() == Args[0] || Asset.GetObjectPathString() == Args[0]; });
		if (!Found)
		{
			Ar.Logf(TEXT("No fact preset named %s."), *Args[0]);
			return;
		}
		Subsystem->ApplyFactPreset(Cast<UKzFactPreset>(Found->GetAsset()), nullptr);
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ListCommand(TEXT("kz.Facts.List"), TEXT("Lists the facts with their counts. kz.Facts.List [part of the tag]"), FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ListFacts));
	FAutoConsoleCommandWithWorldArgsAndOutputDevice SetCommand(TEXT("kz.Facts.Set"), TEXT("Leaves a fact with a count; 0 removes it. kz.Facts.Set <tag> [count]"), FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SetFact));
	FAutoConsoleCommandWithWorldAndArgs RemoveCommand(TEXT("kz.Facts.Remove"), TEXT("Removes a fact. kz.Facts.Remove <tag>"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RemoveFact));
	FAutoConsoleCommandWithWorldArgsAndOutputDevice ApplyCommand(TEXT("kz.Facts.Apply"), TEXT("Applies a fact preset by name or path. kz.Facts.Apply <preset>"), FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ApplyPreset));
}

UKzFactSubsystem* UKzFactSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UKzFactSubsystem>() : nullptr;
}

void UKzFactSubsystem::AddFact(FGameplayTag Fact, int32 Count, const UObject* Instigator)
{
	Change(Fact, GetFactCount(Fact) + Count, Instigator);
}

void UKzFactSubsystem::SetFactCount(FGameplayTag Fact, int32 Count, const UObject* Instigator)
{
	Change(Fact, Count, Instigator);
}

void UKzFactSubsystem::RemoveFact(FGameplayTag Fact, const UObject* Instigator)
{
	Change(Fact, 0, Instigator);
}

void UKzFactSubsystem::ApplyFactSet(const FKzFactSet& Set, const UObject* Instigator)
{
	for (const TPair<FGameplayTag, int32>& Pair : Set.Facts)
	{
		const int32 Count = GetFactCount(Pair.Key);
		switch (Set.Mode)
		{
		case EKzFactSetMode::Add:   Change(Pair.Key, Count + Pair.Value, Instigator); break;
		case EKzFactSetMode::Set:   Change(Pair.Key, Pair.Value, Instigator); break;
		case EKzFactSetMode::Raise: Change(Pair.Key, FMath::Max(Count, Pair.Value), Instigator); break;
		}
	}
}

void UKzFactSubsystem::ApplyFactPreset(const UKzFactPreset* Preset, const UObject* Instigator)
{
	if (Preset)
	{
		ApplyFactSet(Preset->Facts, Instigator ? Instigator : Preset);
	}
}

int32 UKzFactSubsystem::GetFactCount(FGameplayTag Fact) const
{
	const int32* Count = Facts.Find(Fact);
	return Count ? *Count : 0;
}

bool UKzFactSubsystem::MatchesQuery(const FGameplayTagQuery& Query) const
{
	return FactTags.MatchesQuery(Query);
}

bool UKzFactSubsystem::IsProfileFact(FGameplayTag Fact)
{
	return !IsTransientFact(Fact) && Fact.MatchesAny(UKzFactSettings::Get()->ProfileFactRoots);
}

bool UKzFactSubsystem::IsTransientFact(FGameplayTag Fact)
{
	return Fact.MatchesAny(UKzFactSettings::Get()->TransientFactRoots);
}

void UKzFactSubsystem::Change(FGameplayTag Fact, int32 Count, const UObject* Instigator)
{
	if (!Fact.IsValid())
	{
		return;
	}

	Count = FMath::Max(Count, 0);
	const int32 OldCount = GetFactCount(Fact);
	if (Count == OldCount)
	{
		return;
	}

	if (Count > 0)
	{
		Facts.Add(Fact, Count);
		FactTags.AddTag(Fact);
	}
	else
	{
		Facts.Remove(Fact);
		FactTags.RemoveTag(Fact);
	}

	FKzFactChange& Entry = History.AddDefaulted_GetRef();
	Entry.Fact = Fact;
	Entry.OldCount = OldCount;
	Entry.NewCount = Count;
	Entry.Instigator = DescribeInstigator(Instigator);
	Entry.Time = FPlatformTime::Seconds();
	if (History.Num() > MaxHistory)
	{
		History.RemoveAt(0);
	}

	UE_LOG(LogKzFacts, Log, TEXT("%s: %d -> %d (%s)"), *Fact.ToString(), OldCount, Count, *Entry.Instigator);

	if (IsProfileFact(Fact))
	{
		NotifyProfileChanged();
	}
	OnFactChanged.Broadcast(Fact, OldCount, Count);
}

void UKzFactSubsystem::Clear(EKzSaveScope Scope)
{
	for (auto It = Facts.CreateIterator(); It; ++It)
	{
		if (!IsTransientFact(It.Key()) && IsProfileFact(It.Key()) == (Scope == EKzSaveScope::Profile))
		{
			FactTags.RemoveTag(It.Key());
			It.RemoveCurrent();
		}
	}
}

void UKzFactSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FWorldDelegates::OnWorldCleanup.AddUObject(this, &UKzFactSubsystem::HandleWorldCleanup);
	FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &UKzFactSubsystem::HandleActorsInitialized);
}

void UKzFactSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldCleanup.RemoveAll(this);
	FWorldDelegates::OnWorldInitializedActors.RemoveAll(this);
	Super::Deinitialize();
}

void UKzFactSubsystem::HandleActorsInitialized(const FActorsInitializedParams& Params)
{
	const UWorld* World = Params.World;
	if (!World || !World->IsGameWorld() || World->GetGameInstance() != GetGameInstance() || World->IsNetMode(NM_Client))
	{
		return;
	}

	const AKzWorldSettings* WorldSettings = Cast<AKzWorldSettings>(World->GetWorldSettings());
	FKzFactSet MapFacts;
	MapFacts.Mode = EKzFactSetMode::Raise;
	MapFacts.Facts = WorldSettings ? WorldSettings->Facts : TMap<FGameplayTag, int32>();

#if WITH_EDITOR
	FKzFactSet OwnFacts;
	OwnFacts.Mode = EKzFactSetMode::Raise;
	OwnFacts.Facts = UKzEditorFacts::Get()->GetActive();
	for (const TPair<FGameplayTag, int32>& Pair : OwnFacts.Facts)
	{
		MapFacts.Facts.Remove(Pair.Key);
	}
	ApplyFactSet(OwnFacts, UKzEditorFacts::Get());
#endif

	ApplyFactSet(MapFacts, WorldSettings);
}

void UKzFactSubsystem::HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	if (!World || World != GetGameInstance()->GetWorld())
	{
		return;
	}

	int32 Cleared = 0;
	for (auto It = Facts.CreateIterator(); It; ++It)
	{
		if (IsTransientFact(It.Key()))
		{
			FactTags.RemoveTag(It.Key());
			It.RemoveCurrent();
			++Cleared;
		}
	}
	if (Cleared > 0)
	{
		UE_LOG(LogKzFacts, Log, TEXT("Transient facts cleared with the world: %d."), Cleared);
	}
}

bool UKzFactSubsystem::SaveState(EKzSaveScope Scope, FKzSerializedData& OutData)
{
	FKzFactsSaveData Data;
	for (const TPair<FGameplayTag, int32>& Pair : Facts)
	{
		if (!IsTransientFact(Pair.Key) && IsProfileFact(Pair.Key) == (Scope == EKzSaveScope::Profile))
		{
			Data.Facts.Add(Pair);
		}
	}
	OutData = UKzSerializationLibrary::SerializeStruct(Data);
	return true;
}

void UKzFactSubsystem::LoadState(EKzSaveScope Scope, FKzSerializedData& Data, int32 SaveVersion)
{
	FKzFactsSaveData Loaded;
	UKzSerializationLibrary::DeserializeStruct(Loaded, Data);

	Clear(Scope);
	for (const TPair<FGameplayTag, int32>& Pair : Loaded.Facts)
	{
		// A fact that moved to the other scope since it was saved stays where it was found; one that became transient is dropped.
		if (Pair.Key.IsValid() && Pair.Value > 0 && !IsTransientFact(Pair.Key))
		{
			Facts.Add(Pair.Key, Pair.Value);
			FactTags.AddTag(Pair.Key);
		}
	}

	UE_LOG(LogKzFacts, Log, TEXT("%s facts loaded: %d."), Scope == EKzSaveScope::Profile ? TEXT("Profile") : TEXT("Game"), Loaded.Facts.Num());
	OnFactsReloaded.Broadcast();
}

void UKzFactSubsystem::ResetState(EKzSaveScope Scope)
{
	Clear(Scope);
	OnFactsReloaded.Broadcast();
}