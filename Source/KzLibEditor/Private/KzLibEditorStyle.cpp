// Copyright 2026 kirzo

#include "KzLibEditorStyle.h"

#include "Styling/AppStyle.h"
#include "Styling/SlateTypes.h"
#include "Styling/StyleColors.h"

FKzLibEditorStyle::FKzLibEditorStyle()
	: TKzEditorStyle_Base(FName("KzLibEditorStyle"))
{
	SetupPluginResources(TEXT("KzLib"));

	FSlateColor OutlineColor = FSlateColor(FLinearColor(0.1843f, 0.1843f, 0.1843f, 0.5f));
	FSlateColor OutlineColorSelected = FSlateColor(FLinearColor(0.1843f, 0.1843f, 0.1843f, 1.0f));

	// White line icon for lists, menus, the component tree and the Outliner; colour figure for the Content Browser and Place Actors
	const auto SetIcon = [this](const FName Class, const TCHAR* File)
	{
		Set(FName(*FString::Printf(TEXT("ClassIcon.%s"), *Class.ToString())), new FSlateVectorImageBrush(RootToContentDir(FString(TEXT("Icons/")) + File, TEXT(".svg")), FVector2D(16.0f, 16.0f)));
	};
	const auto SetThumbnail = [this](const FName Class, const TCHAR* File)
	{
		Set(FName(*FString::Printf(TEXT("ClassThumbnail.%s"), *Class.ToString())), new FSlateVectorImageBrush(RootToContentDir(FString(TEXT("Icons/")) + File, TEXT(".svg")), FVector2D(64.0f, 64.0f)));
	};

	// Graph editor toolbar
	Set("KzGraphEditor.Arrange", new FSlateVectorImageBrush(RootToContentDir(TEXT("Icons/Arrange"), TEXT(".svg")), FVector2D(20.0f, 20.0f)));

	SetIcon("KzDatabaseAsset", TEXT("Database"));
	SetThumbnail("KzDatabaseAsset", TEXT("DatabaseColor"));
	SetIcon("KzDatabaseComponent", TEXT("Database"));
	SetIcon("KzShapeComponent", TEXT("Shape"));

	// Shape structs, for the instanced struct picker
	SetIcon("KzShape", TEXT("Shape"));
	SetIcon("KzSphere", TEXT("Sphere"));
	SetIcon("KzBox", TEXT("Box"));
	SetIcon("KzCapsule", TEXT("Capsule"));
	SetIcon("KzCylinder", TEXT("Cylinder"));
	SetIcon("KzCone", TEXT("Cone"));
	SetIcon("KzWedge", TEXT("Wedge"));

	SetIcon("KzSplineActor", TEXT("Spline"));
	SetThumbnail("KzSplineActor", TEXT("SplineColor"));
	SetIcon("KzSplineFollowerComponent", TEXT("SplineFollower"));
	SetIcon("KzSplineMarker", TEXT("SplineMarker"));
	SetThumbnail("KzSplineMarker", TEXT("SplineMarkerColor"));
	SetIcon("KzSplineLimit", TEXT("SplineLimit"));
	SetThumbnail("KzSplineLimit", TEXT("SplineLimitColor"));
	SetIcon("KzAlphaVolume", TEXT("AlphaVolume"));
	SetThumbnail("KzAlphaVolume", TEXT("AlphaVolumeColor"));
	SetIcon("KzStandIn", TEXT("StandIn"));
	SetThumbnail("KzStandIn", TEXT("StandInColor"));
	SetIcon("KzAreaNetwork", TEXT("SplineArea"));
	SetThumbnail("KzAreaNetwork", TEXT("SplineAreaColor"));
	SetIcon("KzSplineAreaComponent", TEXT("SplineArea"));
	SetIcon("KzActorGroup", TEXT("ActorGroup"));
	SetThumbnail("KzActorGroup", TEXT("ActorGroupColor"));
	SetIcon("KzInvisibleWall", TEXT("InvisibleWall"));
	SetThumbnail("KzInvisibleWall", TEXT("InvisibleWallColor"));
	SetIcon("KzFactPreset", TEXT("Facts"));
	SetThumbnail("KzFactPreset", TEXT("FactsColor"));

	// Kz Character in Sequencer. Its overlay has a background, to hide the icon of the character's class under it
	SetIcon("KzCharacterBinding", TEXT("KzCharacterBinding"));
	Set("KzCharacterBinding.Overlay", new FSlateVectorImageBrush(RootToContentDir(TEXT("Icons/KzCharacterBindingOverlay"), TEXT(".svg")), FVector2D(16.0f, 16.0f)));

	// My Facts, in the level editor toolbar
	const FLinearColor FactColor(FColor::FromHex("#5FC4C6"));
	Set("KzFacts.Color", FactColor);
	Set("KzFacts.Badge", new FSlateRoundedBoxBrush(FactColor, 7.0f));
	Set("KzFacts.Menu", new FSlateRoundedBoxBrush(FStyleColors::Panel, 0.0f, FStyleColors::DropdownOutline, 1.0f));
	Set("KzFacts.Card", new FSlateRoundedBoxBrush(FStyleColors::Header, 4.0f));
	Set("KzFacts.CardStripe", new FSlateRoundedBoxBrush(FLinearColor::White, FVector4(4.0f, 0.0f, 0.0f, 4.0f)));
	Set("KzFacts.MapCard", new FSlateRoundedBoxBrush(FStyleColors::Transparent, 4.0f, FStyleColors::Header, 1.0f));
	Set("KzFacts.Stepper", new FSlateRoundedBoxBrush(FStyleColors::Input, 4.0f, FStyleColors::InputOutline, 1.0f));
	Set("KzFacts.Count", FEditableTextBoxStyle(FAppStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox"))
		.SetBackgroundImageNormal(FSlateNoResource())
		.SetBackgroundImageHovered(FSlateNoResource())
		.SetBackgroundImageFocused(FSlateNoResource())
		.SetBackgroundImageReadOnly(FSlateNoResource())
		.SetPadding(FMargin(0.0f)));

	const FSlateVectorImageBrush SwitchOn(RootToContentDir(TEXT("Icons/SwitchOn"), TEXT(".svg")), FVector2D(28.0f, 15.0f));
	const FSlateVectorImageBrush SwitchOff(RootToContentDir(TEXT("Icons/SwitchOff"), TEXT(".svg")), FVector2D(28.0f, 15.0f));
	Set("KzFacts.Switch", FCheckBoxStyle(FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("Checkbox"))
		.SetCheckedImage(SwitchOn)
		.SetCheckedHoveredImage(SwitchOn)
		.SetCheckedPressedImage(SwitchOn)
		.SetUncheckedImage(SwitchOff)
		.SetUncheckedHoveredImage(SwitchOff)
		.SetUncheckedPressedImage(SwitchOff)
		.SetBackgroundImage(FSlateNoResource())
		.SetBackgroundHoveredImage(FSlateNoResource())
		.SetBackgroundPressedImage(FSlateNoResource())
		.SetPadding(FMargin(0.0f)));

	const auto DashedFrame = [this](const FSlateColor& Color)
	{
		return FSlateVectorImageBrush(RootToContentDir(TEXT("Icons/DashedFrame"), TEXT(".svg")), FVector2D(410.0f, 30.0f), Color);
	};
	Set("KzFacts.Add", FButtonStyle(FAppStyle::Get().GetWidgetStyle<FButtonStyle>("SimpleButton"))
		.SetNormal(DashedFrame(FStyleColors::DropdownOutline))
		.SetHovered(DashedFrame(FStyleColors::Hover2))
		.SetPressed(DashedFrame(FStyleColors::Hover2))
		.SetDisabled(DashedFrame(FStyleColors::DropdownOutline))
		.SetNormalPadding(FMargin(0.0f))
		.SetPressedPadding(FMargin(0.0f)));

	Set("Kz.CardBorder", new FSlateRoundedBoxBrush(
		FStyleColors::Header, CoreStyleConstants::InputFocusRadius,
		OutlineColor, CoreStyleConstants::InputFocusThickness));

	Set("Kz.CardBorderSelected", new FSlateRoundedBoxBrush(
		FStyleColors::Select, CoreStyleConstants::InputFocusRadius,
		OutlineColorSelected, CoreStyleConstants::InputFocusThickness));

	Set("Kz.ListRowBorder", new FSlateRoundedBoxBrush(
		FStyleColors::Header, CoreStyleConstants::InputFocusRadius,
		OutlineColor, CoreStyleConstants::InputFocusThickness));

	Set("Kz.ListRowBorderSelected", new FSlateRoundedBoxBrush(
		FStyleColors::Select, CoreStyleConstants::InputFocusRadius,
		OutlineColorSelected, CoreStyleConstants::InputFocusThickness));

	Set("Kz.GroupBorder", new FSlateRoundedBoxBrush(
		FStyleColors::Recessed, CoreStyleConstants::InputFocusRadius));
}