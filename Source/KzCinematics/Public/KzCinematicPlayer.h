// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "KzCinematicTransition.h"
#include "KzCinematicPlayer.generated.h"

class ALevelSequenceActor;
class ULevelSequence;
class ULevelSequencePlayer;
class UKzCinematicPlayer;

DECLARE_MULTICAST_DELEGATE_TwoParams(FKzOnCinematicEnded, UKzCinematicPlayer* /*Cinematic*/, bool /*bCompleted*/);

/**
 * Plays a level sequence once, with a way in and a way out. The way out ends on whatever camera gameplay shows by then, and the
 * characters it took stay under it until then. Keep a reference to it while it plays.
 */
UCLASS()
class KZCINEMATICS_API UKzCinematicPlayer : public UObject
{
	GENERATED_BODY()

public:
	/** One to bind to before Play. Null without a world. */
	static UKzCinematicPlayer* Create(const UObject* WorldContextObject, ULevelSequence* Sequence, const FKzCinematicTransition& Enter, const FKzCinematicTransition& Exit);

	void Play();

	/** Cuts it. A Blend out still travels back, but gameplay goes on at once; a Fade out becomes a cut. */
	void Stop();

	bool IsRunning() const { return Phase != EPhase::Idle; }

	/** It is over, way out included: with a Fade out, once it is black. bCompleted is false when it was cut or there was nothing to play. */
	FKzOnCinematicEnded OnEnded;

	virtual UWorld* GetWorld() const override;

private:
	enum class EPhase : uint8
	{
		Idle,
		/** To black, before the sequence. */
		Entering,
		Playing,
		/** Back to the gameplay camera, after the sequence. */
		Leaving
	};

	void StartSequence();
	void StopSequence();
	void Leave();
	void End(bool bCompleted);
	void FadeScreen(float To, float Seconds);

	/** Calls Function after Seconds, in place of the call it was waiting for. */
	void After(float Seconds, void (UKzCinematicPlayer::*Function)());

	/** Black by the time the sequence ends. */
	void FadeOut();

	UFUNCTION()
	void HandleSequenceFinished();

	UPROPERTY()
	TObjectPtr<ULevelSequence> Sequence;

	UPROPERTY()
	TObjectPtr<ULevelSequencePlayer> SequencePlayer;

	UPROPERTY()
	TObjectPtr<ALevelSequenceActor> SequenceActor;

	FKzCinematicTransition Enter;
	FKzCinematicTransition Exit;
	EPhase Phase = EPhase::Idle;
	FTimerHandle Timer;

	/** The picture is black or on its way, and comes back over these seconds; 0 when it isn't. */
	float FadeBackTime = 0.0f;
};