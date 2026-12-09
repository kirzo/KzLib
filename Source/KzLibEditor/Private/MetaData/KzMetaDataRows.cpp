// Copyright 2026 kirzo

#include "MetaData/KzMetaDataRows.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "GameplayTagContainer.h"
#include "HAL/PlatformApplicationMisc.h"
#include "IDetailGroup.h"
#include "MetaData/KzMetaDataTarget.h"
#include "PropertyCustomizationHelpers.h"
#include "SGameplayTagCombo.h"
#include "SGameplayTagContainerCombo.h"
#include "ScopedTransaction.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Styling/AppStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "KzMetaDataRows"

namespace
{
	using FTargetRef = TSharedRef<FKzMetaDataTarget>;
	using FKeyRef = TSharedRef<const FKzMetaDataKey>;

	/** Where rows go: a category, or a group inside one. */
	struct FRowParent
	{
		IDetailCategoryBuilder* Category = nullptr;
		IDetailGroup* Group = nullptr;

		FDetailWidgetRow& AddRow(const FText& FilterText) const
		{
			return Group ? Group->AddWidgetRow().FilterString(FilterText) : Category->AddCustomRow(FilterText);
		}

		IDetailGroup& AddGroup(FName Name, const FText& DisplayName) const
		{
			return Group ? Group->AddGroup(Name, DisplayName) : Category->AddGroup(Name, DisplayName);
		}
	};

	TArray<const FKzMetaDataKey*> GetKeys(EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, const FKzMetaDataKeyFilter& Filter)
	{
		TArray<const FKzMetaDataKey*> Keys;
		TSet<FName> Added;
		auto TryAdd = [&](const FKzMetaDataKey& Key)
		{
			if (!Key.Key.IsNone() && Key.bVariableSection == Filter.bVariableSection && !Added.Contains(Key.Key) && Key.AppliesTo(Usage, Property, Blueprint))
			{
				Added.Add(Key.Key);
				Keys.Add(&Key);
			}
		};

		// The settings first: a project can adjust a plugin's key by adding one of the same name
		if (Filter.bSettingsKeys)
		{
			for (const FKzMetaDataKey& Key : UKzMetaDataSettings::Get()->Keys)
			{
				TryAdd(Key);
			}
		}
		for (const TPair<FName, FKzMetaDataKey>& Pair : UKzMetaDataSettings::GetRegisteredKeys())
		{
			TryAdd(Pair.Value);
		}

		// Loose keys first, then the groups
		Keys.StableSort([](const FKzMetaDataKey& A, const FKzMetaDataKey& B)
		{
			return A.Group < B.Group;
		});
		return Keys;
	}

	void Write(const FKzMetaDataTarget& Target, FName Key, const FString* Value)
	{
		const TOptional<FString> Current = Target.GetValue(Key);
		const bool bUnchanged = Value ? Current.IsSet() && Current->Equals(*Value, ESearchCase::CaseSensitive) : !Current.IsSet();
		if (Target.IsReadOnly() || bUnchanged)
		{
			return;
		}

		const FScopedTransaction Transaction(Value ? LOCTEXT("SetMetaData", "Set Meta Data") : LOCTEXT("RemoveMetaData", "Remove Meta Data"));
		Target.SetValue(Key, Value);
	}

	bool IsKeyShown(const FKzMetaDataKey& Key, const TMap<FName, FString>& Values)
	{
		if (Values.Contains(Key.Key))
		{
			return true;
		}

		if (!Key.RequiredKey.IsNone() && !Values.Contains(Key.RequiredKey))
		{
			return false;
		}

		return !Key.IncompatibleKeys.ContainsByPredicate([&Values](FName Other)
		{
			return Values.Contains(Other);
		});
	}

	/** The value to paste for this key: Key="Value" as a row copies it, or a bare value. */
	TOptional<FString> ParseClipboard(const FKzMetaDataKey& Key, FString Text)
	{
		Text.TrimStartAndEndInline();

		FString Left, Right;
		if (Text.Split(TEXT("="), &Left, &Right))
		{
			Right.TrimStartAndEndInline();
			if (Right.Len() >= 2 && Right.StartsWith(TEXT("\"")) && Right.EndsWith(TEXT("\"")))
			{
				if (FName(*Left.TrimEnd()) != Key.Key)
				{
					return {};
				}
				Text = Right.Mid(1, Right.Len() - 2).ReplaceEscapedCharWithChar();
			}
		}

		auto ValidIf = [&Text](bool bValid)
		{
			return bValid ? TOptional<FString>(Text) : TOptional<FString>();
		};

		switch (Key.Type)
		{
		case EKzMetaDataValueType::Flag:
			return FString();
		case EKzMetaDataValueType::Bool:
			Text.ToLowerInline();
			return ValidIf(Text == TEXT("true") || Text == TEXT("false"));
		case EKzMetaDataValueType::Int:
			return ValidIf(Text.IsNumeric() && !Text.Contains(TEXT(".")));
		case EKzMetaDataValueType::Float:
			return ValidIf(Text.IsNumeric());
		case EKzMetaDataValueType::ValueList:
			return ValidIf(Key.Values.Contains(Text));
		default:
			return ValidIf(!Text.IsEmpty());
		}
	}

	FString ToMetaString(int32 Value) { return FString::FromInt(Value); }
	FString ToMetaString(double Value) { return FString::SanitizeFloat(Value); }

	template <typename T>
	TSharedRef<SWidget> MakeNumberWidget(const FTargetRef& Target, const FKeyRef& Key)
	{
		auto Limit = [](double Value)
		{
			return TOptional<T>(T(FMath::Clamp(Value, double(TNumericLimits<T>::Lowest()), double(TNumericLimits<T>::Max()))));
		};

		const FName Name = Key->Key;

		// While spinning it shows the dragged value, written once on release
		const TSharedRef<TOptional<T>> Dragged = MakeShared<TOptional<T>>();

		// Unset, a spinning box shows a bare text field without background: this border stands in for it
		const FSlateBrush* EmptyBrush = Key->bSlider ? &FAppStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox").BackgroundImageNormal : FStyleDefaults::GetNoBrush();

		return SNew(SBorder)
			.Padding(0.f)
			.BorderImage_Lambda([Target, Name, EmptyBrush]
			{
				return Target->GetValue(Name).IsSet() ? FStyleDefaults::GetNoBrush() : EmptyBrush;
			})
			[
				SNew(SNumericEntryBox<T>)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.AllowSpin(Key->bSlider)
				.MinValue(Limit(Key->Min))
				.MaxValue(Limit(Key->Max))
				.MinSliderValue(Limit(Key->SliderMin))
				.MaxSliderValue(Limit(Key->SliderMax))
				.UndeterminedString(FText::GetEmpty())
				.Value_Lambda([Target, Name, Dragged]() -> TOptional<T>
				{
					if (Dragged->IsSet())
					{
						return *Dragged;
					}

					const TOptional<FString> Value = Target->GetValue(Name);
					if (!Value.IsSet())
					{
						return {};
					}

					T Number{};
					LexFromString(Number, **Value);
					return Number;
				})
				.OnValueChanged_Lambda([Dragged](T Value)
				{
					*Dragged = Value;
				})
				.OnValueCommitted_Lambda([Target, Name, Dragged](T Value, ETextCommit::Type)
				{
					Dragged->Reset();
					const FString Text = ToMetaString(Value);
					Write(*Target, Name, &Text);
				})
			];
	}

	TSharedRef<SWidget> MakeValueWidget(const FTargetRef& Target, const FKeyRef& Key)
	{
		const FName Name = Key->Key;
		auto GetText = [Target, Name]
		{
			return Target->GetValue(Name).Get(FString());
		};

		switch (Key->Type)
		{
		case EKzMetaDataValueType::Flag:
			return SNew(SCheckBox)
				.IsChecked_Lambda([Target, Name]
				{
					return Target->GetValue(Name).IsSet() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
				})
				.OnCheckStateChanged_Lambda([Target, Name](ECheckBoxState State)
				{
					const FString Empty;
					Write(*Target, Name, State == ECheckBoxState::Checked ? &Empty : nullptr);
				});

		case EKzMetaDataValueType::Bool:
			return SNew(SCheckBox)
				.IsChecked_Lambda([Target, Name]
				{
					const TOptional<FString> Value = Target->GetValue(Name);
					return !Value.IsSet() ? ECheckBoxState::Undetermined : FCString::ToBool(**Value) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
				})
				.OnCheckStateChanged_Lambda([Target, Name](ECheckBoxState State)
				{
					const FString Value = State == ECheckBoxState::Checked ? TEXT("true") : TEXT("false");
					Write(*Target, Name, &Value);
				});

		case EKzMetaDataValueType::Int:
			return MakeNumberWidget<int32>(Target, Key);

		case EKzMetaDataValueType::Float:
			return MakeNumberWidget<double>(Target, Key);

		case EKzMetaDataValueType::Tag:
			return SNew(SGameplayTagCombo)
				.Tag_Lambda([GetText]
				{
					return FGameplayTag::RequestGameplayTag(FName(*GetText()), false);
				})
				.OnTagChanged_Lambda([Target, Name](const FGameplayTag Tag)
				{
					const FString Value = Tag.ToString();
					Write(*Target, Name, Tag.IsValid() ? &Value : nullptr);
				});

		case EKzMetaDataValueType::TagContainer:
			return SNew(SGameplayTagContainerCombo)
				.TagContainer_Lambda([GetText]
				{
					TArray<FString> TagNames;
					GetText().ParseIntoArray(TagNames, TEXT(","));

					FGameplayTagContainer Tags;
					for (const FString& TagName : TagNames)
					{
						const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagName.TrimStartAndEnd()), false);
						if (Tag.IsValid())
						{
							Tags.AddTag(Tag);
						}
					}
					return Tags;
				})
				.OnTagContainerChanged_Lambda([Target, Name](const FGameplayTagContainer& Tags)
				{
					const FString Value = FString::JoinBy(Tags.GetGameplayTagArray(), TEXT(","), [](const FGameplayTag& Tag)
					{
						return Tag.ToString();
					});
					Write(*Target, Name, Value.IsEmpty() ? nullptr : &Value);
				});

		case EKzMetaDataValueType::ValueList:
		{
			const TSharedRef<TArray<TSharedPtr<FString>>> Options = MakeShared<TArray<TSharedPtr<FString>>>();
			for (const FString& Option : Key->Values)
			{
				Options->Add(MakeShared<FString>(Option));
			}

			return SNew(SComboBox<TSharedPtr<FString>>)
				.OptionsSource(&Options.Get())
				.OnGenerateWidget_Lambda([Options](TSharedPtr<FString> Option) -> TSharedRef<SWidget>
				{
					return SNew(STextBlock)
						.Text(FText::FromString(*Option))
						.Font(IDetailLayoutBuilder::GetDetailFont());
				})
				.OnSelectionChanged_Lambda([Target, Name](TSharedPtr<FString> Option, ESelectInfo::Type SelectInfo)
				{
					if (Option && SelectInfo != ESelectInfo::Direct)
					{
						Write(*Target, Name, Option.Get());
					}
				})
				[
					SNew(STextBlock)
					.Text_Lambda([GetText] { return FText::FromString(GetText()); })
					.Font(IDetailLayoutBuilder::GetDetailFont())
				];
		}

		default:
			return SNew(SEditableTextBox)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.Text_Lambda([GetText] { return FText::FromString(GetText()); })
				.OnTextCommitted_Lambda([Target, Name](const FText& Text, ETextCommit::Type)
				{
					const FString Value = Text.ToString();
					Write(*Target, Name, Value.IsEmpty() ? nullptr : &Value);
				});
		}
	}

	TSharedRef<SWidget> MakeRemoveButton(const FTargetRef& Target, FName Name, const TFunction<void()>& OnRemoved = nullptr)
	{
		return SNew(SBox)
			.Visibility_Lambda([Target, Name]
			{
				const bool bRemovable = Target->IsOwnValue ? Target->IsOwnValue(Name) : Target->GetValue(Name).IsSet();
				return bRemovable ? EVisibility::Visible : EVisibility::Hidden;
			})
			[
				PropertyCustomizationHelpers::MakeClearButton(FSimpleDelegate::CreateLambda([Target, Name, OnRemoved]
				{
					Write(*Target, Name, nullptr);
					if (OnRemoved)
					{
						OnRemoved();
					}
				}), LOCTEXT("RemoveKey", "Remove this key"))
			];
	}

	void AddKeyRow(const FRowParent& Parent, const FTargetRef& Target, const FKzMetaDataKey& KeyDef)
	{
		// A copy: editing the settings while the panel is open must not leave the rows pointing into them
		const FKeyRef Key = MakeShared<FKzMetaDataKey>(KeyDef);
		const FName Name = Key->Key;
		const bool bCheckBox = Key->Type == EKzMetaDataValueType::Flag || Key->Type == EKzMetaDataValueType::Bool;

		FDetailWidgetRow& Row = Parent.AddRow(Key->GetFilterText());
		Row.NameContent()
		[
			SNew(STextBlock)
			.Text(Key->GetDisplayText())
			.ToolTipText(Key->GetToolTipText())
			.Font(IDetailLayoutBuilder::GetDetailFont())
		];

		TSharedRef<SHorizontalBox> Value = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			.HAlign(bCheckBox ? HAlign_Left : HAlign_Fill)
			.VAlign(VAlign_Center)
			[
				MakeValueWidget(Target, Key)
			];

		// Unchecking already removes a flag
		if (Key->Type != EKzMetaDataValueType::Flag)
		{
			Value->AddSlot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(2.f, 0.f)
			[
				MakeRemoveButton(Target, Name)
			];
		}

		Row.ValueContent()[Value];
		if (Key->Type == EKzMetaDataValueType::Flag && Target->IsOwnValue)
		{
			// An override can't take away a flag it inherits: the property keeps it
			Row.IsEnabled(TAttribute<bool>::CreateLambda([Target, Name]
			{
				return Target->IsOwnValue(Name) || !Target->GetValue(Name).IsSet();
			}));
		}
		else
		{
			Row.IsEnabled(!Target->IsReadOnly());
		}

		Row.CopyAction(FUIAction(
			FExecuteAction::CreateLambda([Target, Name]
			{
				if (const TOptional<FString> Current = Target->GetValue(Name))
				{
					FPlatformApplicationMisc::ClipboardCopy(*FString::Printf(TEXT("%s=\"%s\""), *Name.ToString(), *Current->ReplaceCharWithEscapedChar()));
				}
			}),
			FCanExecuteAction::CreateLambda([Target, Name]
			{
				return Target->GetValue(Name).IsSet();
			})));

		Row.PasteAction(FUIAction(
			FExecuteAction::CreateLambda([Target, Key]
			{
				FString Clipboard;
				FPlatformApplicationMisc::ClipboardPaste(Clipboard);
				if (const TOptional<FString> Pasted = ParseClipboard(*Key, Clipboard))
				{
					Write(*Target, Key->Key, &Pasted.GetValue());
				}
			}),
			FCanExecuteAction::CreateLambda([Target]
			{
				return !Target->IsReadOnly();
			})));

		if (!Key->RequiredKey.IsNone() || !Key->IncompatibleKeys.IsEmpty())
		{
			Row.Visibility(TAttribute<EVisibility>::CreateLambda([Target, Key]
			{
				return IsKeyShown(*Key, Target->GetValues()) ? EVisibility::Visible : EVisibility::Collapsed;
			}));
		}
	}

	/** Every key as text, and a row to add one. */
	void AddRawRows(const FRowParent& Parent, const FTargetRef& Target, const TFunction<void()>& Refresh)
	{
		IDetailGroup& Group = Parent.AddGroup(TEXT("Raw"), LOCTEXT("Raw", "Raw"));

		TArray<FName> Names;
		Target->GetValues().GetKeys(Names);
		Names.Sort(FNameLexicalLess());

		for (const FName Name : Names)
		{
			Group.AddWidgetRow()
			.FilterString(FText::FromName(Name))
			.IsEnabled(!Target->IsReadOnly())
			.NameContent()
			[
				SNew(SEditableTextBox)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.Text(FText::FromName(Name))
				.OnTextCommitted_Lambda([Target, Name, Refresh](const FText& Text, ETextCommit::Type)
				{
					const FName NewName(*Text.ToString().TrimStartAndEnd());
					const TOptional<FString> Current = Target->GetValue(Name);
					if (NewName.IsNone() || NewName == Name || !Current.IsSet() || Target->GetValue(NewName).IsSet())
					{
						return;
					}

					const FScopedTransaction Transaction(LOCTEXT("RenameMetaData", "Rename Meta Data"));
					Target->SetValue(Name, nullptr);
					Target->SetValue(NewName, &Current.GetValue());
					Refresh();
				})
			]
			.ValueContent()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				.VAlign(VAlign_Center)
				[
					SNew(SEditableTextBox)
					.Font(IDetailLayoutBuilder::GetDetailFont())
					.Text_Lambda([Target, Name] { return FText::FromString(Target->GetValue(Name).Get(FString())); })
					.OnTextCommitted_Lambda([Target, Name](const FText& Text, ETextCommit::Type)
					{
						const FString Value = Text.ToString();
						Write(*Target, Name, &Value);
					})
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(2.f, 0.f)
				[
					MakeRemoveButton(Target, Name, Refresh)
				]
			];
		}

		if (Target->IsReadOnly())
		{
			return;
		}

		Group.AddWidgetRow()
		.FilterString(LOCTEXT("AddKey", "Add Key"))
		.NameContent()
		[
			SNew(SEditableTextBox)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.HintText(LOCTEXT("NewKey", "New key"))
			.OnTextCommitted_Lambda([Target, Refresh](const FText& Text, ETextCommit::Type CommitType)
			{
				const FName NewName(*Text.ToString().TrimStartAndEnd());
				if (CommitType == ETextCommit::OnCleared || NewName.IsNone() || Target->GetValue(NewName).IsSet())
				{
					return;
				}

				const FString Empty;
				Write(*Target, NewName, &Empty);
				Refresh();
			})
		];
	}

	FRowParent GetGroup(const FRowParent& Root, const FString& Path, TMap<FString, IDetailGroup*>& Groups)
	{
		if (Path.IsEmpty())
		{
			return Root;
		}

		if (IDetailGroup* const* Found = Groups.Find(Path))
		{
			return { nullptr, *Found };
		}

		FString ParentPath, Name = Path;
		Path.Split(TEXT("|"), &ParentPath, &Name, ESearchCase::CaseSensitive, ESearchDir::FromEnd);

		IDetailGroup& Group = GetGroup(Root, ParentPath, Groups).AddGroup(FName(*Path), FText::FromString(Name));
		Groups.Add(Path, &Group);
		return { nullptr, &Group };
	}

	bool HasRawRows(const FKzMetaDataKeyFilter& Filter)
	{
		return Filter.bSettingsKeys && !Filter.bVariableSection && UKzMetaDataSettings::Get()->bRawEditor;
	}

	void BuildRows(const FRowParent& Root, const FTargetRef& Target, EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, const TFunction<void()>& Refresh, const FKzMetaDataKeyFilter& Filter)
	{
		TMap<FString, IDetailGroup*> Groups;
		for (const FKzMetaDataKey* Key : GetKeys(Usage, Property, Blueprint, Filter))
		{
			AddKeyRow(GetGroup(Root, Key->Group, Groups), Target, *Key);
		}

		if (HasRawRows(Filter))
		{
			AddRawRows(Root, Target, Refresh);
		}
	}
}

bool FKzMetaDataRows::HasRows(EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, const FKzMetaDataKeyFilter& Filter)
{
	return HasRawRows(Filter) || !GetKeys(Usage, Property, Blueprint, Filter).IsEmpty();
}

void FKzMetaDataRows::Build(const TSharedRef<FKzMetaDataTarget>& Target, EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, IDetailCategoryBuilder& Category, const TFunction<void()>& Refresh, const FKzMetaDataKeyFilter& Filter)
{
	BuildRows({ &Category, nullptr }, Target, Usage, Property, Blueprint, Refresh, Filter);
}

void FKzMetaDataRows::Build(const TSharedRef<FKzMetaDataTarget>& Target, EKzMetaDataUsage Usage, const FProperty* Property, const UBlueprint* Blueprint, IDetailGroup& Group, const TFunction<void()>& Refresh, const FKzMetaDataKeyFilter& Filter)
{
	BuildRows({ nullptr, &Group }, Target, Usage, Property, Blueprint, Refresh, Filter);
}

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKzMetaDataKeyTest, "KzLib.MetaData.Keys", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKzMetaDataKeyTest::RunTest(const FString& Parameters)
{
	FKzMetaDataKey Clamp;
	Clamp.Key = TEXT("ClampMin");
	Clamp.Type = EKzMetaDataValueType::Float;
	TestEqual(TEXT("Copied pair"), ParseClipboard(Clamp, TEXT("ClampMin=\"0.5\"")).Get(FString()), FString(TEXT("0.5")));
	TestFalse(TEXT("Pair of another key"), ParseClipboard(Clamp, TEXT("UIMin=\"0.5\"")).IsSet());
	TestEqual(TEXT("Bare value"), ParseClipboard(Clamp, TEXT(" 2 ")).Get(FString()), FString(TEXT("2")));
	TestFalse(TEXT("Not a number"), ParseClipboard(Clamp, TEXT("abc")).IsSet());

	FKzMetaDataKey Condition;
	Condition.Key = TEXT("EditCondition");
	Condition.Type = EKzMetaDataValueType::String;
	TestEqual(TEXT("Quotes and equals inside"), ParseClipboard(Condition, TEXT("EditCondition=\"Mode == \\\"A\\\"\"")).Get(FString()), FString(TEXT("Mode == \"A\"")));
	TestEqual(TEXT("Bare condition"), ParseClipboard(Condition, TEXT("Mode == EMode::A")).Get(FString()), FString(TEXT("Mode == EMode::A")));

	// Type filtering, on the settings' own properties
	const FProperty* KeysProperty = FindFProperty<FProperty>(UKzMetaDataSettings::StaticClass(), GET_MEMBER_NAME_CHECKED(UKzMetaDataSettings, Keys));
	const FProperty* BoolProperty = FindFProperty<FProperty>(UKzMetaDataSettings::StaticClass(), GET_MEMBER_NAME_CHECKED(UKzMetaDataSettings, bVariables));

	FKzMetaDataKey Title;
	Title.Types = { FKzTypeDef(EPropertyBagPropertyType::Struct) };
	Title.Containers = int32(EKzMetaDataContainers::Array);
	TestTrue(TEXT("Any struct, in an array"), Title.AppliesTo(EKzMetaDataUsage::Variables, KeysProperty, nullptr));
	TestFalse(TEXT("Not a bool"), Title.AppliesTo(EKzMetaDataUsage::Variables, BoolProperty, nullptr));
	TestFalse(TEXT("Not on functions"), Title.AppliesTo(EKzMetaDataUsage::Functions, KeysProperty, nullptr));

	Title.Containers = int32(EKzMetaDataContainers::Single);
	TestFalse(TEXT("Not in a container it doesn't accept"), Title.AppliesTo(EKzMetaDataUsage::Variables, KeysProperty, nullptr));
	return true;
}

#endif

#undef LOCTEXT_NAMESPACE