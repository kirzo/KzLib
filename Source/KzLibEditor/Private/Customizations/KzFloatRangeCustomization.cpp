// Copyright 2026 kirzo

#include "Customizations/KzFloatRangeCustomization.h"
#include "Math/KzFloatRange.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Editor.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "KzFloatRangeCustomization"

void FKzFloatRangeCustomization::CustomizeHeader(TSharedRef<IPropertyHandle> PropertyHandle, FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	MinHandle = PropertyHandle->GetChildHandle(GET_MEMBER_NAME_CHECKED(FKzFloatRange, Min));
	MaxHandle = PropertyHandle->GetChildHandle(GET_MEMBER_NAME_CHECKED(FKzFloatRange, Max));

	HeaderRow
		.NameContent()
		[
			PropertyHandle->CreatePropertyNameWidget()
		]
		.ValueContent()
		.MinDesiredWidth(250.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 4.0f, 0.0f)
				[
					SNew(STextBlock)
						.Font(IDetailLayoutBuilder::GetDetailFont())
						.Text(LOCTEXT("Min", "Min"))
				]
			+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					MakeEntry(true)
				]
			+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 4.0f, 0.0f)
				[
					SNew(STextBlock)
						.Font(IDetailLayoutBuilder::GetDetailFont())
						.Text(LOCTEXT("Max", "Max"))
				]
			+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				[
					MakeEntry(false)
				]
		];
}

TSharedRef<SWidget> FKzFloatRangeCustomization::MakeEntry(bool bMin)
{
	const TSharedPtr<IPropertyHandle>& Handle = bMin ? MinHandle : MaxHandle;

	return SNew(SNumericEntryBox<float>)
		.Font(IDetailLayoutBuilder::GetDetailFont())
		.AllowSpin(true)
		.UndeterminedString(LOCTEXT("MultipleValues", "Multiple Values"))
		.IsEnabled_Lambda([Handle]() { return Handle.IsValid() && !Handle->IsEditConst(); })
		.Value_Lambda([this, bMin]() { return GetValue(bMin); })
		.OnBeginSliderMovement_Lambda([this]()
		{
			bSliding = true;
			GEditor->BeginTransaction(LOCTEXT("SetRange", "Set Range"));
		})
		.OnEndSliderMovement_Lambda([this](float)
		{
			bSliding = false;
			GEditor->EndTransaction();
		})
		.OnValueChanged_Lambda([this, bMin](float NewValue)
		{
			if (bSliding)
			{
				SetValue(NewValue, bMin, EPropertyValueSetFlags::InteractiveChange);
			}
		})
		.OnValueCommitted_Lambda([this, bMin](float NewValue, ETextCommit::Type)
		{
			SetValue(NewValue, bMin, EPropertyValueSetFlags::DefaultFlags);
		});
}

TOptional<float> FKzFloatRangeCustomization::GetValue(bool bMin) const
{
	float Value;
	const TSharedPtr<IPropertyHandle>& Handle = bMin ? MinHandle : MaxHandle;
	return Handle.IsValid() && Handle->GetValue(Value) == FPropertyAccess::Success ? TOptional<float>(Value) : TOptional<float>();
}

void FKzFloatRangeCustomization::SetValue(float NewValue, bool bMin, EPropertyValueSetFlags::Type Flags)
{
	IPropertyHandle& Handle = bMin ? *MinHandle : *MaxHandle;
	IPropertyHandle& Other = bMin ? *MaxHandle : *MinHandle;

	// A spin box being destroyed still commits its value, after the objects are gone.
	if (Handle.GetNumOuterObjects() == 0)
	{
		TArray<TSharedPtr<FStructOnScope>> OuterStructs;
		Handle.GetOuterStructs(OuterStructs);
		if (OuterStructs.IsEmpty())
		{
			return;
		}
	}

	const TOptional<float> OtherValue = GetValue(!bMin);
	const bool bPush = OtherValue.IsSet() && (bMin ? NewValue > OtherValue.GetValue() : NewValue < OtherValue.GetValue());
	const float OtherNewValue = bPush ? NewValue : OtherValue.Get(0.0f);

	// Other is set even unchanged, to close the transaction its interactive change opened; the order keeps the two nested.
	if (Flags == EPropertyValueSetFlags::InteractiveChange)
	{
		Handle.SetValue(NewValue, Flags);
		if (OtherValue.IsSet())
		{
			Other.SetValue(OtherNewValue, Flags);
		}
	}
	else
	{
		if (OtherValue.IsSet())
		{
			Other.SetValue(OtherNewValue, Flags);
		}
		Handle.SetValue(NewValue, Flags);
	}
}

#undef LOCTEXT_NAMESPACE