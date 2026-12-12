// Copyright 2026 kirzo

#include "MetaData/KzMetaDataTarget.h"
#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_Tunnel.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/StructureEditorUtils.h"
#include "MetaData/KzBlueprintMetaData.h"
#include "StructUtils/UserDefinedStruct.h"
#include "UObject/MetaData.h"
#include "UserDefinedStructure/UserDefinedStructEditorData.h"

namespace
{
	/** The variable's metadata, and the object to modify before changing it. A component keeps its metadata on its construction script node. */
	TArray<FBPVariableMetaDataEntry>* FindVariableMetaData(UBlueprint* Blueprint, FName VarName, const TWeakObjectPtr<UEdGraph>& ScopeGraph, UObject*& OutOwner)
	{
		if (ScopeGraph.IsExplicitlyNull())
		{
			const int32 Index = FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, VarName);
			if (Index != INDEX_NONE)
			{
				OutOwner = Blueprint;
				return &Blueprint->NewVariables[Index].MetaDataArray;
			}

			USCS_Node* Node = FBlueprintEditorUtils::FindSCS_Node(Blueprint, VarName);
			OutOwner = Node;
			return Node ? &Node->MetaDataArray : nullptr;
		}

		UK2Node_FunctionEntry* Entry = nullptr;
		FBPVariableDescription* Variable = ScopeGraph.IsValid() ? FBlueprintEditorUtils::FindLocalVariable(Blueprint, ScopeGraph.Get(), VarName, &Entry) : nullptr;
		OutOwner = Entry;
		return Variable ? &Variable->MetaDataArray : nullptr;
	}

	FKismetUserDeclaredFunctionMetadata* GetFunctionMetaData(UK2Node_EditablePinBase* Node)
	{
		if (UK2Node_FunctionEntry* Entry = Cast<UK2Node_FunctionEntry>(Node))
		{
			return &Entry->MetaData;
		}
		if (UK2Node_CustomEvent* Event = Cast<UK2Node_CustomEvent>(Node))
		{
			return &Event->GetUserDefinedMetaData();
		}
		if (UK2Node_Tunnel* Tunnel = Cast<UK2Node_Tunnel>(Node))
		{
			return &Tunnel->MetaData;
		}
		return nullptr;
	}
}

TOptional<FString> FKzMetaDataTarget::GetValue(FName Key) const
{
	const TMap<FName, FString> Values = GetValues();
	const FString* Value = Values.Find(Key);
	return Value ? TOptional<FString>(*Value) : TOptional<FString>();
}

FKzMetaDataTarget FKzMetaDataTarget::ForVariable(UBlueprint* Blueprint, FName VarName, UEdGraph* ScopeGraph)
{
	const TWeakObjectPtr<UBlueprint> WeakBlueprint = Blueprint;
	const TWeakObjectPtr<UEdGraph> WeakGraph = ScopeGraph;

	FKzMetaDataTarget Target;
	Target.GetValues = [WeakBlueprint, VarName, WeakGraph]
	{
		TMap<FName, FString> Values;
		UObject* Owner = nullptr;
		if (const TArray<FBPVariableMetaDataEntry>* MetaData = WeakBlueprint.IsValid() ? FindVariableMetaData(WeakBlueprint.Get(), VarName, WeakGraph, Owner) : nullptr)
		{
			for (const FBPVariableMetaDataEntry& Entry : *MetaData)
			{
				Values.Add(Entry.DataKey, Entry.DataValue);
			}
		}
		return Values;
	};
	Target.SetValue = [WeakBlueprint, VarName, WeakGraph](FName Key, const FString* Value)
	{
		UBlueprint* BlueprintObj = WeakBlueprint.Get();
		UObject* Owner = nullptr;
		TArray<FBPVariableMetaDataEntry>* MetaData = BlueprintObj ? FindVariableMetaData(BlueprintObj, VarName, WeakGraph, Owner) : nullptr;
		if (!MetaData || !Owner)
		{
			return;
		}

		Owner->Modify();
		FBPVariableMetaDataEntry* Entry = MetaData->FindByPredicate([Key](const FBPVariableMetaDataEntry& Candidate)
		{
			return Candidate.DataKey == Key;
		});
		if (!Value)
		{
			MetaData->RemoveAll([Key](const FBPVariableMetaDataEntry& Candidate)
			{
				return Candidate.DataKey == Key;
			});
		}
		else if (Entry)
		{
			Entry->DataValue = *Value;
		}
		else
		{
			MetaData->Emplace(Key, *Value);
		}
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BlueprintObj);
	};
	return Target;
}

FKzMetaDataTarget FKzMetaDataTarget::ForFunction(UK2Node_EditablePinBase* Node)
{
	const TWeakObjectPtr<UK2Node_EditablePinBase> WeakNode = Node;

	FKzMetaDataTarget Target;
	Target.GetValues = [WeakNode]
	{
		const FKismetUserDeclaredFunctionMetadata* MetaData = WeakNode.IsValid() ? GetFunctionMetaData(WeakNode.Get()) : nullptr;
		return MetaData ? MetaData->GetMetaDataMap() : TMap<FName, FString>();
	};

	if (Node->IsEditable())
	{
		Target.SetValue = [WeakNode](FName Key, const FString* Value)
		{
			UK2Node_EditablePinBase* NodeObj = WeakNode.Get();
			FKismetUserDeclaredFunctionMetadata* MetaData = NodeObj ? GetFunctionMetaData(NodeObj) : nullptr;
			if (!MetaData)
			{
				return;
			}

			NodeObj->Modify();
			if (Value)
			{
				MetaData->SetMetaData(Key, FStringView(*Value));
			}
			else
			{
				MetaData->RemoveMetaData(Key);
			}
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(FBlueprintEditorUtils::FindBlueprintForNodeChecked(NodeObj));
		};
	}
	return Target;
}

FKzMetaDataTarget FKzMetaDataTarget::ForParam(UBlueprint* Blueprint, const FGuid& PinId)
{
	const TWeakObjectPtr<UBlueprint> WeakBlueprint = Blueprint;

	FKzMetaDataTarget Target;
	Target.GetValues = [WeakBlueprint, PinId]
	{
		const UKzBlueprintMetaData* MetaData = UKzBlueprintMetaData::Find(WeakBlueprint.Get());
		const TMap<FName, FString>* Values = MetaData ? MetaData->FindParam(PinId) : nullptr;
		return Values ? *Values : TMap<FName, FString>();
	};
	Target.SetValue = [WeakBlueprint, PinId](FName Key, const FString* Value)
	{
		UBlueprint* BlueprintObj = WeakBlueprint.Get();
		if (!BlueprintObj)
		{
			return;
		}

		if (Value)
		{
			UKzBlueprintMetaData::FindOrAdd(BlueprintObj)->SetParamValue(PinId, Key, *Value);
		}
		else if (UKzBlueprintMetaData* MetaData = UKzBlueprintMetaData::Find(BlueprintObj))
		{
			MetaData->RemoveParamValue(PinId, Key);
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(BlueprintObj);
	};
	return Target;
}

FKzMetaDataTarget FKzMetaDataTarget::ForStruct(UUserDefinedStruct* Struct)
{
	const TWeakObjectPtr<UUserDefinedStruct> WeakStruct = Struct;

	FKzMetaDataTarget Target;
	Target.GetValues = [WeakStruct]
	{
		const TMap<FName, FString>* Values = WeakStruct.IsValid() ? FMetaData::GetMapForObject(WeakStruct.Get()) : nullptr;
		return Values ? *Values : TMap<FName, FString>();
	};
	Target.SetValue = [WeakStruct](FName Key, const FString* Value)
	{
		UUserDefinedStruct* StructObj = WeakStruct.Get();
		if (!StructObj)
		{
			return;
		}

		// Package metadata stays out of the undo history: this only marks the struct dirty
		StructObj->Modify();
		if (Value)
		{
			StructObj->SetMetaData(Key, **Value);
		}
		else
		{
			StructObj->RemoveMetaData(Key);
		}
	};
	return Target;
}

FKzMetaDataTarget FKzMetaDataTarget::ForStructMember(UUserDefinedStruct* Struct, const FGuid& VarGuid)
{
	const TWeakObjectPtr<UUserDefinedStruct> WeakStruct = Struct;

	FKzMetaDataTarget Target;
	Target.GetValues = [WeakStruct, VarGuid]
	{
		const FStructVariableDescription* Variable = WeakStruct.IsValid() ? FStructureEditorUtils::GetVarDescByGuid(WeakStruct.Get(), VarGuid) : nullptr;
		return Variable ? Variable->MetaData : TMap<FName, FString>();
	};
	Target.SetValue = [WeakStruct, VarGuid](FName Key, const FString* Value)
	{
		UUserDefinedStruct* StructObj = WeakStruct.Get();
		FStructVariableDescription* Variable = StructObj ? FStructureEditorUtils::GetVarDescByGuid(StructObj, VarGuid) : nullptr;
		if (!Variable)
		{
			return;
		}

		// FStructureEditorUtils::SetMetaData can't set an empty value, which is what a flag is
		FStructureEditorUtils::ModifyStructData(StructObj);
		if (Value)
		{
			Variable->MetaData.Add(Key, *Value);
		}
		else
		{
			Variable->MetaData.Remove(Key);
		}
		FStructureEditorUtils::OnStructureChanged(StructObj);
	};
	return Target;
}

FKzMetaDataTarget FKzMetaDataTarget::ForOverride(UBlueprint* Blueprint, const FGuid& VarGuid, const FProperty* Property)
{
	const TWeakObjectPtr<UBlueprint> WeakBlueprint = Blueprint;
	const TMap<FName, FString>* Declared = Property->GetMetaDataMap();

	FKzMetaDataTarget Target;
	Target.GetValues = [WeakBlueprint, VarGuid, Declared = Declared ? *Declared : TMap<FName, FString>()]
	{
		TMap<FName, FString> Values = Declared;
		if (const UBlueprint* BlueprintObj = WeakBlueprint.Get())
		{
			Values.Append(UKzBlueprintMetaData::Resolve(BlueprintObj->GeneratedClass, VarGuid).MetaData);
		}
		return Values;
	};
	Target.SetValue = [WeakBlueprint, VarGuid](FName Key, const FString* Value)
	{
		UBlueprint* BlueprintObj = WeakBlueprint.Get();
		if (!BlueprintObj)
		{
			return;
		}

		if (UKzBlueprintMetaData* MetaData = Value ? UKzBlueprintMetaData::FindOrAdd(BlueprintObj) : UKzBlueprintMetaData::Find(BlueprintObj))
		{
			MetaData->SetOverrideValue(VarGuid, Key, Value);
		}
	};
	Target.IsOwnValue = [WeakBlueprint, VarGuid](FName Key)
	{
		const UKzBlueprintMetaData* MetaData = UKzBlueprintMetaData::Find(WeakBlueprint.Get());
		const FKzVariableOverride* Override = MetaData ? MetaData->FindOverride(VarGuid) : nullptr;
		return Override && Override->MetaData.Contains(Key);
	};
	return Target;
}

FKzMetaDataTarget FKzMetaDataTarget::ForValues(const TMap<FName, FString>* Values)
{
	FKzMetaDataTarget Target;
	Target.GetValues = [Copy = Values ? *Values : TMap<FName, FString>()]
	{
		return Copy;
	};
	return Target;
}