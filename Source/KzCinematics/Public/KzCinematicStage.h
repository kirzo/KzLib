// Copyright 2026 kirzo

#pragma once

#include "IMovieScenePlaybackClient.h"
#include "KzCinematicStage.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UKzCinematicStage : public UMovieScenePlaybackClient
{
	GENERATED_BODY()
};

/**
 * An actor of the level that plays sequences where it stands, such as a grave to pray at. While one of them is open, Sequencer lists it in
 * its world menu and shows the player's Kz Character where this says instead of at the origin of the world. CanPreview says which it plays.
 */
class KZCINEMATICS_API IKzCinematicStage : public IMovieScenePlaybackClient
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	/** Where the player's character stands and what it faces when the sequence starts, on the floor or somewhat above it. */
	virtual FTransform GetPreviewSpot() const = 0;
#endif

	virtual bool RetrieveBindingOverrides(const FGuid& InBindingId, FMovieSceneSequenceID InSequenceID, TArray<UObject*, TInlineAllocator<1>>& OutObjects) const override { return true; }
	virtual UObject* GetInstanceData() const override { return nullptr; }
};