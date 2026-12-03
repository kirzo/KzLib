// Copyright 2026 kirzo

#include "Facts/KzWaitForFact.h"
#include "Facts/KzFactSubsystem.h"

UKzWaitForFact* UKzWaitForFact::WaitForFact(const UObject* WorldContextObject, FGameplayTag Fact, int32 AtLeast)
{
	UKzWaitForFact* Action = NewObject<UKzWaitForFact>();
	Action->Subsystem = UKzFactSubsystem::Get(WorldContextObject);
	Action->WaitedFact = Fact;
	Action->MinCount = FMath::Max(AtLeast, 1);
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UKzWaitForFact::Activate()
{
	if (!Subsystem)
	{
		SetReadyToDestroy();
		return;
	}

	Subsystem->OnFactChanged.AddDynamic(this, &ThisClass::HandleFactChanged);
	Subsystem->OnFactsReloaded.AddDynamic(this, &ThisClass::Check);
	Check();
}

void UKzWaitForFact::HandleFactChanged(FGameplayTag ChangedFact, int32 OldCount, int32 NewCount)
{
	if (ChangedFact == WaitedFact)
	{
		Check();
	}
}

void UKzWaitForFact::Check()
{
	if (Subsystem && Subsystem->GetFactCount(WaitedFact) >= MinCount)
	{
		Subsystem->OnFactChanged.RemoveDynamic(this, &ThisClass::HandleFactChanged);
		Subsystem->OnFactsReloaded.RemoveDynamic(this, &ThisClass::Check);
		Subsystem = nullptr;
		Reached.Broadcast();
		SetReadyToDestroy();
	}
}