// Copyright 2026 kirzo

#include "Facts/KzFactToolbar.h"

#include "Actors/KzWorldSettings.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Facts/KzEditorFacts.h"
#include "KzLibEditorStyle.h"
#include "SGameplayTagPicker.h"
#include "Styling/AppStyle.h"
#include "Styling/StarshipCoreStyle.h"
#include "Styling/StyleColors.h"
#include "ToolMenus.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "KzFactToolbar"

/** The developer's own facts, to edit, and those the open map gives, to change with one of their own. */
class SKzFactList : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SKzFactList) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		ChildSlot
		[
			SNew(SBorder)
			.BorderImage(FKzLibEditorStyle::Get().GetBrush("KzFacts.Menu"))
			.Padding(10.0f, 9.0f, 10.0f, 10.0f)
			[
				SNew(SBox)
				.WidthOverride(410.0f)
				.MaxDesiredHeight(560.0f)
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 7.0f)
					[
						MakeHeader()
					]

					+ SVerticalBox::Slot()
					[
						SNew(SScrollBox)

						+ SScrollBox::Slot()
						[
							SAssignNew(OwnCards, SVerticalBox)
							.IsEnabled_Static(&SKzFactList::IsOn)
						]

						+ SScrollBox::Slot()
						[
							SNew(SBox)
							.HeightOverride(30.0f)
							[
								MakeAddButton()
							]
						]

						+ SScrollBox::Slot()
						[
							SAssignNew(MapCards, SVerticalBox)
						]
					]
				]
			]
		];

		Refresh();
	}

private:
	TSharedPtr<SVerticalBox> OwnCards;
	TSharedPtr<SVerticalBox> MapCards;
	TSharedPtr<SComboButton> AddButton;

	static bool IsOn()
	{
		return UKzEditorFacts::Get()->bEnabled;
	}

	static FKzEditorFact FindOwn(FGameplayTag FactTag)
	{
		return UKzEditorFacts::Get()->Facts.FindRef(FactTag);
	}

	static void EditOwn(FGameplayTag FactTag, TFunctionRef<void(FKzEditorFact&)> Edit)
	{
		if (FKzEditorFact* Fact = UKzEditorFacts::Get()->Facts.Find(FactTag))
		{
			Edit(*Fact);
			UKzEditorFacts::Get()->SaveConfig();
		}
	}

	static void AddToCount(FGameplayTag FactTag, int32 Delta)
	{
		EditOwn(FactTag, [Delta](FKzEditorFact& Fact) { Fact.Count = FMath::Max(Fact.Count + Delta, 0); });
	}

	void AddOwn(FGameplayTag FactTag, int32 Count)
	{
		UKzEditorFacts* Own = UKzEditorFacts::Get();
		if (FactTag.IsValid() && !Own->Facts.Contains(FactTag))
		{
			Own->Facts.Add(FactTag).Count = Count;
			Own->SaveConfig();
			Refresh();
		}
	}

	void RemoveOwn(FGameplayTag FactTag)
	{
		// Filled again so that the others keep their order
		UKzEditorFacts* Own = UKzEditorFacts::Get();
		const TMap<FGameplayTag, FKzEditorFact> Old = MoveTemp(Own->Facts);
		Own->Facts.Reset();
		for (const TPair<FGameplayTag, FKzEditorFact>& Pair : Old)
		{
			if (Pair.Key != FactTag)
			{
				Own->Facts.Add(Pair.Key, Pair.Value);
			}
		}
		Own->SaveConfig();
		Refresh();
	}

	void Refresh()
	{
		const UWorld* World = GEditor->GetEditorWorldContext().World();
		const AKzWorldSettings* WorldSettings = World ? Cast<AKzWorldSettings>(World->GetWorldSettings()) : nullptr;
		const TMap<FGameplayTag, int32> MapFacts = WorldSettings ? WorldSettings->Facts : TMap<FGameplayTag, int32>();
		const FText MapName = FText::FromString(World ? World->GetMapName() : FString());

		OwnCards->ClearChildren();
		for (const TPair<FGameplayTag, FKzEditorFact>& Pair : UKzEditorFacts::Get()->Facts)
		{
			const int32* MapCount = MapFacts.Find(Pair.Key);
			OwnCards->AddSlot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 5.0f)
			[
				MakeOwnCard(Pair.Key, MapCount ? FText::Format(LOCTEXT("MapCount", "{0}: {1}"), MapName, FText::AsNumber(*MapCount)) : FText::GetEmpty())
			];
		}

		MapCards->ClearChildren();
		for (const TPair<FGameplayTag, int32>& Pair : MapFacts)
		{
			if (UKzEditorFacts::Get()->Facts.Contains(Pair.Key))
			{
				continue;
			}
			if (MapCards->NumSlots() == 0)
			{
				MapCards->AddSlot()
				.AutoHeight()
				.Padding(0.0f, 10.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("MapHeader", "From {0}"), MapName))
					.ColorAndOpacity(FSlateColor::UseSubduedForeground())
				];
			}
			MapCards->AddSlot()
			.AutoHeight()
			.Padding(0.0f, 5.0f, 0.0f, 0.0f)
			[
				MakeMapCard(Pair.Key, Pair.Value)
			];
		}
	}

	static TSharedRef<SWidget> MakeHeader()
	{
		return SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("OwnHeader", "My Facts"))
				.Font(FStyleFonts::Get().NormalBold)
				.ColorAndOpacity(FStyleColors::White)
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SCheckBox)
				.Style(&FKzLibEditorStyle::Get().GetWidgetStyle<FCheckBoxStyle>("KzFacts.Switch"))
				.ToolTipText(LOCTEXT("AllTooltip", "Turns all your facts on or off at once."))
				.IsChecked_Lambda([]() { return IsOn() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([](ECheckBoxState State)
				{
					UKzEditorFacts::Get()->bEnabled = State == ECheckBoxState::Checked;
					UKzEditorFacts::Get()->SaveConfig();
				})
			];
	}

	TSharedRef<SWidget> MakeAddButton()
	{
		return SAssignNew(AddButton, SComboButton)
			.ButtonStyle(&FKzLibEditorStyle::Get().GetWidgetStyle<FButtonStyle>("KzFacts.Add"))
			.HasDownArrow(false)
			.ContentPadding(0.0f)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.IsEnabled_Static(&SKzFactList::IsOn)
			.OnGetMenuContent(this, &SKzFactList::MakePicker)
			.ButtonContent()
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 6.0f, 0.0f)
				[
					SNew(SImage)
					.Image(FAppStyle::GetBrush("Icons.PlusCircle"))
					.ColorAndOpacity(FSlateColor::UseForeground())
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("AddFact", "Add Fact"))
				]
			];
	}

	TSharedRef<SWidget> MakePicker()
	{
		const TSharedRef<SGameplayTagPicker> Picker = SNew(SGameplayTagPicker)
			.ShowMenuItems(true)
			.MultiSelect(false)
			.MaxHeight(350.0f)
			.TagContainers({ FGameplayTagContainer() })
			.OnTagChanged_Lambda([this](const TArray<FGameplayTagContainer>& Picked)
			{
				AddOwn(Picked.IsEmpty() ? FGameplayTag() : Picked[0].First(), 1);
				AddButton->SetIsOpen(false);
			});
		AddButton->SetMenuContentWidgetToFocus(Picker->GetWidgetToFocusOnOpen());
		return Picker;
	}

	/** The last part of the tag, with the rest of it below. */
	static TSharedRef<SWidget> MakeName(FGameplayTag FactTag)
	{
		FString Path;
		FString Leaf = FactTag.ToString();
		FactTag.ToString().Split(TEXT("."), &Path, &Leaf, ESearchCase::CaseSensitive, ESearchDir::FromEnd);

		return SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(FText::FromString(Leaf))
				.Font(FStyleFonts::Get().NormalBold)
				.ColorAndOpacity(FStyleColors::White)
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(FText::FromString(Path))
				.Font(FStyleFonts::Get().Small)
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				.Visibility(Path.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
			];
	}

	TSharedRef<SWidget> MakeOwnCard(FGameplayTag FactTag, const FText& MapCount)
	{
		return SNew(SBox)
			.HeightOverride(42.0f)
			[
				SNew(SBorder)
				.BorderImage(FKzLibEditorStyle::Get().GetBrush("KzFacts.Card"))
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot()
					[
						MakeOwnSwitch(FactTag)
					]

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(8.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(MapCount)
						.ToolTipText(LOCTEXT("MapCountTooltip", "The count the map gives, which yours takes the place of."))
						.ColorAndOpacity(FSlateColor::UseSubduedForeground())
					]

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						MakeStepper(FactTag)
					]

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(6.0f, 0.0f, 0.0f, 0.0f)
					[
						SNew(SButton)
						.ButtonStyle(FAppStyle::Get(), "SimpleButton")
						.ToolTipText(LOCTEXT("RemoveTooltip", "Removes this fact from the list."))
						.OnClicked_Lambda([this, FactTag]()
						{
							RemoveOwn(FactTag);
							return FReply::Handled();
						})
						[
							SNew(SImage)
							.Image(FAppStyle::GetBrush("Icons.Delete"))
							.ColorAndOpacity(FSlateColor::UseForeground())
						]
					]
				]
			];
	}

	/** The stripe and the name of a card: a click turns the fact on or off. */
	static TSharedRef<SWidget> MakeOwnSwitch(FGameplayTag FactTag)
	{
		return SNew(SButton)
			.ButtonStyle(FAppStyle::Get(), "NoBorder")
			.ContentPadding(0.0f)
			.Cursor(EMouseCursor::Hand)
			.ToolTipText(FText::Format(LOCTEXT("SwitchTooltip", "{0}\nClick to turn it on or off. Off, it stays in the list without being applied."), FText::FromString(FactTag.ToString())))
			.OnClicked_Lambda([FactTag]()
			{
				EditOwn(FactTag, [](FKzEditorFact& Fact) { Fact.bEnabled = !Fact.bEnabled; });
				return FReply::Handled();
			})
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(SBox)
					.WidthOverride(4.0f)
					[
						SNew(SImage)
						.Image(FKzLibEditorStyle::Get().GetBrush("KzFacts.CardStripe"))
						.ColorAndOpacity_Lambda([FactTag]() { return FindOwn(FactTag).bEnabled ? FSlateColor(FKzLibEditorStyle::Get().GetColor("KzFacts.Color")) : FSlateColor(FStyleColors::Hover); })
					]
				]

				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				.Padding(10.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::GetNoBrush())
					.Padding(0.0f)
					.ColorAndOpacity_Lambda([FactTag]() { return FLinearColor(1.0f, 1.0f, 1.0f, FindOwn(FactTag).bEnabled ? 1.0f : 0.42f); })
					[
						MakeName(FactTag)
					]
				]
			];
	}

	static TSharedRef<SWidget> MakeStepper(FGameplayTag FactTag)
	{
		const auto MakeStep = [FactTag](const FName Icon, int32 Delta)
		{
			return SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "SimpleButton")
				.ContentPadding(FMargin(3.0f, 2.0f))
				.OnClicked_Lambda([FactTag, Delta]()
				{
					AddToCount(FactTag, Delta);
					return FReply::Handled();
				})
				[
					SNew(SImage)
					.Image(FAppStyle::GetBrush(Icon))
					.DesiredSizeOverride(FVector2D(10.0f, 10.0f))
					.ColorAndOpacity(FSlateColor::UseForeground())
				];
		};

		return SNew(SBorder)
			.BorderImage(FKzLibEditorStyle::Get().GetBrush("KzFacts.Stepper"))
			.Padding(1.0f)
			.IsEnabled_Lambda([FactTag]() { return FindOwn(FactTag).bEnabled; })
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					MakeStep("Icons.Minus", -1)
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SNumericEntryBox<int32>)
					.EditableTextBoxStyle(&FKzLibEditorStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("KzFacts.Count"))
					.Justification(ETextJustify::Center)
					.MinDesiredValueWidth(22.0f)
					.ToolTipText(LOCTEXT("CountTooltip", "The count the fact is raised to. 0 leaves out one the map gives."))
					.Value_Lambda([FactTag]() { return TOptional<int32>(FindOwn(FactTag).Count); })
					.OnValueChanged_Lambda([FactTag](int32 Count)
					{
						EditOwn(FactTag, [Count](FKzEditorFact& Fact) { Fact.Count = FMath::Max(Count, 0); });
					})
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					MakeStep("Icons.Plus", 1)
				]
			];
	}

	TSharedRef<SWidget> MakeMapCard(FGameplayTag FactTag, int32 Count)
	{
		return SNew(SBox)
			.HeightOverride(42.0f)
			[
				SNew(SBorder)
				.BorderImage(FKzLibEditorStyle::Get().GetBrush("KzFacts.MapCard"))
				.Padding(10.0f, 0.0f)
				.VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(0.0f, 0.0f, 10.0f, 0.0f)
					[
						SNew(SImage)
						.Image(FAppStyle::GetBrush("Icons.Level"))
						.ColorAndOpacity(FSlateColor::UseSubduedForeground())
					]

					+ SHorizontalBox::Slot()
					.VAlign(VAlign_Center)
					[
						MakeName(FactTag)
					]

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(10.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(FText::AsNumber(Count))
					]

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(SButton)
						.Text(LOCTEXT("Change", "Change"))
						.ToolTipText(LOCTEXT("ChangeTooltip", "Adds this fact to yours, to give it another count. The map stays as it is."))
						.IsEnabled_Static(&SKzFactList::IsOn)
						.OnClicked_Lambda([this, FactTag, Count]()
						{
							AddOwn(FactTag, Count);
							return FReply::Handled();
						})
					]
				]
			];
	}
};

namespace KzFactToolbarPrivate
{
	const FName OwnerName = TEXT("KzFactToolbar");

	/** The icon, in colour and with how many facts will be applied when there are any. */
	TSharedRef<SWidget> MakeButton(const FToolMenuContext& Context, const FToolMenuCustomWidgetContext& WidgetContext)
	{
		return SNew(SOverlay)
			.Visibility(EVisibility::HitTestInvisible)

			+ SOverlay::Slot()
			.Padding(0.0f, 0.0f, 6.0f, 0.0f)
			[
				SNew(SBox)
				.WidthOverride(20.0f)
				.HeightOverride(20.0f)
				[
					SNew(SImage)
					.Image(FKzLibEditorStyle::Get().GetBrush("ClassIcon.KzFactPreset"))
					.ColorAndOpacity_Lambda([]()
					{
						return UKzEditorFacts::Get()->GetActive().IsEmpty() ? FSlateColor::UseForeground() : FSlateColor(FKzLibEditorStyle::Get().GetColor("KzFacts.Color"));
					})
				]
			]

			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Top)
			[
				SNew(SBox)
				.HeightOverride(14.0f)
				.MinDesiredWidth(14.0f)
				.RenderTransform(FSlateRenderTransform(FVector2f(0.0f, -4.0f)))
				.Visibility_Lambda([]() { return UKzEditorFacts::Get()->GetActive().IsEmpty() ? EVisibility::Hidden : EVisibility::HitTestInvisible; })
				[
					SNew(SBorder)
					.BorderImage(FKzLibEditorStyle::Get().GetBrush("KzFacts.Badge"))
					.Padding(FMargin(3.0f, 0.0f))
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 7))
						.ColorAndOpacity(FLinearColor::Black)
						.Text_Lambda([]() { return FText::AsNumber(UKzEditorFacts::Get()->GetActive().Num()); })
					]
				]
			];
	}

	TSharedRef<SWidget> MakeMenu()
	{
		return SNew(SKzFactList);
	}

	void RegisterMenu()
	{
		FToolMenuOwnerScoped Owner(OwnerName);
		FToolMenuSection& Section = UToolMenus::Get()->ExtendMenu(TEXT("LevelEditor.LevelEditorToolBar.User"))->FindOrAddSection(TEXT("Kz"));
		FToolMenuEntry& Button = Section.AddEntry(FToolMenuEntry::InitComboButton(TEXT("KzFacts"), FUIAction(), FOnGetContent::CreateStatic(&MakeMenu),
			LOCTEXT("Facts", "My Facts"), LOCTEXT("FactsTooltip", "Your own facts, there from the start of any map you play. Only you have them: they are kept in your editor, not in the project."),
			FSlateIcon(FKzLibEditorStyle::Get().GetStyleSetName(), "ClassIcon.KzFactPreset")));
		Button.StyleNameOverride = "CalloutToolbar";
		Button.MakeCustomWidget.BindStatic(&MakeButton);
		Button.InsertPosition = FToolMenuInsert(NAME_None, EToolMenuInsertType::First);
	}
}

void KzFactToolbar::Register()
{
	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&KzFactToolbarPrivate::RegisterMenu));
}

void KzFactToolbar::Unregister()
{
	UToolMenus::UnregisterOwner(KzFactToolbarPrivate::OwnerName);
}

#undef LOCTEXT_NAMESPACE