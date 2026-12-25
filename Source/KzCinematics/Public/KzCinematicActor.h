// Copyright 2026 kirzo

#pragma once

#include "UObject/Interface.h"
#include "KzCinematicActor.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UKzCinematicActor : public UInterface
{
	GENERATED_BODY()
};

/** Something of the game that a sequence can take as one of its own, through a Kz Character binding, and gives back when it ends. */
class KZCINEMATICS_API IKzCinematicActor
{
	GENERATED_BODY()

public:
	/**
	 * A sequence takes it: whoever controlled it stops doing so. bTakesHits is whether combat can still hurt it.
	 * Also called while it already acts, when another sequence takes it before the first lets it go; EndActing comes once, after the last.
	 */
	virtual void BeginActing(bool bTakesHits) = 0;

	/** Whether the sequence places it, with a Transform track, or it moves by itself, as between two of them. */
	virtual void SetPlacedBySequence(bool bPlaced) = 0;

	/** Back to whoever controlled it, where the sequence left it. */
	virtual void EndActing() = 0;
};