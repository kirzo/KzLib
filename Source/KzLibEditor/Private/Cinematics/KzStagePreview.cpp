// Copyright 2026 kirzo

#include "Cinematics/KzStagePreview.h"

#include "Containers/Ticker.h"
#include "Core/KzMovementTypes.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Evaluation/MovieSceneEvaluationTemplateInstance.h"
#include "Evaluation/MovieSceneSequenceHierarchy.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "ISequencer.h"
#include "ISequencerModule.h"
#include "KzCharacterBinding.h"
#include "KzCinematicStage.h"
#include "Modules/ModuleManager.h"
#include "MovieScene.h"
#include "MovieSceneBindingReferences.h"
#include "MovieScenePossessable.h"
#include "MovieSceneSequence.h"
#include "MovieSceneSpawnRegister.h"
#include "Tracks/MovieScene3DTransformTrack.h"

/** A copy that Sequencer shows of a character. */
struct FKzCharacterPreview
{
	/** The binding's: none for the player's character. */
	FGameplayTag Tag;

	/** What says where it goes: the stage that plays the sequence or, with Tag, the character of the level. */
	TWeakObjectPtr<AActor> Source;
	double NextSearch = 0.0;

	/** Where it was put. It moves again only when that changes, so it can be dragged elsewhere. */
	TOptional<FTransform> Spot;
};

/** A sequence open in Sequencer. */
struct FKzStagedSequence
{
	TWeakPtr<ISequencer> Sequencer;
	TMap<TWeakObjectPtr<AActor>, FKzCharacterPreview> Copies;

	/** Characters of the level hidden while their copy stands in for them. */
	TArray<TWeakObjectPtr<AActor>> Hidden;
};

class FKzStagePreview
{
public:
	FKzStagePreview()
	{
		CreatedHandle = FModuleManager::LoadModuleChecked<ISequencerModule>(TEXT("Sequencer")).RegisterOnSequencerCreated(FOnSequencerCreated::FDelegate::CreateRaw(this, &FKzStagePreview::HandleCreated));
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(TEXT("KzStagePreview"), 0.0f, [this](float)
			{
				for (FKzStagedSequence& Staged : Sequences)
				{
					Update(Staged);
				}
				return true;
			});
	}

	~FKzStagePreview()
	{
		FTSTicker::RemoveTicker(TickHandle);
		if (ISequencerModule* SequencerModule = FModuleManager::GetModulePtr<ISequencerModule>(TEXT("Sequencer")))
		{
			SequencerModule->UnregisterOnSequencerCreated(CreatedHandle);
		}
		for (FKzStagedSequence& Staged : Sequences)
		{
			if (const TSharedPtr<ISequencer> Sequencer = Staged.Sequencer.Pin())
			{
				Sequencer->OnCloseEvent().RemoveAll(this);
			}
			ShowHidden(Staged);
		}
	}

private:
	/** Seconds between looks through the level for a source that isn't there. */
	static constexpr double SearchInterval = 1.0;

	TArray<FKzStagedSequence> Sequences;
	FDelegateHandle CreatedHandle;
	FTSTicker::FDelegateHandle TickHandle;

	void HandleCreated(TSharedRef<ISequencer> Sequencer)
	{
		Sequences.AddDefaulted_GetRef().Sequencer = Sequencer;
		Sequencer->OnCloseEvent().AddRaw(this, &FKzStagePreview::HandleClosed);
	}

	void HandleClosed(TSharedRef<ISequencer> Sequencer)
	{
		const int32 Index = Sequences.IndexOfByPredicate([&Sequencer](const FKzStagedSequence& Staged) { return Staged.Sequencer.HasSameObject(&Sequencer.Get()); });
		if (Index != INDEX_NONE)
		{
			ShowHidden(Sequences[Index]);
			Sequences.RemoveAtSwap(Index);
		}
	}

	static void ShowHidden(const FKzStagedSequence& Staged)
	{
		for (const TWeakObjectPtr<AActor>& Original : Staged.Hidden)
		{
			if (Original.IsValid())
			{
				Original->SetIsTemporarilyHiddenInEditor(false);
			}
		}
	}

	static void Update(FKzStagedSequence& Staged)
	{
		const TSharedPtr<ISequencer> Sequencer = Staged.Sequencer.Pin();
		const UMovieSceneSequence* Root = Sequencer ? Sequencer->GetRootMovieSceneSequence() : nullptr;
		const UObject* Context = Sequencer ? Sequencer->GetPlaybackContext() : nullptr;
		const UWorld* World = Context ? Context->GetWorld() : nullptr;
		if (!Root || !World || World->WorldType != EWorldType::Editor)
		{
			return;
		}

		UpdateCopies(Staged, *Sequencer, *Root, *World, *Root, MovieSceneSequenceID::Root);
		if (const FMovieSceneSequenceHierarchy* Hierarchy = Sequencer->GetEvaluationTemplate().GetHierarchy())
		{
			for (const TPair<FMovieSceneSequenceID, FMovieSceneSubSequenceData>& Shot : Hierarchy->AllSubSequenceData())
			{
				if (const UMovieSceneSequence* Sequence = Shot.Value.GetSequence())
				{
					UpdateCopies(Staged, *Sequencer, *Root, *World, *Sequence, Shot.Key);
				}
			}
		}
	}

	/** Those of a sequence, Root or one of its shots. */
	static void UpdateCopies(FKzStagedSequence& Staged, ISequencer& Sequencer, const UMovieSceneSequence& Root, const UWorld& World, const UMovieSceneSequence& Sequence, FMovieSceneSequenceID SequenceID)
	{
		UMovieScene* MovieScene = Sequence.GetMovieScene();
		const FMovieSceneBindingReferences* References = Sequence.GetBindingReferences();
		if (!MovieScene || !References)
		{
			return;
		}

		for (int32 Index = 0; Index < MovieScene->GetPossessableCount(); ++Index)
		{
			const FGuid Id = MovieScene->GetPossessable(Index).GetGuid();
			const TArrayView<const FMovieSceneBindingReference> Bindings = References->GetReferences(Id);
			for (int32 BindingIndex = 0; BindingIndex < Bindings.Num(); ++BindingIndex)
			{
				const UKzCharacterBinding* Character = Cast<UKzCharacterBinding>(Bindings[BindingIndex].CustomBinding.Get());
				AActor* Copy = Character ? Cast<AActor>(Sequencer.GetSpawnRegister().FindSpawnedObject(Id, SequenceID, BindingIndex).Get()) : nullptr;
				if (!Copy)
				{
					continue;
				}

				FKzCharacterPreview& Preview = FindPreview(Staged, *Copy, Character->Tag);
				const bool bPlacedBySequence = MovieScene->FindTrack<UMovieScene3DTransformTrack>(Id) != nullptr;
				if (Character->Tag.IsValid())
				{
					const AActor* Original = FindOriginal(Staged, Preview, *Character, World);
					if (Original && !bPlacedBySequence)
					{
						Place(Preview, *Copy, Original->GetActorTransform(), EKzTargetVerticalAlignment::UseTargetZ);
					}
				}
				else if (!bPlacedBySequence)
				{
					if (const IKzCinematicStage* Stage = FindStage(Preview, Sequencer, Root, World))
					{
						Place(Preview, *Copy, Stage->GetPreviewSpot(), EKzTargetVerticalAlignment::AlignFeetToFloor);
					}
				}
			}
		}
	}

	static FKzCharacterPreview& FindPreview(FKzStagedSequence& Staged, AActor& Copy, const FGameplayTag& Tag)
	{
		const TWeakObjectPtr<AActor> Key(&Copy);
		FKzCharacterPreview* Preview = Staged.Copies.Find(Key);
		if (!Preview)
		{
			// Sequencer destroys them and makes new ones as it goes
			for (auto It = Staged.Copies.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid())
				{
					It.RemoveCurrent();
				}
			}
			Preview = &Staged.Copies.Add(Key);
		}
		if (Preview->Tag != Tag)
		{
			*Preview = FKzCharacterPreview();
			Preview->Tag = Tag;
		}
		return *Preview;
	}

	static bool IsTimeToSearch(FKzCharacterPreview& Preview)
	{
		const double Now = FPlatformTime::Seconds();
		if (Now < Preview.NextSearch)
		{
			return false;
		}
		Preview.NextSearch = Now + SearchInterval;
		return true;
	}

	/** The character of the level it is a copy of, hidden from then on. */
	static const AActor* FindOriginal(FKzStagedSequence& Staged, FKzCharacterPreview& Preview, const UKzCharacterBinding& Character, const UWorld& World)
	{
		if (!Preview.Source.IsValid() && IsTimeToSearch(Preview))
		{
			AActor* Original = Character.FindActor(&World);
			if (Original && !Original->IsTemporarilyHiddenInEditor())
			{
				Original->SetIsTemporarilyHiddenInEditor(true);
				Staged.Hidden.Add(Original);
			}
			Preview.Source = Original;
		}
		return Preview.Source.Get();
	}

	/** The actor Sequencer is bound to, which is the one selected as it opened or picked in its world menu, or else any that plays it. */
	static const IKzCinematicStage* FindStage(FKzCharacterPreview& Preview, const ISequencer& Sequencer, const UMovieSceneSequence& Root, const UWorld& World)
	{
		const auto AsStage = [&Root](const UObject* Object) -> const IKzCinematicStage*
			{
				const IKzCinematicStage* Stage = Cast<IKzCinematicStage>(Object);
				return Stage && Stage->CanPreview(Root) ? Stage : nullptr;
			};

		if (const IKzCinematicStage* Bound = AsStage(Sequencer.GetPlaybackContext()))
		{
			return Bound;
		}
		if (const IKzCinematicStage* Found = AsStage(Preview.Source.Get()))
		{
			return Found;
		}

		Preview.Source = nullptr;
		if (IsTimeToSearch(Preview))
		{
			for (TActorIterator<AActor> It(&World); It; ++It)
			{
				if (const IKzCinematicStage* Stage = AsStage(*It))
				{
					Preview.Source = *It;
					return Stage;
				}
			}
		}
		return nullptr;
	}

	static void Place(FKzCharacterPreview& Preview, AActor& Copy, const FTransform& Spot, EKzTargetVerticalAlignment Alignment)
	{
		if (Preview.Spot.IsSet() && Preview.Spot->Equals(Spot))
		{
			return;
		}
		Preview.Spot = Spot;
		Copy.SetActorLocationAndRotation(Kz::ResolveVerticalAlignedLocation(&Copy, Spot.GetLocation(), Alignment), FRotator(0.0, Spot.Rotator().Yaw, 0.0));
		GEditor->RedrawLevelEditingViewports();
	}
};

static TUniquePtr<FKzStagePreview> GKzStagePreview;

void KzStagePreview::Register()
{
	GKzStagePreview = MakeUnique<FKzStagePreview>();
}

void KzStagePreview::Unregister()
{
	GKzStagePreview.Reset();
}