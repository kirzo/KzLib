// Copyright 2026 kirzo

#include "Customizations/KzShowUnitsCustomization.h"
#include "Customizations/MathStructCustomizations.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "PropertyHandle.h"

namespace
{
	class FKzShowUnitsCustomization : public FMathStructCustomization
	{
	public:
		static TSharedRef<IPropertyTypeCustomization> MakeInstance() { return MakeShared<FKzShowUnitsCustomization>(); }

	protected:
		virtual void GetSortedChildren(TSharedRef<IPropertyHandle> StructHandle, TArray<TSharedRef<IPropertyHandle>>& OutChildren) override
		{
			// The engine's order for rotators, by axis
			for (const TCHAR* Name : { TEXT("Roll"), TEXT("Pitch"), TEXT("Yaw") })
			{
				if (const TSharedPtr<IPropertyHandle> Child = StructHandle->GetChildHandle(Name))
				{
					OutChildren.Add(Child.ToSharedRef());
				}
			}

			if (OutChildren.IsEmpty())
			{
				FMathStructCustomization::GetSortedChildren(StructHandle, OutChildren);
			}
		}

		virtual TSharedRef<SWidget> MakeChildWidget(TSharedRef<IPropertyHandle>& StructHandle, TSharedRef<IPropertyHandle>& ChildHandle) override
		{
			// The regular number editor reads its units from here, also in the expanded rows
			ChildHandle->SetInstanceMetaData(TEXT("Units"), StructHandle->GetMetaData(TEXT("Units")));
			return ChildHandle->CreatePropertyValueWidget(false);
		}
	};

	class FKzShowUnitsIdentifier : public IPropertyTypeIdentifier
	{
	public:
		virtual bool IsPropertyTypeCustomized(const IPropertyHandle& PropertyHandle) const override { return PropertyHandle.HasMetaData(TEXT("ShowUnits")); }
	};

	const FName ShowUnitsTypes[] = { NAME_Vector, NAME_Rotator };
	TSharedPtr<IPropertyTypeIdentifier> ShowUnitsIdentifier;
}

void KzShowUnits::Register()
{
	ShowUnitsIdentifier = MakeShared<FKzShowUnitsIdentifier>();

	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	for (const FName Type : ShowUnitsTypes)
	{
		PropertyEditor.RegisterCustomPropertyTypeLayout(Type, FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FKzShowUnitsCustomization::MakeInstance), ShowUnitsIdentifier);
	}
}

void KzShowUnits::Unregister()
{
	// Without the identifier, this would remove the engine's customization
	FPropertyEditorModule* PropertyEditor = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor");
	if (PropertyEditor && ShowUnitsIdentifier)
	{
		for (const FName Type : ShowUnitsTypes)
		{
			PropertyEditor->UnregisterCustomPropertyTypeLayout(Type, ShowUnitsIdentifier);
		}
	}
	ShowUnitsIdentifier.Reset();
}