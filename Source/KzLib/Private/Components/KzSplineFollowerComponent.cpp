// Copyright 2026 kirzo

#include "Components/KzSplineFollowerComponent.h"
#include "Actors/KzSplineLimit.h"
#include "Actors/KzSplineMarker.h"
#include "Components/SplineComponent.h"
#include "Core/KzRegistrySubsystem.h"
#include "Core/KzTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

namespace
{
	/** How far short of a limit the follower stops, so it stays on its side and can still move away. */
	constexpr float LimitMargin = 0.1f;

	/** How close to a stop counts as on it. */
	constexpr float StopTolerance = 0.01f;
}

UKzSplineFollowerComponent::UKzSplineFollowerComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	SetAutoActivate(false);

	SetIsReplicatedByDefault(true);
}

void UKzSplineFollowerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UKzSplineFollowerComponent, Speed);
	DOREPLIFETIME(UKzSplineFollowerComponent, CurrentDistance);
}

void UKzSplineFollowerComponent::OnRegister()
{
	// A projecting follower tracks something that moves during the frame, so it goes after movement.
	if (Mode == EKzSplineFollowMode::Projection)
	{
		SetTickGroup(TG_PostPhysics);
	}

	Super::OnRegister();

	bTickInEditor = bShouldTickInEditor;
	InitializeReferences();

	// Markers placed in the editor look here for the splines in use.
	if (UKzRegistrySubsystem* Registry = UKzRegistrySubsystem::Get(this))
	{
		Registry->Register(this);
	}
}

void UKzSplineFollowerComponent::OnUnregister()
{
	if (UKzRegistrySubsystem* Registry = UKzRegistrySubsystem::Get(this))
	{
		Registry->Unregister(this);
	}

	Super::OnUnregister();
}

void UKzSplineFollowerComponent::BeginPlay()
{
	Super::BeginPlay();
	InitializeReferences();
}

void UKzSplineFollowerComponent::InitializeReferences()
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	UpdatedComponent = TargetComponentRef.GetComponent(this);
	if (!UpdatedComponent)
	{
		UpdatedComponent = Owner->GetRootComponent();
	}

	const USplineComponent* OldSpline = SplineComponent;

	SplineComponent = SplineComponentRef.GetComponent<USplineComponent>(this);
	if (!SplineComponent)
	{
		SplineComponent = Owner->FindComponentByClass<USplineComponent>();
	}

	if (SplineComponent != OldSpline)
	{
		MarkerSides.Reset();
	}

	bPendingTeleport = true;

	if (SplineComponent)
	{
		SplineLength = SplineComponent->GetSplineLength();
		CurrentDistance = StartAlpha * SplineLength;
	}
	else if (HasBegunPlay())
	{
		// Only disable tick if we are in game and definitively failed to find a spline
		SetComponentTickEnabled(false);
	}
}

void UKzSplineFollowerComponent::Reset()
{
	const AActor* Owner = GetOwner();
	if (Owner && !Owner->HasAuthority()) return;

	InitializeReferences();
	Speed = FMath::Abs(Speed); // Ensure forward movement on reset

	OnReset.Broadcast();
}

void UKzSplineFollowerComponent::SetDistance(float NewDistance)
{
	const AActor* Owner = GetOwner();
	if (Owner && !Owner->HasAuthority()) return;

	if (!SplineComponent || !UpdatedComponent || SplineLength <= 0.0f) return;

	// Apply mode-specific rules
	if (SplineComponent->IsClosedLoop())
	{
		NewDistance = FMath::Fmod(NewDistance, SplineLength);
		if (NewDistance < 0.0f)
		{
			NewDistance += SplineLength;
		}
	}
	else
	{
		NewDistance = FMath::Clamp(NewDistance, 0.0f, SplineLength);
	}

	CurrentDistance = NewDistance;
	bPendingTeleport = true;
	MoveToDistance(CurrentDistance, 0.0f);
}

void UKzSplineFollowerComponent::SetAlpha(float NewAlpha)
{
	NewAlpha = FMath::Clamp(NewAlpha, 0.0f, 1.0f);
	SetDistance(NewAlpha * SplineLength);
}

FTransform UKzSplineFollowerComponent::GetTransformAtDistance(float Distance) const
{
	if (!SplineComponent)
	{
		return UpdatedComponent ? UpdatedComponent->GetComponentTransform() : FTransform::Identity;
	}

	const FVector SplineLocation = SplineComponent->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);

	if (bMatchRotation)
	{
		const FQuat SplineRotation = SplineComponent->GetQuaternionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		return FTransform(SplineRotation * RotationOffset.Quaternion(), SplineLocation + SplineRotation.RotateVector(LocationOffset));
	}

	return FTransform(UpdatedComponent ? UpdatedComponent->GetComponentQuat() : FQuat::Identity, SplineLocation);
}

void UKzSplineFollowerComponent::MoveToDistance(float Distance, float DeltaTime)
{
	if (!SplineComponent || !UpdatedComponent) return;

	const FTransform Transform = GetTransformAtDistance(Distance);
	const FVector OldLocation = UpdatedComponent->GetComponentLocation();

	const bool bTeleport = bTeleportPhysics || DeltaTime <= UE_KINDA_SMALL_NUMBER;
	const ETeleportType TeleportType = bTeleport ? ETeleportType::TeleportPhysics : ETeleportType::None;

	if (bMatchRotation)
	{
		UpdatedComponent->SetWorldLocationAndRotation(Transform.GetLocation(), Transform.GetRotation(), false, nullptr, TeleportType);
	}
	else
	{
		UpdatedComponent->SetWorldLocation(Transform.GetLocation(), false, nullptr, TeleportType);
	}

	// Kinematic velocity for physics; teleports kill it so they don't fling whatever rides the component.
	UpdatedComponent->ComponentVelocity = bTeleport ? FVector::ZeroVector : (Transform.GetLocation() - OldLocation) / DeltaTime;
}

AActor* UKzSplineFollowerComponent::GetProjectedActor() const
{
	const UWorld* World = GetWorld();
	if (bProjectPlayerPawn && World && World->IsGameWorld())
	{
		const APlayerController* PlayerController = World->GetFirstPlayerController();
		return PlayerController ? PlayerController->GetPawn() : nullptr;
	}

	return ProjectionTarget;
}

bool UKzSplineFollowerComponent::CanMove() const
{
	if (!SplineComponent || !UpdatedComponent || SplineLength <= 0.0f) return false;

	const AActor* Owner = GetOwner();
	return !Owner || Owner->HasAuthority();
}

bool UKzSplineFollowerComponent::BeginMove(bool bTeleport)
{
	bTeleported = bPendingTeleport || bTeleport;
	bPendingTeleport = false;

	// Markers project the way this follower does: once in game, every move in the editor, where the spline and markers may have just been edited.
	UKzRegistrySubsystem* Registry = UKzRegistrySubsystem::Get(this);
	if (Registry)
	{
		const bool bEditorWorld = !GetWorld()->IsGameWorld();
		Registry->ForEach<AKzSplineMarker>(SplineComponent.Get(), [this, bEditorWorld](AKzSplineMarker* Marker)
		{
			if (bEditorWorld || Marker->GetProjectionAxes() != IgnoredAxes)
			{
				Marker->UpdateProjection(IgnoredAxes);
			}
		});
	}

	// A sticky limit holds the follower until it is disabled; a teleport releases it.
	const AKzSplineLimit* Stuck = StuckLimit.Get();
	const bool bStuck = Stuck && Stuck->bEnabled && !bTeleported;
	if (!bStuck)
	{
		StuckLimit.Reset();
	}
	return bStuck;
}

void UKzSplineFollowerComponent::FinishMove(float NewDistance, float DeltaTime, bool bStuck)
{
	TOptional<float> Low;
	TOptional<float> High;
	float LimitedDistance;
	if (bStuck)
	{
		// Held by a sticky limit, it only finishes braking onto it.
		const float LimitDistance = StuckLimit->GetDistance();
		LimitedDistance = CurrentDistance < LimitDistance ? LimitDistance - LimitMargin : LimitDistance + LimitMargin;
		Low = LimitedDistance;
		High = LimitedDistance;
	}
	else
	{
		LimitedDistance = ApplyLimits(CurrentDistance, NewDistance, Low, High);
	}

	const float BrakedDistance = ApplyBrake(LimitedDistance, DeltaTime, Low, High);

	CurrentDistance = BrakedDistance;
	if (ReleaseDuration > 0.0f)
	{
		ReleaseElapsed += DeltaTime;
		const float Alpha = ReleaseElapsed / ReleaseDuration;
		if (bTeleported || bStuck || Alpha >= 1.0f)
		{
			ReleaseDuration = 0.0f;
		}
		else
		{
			// Toward where it should be now, which keeps moving with the target.
			CurrentDistance = FMath::Lerp(ReleaseFrom, BrakedDistance, FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f));
		}
	}
	MoveToDistance(CurrentDistance, bTeleported ? 0.0f : DeltaTime);
}

float UKzSplineFollowerComponent::ApplyBrake(float Distance, float DeltaTime, const TOptional<float>& Low, const TOptional<float>& High)
{
	const float GoalSpeed = DeltaTime > 0.0f ? (Distance - LastGoal) / DeltaTime : 0.0f;
	LastGoal = Distance;

	// Following a target, the editor previews where it settles; at a set speed it previews the motion.
	const bool bSetSpeed = Mode == EKzSplineFollowMode::Speed;
	if (!bBrake || bTeleported || DeltaTime <= 0.0f || (!bSetSpeed && !GetWorld()->IsGameWorld()))
	{
		bCatchingUp = false;
		return Distance;
	}

	// At a set speed there is no goal to catch up with; easing out of a limit that turned off moves it instead.
	const bool bCanCatchUp = !bSetSpeed && ReleaseDuration <= 0.0f;
	bCatchingUp &= bCanCatchUp;

	float Move = Distance - CurrentDistance;

	// Sitting on a stop when the goal moves off it, it pulls away from rest instead of jumping to the goal's speed.
	const bool bOnStop = (Low.IsSet() && FMath::Abs(CurrentDistance - Low.GetValue()) <= StopTolerance) || (High.IsSet() && FMath::Abs(CurrentDistance - High.GetValue()) <= StopTolerance);
	if (bCanCatchUp && !bCatchingUp && bOnStop && Move != 0.0f)
	{
		bCatchingUp = true;
		CatchUpSpeed = 0.0f;
	}

	if (bCatchingUp)
	{
		// Faster than the goal while behind it, braking against it to arrive at its speed, as onto a stop.
		const float Behind = Move - GoalSpeed * DeltaTime;
		const float TargetSpeed = GoalSpeed + FMath::Sign(Behind) * FMath::Sqrt(2.0f * BrakeDeceleration * FMath::Abs(Behind));
		const float Change = TargetSpeed - CatchUpSpeed;

		// Closing in faster than BrakeDeceleration can take, as when the goal stops or turns back, it brakes as hard as it takes to land on it.
		const float Closing = (CatchUpSpeed - GoalSpeed) * FMath::Sign(Behind);
		const float Needed = Closing > 0.0f ? FMath::Square(Closing) / (2.0f * FMath::Abs(Behind)) : 0.0f;
		const float Rate = FMath::Max(Change * CatchUpSpeed < 0.0f ? BrakeDeceleration : PullAwayAcceleration, Needed);
		CatchUpSpeed += FMath::Clamp(Change, -Rate * DeltaTime, Rate * DeltaTime);

		// Caught up when it reaches the goal: from here it follows the goal, never going past it.
		const float CatchUpMove = CatchUpSpeed * DeltaTime;
		if (CatchUpMove * Move >= Move * Move)
		{
			bCatchingUp = false;
		}
		else
		{
			Move = CatchUpMove;
		}
	}

	// The speed from which BrakeDeceleration stops it right on the stop ahead, and never past it.
	if (const TOptional<float>& Stop = Move > 0.0f ? High : Low; Stop.IsSet())
	{
		const float Room = FMath::Abs(Stop.GetValue() - CurrentDistance);
		const float MaxMove = FMath::Min(FMath::Sqrt(2.0f * BrakeDeceleration * Room) * DeltaTime, Room);
		if (FMath::Abs(Move) > MaxMove)
		{
			Move = FMath::Clamp(Move, -MaxMove, MaxMove);

			// Held back, it falls behind the goal: catching up keeps it from jumping to the goal's speed if the goal turns back.
			bCatchingUp = bCanCatchUp;
		}
	}

	if (bCatchingUp)
	{
		CatchUpSpeed = Move / DeltaTime;
	}
	return CurrentDistance + Move;
}

void UKzSplineFollowerComponent::ProjectTo(const FVector& Location, bool bTeleport, float DeltaTime)
{
	if (!CanMove()) return;

	const bool bStuck = BeginMove(bTeleport);
	FinishMove(bStuck ? CurrentDistance : ProjectLocation(Location), FMath::Min(DeltaTime, MaxTickTime), bStuck);
	UpdateMarkers();
}

float UKzSplineFollowerComponent::ProjectLocation(const FVector& Location) const
{
	return FindClosestDistance(SplineComponent, Location, IgnoredAxes, bTeleported ? -1.0f : CurrentDistance);
}

namespace
{
	/** 1 on the axes that count, 0 on the ignored ones. */
	FVector KeptAxes(int32 IgnoredAxes)
	{
		return FVector(
			IgnoredAxes & static_cast<int32>(EKzAxis3D::X) ? 0.0 : 1.0,
			IgnoredAxes & static_cast<int32>(EKzAxis3D::Y) ? 0.0 : 1.0,
			IgnoredAxes & static_cast<int32>(EKzAxis3D::Z) ? 0.0 : 1.0);
	}

	/** Squared distance from the spline at Key to Location, on the kept axes only. */
	double MaskedDistSquared(const USplineComponent* Spline, float Key, const FVector& Location, const FVector& Kept)
	{
		return ((Spline->GetLocationAtSplineInputKey(Key, ESplineCoordinateSpace::World) - Location) * Kept).SizeSquared();
	}

	/**
	 * The engine only measures in 3D: pick the best of a few samples, then refine it with Newton steps on the masked distance.
	 * The steps land on the exact point whatever the segment's length, so a slowly moving target gives a smoothly moving result.
	 */
	float FindKeyOnSegment(const USplineComponent* Spline, const FVector& Location, int32 Segment, const FVector& Kept)
	{
		if (Kept == FVector::OneVector)
		{
			return Spline->FindInputKeyOnSegmentClosestToWorldLocation(Location, Segment);
		}

		constexpr int32 Samples = 8;
		float BestT = 0.0f;
		double BestDistSq = TNumericLimits<double>::Max();
		for (int32 Sample = 0; Sample <= Samples; ++Sample)
		{
			const float T = static_cast<float>(Sample) / Samples;
			const double DistSq = MaskedDistSquared(Spline, Segment + T, Location, Kept);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				BestT = T;
			}
		}

		// Kept within the best sample's neighbourhood, so a step can't jump to another dip of the curve.
		const float Low = FMath::Max(BestT - 1.0f / Samples, 0.0f);
		const float High = FMath::Min(BestT + 1.0f / Samples, 1.0f);

		float T = BestT;
		for (int32 Iteration = 0; Iteration < 10; ++Iteration)
		{
			const float Key = Segment + T;
			const FVector Delta = (Spline->GetLocationAtSplineInputKey(Key, ESplineCoordinateSpace::World) - Location) * Kept;
			const FVector Tangent = Spline->GetTangentAtSplineInputKey(Key, ESplineCoordinateSpace::World) * Kept;

			const double TangentSq = Tangent.SizeSquared();
			if (TangentSq < UE_SMALL_NUMBER) break;

			const float Step = static_cast<float>(FVector::DotProduct(Delta, Tangent) / TangentSq);
			T = FMath::Clamp(T - Step, Low, High);
			if (FMath::Abs(Step) < 1e-6f) break;
		}

		return Segment + T;
	}
}

float UKzSplineFollowerComponent::FindClosestDistance(const USplineComponent* Spline, const FVector& Location, int32 IgnoredAxes, float NearDistance)
{
	const int32 NumSegments = Spline ? Spline->GetNumberOfSplineSegments() : 0;
	if (NumSegments <= 0) return 0.0f;

	if (NearDistance < 0.0f && IgnoredAxes == 0)
	{
		return Spline->GetDistanceAlongSplineAtSplineInputKey(Spline->FindInputKeyClosestToWorldLocation(Location));
	}

	// Near a distance, only its segment and the neighbours, so a spline that doubles back can't steal the projection.
	int32 First = 0;
	int32 Last = NumSegments - 1;
	if (NearDistance >= 0.0f)
	{
		const int32 Segment = FMath::FloorToInt(Spline->GetInputKeyValueAtDistanceAlongSpline(NearDistance));
		First = Segment - 1;
		Last = Segment + 1;
	}

	const FVector Kept = KeptAxes(IgnoredAxes);
	float BestKey = 0.0f;
	double BestDistSq = TNumericLimits<double>::Max();
	for (int32 Candidate = First; Candidate <= Last; ++Candidate)
	{
		int32 Segment = Candidate;
		if (Spline->IsClosedLoop())
		{
			Segment = (Segment % NumSegments + NumSegments) % NumSegments;
		}
		else if (Segment < 0 || Segment >= NumSegments)
		{
			continue;
		}

		const float Key = FindKeyOnSegment(Spline, Location, Segment, Kept);
		const double DistSq = MaskedDistSquared(Spline, Key, Location, Kept);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestKey = Key;
		}
	}

	return Spline->GetDistanceAlongSplineAtSplineInputKey(BestKey);
}

void UKzSplineFollowerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Mode == EKzSplineFollowMode::Driven || !CanMove()) return;

	// Clamp DeltaTime to avoid massive skips during hitches
	const float SafeDeltaTime = FMath::Min(DeltaTime, MaxTickTime);
	const float PrevDistance = CurrentDistance;

	// A projected actor that changes or jumps too far teleports the follower.
	const AActor* Target = Mode == EKzSplineFollowMode::Projection ? GetProjectedActor() : nullptr;
	bool bTargetTeleported = false;
	if (Target)
	{
		const FVector Location = Target->GetActorLocation();
		bTargetTeleported = Target != LastProjectedActor.Get() || (TeleportDistance > 0.0f && FVector::DistSquared(Location, LastProjectedLocation) > FMath::Square(TeleportDistance));
		LastProjectedActor = Target;
		LastProjectedLocation = Location;
	}

	const bool bStuck = BeginMove(bTargetTeleported);

	float NewDistance = PrevDistance;
	bool bLooped = false;
	bool bBounced = false;
	bool bReachedEnd = false;

	if (bStuck)
	{
		NewDistance = PrevDistance;
	}
	else if (Mode == EKzSplineFollowMode::Projection)
	{
		if (Target)
		{
			NewDistance = ProjectLocation(Target->GetActorLocation());
		}
	}
	else
	{
		// With Brake, how fast it really goes eases toward Speed: up at PullAwayAcceleration, down at BrakeDeceleration.
		if (bBrake)
		{
			if (bTeleported)
			{
				CurrentSpeed = Speed;
			}
			const float Change = Speed - CurrentSpeed;
			const float Rate = Change * CurrentSpeed < 0.0f ? BrakeDeceleration : PullAwayAcceleration;
			CurrentSpeed += FMath::Clamp(Change, -Rate * SafeDeltaTime, Rate * SafeDeltaTime);
		}

		const float DistanceDelta = (bBrake ? CurrentSpeed : Speed) * SafeDeltaTime;
		NewDistance = PrevDistance + DistanceDelta;

		if (SplineComponent->IsClosedLoop())
		{
			// Crossed the finish line forwards, or the start line backwards
			if ((DistanceDelta > 0.0f && NewDistance >= SplineLength) || (DistanceDelta < 0.0f && NewDistance < 0.0f))
			{
				bLooped = true;
				NewDistance = FMath::Fmod(NewDistance, SplineLength);
				if (NewDistance < 0.0f)
				{
					NewDistance += SplineLength;
				}
			}
		}
		else if (bBackAndForthLoop && !bBrake)
		{
			if (NewDistance > SplineLength)
			{
				// Calculate how much it overshot, and subtract it from the end
				NewDistance = SplineLength - (NewDistance - SplineLength);
				Speed *= -1.0f;
				bBounced = true;
			}
			else if (NewDistance < 0.0f)
			{
				// Calculate how much it overshot backwards, and add it from the start
				NewDistance = FMath::Abs(NewDistance);
				Speed *= -1.0f;
				bBounced = true;
			}
			NewDistance = FMath::Clamp(NewDistance, 0.0f, SplineLength);
		}
		else
		{
			NewDistance = FMath::Clamp(NewDistance, 0.0f, SplineLength);
		}
	}

	FinishMove(NewDistance, SafeDeltaTime, bStuck);

	if (Mode == EKzSplineFollowMode::Speed)
	{
		// With Brake, it keeps how fast it really went after the limits and braking, across the loop's seam if it crossed it.
		if (bBrake && !bTeleported && SafeDeltaTime > 0.0f)
		{
			float Moved = CurrentDistance - PrevDistance;
			if (SplineComponent->IsClosedLoop())
			{
				Moved = FMath::Fmod(Moved + 1.5f * SplineLength, SplineLength) - 0.5f * SplineLength;
			}
			CurrentSpeed = Moved / SafeDeltaTime;
		}

		// On an open spline, an end turns it back or stops it. Without Brake, Back And Forth Loop already bounced off it.
		if (!SplineComponent->IsClosedLoop())
		{
			const bool bOnEnd = CurrentDistance >= SplineLength - StopTolerance;
			const bool bOnStart = CurrentDistance <= StopTolerance;
			if (!bBackAndForthLoop)
			{
				bReachedEnd = (bOnEnd && PrevDistance < SplineLength - StopTolerance) || (bOnStart && PrevDistance > StopTolerance);
			}
			else if (bBrake && ((bOnEnd && Speed > 0.0f) || (bOnStart && Speed < 0.0f)))
			{
				Speed = -Speed;
				bBounced = true;
			}
		}
	}

	// Broadcast after committing, so handlers reading GetCurrentDistance() see where the follower actually is.
	if (bLooped)
	{
		OnSplineLoopCompleted.Broadcast();
	}
	if (bBounced)
	{
		OnDirectionChanged.Broadcast();
	}
	if (bReachedEnd)
	{
		OnSplineEndReached.Broadcast();
	}

	UpdateMarkers();
}

float UKzSplineFollowerComponent::ApplyLimits(float PrevDistance, float NewDistance, TOptional<float>& OutLow, TOptional<float>& OutHigh)
{
	if (!SplineComponent->IsClosedLoop())
	{
		OutLow = 0.0f;
		OutHigh = SplineLength;
	}

	const bool bGameWorld = GetWorld()->IsGameWorld();
	UKzRegistrySubsystem* Registry = UKzRegistrySubsystem::Get(this);

	if (!Registry || bTeleported || (!bGameWorld && !bApplyLimitsInEditor))
	{
		LastHitLimit.Reset();
		return NewDistance;
	}

	// The limit that held it last frame turned off. At a set speed with Brake, it pulls away instead.
	if (const AKzSplineLimit* Released = LastHitLimit.Get(); Released && !Released->bEnabled && !(Mode == EKzSplineFollowMode::Speed && bBrake))
	{
		ReleaseFrom = PrevDistance;
		ReleaseElapsed = 0.0f;
		ReleaseDuration = Released->bOverrideReleaseTime ? Released->ReleaseTime : LimitReleaseTime;
	}

	// The nearest enabled limit on each side of where the follower was that stops it going that way.
	AKzSplineLimit* Below = nullptr;
	AKzSplineLimit* Above = nullptr;

	Registry->ForEach<AKzSplineLimit>(SplineComponent.Get(), [&](AKzSplineLimit* Limit)
	{
		if (!Limit->bEnabled) return;

		const float LimitDistance = Limit->GetDistance();
		if (Limit->BlockDirection != EKzSplineLimitDirection::Backward && LimitDistance >= PrevDistance && (!Above || LimitDistance < Above->GetDistance()))
		{
			Above = Limit;
		}
		if (Limit->BlockDirection != EKzSplineLimitDirection::Forward && LimitDistance <= PrevDistance && (!Below || LimitDistance > Below->GetDistance()))
		{
			Below = Limit;
		}
	});

	if (Above)
	{
		OutHigh = Above->GetDistance() - LimitMargin;
	}
	if (Below)
	{
		OutLow = Below->GetDistance() + LimitMargin;
	}

	AKzSplineLimit* Hit = nullptr;

	if (Above && NewDistance >= Above->GetDistance())
	{
		NewDistance = OutHigh.GetValue();
		Hit = Above;
	}
	else if (Below && NewDistance <= Below->GetDistance())
	{
		NewDistance = OutLow.GetValue();
		Hit = Below;
	}

	if (Hit && Hit != LastHitLimit.Get())
	{
		if (bGameWorld && Hit->bSticky)
		{
			StuckLimit = Hit;
		}
		OnLimitReached.Broadcast(Hit);
	}

	LastHitLimit = Hit;
	return NewDistance;
}

void UKzSplineFollowerComponent::UpdateMarkers()
{
	UKzRegistrySubsystem* Registry = UKzRegistrySubsystem::Get(this);
	if (!Registry) return;

	struct FCrossing
	{
		AKzSplineMarker* Marker;
		bool bForward;
		bool bTeleport;
	};

	TArray<FCrossing, TInlineAllocator<8>> Crossings;
	TMap<TObjectKey<AKzSplineMarker>, bool> NewSides;

	Registry->ForEach<AKzSplineMarker>(SplineComponent.Get(), [&](AKzSplineMarker* Marker)
	{
		// A passed marker is only crossed back BackMargin behind it, unless the follower jumped.
		const bool* bWasPassed = MarkerSides.Find(Marker);
		const bool bKeepPassed = bWasPassed && *bWasPassed && !bTeleported;
		const bool bPassed = Marker->GetDistance() - (bKeepPassed ? Marker->BackMargin : 0.0f) <= CurrentDistance;
		NewSides.Add(TObjectKey<AKzSplineMarker>(Marker), bPassed);

		// A marker first seen already behind (start, streaming, placed in the editor) was jumped over, not crossed.
		if (bWasPassed ? *bWasPassed != bPassed : bPassed)
		{
			Crossings.Add({ Marker, bPassed, bTeleported || !bWasPassed });
		}
	});

	// A passed marker moved to another spline is crossed back, so whatever it started gets undone.
	// One that just unregistered (its level streamed out) is forgotten instead.
	for (const TPair<TObjectKey<AKzSplineMarker>, bool>& Side : MarkerSides)
	{
		AKzSplineMarker* Marker = Side.Key.ResolveObjectPtr();
		if (Side.Value && Marker && !NewSides.Contains(Side.Key) && Marker->GetSpline() != SplineComponent)
		{
			Crossings.Add({ Marker, false, true });
		}
	}

	MarkerSides = MoveTemp(NewSides);

	// Backward crossings first; within each direction, in the order the follower meets them.
	Crossings.Sort([](const FCrossing& A, const FCrossing& B)
	{
		if (A.bForward != B.bForward)
		{
			return !A.bForward;
		}
		return A.bForward ? A.Marker->GetDistance() < B.Marker->GetDistance() : A.Marker->GetDistance() > B.Marker->GetDistance();
	});

	for (const FCrossing& Crossing : Crossings)
	{
		Crossing.Marker->NotifyCrossed(this, Crossing.bForward, Crossing.bTeleport);
	}
}
