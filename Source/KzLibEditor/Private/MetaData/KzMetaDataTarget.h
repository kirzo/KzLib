// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UEdGraph;
class UK2Node_EditablePinBase;
class UUserDefinedStruct;

/** Where the metadata of one element lives: what the panel reads and how it writes. Writes go inside the caller's transaction. */
struct FKzMetaDataTarget
{
	TFunction<TMap<FName, FString>()> GetValues;

	/** Sets the key, or removes it when Value is null. Unbound when the element can't be edited here. */
	TFunction<void(FName Key, const FString* Value)> SetValue;

	/** Bound on overrides: true if the key is set here, false if it is only inherited. */
	TFunction<bool(FName Key)> IsOwnValue;

	TOptional<FString> GetValue(FName Key) const;
	bool IsReadOnly() const { return !SetValue; }

	/** A member variable or a component, or a local variable when ScopeGraph is the function graph that declares it. */
	static FKzMetaDataTarget ForVariable(UBlueprint* Blueprint, FName VarName, UEdGraph* ScopeGraph);
	/** A function, custom event or macro. */
	static FKzMetaDataTarget ForFunction(UK2Node_EditablePinBase* Node);
	/** An input of a function or custom event. */
	static FKzMetaDataTarget ForParam(UBlueprint* Blueprint, const FGuid& PinId);
	static FKzMetaDataTarget ForStruct(UUserDefinedStruct* Struct);
	static FKzMetaDataTarget ForStructMember(UUserDefinedStruct* Struct, const FGuid& VarGuid);
	/** A variable Blueprint inherits from a parent Blueprint: what Blueprint overrides for itself and its children. */
	static FKzMetaDataTarget ForOverride(UBlueprint* Blueprint, const FGuid& VarGuid, const FProperty* Property);
	/** Read only, for what is declared somewhere else. */
	static FKzMetaDataTarget ForValues(const TMap<FName, FString>* Values);
};