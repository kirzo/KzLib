// Copyright 2026 kirzo

#include "Factories/KzFactPresetFactory.h"
#include "Facts/KzFactTypes.h"

UKzFactPresetFactory::UKzFactPresetFactory()
{
	bCreateNew = true;
	bEditAfterNew = true;
	SupportedClass = UKzFactPreset::StaticClass();
}

UObject* UKzFactPresetFactory::FactoryCreateNew(UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return NewObject<UKzFactPreset>(InParent, Class, Name, Flags | RF_Transactional);
}