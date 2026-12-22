// Copyright 2026 kirzo

#include "Facts/KzFactToolbar.h"

#include "Actors/KzWorldSettings.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Facts/KzEditorFacts.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "KzLibEditorStyle.h"
#include "SGameplayTagCombo.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "KzFactToolbar"

/** The developer's own facts, to edit, and those of the open map, to look at. */
class SKzFactList : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SKzFactList) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		ChildSlot
		[
			SNew(SBox)
			.WidthOverride(430.0f)
			.Padding(10.0f, 6.0f)
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 0.0f, 0.0f, 4.0f)
				[
					SNew(SHorizontalBox)
					.ToolTipText(LOCTEXT("AllTooltip", "Turns all your facts on or off at once."))

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(SCheckBox)
						.IsChecked_Lambda([]() { return UKzEditorFacts::Get()->bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
						.OnCheckStateChanged_Lambda([](ECheckBoxState State)
						{
							UKzEditorFacts::Get()->bEnabled = State == ECheckBoxState::Checked;
							UKzEditorFacts::Get()->SaveConfig();
						})
					]

					+ SHorizontalBox::Slot()
					.VAlign(VAlign_Center)
					[
						MakeHeader(LOCTEXT("OwnHeader", "MY FACTS"))
					]
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SAssignNew(RowBox, SVerticalBox)
					.IsEnabled_Lambda([]() { return UKzEditorFacts::Get()->bEnabled; })
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Left)
				[
					SNew(SButton)
					.ButtonStyle(FAppStyle::Get(), "SimpleButton")
					.ContentPadding(FMargin(0.0f, 4.0f))
					.IsEnabled_Lambda([]() { return UKzEditorFacts::Get()->bEnabled; })
					.OnClicked_Lambda([this]()
					{
						AddRow(FGameplayTag(), FKzEditorFact());
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Text(LOCTEXT("AddFact", "+ Add Fact"))
					]
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 4.0f, 0.0f, 8.0f)
				[
					SNew(SSeparator)
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					MakeMapFacts()
				]
			]
		];

		for (const TPair<FGameplayTag, FKzEditorFact>& Pair : UKzEditorFacts::Get()->Facts)
		{
			AddRow(Pair.Key, Pair.Value);
		}
	}

private:
	/** A fact as edited: without a tag until one is picked. */
	struct FRow
	{
		FGameplayTag Tag;
		FKzEditorFact Fact;
	};

	/** In the order of RowBox. */
	TArray<TSharedRef<FRow>> Rows;
	TSharedPtr<SVerticalBox> RowBox;

	static TSharedRef<SWidget> MakeHeader(const FText& Text)
	{
		return SNew(STextBlock)
			.Text(Text)
			.TextStyle(FAppStyle::Get(), "SmallText.Subdued");
	}

	void AddRow(FGameplayTag FactTag, const FKzEditorFact& Fact)
	{
		const TSharedRef<FRow> Row = MakeShared<FRow>(FRow{ FactTag, Fact });
		Rows.Add(Row);

		RowBox->AddSlot()
		.AutoHeight()
		.Padding(0.0f, 2.0f)
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0.0f, 0.0f, 8.0f, 0.0f)
			[
				SNew(SCheckBox)
				.ToolTipText(LOCTEXT("EnabledTooltip", "Whether this fact is applied. Off, it stays in the list."))
				.IsChecked_Lambda([Row]() { return Row->Fact.bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([this, Row](ECheckBoxState State)
				{
					Row->Fact.bEnabled = State == ECheckBoxState::Checked;
					Save();
				})
			]

			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.Padding(0.0f, 0.0f, 8.0f, 0.0f)
			[
				SNew(SGameplayTagCombo)
				.IsEnabled_Lambda([Row]() { return Row->Fact.bEnabled; })
				.Tag_Lambda([Row]() { return Row->Tag; })
				.OnTagChanged_Lambda([this, Row](const FGameplayTag NewTag) { SetRowTag(Row, NewTag); })
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(56.0f)
				[
					SNew(SNumericEntryBox<int32>)
					.IsEnabled_Lambda([Row]() { return Row->Fact.bEnabled; })
					.ToolTipText(LOCTEXT("CountTooltip", "The count the fact is raised to. 0 leaves out one the map gives."))
					.Value_Lambda([Row]() { return TOptional<int32>(Row->Fact.Count); })
					.OnValueChanged_Lambda([this, Row](int32 Count)
					{
						Row->Fact.Count = FMath::Max(Count, 0);
						Save();
					})
				]
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(4.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "SimpleButton")
				.ToolTipText(LOCTEXT("RemoveTooltip", "Removes this fact from the list."))
				.OnClicked_Lambda([this, Row]()
				{
					RemoveRow(Row);
					Save();
					return FReply::Handled();
				})
				[
					SNew(SImage)
					.Image(FAppStyle::GetBrush("Icons.Delete"))
					.ColorAndOpacity(FSlateColor::UseForeground())
				]
			]
		];
	}

	void RemoveRow(const TSharedRef<FRow>& Row)
	{
		const int32 Index = Rows.Find(Row);
		if (Index != INDEX_NONE)
		{
			Rows.RemoveAt(Index);
			RowBox->RemoveSlot(RowBox->GetChildren()->GetChildAt(Index));
		}
	}

	void SetRowTag(const TSharedRef<FRow>& Row, FGameplayTag FactTag)
	{
		// A fact is in the list once: the row it is picked in takes the place of the other.
		const TSharedRef<FRow>* Other = FactTag.IsValid() ? Rows.FindByPredicate([&Row, FactTag](const TSharedRef<FRow>& It) { return It != Row && It->Tag == FactTag; }) : nullptr;
		if (Other)
		{
			RemoveRow(TSharedRef<FRow>(*Other));
		}
		Row->Tag = FactTag;
		Save();
	}

	void Save() const
	{
		UKzEditorFacts* Own = UKzEditorFacts::Get();
		Own->Facts.Reset();
		for (const TSharedRef<FRow>& Row : Rows)
		{
			if (Row->Tag.IsValid())
			{
				Own->Facts.Add(Row->Tag, Row->Fact);
			}
		}
		Own->SaveConfig();
	}

	static TSharedRef<SWidget> MakeMapFacts()
	{
		const UWorld* World = GEditor->GetEditorWorldContext().World();
		const AKzWorldSettings* WorldSettings = World ? Cast<AKzWorldSettings>(World->GetWorldSettings()) : nullptr;

		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 4.0f)
			[
				MakeHeader(FText::Format(LOCTEXT("MapHeader", "FROM THIS LEVEL \u00B7 {0}"), FText::FromString(World ? World->GetMapName() : FString())))
			];

		if (!WorldSettings || WorldSettings->Facts.IsEmpty())
		{
			Box->AddSlot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(LOCTEXT("NoMapFacts", "None"))
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			];
			return Box;
		}

		for (const TPair<FGameplayTag, int32>& Pair : WorldSettings->Facts)
		{
			const FGameplayTag FactTag = Pair.Key;
			const auto FindOwn = [FactTag]()
			{
				const TMap<FGameplayTag, int32> Active = UKzEditorFacts::Get()->GetActive();
				const int32* Count = Active.Find(FactTag);
				return Count ? TOptional<int32>(*Count) : TOptional<int32>();
			};

			Box->AddSlot()
			.AutoHeight()
			.Padding(0.0f, 2.0f)
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot()
				.HAlign(HAlign_Left)
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("MapFact", "{0} = {1}"), FText::FromString(FactTag.ToString()), FText::AsNumber(Pair.Value)))
					.StrikeBrush_Lambda([FindOwn]() { return FindOwn().IsSet() ? FAppStyle::GetBrush("DefaultTextUnderline") : FAppStyle::GetNoBrush(); })
					.ColorAndOpacity_Lambda([FindOwn]() { return FindOwn().IsSet() ? FSlateColor::UseSubduedForeground() : FSlateColor::UseForeground(); })
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(STextBlock)
					.Text_Lambda([FindOwn]()
					{
						const TOptional<int32> Count = FindOwn();
						return Count.IsSet() ? FText::Format(LOCTEXT("OwnWins", "yours: {0}"), FText::AsNumber(Count.GetValue())) : FText::GetEmpty();
					})
					.ColorAndOpacity(FKzLibEditorStyle::Get().GetColor("KzFacts.Color"))
				]
			];
		}
		return Box;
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
		FMenuBuilder MenuBuilder(false, nullptr, nullptr, false, &FCoreStyle::Get(), false);
		MenuBuilder.AddWidget(SNew(SKzFactList), FText::GetEmpty(), true, false);
		return MenuBuilder.MakeWidget();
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