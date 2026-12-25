// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KzActingSubsystem.generated.h"

class ULevelSequencePlayer;

namespace UE::MovieScene
{
	struct FSharedPlaybackState;
}

/**
 * The actors of the game that sequences have taken. It tells each one when it starts acting, whether the sequence places it, and when it
 * stops, and leaves it where the sequence put it.
 */
UCLASS()
class KZCINEMATICS_API UKzActingSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Actor acts for as long as the sequence of Playback plays or holds a frame. Safe while the sequence updates: it starts later in the frame. */
	static void Take(AActor& Actor, const TSharedRef<const UE::MovieScene::FSharedPlaybackState>& Playback, bool bTakesHits);

	/** The actors Player has go on acting for Seconds more once it stops, such as while the camera travels back. */
	static void KeepActing(const ULevelSequencePlayer* Player, float Seconds);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return !Acting.IsEmpty(); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FActing
	{
		TWeakObjectPtr<AActor> Actor;

		/** The sequence player. */
		TWeakObjectPtr<UObject> Player;
		TWeakPtr<const UE::MovieScene::FSharedPlaybackState> Playback;
		bool bTakesHits = false;

		/** Acting now. The entry stays afterwards, for a player that plays again. */
		bool bStarted = false;
		bool bPlaced = false;

		/** Seconds it goes on once the player stops, and when that is over, from then on. */
		float KeepTime = 0.0f;
		double EndTime = -1.0;
	};

	TArray<FActing> Acting;
};