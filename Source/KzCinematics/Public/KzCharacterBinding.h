// Copyright 2026 kirzo

#pragma once

#include "Bindings/MovieSceneReplaceableBinding.h"
#include "GameplayTagContainer.h"
#include "KzCharacterBinding.generated.h"

/**
 * A character of the game acting in the sequence, with what it wears and carries, instead of a copy of it. The editor previews it with a
 * copy; in game it is the player's pawn, or the actor with a tag. While it acts nobody else controls it, but its abilities work, so the
 * sequence can press its inputs. A Transform track places it; without one it moves and falls by itself, and it stays where the sequence leaves it.
 */
UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced, meta = (DisplayName = "Kz Character"))
class KZCINEMATICS_API UKzCharacterBinding : public UMovieSceneReplaceableBindingBase
{
	GENERATED_BODY()

public:
	/** The actor that has this tag, as a gameplay tag or among its Actor Tags. Empty takes the player's pawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	FGameplayTag Tag;

	/** Combat can still hurt it while it acts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character")
	bool bTakesHits = false;

	/** The player's pawn, or the actor of the world with Tag. Never a copy that Sequencer shows of it. */
	AActor* FindActor(const UWorld* World) const;

	virtual UClass* GetBoundObjectClass() const override;

#if WITH_EDITOR
	virtual FText GetBindingTypePrettyName() const override;
	virtual FSlateIcon GetBindingTrackCustomIconOverlay() const override;
	virtual FText GetBindingTrackIconTooltip() const override;
#endif

protected:
	virtual FMovieSceneBindingResolveResult ResolveRuntimeBindingInternal(const FMovieSceneBindingResolveParams& ResolveParams, int32 BindingIndex, TSharedRef<const UE::MovieScene::FSharedPlaybackState> SharedPlaybackState) const override;
	virtual void InitReplaceableBinding(UObject* SourceObject, UMovieScene& OwnerMovieScene) override {}
	virtual TSubclassOf<UMovieSceneSpawnableBindingBase> GetInnerSpawnableClass() const override;
};