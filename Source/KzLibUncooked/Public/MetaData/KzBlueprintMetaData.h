// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/BlueprintExtension.h"
#include "KzBlueprintMetaData.generated.h"

class UBlueprint;
class UK2Node_EditablePinBase;

USTRUCT()
struct FKzMetaDataValues
{
	GENERATED_BODY()

	UPROPERTY()
	TMap<FName, FString> Values;
};

/**
 * Metadata a Blueprint keeps where the engine has no place for it: on the inputs of its functions and custom events.
 * Lives inside the Blueprint and puts the metadata back on the functions every time the Blueprint compiles or regenerates its skeleton.
 */
UCLASS()
class KZLIBUNCOOKED_API UKzBlueprintMetaData : public UBlueprintExtension
{
	GENERATED_BODY()

public:
	static UKzBlueprintMetaData* Find(const UBlueprint* Blueprint);
	static UKzBlueprintMetaData* FindOrAdd(UBlueprint* Blueprint);

	/** The name of the function a function entry or a custom event generates. */
	static FName GetFunctionName(const UK2Node_EditablePinBase* Node);

	const TMap<FName, FString>* FindParam(const FGuid& PinId) const;
	void SetParamValue(const FGuid& PinId, FName Key, const FString& Value);
	void RemoveParamValue(const FGuid& PinId, FName Key);

	virtual void PostInitProperties() override;
	virtual void PostEditUndo() override;

private:
	void ApplyParams(UBlueprint* Blueprint);

	/** By the PinId of the input on its function entry or custom event, which survives renaming the input. */
	UPROPERTY()
	TMap<FGuid, FKzMetaDataValues> Params;
};