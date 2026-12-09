// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "MetaData/KzMetaDataSettings.h"

class IDetailCategoryBuilder;
class IDetailGroup;
class UBlueprint;
struct FKzMetaDataTarget;

/** Builds the metadata rows of an element in a details panel. */
struct FKzMetaDataRows
{
	/** True if Build would add any row. Property is the element's, null for functions and structs. */
	static bool HasRows(EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint);

	/** A row per key that applies to the element, and the raw rows if the settings ask for them. Refresh rebuilds the panel after a raw row adds or removes a key. */
	static void Build(const TSharedRef<FKzMetaDataTarget>& Target, EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, IDetailCategoryBuilder& Category, const TFunction<void()>& Refresh);
	static void Build(const TSharedRef<FKzMetaDataTarget>& Target, EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, IDetailGroup& Group, const TFunction<void()>& Refresh);
};