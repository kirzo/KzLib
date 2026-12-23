// Copyright 2026 kirzo

#include "Components/KzSplineAreaComponent.h"
#include "Kismet/KzGeomLibrary.h"
#include "Math/Geometry/KzGeometry.h"

namespace
{
	/** The point of a polygon's edge nearest to a point, seen from above, and which way that side of it goes. */
	FVector2D GetClosestPointOnAreaEdge(const TArray<FVector>& Polygon, const FVector2D& Point, FVector2D& OutAlong)
	{
		FVector2D Closest = Point;
		double ClosestDistance = TNumericLimits<double>::Max();
		for (int32 Index = 0, Previous = Polygon.Num() - 1; Index < Polygon.Num(); Previous = Index++)
		{
			const FVector2D Start(Polygon[Previous]);
			const FVector2D End(Polygon[Index]);
			const FVector2D Candidate = FMath::ClosestPointOnSegment2D(Point, Start, End);
			const double Distance = FVector2D::DistSquared(Point, Candidate);
			if (Distance < ClosestDistance)
			{
				ClosestDistance = Distance;
				Closest = Candidate;
				OutAlong = (End - Start).GetSafeNormal();
			}
		}
		return Closest;
	}
}

UKzSplineAreaComponent::UKzSplineAreaComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ClearSplinePoints(false);
	AddSplineLocalPoint(FVector(-500.0f, -500.0f, 0.0f));
	AddSplineLocalPoint(FVector(-500.0f, 500.0f, 0.0f));
	AddSplineLocalPoint(FVector(500.0f, 500.0f, 0.0f));
	AddSplineLocalPoint(FVector(500.0f, -500.0f, 0.0f));

	SetClosedLoop(true);

	CachedBounds = FBox(ForceInit);
}

const TArray<FVector>& UKzSplineAreaComponent::GetPolygon() const
{
	if (!bCached || !CachedTransform.Equals(GetComponentTransform()))
	{
		BuildPolygon();
	}
	return CachedPolygon;
}

void UKzSplineAreaComponent::CachePolygonData()
{
	BuildPolygon();
}

void UKzSplineAreaComponent::UpdateSpline()
{
	Super::UpdateSpline();
	bCached = false;
}

void UKzSplineAreaComponent::BuildPolygon() const
{
	CachedPolygon = UKzGeomLibrary::SplineToPolygon(const_cast<UKzSplineAreaComponent*>(this), true, GenerationThreshold);
	CachedTransform = GetComponentTransform();
	bCached = true;

	CachedBounds = FBox(ForceInit);
	double Area = 0.0;
	for (int32 Index = 0, Previous = CachedPolygon.Num() - 1; Index < CachedPolygon.Num(); Previous = Index++)
	{
		CachedBounds += CachedPolygon[Index];

		// From a corner, as far from the origin the products lose precision
		Area += FVector2D::CrossProduct(FVector2D(CachedPolygon[Previous] - CachedPolygon[0]), FVector2D(CachedPolygon[Index] - CachedPolygon[0]));
	}
	CachedWinding = Area >= 0.0 ? 1.0 : -1.0;
}

bool UKzSplineAreaComponent::IsPointInside(const FVector& Point, float Margin) const
{
	const TArray<FVector>& Polygon = GetPolygon();
	if (!CachedBounds.IsInsideXY(Point) || !Kz::Geom::IsPointInPolygon2D(Point, Polygon))
	{
		return false;
	}

	FVector2D Along;
	return Margin <= 0.0f || FVector2D::DistSquared(FVector2D(Point), GetClosestPointOnAreaEdge(Polygon, FVector2D(Point), Along)) >= FMath::Square(Margin);
}

FVector UKzSplineAreaComponent::GetClosestPointOnArea(const FVector& Point, bool bKeepInputZ, float Margin) const
{
	const double Z = bKeepInputZ ? Point.Z : GetComponentLocation().Z;
	const TArray<FVector>& Polygon = GetPolygon();
	if (Polygon.Num() < 3 || IsPointInside(Point, Margin))
	{
		return FVector(Point.X, Point.Y, Z);
	}

	FVector2D Along;
	const FVector2D OnEdge = GetClosestPointOnAreaEdge(Polygon, FVector2D(Point), Along);
	if (Margin > 0.0f)
	{
		// In from the nearest side until it is far enough from all of them: a corner takes a few steps
		FVector2D Result(Point);
		for (int32 Step = 0; Step < 8; ++Step)
		{
			Result = GetClosestPointOnAreaEdge(Polygon, Result, Along) + FVector2D(-Along.Y, Along.X) * CachedWinding * Margin;
			if (IsPointInside(FVector(Result, Z), Margin * 0.99f))
			{
				return FVector(Result, Z);
			}
		}
	}
	return FVector(OnEdge, Z);
}

FVector UKzSplineAreaComponent::GetRandomPointInside(int32 MaxAttempts) const
{
	const TArray<FVector>& Polygon = GetPolygon();
	return Polygon.Num() < 3 ? FVector::ZeroVector : Kz::Geom::GetRandomPointInPolygon2D(Polygon, CachedBounds, MaxAttempts);
}

#if WITH_EDITOR
void UKzSplineAreaComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (!IsClosedLoop())
	{
		SetClosedLoop(true);
	}
	bCached = false;
}

bool UKzSplineAreaComponent::CanEditChange(const FProperty* InProperty) const
{
	if (InProperty->GetFName() == TEXT("bClosedLoop"))
	{
		return false;
	}

	return Super::CanEditChange(InProperty);
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKzSplineAreaTest, "KzLib.SplineArea", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKzSplineAreaTest::RunTest(const FString& Parameters)
{
	// An L with straight sides: 1000 x 1000 without its far corner
	UKzSplineAreaComponent* Area = NewObject<UKzSplineAreaComponent>();
	Area->SetSplinePoints({ FVector(0, 0, 0), FVector(1000, 0, 0), FVector(1000, 500, 0), FVector(500, 500, 0), FVector(500, 1000, 0), FVector(0, 1000, 0) }, ESplineCoordinateSpace::Local);
	for (int32 Point = 0; Point < Area->GetNumberOfSplinePoints(); ++Point)
	{
		Area->SetSplinePointType(Point, ESplinePointType::Linear);
	}

	TestEqual(TEXT("Straight sides keep just their corners"), Area->GetPolygon().Num(), 6);
	TestTrue(TEXT("Inside at a corner"), Area->IsPointInside(FVector(990, 10, 0)));
	TestTrue(TEXT("Inside whatever the height"), Area->IsPointInside(FVector(100, 100, 5000)));
	TestFalse(TEXT("Outside in the corner cut out"), Area->IsPointInside(FVector(600, 600, 0)));
	TestTrue(TEXT("Inside by the margin"), Area->IsPointInside(FVector(100, 100, 0), 90.0f));
	TestFalse(TEXT("Too close to the edge for the margin"), Area->IsPointInside(FVector(100, 100, 0), 110.0f));

	TestTrue(TEXT("Closest inside is the point itself"), Area->GetClosestPointOnArea(FVector(100, 100, 7), true, 50.0f).Equals(FVector(100, 100, 7)));
	TestTrue(TEXT("Closest from outside"), Area->GetClosestPointOnArea(FVector(-300, 200, 0)).Equals(FVector(0, 200, 0), 0.1));
	TestTrue(TEXT("Closest from outside with a margin"), Area->GetClosestPointOnArea(FVector(-300, 200, 0), true, 50.0f).Equals(FVector(50, 200, 0), 0.1));
	TestTrue(TEXT("Closest from a corner with a margin"), Area->GetClosestPointOnArea(FVector(-300, -300, 0), true, 50.0f).Equals(FVector(50, 50, 0), 0.1));
	TestTrue(TEXT("Closest from the corner cut out"), Area->IsPointInside(Area->GetClosestPointOnArea(FVector(700, 600, 0), true, 50.0f), 49.0f));

	Area->SetWorldLocation(FVector(5000, 0, 0));
	TestTrue(TEXT("Follows the component"), Area->IsPointInside(FVector(5100, 100, 0)) && !Area->IsPointInside(FVector(100, 100, 0)));

	Area->SetLocationAtSplinePoint(1, FVector(2000, 0, 0), ESplineCoordinateSpace::Local);
	TestTrue(TEXT("Follows the spline"), Area->IsPointInside(FVector(6200, 100, 0)));

	// The default one is curved, and rounder than its square
	const UKzSplineAreaComponent* Curved = NewObject<UKzSplineAreaComponent>();
	TestTrue(TEXT("Curves take more corners"), Curved->GetPolygon().Num() > 8);
	TestTrue(TEXT("Curves bulge out"), Curved->IsPointInside(FVector(-600, 0, 0)));
	return true;
}
#endif