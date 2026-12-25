// Copyright 2026 kirzo

#include "KzCinematicPlayer.h"
#include "KzActingSubsystem.h"
#include "KzCinematicView.h"
#include "Engine/World.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "TimerManager.h"

UKzCinematicPlayer* UKzCinematicPlayer::Create(const UObject* WorldContextObject, ULevelSequence* Sequence, const FKzCinematicTransition& Enter, const FKzCinematicTransition& Exit)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	UKzCinematicPlayer* Cinematic = NewObject<UKzCinematicPlayer>(World);
	Cinematic->Sequence = Sequence;
	Cinematic->Enter = Enter;
	Cinematic->Exit = Exit;
	return Cinematic;
}

UWorld* UKzCinematicPlayer::GetWorld() const
{
	return Cast<UWorld>(GetOuter());
}

void UKzCinematicPlayer::Play()
{
	if (IsRunning())
	{
		return;
	}

	Phase = EPhase::Entering;
	if (Enter.GetFadeTime() > 0.0f && Sequence)
	{
		FadeScreen(1.0f, Enter.GetFadeTime());
		After(Enter.GetFadeTime(), &UKzCinematicPlayer::StartSequence);
	}
	else
	{
		StartSequence();
	}
}

void UKzCinematicPlayer::StartSequence()
{
	// Held on its last frame until the way out takes it away
	FMovieSceneSequencePlaybackSettings Settings;
	Settings.bPauseAtEnd = true;

	ALevelSequenceActor* Actor = nullptr;
	SequencePlayer = Sequence ? ULevelSequencePlayer::CreateLevelSequencePlayer(GetWorld(), Sequence, Settings, Actor) : nullptr;
	SequenceActor = Actor;
	if (!SequencePlayer)
	{
		End(false);
		return;
	}

	Phase = EPhase::Playing;
	KzCinematicView::BlendFromHere(this, Enter.GetBlendTime());
	SequencePlayer->OnFinished.AddDynamic(this, &UKzCinematicPlayer::HandleSequenceFinished);
	SequencePlayer->Play();

	if (FadeBackTime > 0.0f)
	{
		FadeScreen(0.0f, FadeBackTime);
	}
	if (Exit.GetFadeTime() > 0.0f)
	{
		const float Length = static_cast<float>(SequencePlayer->GetDuration().AsSeconds() / FMath::Max(SequencePlayer->GetPlayRate(), UE_KINDA_SMALL_NUMBER));
		After(FMath::Max(Length - Exit.GetFadeTime(), 0.01f), &UKzCinematicPlayer::FadeOut);
	}
}

void UKzCinematicPlayer::FadeOut()
{
	// Black by its last frame, also when it is shorter than its fade
	const float Left = static_cast<float>((SequencePlayer->GetEndTime().AsSeconds() - SequencePlayer->GetCurrentTime().AsSeconds()) / FMath::Max(SequencePlayer->GetPlayRate(), UE_KINDA_SMALL_NUMBER));
	KzCinematicView::Fade(this, 1.0f, FMath::Clamp(Left, 0.0f, Exit.GetFadeTime()));
	FadeBackTime = Exit.GetFadeTime();
}

void UKzCinematicPlayer::HandleSequenceFinished()
{
	// It finishes inside its own update: the way out waits for it to be over
	if (Phase == EPhase::Playing)
	{
		Phase = EPhase::Leaving;
		After(0.0f, &UKzCinematicPlayer::Leave);
	}
}

void UKzCinematicPlayer::Leave()
{
	const float BlendTime = Exit.GetBlendTime();
	if (BlendTime > 0.0f)
	{
		KzCinematicView::BlendFromHere(this, BlendTime);
		UKzActingSubsystem::KeepActing(SequencePlayer, BlendTime);
		StopSequence();
		GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &UKzCinematicPlayer::End, true), BlendTime, false);
	}
	else
	{
		StopSequence();
		End(true);
	}
}

void UKzCinematicPlayer::Stop()
{
	if (!IsRunning())
	{
		return;
	}

	if (SequencePlayer && FadeBackTime <= 0.0f)
	{
		KzCinematicView::BlendFromHere(this, Exit.GetBlendTime());
	}
	End(false);
}

void UKzCinematicPlayer::End(bool bCompleted)
{
	StopSequence();
	GetWorld()->GetTimerManager().ClearTimer(Timer);
	Phase = EPhase::Idle;
	if (FadeBackTime > 0.0f)
	{
		FadeScreen(0.0f, FadeBackTime);
	}
	OnEnded.Broadcast(this, bCompleted);
}

void UKzCinematicPlayer::StopSequence()
{
	if (SequencePlayer)
	{
		SequencePlayer->OnFinished.RemoveAll(this);
		SequencePlayer->Stop();
	}
	if (SequenceActor)
	{
		// Stop waits out an update in progress, Destroy would tear the sequence down inside it: the actor goes next tick
		SequenceActor->GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(SequenceActor.Get(), [Actor = SequenceActor.Get()]() { Actor->Destroy(); }));
	}
	SequencePlayer = nullptr;
	SequenceActor = nullptr;
}

void UKzCinematicPlayer::FadeScreen(float To, float Seconds)
{
	KzCinematicView::Fade(this, To, Seconds);
	FadeBackTime = To > 0.0f ? Seconds : 0.0f;
}

void UKzCinematicPlayer::After(float Seconds, void (UKzCinematicPlayer::*Function)())
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(Timer);
	if (Seconds > 0.0f)
	{
		Timers.SetTimer(Timer, this, Function, Seconds, false);
	}
	else
	{
		Timer = Timers.SetTimerForNextTick(this, Function);
	}
}