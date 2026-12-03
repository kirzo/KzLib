// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Serialization/KzSerializationLibrary.h"
#include "KzSaveParticipant.generated.h"

/** Which save something goes in. */
UENUM(BlueprintType)
enum class EKzSaveScope : uint8
{
	/** The game being played: each slot has its own, and a new game resets it. */
	Game,

	/** Every game of the player, such as an intro seen once or what is unlocked: a new game doesn't touch it. */
	Profile
};

UINTERFACE(MinimalAPI, BlueprintType)
class UKzSaveParticipant : public UInterface
{
	GENERATED_BODY()
};

/**
 * Global state that goes in the saved game, such as a game instance subsystem. Its SaveGame properties are saved, loaded and reset
 * with nothing else to do; in C++ it can write data of its own instead. The save system finds the game instance and its subsystems
 * by itself, and any other object registers with a key.
 */
class KZLIB_API IKzSaveParticipant
{
	GENERATED_BODY()

public:
	/** Which save it goes in. */
	UFUNCTION(BlueprintNativeEvent, Category = "Save")
	EKzSaveScope GetSaveScope() const;

	/** Right before it is saved: copy into its SaveGame properties what lives elsewhere. */
	UFUNCTION(BlueprintNativeEvent, Category = "Save")
	void BeforeSave();

	/** Its SaveGame properties were loaded. Save Version is the one the game was saved with, to bring older data up to date. */
	UFUNCTION(BlueprintNativeEvent, Category = "Save")
	void AfterLoad(int32 SaveVersion);

	/** A new game starts, or the save has nothing of it: back to how it starts. By default its SaveGame properties go back to their defaults. */
	UFUNCTION(BlueprintNativeEvent, Category = "Save", meta = (DisplayName = "Reset"))
	void ResetSaveState();

	virtual EKzSaveScope GetSaveScope_Implementation() const { return EKzSaveScope::Game; }
	virtual void BeforeSave_Implementation() {}
	virtual void AfterLoad_Implementation(int32 SaveVersion) {}
	virtual void ResetSaveState_Implementation();

	/** Writes its state of Scope; false when it has none there. By default its SaveGame properties, in its own scope. */
	virtual bool SaveState(EKzSaveScope Scope, FKzSerializedData& OutData);

	/** Reads back what Save State wrote in Scope. */
	virtual void LoadState(EKzSaveScope Scope, FKzSerializedData& Data, int32 SaveVersion);

	/** Back to how it starts in Scope. */
	virtual void ResetState(EKzSaveScope Scope);

	/** Save State, Load State and Reset State of any participant, written in C++ or in Blueprint. */
	static bool SaveObject(UObject* Participant, EKzSaveScope Scope, FKzSerializedData& OutData);
	static void LoadObject(UObject* Participant, EKzSaveScope Scope, FKzSerializedData& Data, int32 SaveVersion);
	static void ResetObject(UObject* Participant, EKzSaveScope Scope);

	/** Something of Profile scope changed: the save system writes the profile, once a frame at most. */
	static void NotifyProfileChanged();
	static FSimpleMulticastDelegate& OnProfileChanged();
};