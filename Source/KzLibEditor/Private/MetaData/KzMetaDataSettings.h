// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Core/KzTypeDef.h"
#include "KzMetaDataSettings.generated.h"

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
	ChildOverrides = 1 << 6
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
struct FKzMetaDataKey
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

/** Metadata keys the details panels offer on Blueprints and structs, under Project Settings -> Plugins -> Kz Meta Data. */
UCLASS(Config = Editor, DefaultConfig, meta = (DisplayName = "Kz Meta Data"))
class UKzMetaDataSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UKzMetaDataSettings();

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	static const UKzMetaDataSettings* Get() { return GetDefault<UKzMetaDataSettings>(); }

	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bVariables = true;

	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bLocalVariables = true;

	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bFunctions = true;

	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bCustomEvents = true;

	/** Collapsed graphs and macros. */
	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bMacros = false;

	/** Inputs of functions and custom events. */
	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bParameters = true;

	/** A Metadata tab in the struct editor, for the struct and its members. */
	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bStructs = true;

	/** Where a Blueprint variable is visible and editable: class defaults, instances, both or neither. */
	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bPropertyVisibility = true;

	/** On a variable inherited from a parent Blueprint: its visibility and metadata, overridden for this Blueprint and its children, in details panels only. */
	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bChildOverrides = true;

	/** Every key and value as text, with a row to add any key. */
	UPROPERTY(Config, EditAnywhere, Category = "Show On")
	bool bRawEditor = false;

	UPROPERTY(Config, EditAnywhere, Category = "Keys", meta = (TitleProperty = "{Key} ({Type})"))
	TArray<FKzMetaDataKey> Keys;

private:
	UFUNCTION()
	TArray<FName> GetKeyNames() const;
};