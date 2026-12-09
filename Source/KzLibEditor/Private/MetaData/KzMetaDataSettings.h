// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MetaData/KzMetaDataKey.h"
#include "KzMetaDataSettings.generated.h"

/** Metadata keys the details panels offer on Blueprints and structs, under Project Settings -> Plugins -> Kz Meta Data. */
UCLASS(Config = Editor, DefaultConfig, meta = (DisplayName = "Kz Meta Data"))
class UKzMetaDataSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UKzMetaDataSettings();

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	static const UKzMetaDataSettings* Get() { return GetDefault<UKzMetaDataSettings>(); }

	/** The keys plugins register, by owner. */
	static const TArray<TPair<FName, FKzMetaDataKey>>& GetRegisteredKeys();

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