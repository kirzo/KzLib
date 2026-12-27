// Copyright 2026 kirzo

#include "SKzGraphNode.h"
#include "KzEdGraphNode.h"
#include "KzGraph.h"
#include "KzGraphEditorUtils.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "ScopedTransaction.h"
#include "SGraphPin.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SComboButton.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SKzGraphNode"

namespace
{
	/** A Go To target's icon: a Label's bookmark, an Entry's own. */
	FSlateIcon GetTargetIcon(const UEdGraphNode* Target)
	{
		FLinearColor Tint;
		return Target ? Target->GetIconAndTint(Tint) : FSlateIcon();
	}

	/** A Go To's target, picked on the node among the graph's Labels and Entries, each kind under its heading. */
	TSharedRef<SWidget> MakeGoToBody(UKzEdGraphNode_GoTo& GoTo)
	{
		const TWeakObjectPtr<UKzEdGraphNode_GoTo> Weak(&GoTo);
		auto SetTarget = [Weak](FName Name)
		{
			if (UKzEdGraphNode_GoTo* Node = Weak.Get())
			{
				const FScopedTransaction Transaction(LOCTEXT("SetGoToTarget", "Set Go To Target"));
				Node->Modify();
				Node->Target = Name;
				Node->PostEditChange();
			}
		};

		return SNew(SBox)
			.Padding(FMargin(6.0f, 2.0f, 6.0f, 4.0f))
			[
				SNew(SComboButton)
				.ContentPadding(FMargin(4.0f, 1.0f))
				.OnGetMenuContent_Lambda([Weak, SetTarget]()
				{
					FMenuBuilder Menu(true, nullptr);
					const UKzEdGraphNode_GoTo* Node = Weak.Get();
					const UEdGraph* Graph = Node ? Node->GetGraph() : nullptr;
					TArray<UKzEdGraphNode_Label*> Labels;
					TArray<UKzEdGraphNode*> Entries;
					if (Graph)
					{
						UKzEdGraphNode_GoTo::GetTargets(*Graph, Labels, Entries);
					}

					auto AddTargets = [&Menu, &Weak, &SetTarget](FName Section, const FText& Heading, const auto& Targets)
					{
						Menu.BeginSection(Section, Heading);
						for (const UEdGraphNode* Target : Targets)
						{
							const FName Name = UKzEdGraphNode_GoTo::GetTargetName(*Target);
							if (Name.IsNone())
							{
								continue;
							}
							Menu.AddMenuEntry(FText::FromName(Name), FText::GetEmpty(), GetTargetIcon(Target), FUIAction(
								FExecuteAction::CreateLambda([SetTarget, Name]() { SetTarget(Name); }),
								FCanExecuteAction(),
								FIsActionChecked::CreateLambda([Weak, Name]() { return Weak.IsValid() && Weak->Target == Name; })), NAME_None, EUserInterfaceActionType::RadioButton);
						}
						Menu.EndSection();
					};
					AddTargets(TEXT("Labels"), LOCTEXT("LabelsHeading", "Labels"), Labels);
					AddTargets(TEXT("Entries"), LOCTEXT("EntriesHeading", "Entries"), Entries);
					return Menu.MakeWidget();
				})
				.ButtonContent()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(0.0f, 0.0f, 4.0f, 0.0f)
					[
						SNew(SImage)
						.DesiredSizeOverride(FVector2D(16.0, 16.0))
						.Image_Lambda([Weak]()
						{
							const UEdGraphNode* Target = Weak.IsValid() ? Weak->FindTarget() : nullptr;
							return Target ? GetTargetIcon(Target).GetIcon() : nullptr;
						})
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text_Lambda([Weak]()
						{
							const UKzEdGraphNode_GoTo* Node = Weak.Get();
							return !Node || Node->Target.IsNone() ? LOCTEXT("NoTarget", "Pick a target") : FText::FromName(Node->Target);
						})
						.ColorAndOpacity_Lambda([Weak]()
						{
							const UKzEdGraphNode_GoTo* Node = Weak.Get();
							return Node && !Node->Target.IsNone() && !Node->FindTarget() ? FSlateColor(FLinearColor(1.0f, 0.35f, 0.3f)) : FSlateColor::UseForeground();
						})
					]
				]
			];
	}

	/** Lightens toward white (positive) or darkens toward black (negative) in sRGB, as a designer picks shades. */
	FLinearColor Shade(const FLinearColor& Color, float Amount)
	{
		const FColor SRGB = Color.ToFColor(true);
		auto Channel = [Amount](uint8 Value)
		{
			const float Shaded = Amount >= 0.0f ? Value + (255.0f - Value) * Amount : Value * (1.0f + Amount);
			return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Shaded), 0, 255));
		};
		return FLinearColor(FColor(Channel(SRGB.R), Channel(SRGB.G), Channel(SRGB.B), SRGB.A));
	}

	/** The title band of a vertical node: its color, lighter at the top and darker at the bottom. */
	class SKzGraphTitleBand : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SKzGraphTitleBand) {}
			SLATE_ATTRIBUTE(FSlateColor, Color)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Color = InArgs._Color;
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FLinearColor Base = Color.Get().GetSpecifiedColor() * InWidgetStyle.GetColorAndOpacityTint();
			TArray<FSlateGradientStop> Stops;
			Stops.Emplace(FVector2f(0.0f, 0.0f), Shade(Base, 0.25f));
			Stops.Emplace(FVector2f(0.0f, AllottedGeometry.GetLocalSize().Y), Shade(Base, -0.38f));
			FSlateDrawElement::MakeGradient(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(Stops), Orient_Horizontal, ESlateDrawEffect::None, FVector4f(4.0f, 4.0f, 4.0f, 4.0f));
			return LayerId;
		}

	private:
		TAttribute<FSlateColor> Color;
	};
}

void SKzGraphPin::Construct(const FArguments& InArgs, UEdGraphPin* InPin)
{
	SGraphPinExec::Construct(SGraphPinExec::FArguments(), InPin);

	const UEdGraphNode* Node = InPin->GetOwningNode();
	const UKzGraph* Asset = KzGraphEditor::GetGraphAsset(Node->GetGraph());
	if (!Asset || Asset->GetFlow() != EKzGraphFlow::Vertical)
	{
		return;
	}

	// Vertical flow: the arrow turned to point down along the flow, wires leaving below it and arriving above it.
	const TSharedRef<SWidget> Arrow = SNew(SImage)
		.Image_Lambda([this]() { return GetPinIcon(); })
		.ColorAndOpacity_Lambda([this]() { return GetPinColor(); })
		.RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(90.0f))))
		.RenderTransformPivot(FVector2D(0.5f, 0.5f));
	Arrow->SetCursor(TAttribute<TOptional<EMouseCursor::Type>>::CreateLambda([this]() { return GetPinCursor(); }));
	SetPinImageWidget(Arrow);

	// A lone input or output needs no name; several are told apart by theirs.
	const int32 PinsOnSide = Node->Pins.FilterByPredicate([InPin](const UEdGraphPin* Pin) { return Pin->Direction == InPin->Direction; }).Num();
	TSharedRef<SWidget> Label = SNullWidget::NullWidget;
	if (PinsOnSide > 1)
	{
		Label = SNew(STextBlock)
			.Text_Lambda([this]() { return GetPinLabel(); })
			.TextStyle(FAppStyle::Get(), "Graph.Node.PinName")
			.ColorAndOpacity_Lambda([this]() { return GetPinTextColor(); });
	}

	const bool bInput = InPin->Direction == EGPD_Input;
	SetContent(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		[
			bInput ? Arrow : Label
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		[
			bInput ? Label : Arrow
		]);
}

FSlateColor SKzGraphPin::GetPinColor() const
{
	// A rebuilt node trashes its old pins, whose widgets still paint until the panel catches up.
	const UEdGraphPin* Pin = GetPinObj();
	const UEdGraphNode* Node = Pin && !Pin->IsPendingKill() ? Pin->GetOwningNodeUnchecked() : nullptr;
	const UKzGraph* Asset = Node ? Node->GetTypedOuter<UKzGraph>() : nullptr;
	if (!Asset)
	{
		return SGraphPinExec::GetPinColor();
	}

	const FLinearColor Color = Asset->GetPinColor(Pin->PinType.PinCategory);
	return IsHovered() ? Color : Color * FLinearColor(0.9f, 0.9f, 0.9f, 1.0f);
}

void SKzGraphNode::Construct(const FArguments& InArgs, UKzEdGraphNodeBase* InNode)
{
	GraphNode = InNode;
	SetCursor(EMouseCursor::CardinalCross);
	UpdateGraphNode();
}

void SKzGraphNode::UpdateGraphNode()
{
	const UKzEdGraphNode* Node = Cast<UKzEdGraphNode>(GraphNode);
	FixedWidth = Node ? KzGraphEditor::GetNodeWidth(*Node) : 0.0f;

	if (!IsVertical())
	{
		SGraphNode::UpdateGraphNode();
		return;
	}

	InputPins.Empty();
	OutputPins.Empty();
	RightNodeBox.Reset();
	LeftNodeBox.Reset();
	SetupErrorReporting();

	const TSharedPtr<SNodeTitle> NodeTitle = SNew(SNodeTitle, GraphNode);

	// A side without pins takes no room, so the title band can be the top or the bottom of the node.
	const bool bHasInputs = GraphNode->Pins.ContainsByPredicate([](const UEdGraphPin* Pin) { return Pin->Direction == EGPD_Input; });
	const bool bHasOutputs = GraphNode->Pins.ContainsByPredicate([](const UEdGraphPin* Pin) { return Pin->Direction == EGPD_Output; });

	GetOrAddSlot(ENodeZone::Center)
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Center)
	[
		SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("Graph.Node.Body"))
		.Padding(0.0f)
		[
			SNew(SBox)
			.MinDesiredWidth(KzGraphEditor::VerticalNodeWidth)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(bHasInputs ? FMargin(4.0f, 2.0f) : FMargin(0.0f))
				[
					SAssignNew(TopPinBox, SHorizontalBox)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(2.0f)
				[
					SNew(SBox)
					.MaxDesiredWidth(KzGraphEditor::VerticalNodeWidth - 4.0f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()
						[
							SNew(SKzGraphTitleBand)
							.Color(this, &SKzGraphNode::GetBodyColor)
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.Padding(FMargin(10.0f, 4.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot()
							.AutoWidth()
							.VAlign(VAlign_Center)
							.Padding(0.0f, 0.0f, 4.0f, 0.0f)
							[
								CreateIconWidget()
							]
							+ SHorizontalBox::Slot()
							.FillWidth(1.0f)
							.VAlign(VAlign_Center)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot()
								.AutoHeight()
								.HAlign(HAlign_Center)
								[
									CreateTitleWidget(NodeTitle)
								]
								+ SVerticalBox::Slot()
								.AutoHeight()
								.HAlign(HAlign_Center)
								[
									NodeTitle.ToSharedRef()
								]
							]
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					MakeBody()
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(bHasOutputs ? FMargin(4.0f, 2.0f) : FMargin(0.0f))
				[
					SAssignNew(BottomPinBox, SHorizontalBox)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					ErrorReporting->AsWidget()
				]
			]
		]
	];

	CreatePinWidgets();
}

void SKzGraphNode::AddPin(const TSharedRef<SGraphPin>& PinToAdd)
{
	if (!IsVertical())
	{
		SGraphNode::AddPin(PinToAdd);
		return;
	}

	PinToAdd->SetOwner(SharedThis(this));
	const bool bInput = PinToAdd->GetDirection() == EGPD_Input;
	(bInput ? TopPinBox : BottomPinBox)->AddSlot()
	.AutoWidth()
	.Padding(4.0f, 0.0f)
	[
		PinToAdd
	];
	(bInput ? InputPins : OutputPins).Add(PinToAdd);
}

TSharedPtr<SGraphPin> SKzGraphNode::CreatePinWidget(UEdGraphPin* Pin) const
{
	return SNew(SKzGraphPin, Pin);
}

FVector2D SKzGraphNode::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	FVector2D Size = SGraphNode::ComputeDesiredSize(LayoutScaleMultiplier);
	if (FixedWidth > 0.0f)
	{
		Size.X = FixedWidth;
	}
	return Size;
}

void SKzGraphNode::CreateBelowPinControls(TSharedPtr<SVerticalBox> MainBox)
{
	MainBox->AddSlot()
	.AutoHeight()
	[
		MakeBody()
	];
}

TSharedRef<SWidget> SKzGraphNode::CreateTitleWidget(TSharedPtr<SNodeTitle> InNodeTitle)
{
	const float Cell = SNodePanel::GetSnapGridSize();
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SBox)
			.MinDesiredHeight(Cell)
			.VAlign(VAlign_Center)
			[
				SGraphNode::CreateTitleWidget(InNodeTitle)
			]
		];

	const UKzEdGraphNodeBase* Node = Cast<UKzEdGraphNodeBase>(GraphNode);
	const FText Subtitle = Node ? Node->GetSubtitle() : FText::GetEmpty();
	if (!Subtitle.IsEmpty())
	{
		Lines->AddSlot()
		.AutoHeight()
		.HAlign(IsVertical() ? HAlign_Center : HAlign_Left)
		[
			SNew(SBox)
			.HeightOverride(Cell)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.TextStyle(FAppStyle::Get(), "Graph.Node.NodeTitleExtraLines")
				.Text(Subtitle)
				.ToolTipText(Subtitle)
				.OverflowPolicy(ETextOverflowPolicy::MiddleEllipsis)
			]
		];
	}
	return Lines;
}

TSharedRef<SWidget> SKzGraphNode::MakeBody() const
{
	if (UKzEdGraphNode_GoTo* GoTo = Cast<UKzEdGraphNode_GoTo>(GraphNode))
	{
		return MakeGoToBody(*GoTo);
	}

	const UKzEdGraphNode* Node = Cast<UKzEdGraphNode>(GraphNode);
	const TSharedPtr<SWidget> Body = Node ? KzGraphEditor::MakeNodeBody(*Node) : nullptr;
	return Body.IsValid() ? Body.ToSharedRef() : SNullWidget::NullWidget;
}

bool SKzGraphNode::IsVertical() const
{
	const UKzGraph* Asset = GraphNode ? KzGraphEditor::GetGraphAsset(GraphNode->GetGraph()) : nullptr;
	return Asset && Asset->GetFlow() == EKzGraphFlow::Vertical;
}

FSlateColor SKzGraphNode::GetBodyColor() const
{
	return GraphNode ? GraphNode->GetNodeTitleColor() : FLinearColor::Gray;
}

#undef LOCTEXT_NAMESPACE