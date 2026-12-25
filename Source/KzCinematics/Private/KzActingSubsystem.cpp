// Copyright 2026 kirzo

#include "KzActingSubsystem.h"
#include "KzCinematicActor.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EntitySystem/BuiltInComponentTypes.h"
#include "EntitySystem/MovieSceneEntitySystemLinker.h"
#include "EntitySystem/MovieSceneEntitySystemTask.h"
#include "EntitySystem/MovieSceneSharedPlaybackState.h"
#include "GameFramework/Actor.h"
#include "IMovieScenePlayer.h"
#include "LevelSequencePlayer.h"
#include "MovieSceneTracksComponentTypes.h"

using namespace UE::MovieScene;

namespace
{
	/** Whether a Transform track of a sequence is moving Component now. */
	bool IsPlacedBySequence(const FSharedPlaybackState& Playback, const USceneComponent* Component)
	{
		UMovieSceneEntitySystemLinker* Linker = Playback.GetLinker();
		if (!Linker || !Component)
		{
			return false;
		}

		bool bFound = false;
		FEntityTaskBuilder()
			.Read(FBuiltInComponentTypes::Get()->BoundObject)
			.FilterAll({ FMovieSceneTracksComponentTypes::Get()->ComponentTransform.PropertyTag })
			.FilterNone({ FBuiltInComponentTypes::Get()->Tags.Finished })
			.Iterate_PerEntity(&Linker->EntityManager, [&bFound, Component](UObject* Object) { bFound |= Object == Component; });
		return bFound;
	}
}

bool UKzActingSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UKzActingSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UKzActingSubsystem, STATGROUP_Tickables);
}

void UKzActingSubsystem::Take(AActor& Actor, const TSharedRef<const FSharedPlaybackState>& Playback, bool bTakesHits)
{
	UKzActingSubsystem* Subsystem = UWorld::GetSubsystem<UKzActingSubsystem>(Actor.GetWorld());
	IMovieScenePlayer* Player = FPlayerIndexPlaybackCapability::GetPlayer(Playback);
	UObject* PlayerObject = Player ? Player->AsUObject() : nullptr;
	if (!Subsystem || !PlayerObject || !Actor.Implements<UKzCinematicActor>())
	{
		return;
	}

	// A binding is resolved again each time the sequence's objects may have changed
	FActing* Entry = Subsystem->Acting.FindByPredicate([&Actor, PlayerObject](const FActing& Each) { return Each.Actor == &Actor && Each.Player == PlayerObject; });
	if (!Entry)
	{
		Entry = &Subsystem->Acting.AddDefaulted_GetRef();
		Entry->Actor = &Actor;
		Entry->Player = PlayerObject;
	}
	Entry->Playback = Playback;
	Entry->bTakesHits = bTakesHits;
}

void UKzActingSubsystem::KeepActing(const ULevelSequencePlayer* Player, float Seconds)
{
	if (UKzActingSubsystem* Subsystem = Player ? UWorld::GetSubsystem<UKzActingSubsystem>(Player->GetWorld()) : nullptr)
	{
		for (FActing& Each : Subsystem->Acting)
		{
			Each.KeepTime = Each.Player == Player ? Seconds : Each.KeepTime;
		}
	}
}

void UKzActingSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// One that started stays until it is told that it is over, also when the sequence is destroyed before that
	Acting.RemoveAll([](const FActing& Each) { return !Each.Actor.IsValid() || (!Each.bStarted && !Each.Player.IsValid()); });

	auto IsPlaying = [](const FActing& Each)
	{
		const UMovieSceneSequencePlayer* Player = Cast<UMovieSceneSequencePlayer>(Each.Player.Get());
		return Player && (Player->IsPlaying() || Player->IsPaused());
	};

	// What an actor does when told may take another or destroy one: entries are only added meanwhile, and read again by index
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Acting.Num(); ++Index)
	{
		if (!Acting[Index].bStarted && IsPlaying(Acting[Index]))
		{
			Acting[Index].bStarted = true;
			Acting[Index].KeepTime = 0.0f;
			Acting[Index].EndTime = -1.0;
			if (IKzCinematicActor* Performer = Cast<IKzCinematicActor>(Acting[Index].Actor.Get()))
			{
				Performer->BeginActing(Acting[Index].bTakesHits);
			}
		}
	}

	for (int32 Index = 0; Index < Acting.Num(); ++Index)
	{
		AActor* Actor = Acting[Index].Actor.Get();
		IKzCinematicActor* Performer = Cast<IKzCinematicActor>(Actor);
		if (!Performer || !Acting[Index].bStarted)
		{
			continue;
		}

		const TSharedPtr<const FSharedPlaybackState> Playback = Acting[Index].Playback.Pin();
		const bool bPlaced = Playback && IsPlacedBySequence(*Playback, Actor->GetRootComponent());
		if (bPlaced)
		{
			// Where the sequence leaves it is where it stays: without this, the end of the track would send it back to where it was
			ConstCastSharedPtr<FSharedPlaybackState>(Playback)->GetPreAnimatedState().DiscardAndRemoveEntityTokensForObject(*Actor->GetRootComponent());
		}
		if (Acting[Index].bPlaced != bPlaced)
		{
			Acting[Index].bPlaced = bPlaced;
			Performer->SetPlacedBySequence(bPlaced);
		}

		FActing& Each = Acting[Index];
		if (IsPlaying(Each))
		{
			continue;
		}
		Each.EndTime = Each.EndTime < 0.0 ? Now + Each.KeepTime : Each.EndTime;
		if (Now >= Each.EndTime)
		{
			// In two sequences at once, or one right after another, it acts until the last
			Each.bStarted = false;
			if (!Acting.ContainsByPredicate([Actor](const FActing& Other) { return Other.bStarted && Other.Actor == Actor; }))
			{
				Performer->EndActing();
			}
		}
	}
}