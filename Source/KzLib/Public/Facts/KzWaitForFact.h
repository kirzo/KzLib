// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "KzWaitForFact.generated.h"

class UKzFactSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKzWaitForFactPin);

/** Waits until a fact's count reaches At Least; at once if it already has. */
UCLASS()
class KZLIB_API UKzWaitForFact : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Facts", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject"))
	static UKzWaitForFact* WaitForFact(const UObject* WorldContextObject, FGameplayTag Fact, int32 AtLeast = 1);

	UPROPERTY(BlueprintAssignable)
	FKzWaitForFactPin Reached;

	virtual void Activate() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UKzFactSubsystem> Subsystem;

	FGameplayTag WaitedFact;
	int32 MinCount = 1;

	UFUNCTION()
	void HandleFactChanged(FGameplayTag ChangedFact, int32 OldCount, int32 NewCount);

	UFUNCTION()
	void Check();
};