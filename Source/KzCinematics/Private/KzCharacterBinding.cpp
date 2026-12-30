// Copyright 2026 kirzo

#include "KzCharacterBinding.h"
#include "KzActingSubsystem.h"
#include "Bindings/MovieSceneSpawnableActorBinding.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EntitySystem/MovieSceneSharedPlaybackState.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagAssetInterface.h"
#include "IMovieScenePlayer.h"

#define LOCTEXT_NAMESPACE "KzCharacterBinding"

TSubclassOf<UMovieSceneSpawnableBindingBase> UKzCharacterBinding::GetInnerSpawnableClass() const
{
	return UMovieSceneSpawnableActorBinding::StaticClass();
}

UClass* UKzCharacterBinding::GetBoundObjectClass() const
{
#if WITH_EDITORONLY_DATA
	if (PreviewSpawnable)
	{
		return PreviewSpawnable->GetBoundObjectClass();
	}
#endif
	return Super::GetBoundObjectClass();
}

FMovieSceneBindingResolveResult UKzCharacterBinding::ResolveRuntimeBindingInternal(const FMovieSceneBindingResolveParams& ResolveParams, int32 BindingIndex, TSharedRef<const UE::MovieScene::FSharedPlaybackState> SharedPlaybackState) const
{
	FMovieSceneBindingResolveResult Result;

	// A sequence open in Sequencer binds to the running game too, and would take the character away from it
	IMovieScenePlayer* Player = UE::MovieScene::FPlayerIndexPlaybackCapability::GetPlayer(SharedPlaybackState);
	if (!Player || !Player->AsUObject())
	{
		return Result;
	}

	const UObject* PlaybackContext = SharedPlaybackState->GetPlaybackContext();
	if (AActor* Actor = FindActor(PlaybackContext ? PlaybackContext->GetWorld() : nullptr))
	{
		Result.Objects.Add(Actor);
		UKzActingSubsystem::Take(*Actor, SharedPlaybackState, bTakesHits);
	}
	return Result;
}

AActor* UKzCharacterBinding::FindActor(const UWorld* World) const
{
	if (!World)
	{
		return nullptr;
	}
	if (!Tag.IsValid())
	{
		const APlayerController* Player = World->GetFirstPlayerController();
		return Player ? Player->GetPawn() : nullptr;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (!World->IsGameWorld() && It->ActorHasTag(TEXT("SequencerActor")))
		{
			continue;
		}

		const IGameplayTagAssetInterface* Tagged = Cast<IGameplayTagAssetInterface>(*It);
		if (It->ActorHasTag(Tag.GetTagName()) || (Tagged && Tagged->HasMatchingGameplayTag(Tag)))
		{
			return *It;
		}
	}
	return nullptr;
}

#if WITH_EDITOR
FText UKzCharacterBinding::GetBindingTypePrettyName() const
{
	return LOCTEXT("PrettyName", "Kz Character");
}

FSlateIcon UKzCharacterBinding::GetBindingTrackCustomIconOverlay() const
{
	return FSlateIcon("KzLibEditorStyle", "KzCharacterBinding.Overlay");
}

FText UKzCharacterBinding::GetBindingTrackIconTooltip() const
{
	return LOCTEXT("Tooltip", "In game this is the player's own character, or the actor with its tag. Here it is a copy to preview it.");
}
#endif

#undef LOCTEXT_NAMESPACE