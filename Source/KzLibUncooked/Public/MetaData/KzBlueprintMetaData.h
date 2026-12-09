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

/** What a Blueprint changes in how a variable it inherits from a parent Blueprint shows in details panels, for itself and its children. */
USTRUCT()
struct FKzVariableOverride
{
	GENERATED_BODY()

	/** EditConst, DisableEditOnInstance and DisableEditOnTemplate, added to the declaration's. Only while bVisibility. */
	UPROPERTY()
	uint64 VisibilityFlags = 0;

	UPROPERTY()
	bool bVisibility = false;

	UPROPERTY()
	TMap<FName, FString> MetaData;

	bool IsEmpty() const { return !bVisibility && MetaData.IsEmpty(); }
};

/**
 * Metadata a Blueprint keeps where the engine has no place for it: on the inputs of its functions and custom events, and its overrides of inherited variables.
 * Lives inside the Blueprint and puts the inputs' metadata back on the functions every time the Blueprint compiles or regenerates its skeleton.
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

	const TMap<FGuid, FKzVariableOverride>& GetOverrides() const { return Overrides; }
	const FKzVariableOverride* FindOverride(const FGuid& VarGuid) const { return Overrides.Find(VarGuid); }
	/** Sets the key, or removes it when Value is null. */
	void SetOverrideValue(const FGuid& VarGuid, FName Key, const FString* Value);
	/** Sets the flags, or stops overriding the visibility when Flags is unset. */
	void SetOverrideVisibility(const FGuid& VarGuid, TOptional<EPropertyFlags> Flags);

	/** The overrides Class and its parents make on a variable, nearest first: each metadata key on its own, the visibility as a whole. */
	static FKzVariableOverride Resolve(const UClass* Class, const FGuid& VarGuid);

	virtual void PostInitProperties() override;
	virtual void PostEditUndo() override;

private:
	void ApplyParams(UBlueprint* Blueprint);

	/** By the PinId of the input on its function entry or custom event, which survives renaming the input. */
	UPROPERTY()
	TMap<FGuid, FKzMetaDataValues> Params;

	/** By the VarGuid of the variable in the parent Blueprint that declares it, which survives renaming it. */
	UPROPERTY()
	TMap<FGuid, FKzVariableOverride> Overrides;

	void RemoveIfEmpty(const FGuid& VarGuid);
};