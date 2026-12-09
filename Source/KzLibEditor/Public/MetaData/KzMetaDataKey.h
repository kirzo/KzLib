// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Core/KzTypeDef.h"
#include "UObject/SoftObjectPtr.h"
#include "KzMetaDataKey.generated.h"

class UBlueprint;

UENUM()
enum class EKzMetaDataValueType : uint8
{
	/** Set or not, without a value. */
	Flag,
	/** true or false. */
	Bool,
	String,
	Int,
	Float,
	/** One gameplay tag. */
	Tag,
	/** Gameplay tags separated by commas. */
	TagContainer,
	/** One of the values in the key's list. */
	ValueList
};

/** Where a key can be set. */
UENUM(meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EKzMetaDataUsage : uint8
{
	None = 0 UMETA(Hidden),
	Variables = 1 << 0,
	LocalVariables = 1 << 1,
	Parameters = 1 << 2,
	StructMembers = 1 << 3,
	Functions = 1 << 4,
	Structs = 1 << 5,
	/** Variables a child Blueprint inherits, overridden for itself and its children. Only keys the details panel reads through the property handle take effect. */
	ChildOverrides = 1 << 6,
	/** Components a Blueprint declares in its construction script. */
	Components = 1 << 7
};
ENUM_CLASS_FLAGS(EKzMetaDataUsage);

/** The containers a key accepts. */
UENUM(meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EKzMetaDataContainers : uint8
{
	None = 0 UMETA(Hidden),
	Single = 1 << 0,
	Array = 1 << 1,
	Set = 1 << 2,
	Map = 1 << 3
};
ENUM_CLASS_FLAGS(EKzMetaDataContainers);

/** A metadata key the panel offers, and where it applies. */
USTRUCT()
struct KZLIBEDITOR_API FKzMetaDataKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Key")
	FName Key;

	UPROPERTY(EditAnywhere, Category = "Key")
	EKzMetaDataValueType Type = EKzMetaDataValueType::Flag;

	/** Shown instead of the key, which still appears in the tooltip. */
	UPROPERTY(EditAnywhere, Category = "Key")
	FText DisplayName;

	UPROPERTY(EditAnywhere, Category = "Key", meta = (MultiLine))
	FString Description;

	/** Groups the key in the panel. | nests groups. */
	UPROPERTY(EditAnywhere, Category = "Key")
	FString Group;

	/** In the Variable section, with the engine's rows, instead of Metadata. Only on variables and components a Blueprint declares. */
	UPROPERTY(EditAnywhere, Category = "Key")
	bool bVariableSection = false;

	UPROPERTY(EditAnywhere, Category = "Applies To", meta = (Bitmask, BitmaskEnum = "/Script/KzLibEditor.EKzMetaDataUsage"))
	int32 Usage = int32(EKzMetaDataUsage::Variables | EKzMetaDataUsage::LocalVariables | EKzMetaDataUsage::Parameters | EKzMetaDataUsage::StructMembers);

	/**
	 * The element types it applies to, empty for any. In a container it is the type of the elements; in a map, the key or the value.
	 * A struct or an enum without a type stands for any struct or enum.
	 */
	UPROPERTY(EditAnywhere, Category = "Applies To", meta = (NoArrays))
	TArray<FKzTypeDef> Types;

	UPROPERTY(EditAnywhere, Category = "Applies To", meta = (Bitmask, BitmaskEnum = "/Script/KzLibEditor.EKzMetaDataContainers"))
	int32 Containers = int32(EKzMetaDataContainers::Single | EKzMetaDataContainers::Array | EKzMetaDataContainers::Set | EKzMetaDataContainers::Map);

	/** The kinds of Blueprint it shows in, empty for all. */
	UPROPERTY(EditAnywhere, Category = "Applies To")
	TArray<TSoftClassPtr<UBlueprint>> Blueprints;

	/** Only in Blueprints whose parent class is one of these or a child of one, empty for all. */
	UPROPERTY(EditAnywhere, Category = "Applies To", meta = (AllowAbstract))
	TArray<TSoftClassPtr<UObject>> ParentClasses;

	/** Hidden until this key is set too. */
	UPROPERTY(EditAnywhere, Category = "Applies To", meta = (GetOptions = "GetKeyNames"))
	FName RequiredKey;

	/** Hidden while any of these keys is set. */
	UPROPERTY(EditAnywhere, Category = "Applies To", meta = (GetOptions = "GetKeyNames"))
	TArray<FName> IncompatibleKeys;

	UPROPERTY(EditAnywhere, Category = "Value", meta = (EditCondition = "Type == EKzMetaDataValueType::Int || Type == EKzMetaDataValueType::Float", EditConditionHides))
	double Min = TNumericLimits<double>::Lowest();

	UPROPERTY(EditAnywhere, Category = "Value", meta = (EditCondition = "Type == EKzMetaDataValueType::Int || Type == EKzMetaDataValueType::Float", EditConditionHides))
	double Max = TNumericLimits<double>::Max();

	UPROPERTY(EditAnywhere, Category = "Value", meta = (EditCondition = "Type == EKzMetaDataValueType::Int || Type == EKzMetaDataValueType::Float", EditConditionHides))
	bool bSlider = true;

	UPROPERTY(EditAnywhere, Category = "Value", meta = (EditCondition = "bSlider && (Type == EKzMetaDataValueType::Int || Type == EKzMetaDataValueType::Float)", EditConditionHides))
	double SliderMin = 0.0;

	UPROPERTY(EditAnywhere, Category = "Value", meta = (EditCondition = "bSlider && (Type == EKzMetaDataValueType::Int || Type == EKzMetaDataValueType::Float)", EditConditionHides))
	double SliderMax = 100.0;

	UPROPERTY(EditAnywhere, Category = "Value", meta = (EditCondition = "Type == EKzMetaDataValueType::ValueList", EditConditionHides))
	TArray<FString> Values;

	/** True if the key shows for this element: where it is, the type of its property (none for functions and structs) and its Blueprint. */
	bool AppliesTo(EKzMetaDataUsage InUsage, const FProperty* Property, const UBlueprint* Blueprint) const;

	FText GetDisplayText() const;
	FText GetToolTipText() const;
	FText GetFilterText() const;
};

namespace KzMetaData
{
	/** Shows a key in the metadata panels until Owner unregisters it: what a plugin needs, without a customization of its own. A key of the same name in the project settings wins. */
	KZLIBEDITOR_API void RegisterKey(FName Owner, const FKzMetaDataKey& Key);
	KZLIBEDITOR_API void UnregisterKeys(FName Owner);
}