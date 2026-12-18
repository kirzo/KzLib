// Copyright 2026 kirzo

#include "Actors/KzWorldSettings.h"
#include "Facts/KzFactSubsystem.h"

#include "Engine/World.h"

void AKzWorldSettings::NotifyBeginPlay()
{
	UWorld* World = GetWorld();
	UKzFactSubsystem* FactSubsystem = UKzFactSubsystem::Get(this);
	if (World && !World->GetBegunPlay() && HasAuthority() && FactSubsystem && !Facts.IsEmpty())
	{
		FKzFactSet Set;
		Set.Mode = EKzFactSetMode::Raise;
		Set.Facts = Facts;
		FactSubsystem->ApplyFactSet(Set, this);
	}

	Super::NotifyBeginPlay();
}