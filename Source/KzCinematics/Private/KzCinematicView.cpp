// Copyright 2026 kirzo

#include "KzCinematicView.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
	APlayerCameraManager* GetViewCameraManager(const UObject* WorldContextObject)
	{
		const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		return Player ? Player->PlayerCameraManager.Get() : nullptr;
	}
}

void KzCinematicView::BlendFromHere(const UObject* WorldContextObject, float Seconds)
{
	APlayerCameraManager* Camera = GetViewCameraManager(WorldContextObject);
	if (!Camera)
	{
		return;
	}

	UKzCinematicViewBlend* Blend = Cast<UKzCinematicViewBlend>(Camera->FindCameraModifierByClass(UKzCinematicViewBlend::StaticClass()));
	if (Seconds <= 0.0f)
	{
		if (Blend)
		{
			Blend->DisableModifier(true);
		}
		return;
	}

	if (!Blend)
	{
		Blend = Cast<UKzCinematicViewBlend>(Camera->AddNewCameraModifier(UKzCinematicViewBlend::StaticClass()));
	}
	if (Blend)
	{
		Blend->Start(Seconds);
	}
}

void KzCinematicView::Fade(const UObject* WorldContextObject, float To, float Seconds)
{
	if (APlayerCameraManager* Camera = GetViewCameraManager(WorldContextObject))
	{
		const float FadedNow = Camera->bEnableFading ? Camera->FadeAmount : 0.0f;
		Camera->StartCameraFade(FadedNow, To, FMath::Max(Seconds, 0.01f), FLinearColor::Black, true, To > 0.0f);
	}
}

UKzCinematicViewBlend::UKzCinematicViewBlend()
{
	// Last, over whatever else moves the camera
	Priority = 255;
}

void UKzCinematicViewBlend::Start(float InSeconds)
{
	From = CameraOwner->GetCameraCacheView();
	StartTime = GetWorld()->GetTimeSeconds();
	Seconds = InSeconds;
	EnableModifier();
}

bool UKzCinematicViewBlend::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	// By time and not by DeltaTime: while the engine blends two cameras, it asks once for each
	const float Progress = FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - StartTime) / Seconds, 0.0f, 1.0f), 2.0f);
	if (Progress >= 1.0f)
	{
		DisableModifier(true);
		return false;
	}

	InOutPOV.Location = FMath::Lerp(From.Location, InOutPOV.Location, Progress);
	InOutPOV.Rotation = From.Rotation + (InOutPOV.Rotation - From.Rotation).GetNormalized() * Progress;
	InOutPOV.FOV = FMath::Lerp(From.FOV, InOutPOV.FOV, Progress);

	// With black bars on one side only, they slide in or out
	if (From.bConstrainAspectRatio || InOutPOV.bConstrainAspectRatio)
	{
		const float ScreenAspectRatio = GetScreenAspectRatio();
		const float FromAspectRatio = From.bConstrainAspectRatio ? From.AspectRatio : ScreenAspectRatio;
		const float ToAspectRatio = InOutPOV.bConstrainAspectRatio ? InOutPOV.AspectRatio : ScreenAspectRatio;
		InOutPOV.AspectRatio = FMath::Lerp(FromAspectRatio, ToAspectRatio, Progress);
		InOutPOV.bConstrainAspectRatio = true;
	}

	InOutPOV.PostProcessBlendWeight *= Progress;
	CameraOwner->AddCachedPPBlend(From.PostProcessSettings, From.PostProcessBlendWeight * (1.0f - Progress), VTBlendOrder_Override);

	// The camera behind may have cut, but the picture goes on
	CameraOwner->bGameCameraCutThisFrame = false;
	return false;
}

float UKzCinematicViewBlend::GetScreenAspectRatio() const
{
	const APlayerController* Player = CameraOwner->GetOwningPlayerController();
	const ULocalPlayer* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
	FVector2D Size = FVector2D::ZeroVector;
	if (LocalPlayer && LocalPlayer->ViewportClient)
	{
		LocalPlayer->ViewportClient->GetViewportSize(Size);
		Size *= LocalPlayer->Size;
	}
	return Size.X > 0.0 && Size.Y > 0.0 ? static_cast<float>(Size.X / Size.Y) : CameraOwner->DefaultAspectRatio;
}