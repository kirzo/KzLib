// Copyright 2026 kirzo

#include "MetaData/KzBlueprintMetaData.h"
#include "Engine/Blueprint.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_FunctionEntry.h"
#include "Kismet2/BlueprintEditorUtils.h"

namespace
{
	/** Calls Func with every input of the Blueprint's function entries and custom events. */
	void ForEachInputPin(const UBlueprint* Blueprint, TFunctionRef<void(const UK2Node_EditablePinBase&, const UEdGraphPin&)> Func)
	{
		if (!Blueprint)
		{
			return;
		}

		TArray<UK2Node_EditablePinBase*> Nodes;
		FBlueprintEditorUtils::GetAllNodesOfClass(Blueprint, Nodes);
		for (const UK2Node_EditablePinBase* Node : Nodes)
		{
			if (!Node->IsA<UK2Node_FunctionEntry>() && !Node->IsA<UK2Node_CustomEvent>())
			{
				continue;
			}

			// The inputs of a function come out of its entry node
			for (const UEdGraphPin* Pin : Node->Pins)
			{
				if (Pin && Pin->Direction == EGPD_Output)
				{
					Func(*Node, *Pin);
				}
			}
		}
	}

	/** Calls Func with the parameter the pin makes, in the skeleton and in the generated class. */
	void ForEachParamProperty(const UBlueprint* Blueprint, const UK2Node_EditablePinBase& Node, const UEdGraphPin& Pin, TFunctionRef<void(FProperty&)> Func)
	{
		const FName FunctionName = UKzBlueprintMetaData::GetFunctionName(&Node);
		for (const UClass* Class : { Blueprint->SkeletonGeneratedClass.Get(), Blueprint->GeneratedClass.Get() })
		{
			const UFunction* Function = Class ? Class->FindFunctionByName(FunctionName, EIncludeSuperFlag::ExcludeSuper) : nullptr;
			if (FProperty* Property = Function ? FindFProperty<FProperty>(Function, Pin.PinName) : nullptr)
			{
				Func(*Property);
			}
		}
	}

	void ForEachPropertyOfPin(const UBlueprint* Blueprint, const FGuid& PinId, TFunctionRef<void(FProperty&)> Func)
	{
		ForEachInputPin(Blueprint, [Blueprint, &PinId, &Func](const UK2Node_EditablePinBase& Node, const UEdGraphPin& Pin)
		{
			if (Pin.PinId == PinId)
			{
				ForEachParamProperty(Blueprint, Node, Pin, Func);
			}
		});
	}
}

UKzBlueprintMetaData* UKzBlueprintMetaData::Find(const UBlueprint* Blueprint)
{
	if (Blueprint)
	{
		for (const TObjectPtr<UBlueprintExtension>& Extension : Blueprint->GetExtensions())
		{
			if (UKzBlueprintMetaData* MetaData = Cast<UKzBlueprintMetaData>(Extension))
			{
				return MetaData;
			}
		}
	}

	return nullptr;
}

UKzBlueprintMetaData* UKzBlueprintMetaData::FindOrAdd(UBlueprint* Blueprint)
{
	if (UKzBlueprintMetaData* MetaData = Find(Blueprint))
	{
		return MetaData;
	}

	Blueprint->Modify();
	UKzBlueprintMetaData* MetaData = NewObject<UKzBlueprintMetaData>(Blueprint, NAME_None, RF_Transactional);
	Blueprint->AddExtension(MetaData);
	return MetaData;
}

FName UKzBlueprintMetaData::GetFunctionName(const UK2Node_EditablePinBase* Node)
{
	if (const UK2Node_CustomEvent* Event = Cast<UK2Node_CustomEvent>(Node))
	{
		return Event->CustomFunctionName;
	}

	if (const UK2Node_FunctionEntry* Entry = Cast<UK2Node_FunctionEntry>(Node))
	{
		return Entry->CustomGeneratedFunctionName.IsNone() ? Entry->GetGraph()->GetFName() : Entry->CustomGeneratedFunctionName;
	}

	return NAME_None;
}

const TMap<FName, FString>* UKzBlueprintMetaData::FindParam(const FGuid& PinId) const
{
	const FKzMetaDataValues* Param = Params.Find(PinId);
	return Param ? &Param->Values : nullptr;
}

void UKzBlueprintMetaData::SetParamValue(const FGuid& PinId, FName Key, const FString& Value)
{
	Modify();
	Params.FindOrAdd(PinId).Values.Add(Key, Value);

	ForEachPropertyOfPin(GetTypedOuter<UBlueprint>(), PinId, [Key, &Value](FProperty& Property)
	{
		Property.SetMetaData(Key, *Value);
	});
}

void UKzBlueprintMetaData::RemoveParamValue(const FGuid& PinId, FName Key)
{
	Modify();
	if (FKzMetaDataValues* Param = Params.Find(PinId))
	{
		Param->Values.Remove(Key);
		if (Param->Values.IsEmpty())
		{
			Params.Remove(PinId);
		}
	}

	ForEachPropertyOfPin(GetTypedOuter<UBlueprint>(), PinId, [Key](FProperty& Property)
	{
		Property.RemoveMetaData(Key);
	});
}

void UKzBlueprintMetaData::SetOverrideValue(const FGuid& VarGuid, FName Key, const FString* Value)
{
	Modify();
	if (Value)
	{
		Overrides.FindOrAdd(VarGuid).MetaData.Add(Key, *Value);
	}
	else if (FKzVariableOverride* Override = Overrides.Find(VarGuid))
	{
		Override->MetaData.Remove(Key);
		RemoveIfEmpty(VarGuid);
	}
}

void UKzBlueprintMetaData::SetOverrideVisibility(const FGuid& VarGuid, TOptional<EPropertyFlags> Flags)
{
	Modify();
	if (Flags.IsSet())
	{
		FKzVariableOverride& Override = Overrides.FindOrAdd(VarGuid);
		Override.bVisibility = true;
		Override.VisibilityFlags = uint64(*Flags);
	}
	else if (FKzVariableOverride* Override = Overrides.Find(VarGuid))
	{
		Override->bVisibility = false;
		Override->VisibilityFlags = 0;
		RemoveIfEmpty(VarGuid);
	}
}

FKzVariableOverride UKzBlueprintMetaData::Resolve(const UClass* Class, const FGuid& VarGuid)
{
	FKzVariableOverride Result;
	for (; Class; Class = Class->GetSuperClass())
	{
		const UKzBlueprintMetaData* MetaData = Find(UBlueprint::GetBlueprintFromClass(Class));
		const FKzVariableOverride* Override = MetaData ? MetaData->FindOverride(VarGuid) : nullptr;
		if (!Override)
		{
			continue;
		}

		if (!Result.bVisibility && Override->bVisibility)
		{
			Result.bVisibility = true;
			Result.VisibilityFlags = Override->VisibilityFlags;
		}

		for (const TPair<FName, FString>& Pair : Override->MetaData)
		{
			if (!Result.MetaData.Contains(Pair.Key))
			{
				Result.MetaData.Add(Pair);
			}
		}
	}
	return Result;
}

void UKzBlueprintMetaData::RemoveIfEmpty(const FGuid& VarGuid)
{
	if (const FKzVariableOverride* Override = Overrides.Find(VarGuid); Override && Override->IsEmpty())
	{
		Overrides.Remove(VarGuid);
	}
}

void UKzBlueprintMetaData::PostInitProperties()
{
	Super::PostInitProperties();

	if (UBlueprint* Blueprint = HasAnyFlags(RF_ClassDefaultObject) ? nullptr : GetTypedOuter<UBlueprint>())
	{
		// Compiling and regenerating the skeleton rebuild the functions from the graphs, without the params' metadata
		Blueprint->OnChanged().AddUObject(this, &UKzBlueprintMetaData::ApplyParams);
		Blueprint->OnCompiled().AddUObject(this, &UKzBlueprintMetaData::ApplyParams);
	}
}

void UKzBlueprintMetaData::PostEditUndo()
{
	Super::PostEditUndo();
	ApplyParams(GetTypedOuter<UBlueprint>());
}

void UKzBlueprintMetaData::ApplyParams(UBlueprint* Blueprint)
{
	if (Params.IsEmpty())
	{
		return;
	}

	ForEachInputPin(Blueprint, [this, Blueprint](const UK2Node_EditablePinBase& Node, const UEdGraphPin& Pin)
	{
		if (const FKzMetaDataValues* Param = Params.Find(Pin.PinId))
		{
			ForEachParamProperty(Blueprint, Node, Pin, [Param](FProperty& Property)
			{
				Property.AppendMetaData(Param->Values);
			});
		}
	});
}