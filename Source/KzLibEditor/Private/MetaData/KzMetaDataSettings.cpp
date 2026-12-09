// Copyright 2026 kirzo

#include "MetaData/KzMetaDataSettings.h"
#include "Animation/WidgetAnimation.h"
#include "Components/Widget.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/PrimaryAssetId.h"

namespace
{
	using EType = EPropertyBagPropertyType;

	TArray<TPair<FName, FKzMetaDataKey>>& RegisteredKeys()
	{
		static TArray<TPair<FName, FKzMetaDataKey>> Keys;
		return Keys;
	}

	FKzTypeDef MakeType(EType Type, const UObject* Object = nullptr)
	{
		return FKzTypeDef(Type, Object);
	}

	bool MatchesElement(const FKzTypeDef& Type, const FProperty* Property)
	{
		if (!Type.ValueTypeObject)
		{
			if (Type.ValueType == EType::Struct)
			{
				return Property->IsA<FStructProperty>();
			}

			if (Type.ValueType == EType::Enum)
			{
				const FByteProperty* ByteProperty = CastField<FByteProperty>(Property);
				return Property->IsA<FEnumProperty>() || (ByteProperty && ByteProperty->Enum);
			}
		}

		return Type.MatchesProperty(Property);
	}
}

bool FKzMetaDataKey::AppliesTo(EKzMetaDataUsage InUsage, const FProperty* Property, const UBlueprint* Blueprint) const
{
	if (!(Usage & int32(InUsage)))
	{
		return false;
	}

	if (!ParentClasses.IsEmpty())
	{
		const UClass* Parent = Blueprint ? Blueprint->ParentClass.Get() : nullptr;
		const bool bSupported = Parent && ParentClasses.ContainsByPredicate([Parent](const TSoftClassPtr<UObject>& Class)
		{
			return Class.Get() && Parent->IsChildOf(Class.Get());
		});

		if (!bSupported)
		{
			return false;
		}
	}

	if (!Blueprints.IsEmpty())
	{
		const bool bSupported = Blueprint && Blueprints.ContainsByPredicate([Blueprint](const TSoftClassPtr<UBlueprint>& Class)
		{
			return Class.Get() && Blueprint->IsA(Class.Get());
		});

		if (!bSupported)
		{
			return false;
		}
	}

	if (!Property)
	{
		return true;
	}

	EKzMetaDataContainers Container = EKzMetaDataContainers::Single;
	TArray<const FProperty*, TInlineAllocator<2>> Elements;
	if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
	{
		Container = EKzMetaDataContainers::Array;
		Elements.Add(ArrayProperty->Inner);
	}
	else if (const FSetProperty* SetProperty = CastField<FSetProperty>(Property))
	{
		Container = EKzMetaDataContainers::Set;
		Elements.Add(SetProperty->ElementProp);
	}
	else if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
	{
		Container = EKzMetaDataContainers::Map;
		Elements.Add(MapProperty->KeyProp);
		Elements.Add(MapProperty->ValueProp);
	}
	else
	{
		Elements.Add(Property);
	}

	if (!(Containers & int32(Container)))
	{
		return false;
	}

	// The elements' widgets don't see a container's override: only keys of the row itself apply, and the tag filter through the tags manager
	if (InUsage == EKzMetaDataUsage::ChildOverrides && Container != EKzMetaDataContainers::Single && !Types.IsEmpty() && Type != EKzMetaDataValueType::TagContainer)
	{
		return false;
	}

	if (Types.IsEmpty())
	{
		return true;
	}

	for (const FProperty* Element : Elements)
	{
		for (const FKzTypeDef& TypeDef : Types)
		{
			if (MatchesElement(TypeDef, Element))
			{
				return true;
			}
		}
	}

	return false;
}

FText FKzMetaDataKey::GetDisplayText() const
{
	return DisplayName.IsEmpty() ? FText::FromString(FName::NameToDisplayString(Key.ToString(), false)) : DisplayName;
}

FText FKzMetaDataKey::GetToolTipText() const
{
	const FString KeyLine = FString::Printf(TEXT("Meta data key: %s"), *Key.ToString());
	return FText::FromString(Description.IsEmpty() ? KeyLine : Description + TEXT("\n\n") + KeyLine);
}

FText FKzMetaDataKey::GetFilterText() const
{
	return FText::FromString(Key.ToString() + TEXT(" ") + GetDisplayText().ToString());
}

UKzMetaDataSettings::UKzMetaDataSettings()
{
	const int32 NoParams = int32(EKzMetaDataUsage::Variables | EKzMetaDataUsage::LocalVariables | EKzMetaDataUsage::StructMembers);

	auto Add = [this](const TCHAR* Key, EKzMetaDataValueType Type, const TCHAR* Description, const TArray<FKzTypeDef>& Types = {}) -> FKzMetaDataKey&
	{
		FKzMetaDataKey& NewKey = Keys.AddDefaulted_GetRef();
		NewKey.Key = Key;
		NewKey.Type = Type;
		NewKey.Description = Description;
		NewKey.Types = Types;
		return NewKey;
	};

	// Keys the details panel reads through the property handle, where a child Blueprint's override reaches them
	const int32 Overrides = int32(EKzMetaDataUsage::ChildOverrides);
	auto AddOverridable = [&Add, Overrides](const TCHAR* Key, EKzMetaDataValueType Type, const TCHAR* Description, const TArray<FKzTypeDef>& Types = {}) -> FKzMetaDataKey&
	{
		FKzMetaDataKey& NewKey = Add(Key, Type, Description, Types);
		NewKey.Usage |= Overrides;
		return NewKey;
	};

	using EValue = EKzMetaDataValueType;

	const TArray<FKzTypeDef> Numbers = { MakeType(EType::Int32), MakeType(EType::Int64), MakeType(EType::Float) };
	const TArray<FKzTypeDef> Integers = { MakeType(EType::Int32), MakeType(EType::Int64) };
	const TArray<FKzTypeDef> Floats = { MakeType(EType::Float) };
	const TArray<FKzTypeDef> AnyStruct = { MakeType(EType::Struct) };
	const TArray<FKzTypeDef> SoftObjectPaths = { MakeType(EType::Struct, TBaseStructure<FSoftObjectPath>::Get()), MakeType(EType::Struct, TBaseStructure<FSoftClassPath>::Get()) };
	const TArray<FKzTypeDef> Assets = {
		MakeType(EType::Object), MakeType(EType::SoftObject), MakeType(EType::Class), MakeType(EType::SoftClass),
		SoftObjectPaths[0], SoftObjectPaths[1], MakeType(EType::Struct, TBaseStructure<FPrimaryAssetId>::Get()) };
	const TArray<FKzTypeDef> SoftReferences = { MakeType(EType::SoftObject), MakeType(EType::SoftClass), SoftObjectPaths[0], SoftObjectPaths[1] };
	const TArray<FKzTypeDef> Classes = { MakeType(EType::Class), MakeType(EType::SoftClass), SoftObjectPaths[1] };
	const TArray<FKzTypeDef> InstancedStructs = { MakeType(EType::Struct, FInstancedStruct::StaticStruct()) };

	// Any property
	Add(TEXT("EditCondition"), EValue::String, TEXT("Editable only while this condition holds, such as bEnabled or Mode == EMyMode::Custom.")).Usage = NoParams;
	{
		FKzMetaDataKey& Key = Add(TEXT("EditConditionHides"), EValue::Flag, TEXT("Hides the property, instead of greying it out, while its EditCondition is false."));
		Key.Usage = NoParams;
		Key.RequiredKey = TEXT("EditCondition");
	}
	Add(TEXT("DisplayAfter"), EValue::String, TEXT("Shows the property right after the one named here.")).Usage = NoParams;
	Add(TEXT("DisplayPriority"), EValue::Int, TEXT("Order in the panel: lower values come first.")).Usage = NoParams;
	Add(TEXT("NoResetToDefault"), EValue::Flag, TEXT("Never shows the arrow that resets the value to its default.")).Usage = NoParams | Overrides;
	Add(TEXT("InlineEditConditionToggle"), EValue::Flag, TEXT("When this bool is the EditCondition of another property, it shows as a checkbox on that property's row."), { MakeType(EType::Bool) }).Usage = NoParams;

	// Numbers
	AddOverridable(TEXT("NoSpinbox"), EValue::Bool, TEXT("Turns off dragging to change the value."), Numbers);
	for (const TArray<FKzTypeDef>* NumberTypes : { &Integers, &Floats })
	{
		const EValue Type = NumberTypes == &Integers ? EValue::Int : EValue::Float;
		AddOverridable(TEXT("SliderExponent"), Type, TEXT("How fast the value changes while dragging."), *NumberTypes).Min = 1.0;
		AddOverridable(TEXT("Delta"), Type, TEXT("How much each step of a drag changes the value."), *NumberTypes);
		AddOverridable(TEXT("ClampMin"), Type, TEXT("The lowest value that can be entered."), *NumberTypes).Group = TEXT("Value Range");
		AddOverridable(TEXT("ClampMax"), Type, TEXT("The highest value that can be entered."), *NumberTypes).Group = TEXT("Value Range");
		AddOverridable(TEXT("UIMin"), Type, TEXT("The lowest value of the slider."), *NumberTypes).Group = TEXT("Value Range");
		AddOverridable(TEXT("UIMax"), Type, TEXT("The highest value of the slider."), *NumberTypes).Group = TEXT("Value Range");
	}
	// The engine only reads it on integers
	AddOverridable(TEXT("Multiple"), EValue::Int, TEXT("The value snaps to multiples of this."), Integers);
	{
		FKzMetaDataKey& Key = Add(TEXT("ArrayClamp"), EValue::String, TEXT("Limits the value to the valid indices of the array named here."), Integers);
		Key.Usage = NoParams | Overrides;
		Key.Group = TEXT("Value Range");
	}

	// Strings and names
	Add(TEXT("GetOptions"), EValue::String, TEXT("Function that returns the valid values, shown as a dropdown. Only C++ functions work."), { MakeType(EType::String), MakeType(EType::Name) });

	// Containers
	Add(TEXT("NoElementDuplicate"), EValue::Flag, TEXT("Hides the duplicate button on the elements.")).Containers = int32(EKzMetaDataContainers::Array);
	Add(TEXT("ForceInlineRow"), EValue::Flag, TEXT("Shows each key and its value on one row.")).Containers = int32(EKzMetaDataContainers::Map);
	Add(TEXT("TitleProperty"), EValue::String, TEXT("Member, or format such as {Name} ({Count}), that titles each element."), AnyStruct).Containers = int32(EKzMetaDataContainers::Array);

	// Structs
	{
		FKzMetaDataKey& Key = Add(TEXT("ShowOnlyInnerProperties"), EValue::Flag, TEXT("Shows the members of the struct directly, without the struct's own row."), AnyStruct);
		Key.Usage = NoParams;
		Key.Containers = int32(EKzMetaDataContainers::Single);
	}

	// Enums
	Add(TEXT("ValidEnumValues"), EValue::String, TEXT("Only these values can be picked, separated by commas."), { MakeType(EType::Enum) });
	Add(TEXT("InvalidEnumValues"), EValue::String, TEXT("These values can't be picked, separated by commas."), { MakeType(EType::Enum) });

	// Gameplay tags
	AddOverridable(TEXT("Categories"), EValue::TagContainer, TEXT("Only tags under these can be picked."),
		{ MakeType(EType::Struct, FGameplayTag::StaticStruct()), MakeType(EType::Struct, FGameplayTagContainer::StaticStruct()) }).DisplayName = NSLOCTEXT("KzMetaDataSettings", "TagFilter", "Tag Filter");

	// Assets
	AddOverridable(TEXT("AllowedTypes"), EValue::String, TEXT("The primary asset types that can be picked, separated by commas."), { MakeType(EType::Struct, TBaseStructure<FPrimaryAssetId>::Get()) });
	Add(TEXT("DisplayThumbnail"), EValue::Bool, TEXT("Shows the thumbnail of the asset."), Assets);
	Add(TEXT("AllowedClasses"), EValue::String, TEXT("Only assets of these classes or interfaces, separated by commas."), Assets);
	Add(TEXT("DisallowedClasses"), EValue::String, TEXT("No assets of these classes or interfaces, separated by commas."), Assets);
	Add(TEXT("AssetBundles"), EValue::String, TEXT("The asset bundles the reference belongs to."), SoftReferences);
	Add(TEXT("Untracked"), EValue::Flag, TEXT("The reference is not tracked: it doesn't cook the asset, nor stop deleting or redirecting it."), SoftReferences);

	const TArray<FKzTypeDef> DataTables = {
		MakeType(EType::Struct, FDataTableRowHandle::StaticStruct()), MakeType(EType::Object, UDataTable::StaticClass()), MakeType(EType::SoftObject, UDataTable::StaticClass()) };
	AddOverridable(TEXT("RowType"), EValue::String, TEXT("Only data tables with this row struct."), DataTables);
	Add(TEXT("RequiredAssetDataTags"), EValue::String, TEXT("Only data tables with these asset registry tags."), DataTables);

	// Classes
	Add(TEXT("AllowAbstract"), EValue::Flag, TEXT("Abstract classes can be picked."), Classes);
	Add(TEXT("ShowTreeView"), EValue::Flag, TEXT("Shows the class picker as a tree."), Classes);
	Add(TEXT("BlueprintBaseOnly"), EValue::Flag, TEXT("Only Blueprint classes can be picked."), Classes);
	Add(TEXT("ExactClass"), EValue::Flag, TEXT("Only the allowed classes themselves, not their children."), Classes).RequiredKey = TEXT("AllowedClasses");
	Add(TEXT("MustImplement"), EValue::String, TEXT("Only classes that implement this interface."), Classes);

	// Colors
	Add(TEXT("HideAlphaChannel"), EValue::Flag, TEXT("Hides alpha in the color picker."),
		{ MakeType(EType::Struct, TBaseStructure<FLinearColor>::Get()), MakeType(EType::Struct, TBaseStructure<FColor>::Get()) });

	// Instanced structs
	AddOverridable(TEXT("BaseStruct"), EValue::String, TEXT("The struct it can hold, or any of its children."), InstancedStructs);
	AddOverridable(TEXT("ExcludeBaseStruct"), EValue::Flag, TEXT("Only children of the base struct, not the base struct itself."), InstancedStructs).RequiredKey = TEXT("BaseStruct");
	AddOverridable(TEXT("AllowedClasses"), EValue::String, TEXT("Only these structs, separated by commas."), InstancedStructs).DisplayName = NSLOCTEXT("KzMetaDataSettings", "AllowedStructs", "Allowed Structs");
	AddOverridable(TEXT("DisallowedClasses"), EValue::String, TEXT("Not these structs, separated by commas."), InstancedStructs).DisplayName = NSLOCTEXT("KzMetaDataSettings", "DisallowedStructs", "Disallowed Structs");
	AddOverridable(TEXT("ShowTreeView"), EValue::Flag, TEXT("Shows the struct picker as a tree."), InstancedStructs);
	AddOverridable(TEXT("StructTypeConst"), EValue::Flag, TEXT("The struct type can't be changed."), InstancedStructs).DisplayName = NSLOCTEXT("KzMetaDataSettings", "StructTypeConst", "Fixed Struct Type");

	// Widget Blueprints
	const TSoftClassPtr<UBlueprint> WidgetBlueprint(FSoftObjectPath(TEXT("/Script/UMGEditor.WidgetBlueprint")));
	auto AddWidget = [&Add, &WidgetBlueprint](const TCHAR* Key, const TCHAR* Description, const TCHAR* Group, const UClass* Class, const TCHAR* Incompatible) -> FKzMetaDataKey&
	{
		FKzMetaDataKey& NewKey = Add(Key, EValue::Flag, Description, Class ? TArray<FKzTypeDef>{ MakeType(EType::Object, Class) } : TArray<FKzTypeDef>());
		NewKey.Usage = int32(EKzMetaDataUsage::Variables);
		NewKey.Blueprints = { WidgetBlueprint };
		NewKey.Group = Group;
		if (Incompatible)
		{
			NewKey.IncompatibleKeys = { Incompatible };
		}
		return NewKey;
	};
	AddWidget(TEXT("DesignerRebuild"), TEXT("Rebuilds the widget preview when the value changes."), TEXT("UMG"), nullptr, nullptr);
	AddWidget(TEXT("BindWidget"), TEXT("Child Widget Blueprints must bind a widget to it."), TEXT("UMG|Bind Widget"), UWidget::StaticClass(), TEXT("BindWidgetOptional"));
	AddWidget(TEXT("BindWidgetOptional"), TEXT("Child Widget Blueprints can bind a widget to it."), TEXT("UMG|Bind Widget"), UWidget::StaticClass(), TEXT("BindWidget"));
	AddWidget(TEXT("BindWidgetAnim"), TEXT("Child Widget Blueprints must bind an animation to it."), TEXT("UMG|Bind Widget Anim"), UWidgetAnimation::StaticClass(), TEXT("BindWidgetAnimOptional"));
	AddWidget(TEXT("BindWidgetAnimOptional"), TEXT("Child Widget Blueprints can bind an animation to it."), TEXT("UMG|Bind Widget Anim"), UWidgetAnimation::StaticClass(), TEXT("BindWidgetAnim"));

	// Overrides only: on its own variables the engine's rows already edit these
	Add(TEXT("DisplayName"), EValue::String, TEXT("The name the property shows with.")).Usage = Overrides;
	Add(TEXT("ToolTip"), EValue::String, TEXT("The tooltip of the property.")).Usage = Overrides;
	Add(TEXT("Category"), EValue::String, TEXT("The category the property shows in.")).Usage = Overrides;

	// Functions
	Add(TEXT("DefaultToSelf"), EValue::String, TEXT("The input that takes the caller when nothing is connected to it.")).Usage = int32(EKzMetaDataUsage::Functions);

	// Structs themselves
	Add(TEXT("HiddenByDefault"), EValue::Flag, TEXT("Make and Break nodes start with every pin hidden.")).Usage = int32(EKzMetaDataUsage::Structs);
	Add(TEXT("DisableSplitPin"), EValue::Flag, TEXT("Pins of this struct can't be split.")).Usage = int32(EKzMetaDataUsage::Structs);

	Keys.StableSort([](const FKzMetaDataKey& A, const FKzMetaDataKey& B)
	{
		return A.Key.LexicalLess(B.Key);
	});
}

const TArray<TPair<FName, FKzMetaDataKey>>& UKzMetaDataSettings::GetRegisteredKeys()
{
	return RegisteredKeys();
}

void KzMetaData::RegisterKey(FName Owner, const FKzMetaDataKey& Key)
{
	RegisteredKeys().Emplace(Owner, Key);
}

void KzMetaData::UnregisterKeys(FName Owner)
{
	RegisteredKeys().RemoveAll([Owner](const TPair<FName, FKzMetaDataKey>& Pair)
	{
		return Pair.Key == Owner;
	});
}

TArray<FName> UKzMetaDataSettings::GetKeyNames() const
{
	TArray<FName> Names = { NAME_None };
	for (const FKzMetaDataKey& Key : Keys)
	{
		Names.AddUnique(Key.Key);
	}
	return Names;
}