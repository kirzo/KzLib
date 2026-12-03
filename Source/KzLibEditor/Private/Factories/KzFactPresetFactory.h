// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "KzFactPresetFactory.generated.h"

UCLASS()
class UKzFactPresetFactory : public UFactory
{
	GENERATED_BODY()

public:
	UKzFactPresetFactory();

	virtual UObject* FactoryCreateNew(UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
};