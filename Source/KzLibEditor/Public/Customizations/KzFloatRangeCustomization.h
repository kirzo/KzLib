// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "IPropertyTypeCustomization.h"
#include "PropertyHandle.h"

/** Customization for FKzFloatRange: Min and Max side by side in one row. Raising Min past Max pushes Max along, and lowering Max past Min pushes Min. */
class FKzFloatRangeCustomization : public IPropertyTypeCustomization
{
public:
	static TSharedRef<IPropertyTypeCustomization> MakeInstance() { return MakeShareable(new FKzFloatRangeCustomization); }

	virtual void CustomizeHeader(TSharedRef<IPropertyHandle> PropertyHandle, FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& CustomizationUtils) override;
	virtual void CustomizeChildren(TSharedRef<IPropertyHandle> PropertyHandle, IDetailChildrenBuilder& ChildBuilder, IPropertyTypeCustomizationUtils& CustomizationUtils) override {}

private:
	TSharedRef<SWidget> MakeEntry(bool bMin);
	TOptional<float> GetValue(bool bMin) const;
	void SetValue(float NewValue, bool bMin, EPropertyValueSetFlags::Type Flags);

	TSharedPtr<IPropertyHandle> MinHandle;
	TSharedPtr<IPropertyHandle> MaxHandle;
	bool bSliding = false;
};