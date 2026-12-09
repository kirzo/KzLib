// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

class IBlueprintEditor;
class UBlueprint;

/** Metadata and Property Visibility of member and local variables, in the Blueprint editor. */
class FKzVariableMetaDataCustomization : public IDetailCustomization
{
public:
	static TSharedPtr<IDetailCustomization> MakeInstance(TSharedPtr<IBlueprintEditor> BlueprintEditor);

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailLayout) override;

private:
	TWeakObjectPtr<UBlueprint> Blueprint;
};

/** Metadata of functions, custom events and macros, and of the inputs of functions and custom events. */
class FKzFunctionMetaDataCustomization : public IDetailCustomization
{
public:
	static TSharedPtr<IDetailCustomization> MakeInstance(TSharedPtr<IBlueprintEditor> BlueprintEditor);

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailLayout) override;
};

/** Hooks the customizations into the Blueprint editor and the Metadata tab into the struct editor. */
namespace KzMetaData
{
	void Register();
	void Unregister();
}