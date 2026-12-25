// Copyright 2026 kirzo

#pragma once

#include "Camera/CameraModifier.h"
#include "Camera/CameraTypes.h"
#include "KzCinematicView.generated.h"

/** What the first local player sees, around a cinematic. */
namespace KzCinematicView
{
	/**
	 * The view travels from the one on screen now to whatever camera is shown from here on, over Seconds, even if that camera moves or changes on the way.
	 * 0 ends the one under way.
	 */
	KZCINEMATICS_API void BlendFromHere(const UObject* WorldContextObject, float Seconds);

	/** Fades picture and sound from where they are to black (To 1), which holds, or back (To 0). */
	KZCINEMATICS_API void Fade(const UObject* WorldContextObject, float To, float Seconds);
}

/** Holds the view a blend starts from. KzCinematicView::BlendFromHere uses it. */
UCLASS(NotBlueprintable, HideDropdown)
class UKzCinematicViewBlend : public UCameraModifier
{
	GENERATED_BODY()

public:
	UKzCinematicViewBlend();

	void Start(float InSeconds);

	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;

private:
	UPROPERTY(Transient)
	FMinimalViewInfo From;

	double StartTime = 0.0;
	float Seconds = 0.0f;

	/** The aspect ratio of the player's part of the screen. */
	float GetScreenAspectRatio() const;
};