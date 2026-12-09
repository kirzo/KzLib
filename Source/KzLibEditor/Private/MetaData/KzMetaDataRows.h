// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "MetaData/KzMetaDataSettings.h"

class IDetailCategoryBuilder;
class IDetailGroup;
class UBlueprint;
struct FKzMetaDataTarget;

/** Which keys a panel builds rows for. */
struct FKzMetaDataKeyFilter
{
	/** The project settings' keys, off where Show On switches them off. The keys plugins register always show. */
	bool bSettingsKeys = true;

	/** The keys for the Variable section instead of Metadata. */
	bool bVariableSection = false;
};

/** Builds the metadata rows of an element in a details panel. */
struct FKzMetaDataRows
{
	/** True if Build would add any row. Property is the element's, null for functions and structs. */
	static bool HasRows(EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, const FKzMetaDataKeyFilter& Filter = {});

	/** A row per key that applies to the element, and the raw rows if the settings ask for them. Refresh rebuilds the panel after a raw row adds or removes a key. */
	static void Build(const TSharedRef<FKzMetaDataTarget>& Target, EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, IDetailCategoryBuilder& Category, const TFunction<void()>& Refresh, const FKzMetaDataKeyFilter& Filter = {});
	static void Build(const TSharedRef<FKzMetaDataTarget>& Target, EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, IDetailGroup& Group, const TFunction<void()>& Refresh, const FKzMetaDataKeyFilter& Filter = {});
};