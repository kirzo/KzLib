// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Components/SplineComponent.h"
#include "KzSplineAreaComponent.generated.h"

/** An always closed spline as the edge of an area. The area is flat, seen from above: points are inside whatever their height. */
UCLASS(ClassGroup = (KzLib), meta = (BlueprintSpawnableComponent))
class KZLIB_API UKzSplineAreaComponent : public USplineComponent
{
	GENERATED_BODY()

public:
	UKzSplineAreaComponent(const FObjectInitializer& ObjectInitializer);

	/** How far the area's edge may be from the spline on its curves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KzArea", meta = (ClampMin = "1.0", Units = "Centimeters"))
	float GenerationThreshold = 10.0f;

	/**
	 * Whether a world point is inside this area.
	 * @param Margin How far from its edge the point has to be at least.
	 */
	UFUNCTION(BlueprintPure, Category = "KzLib|Area", meta = (AdvancedDisplay = "Margin"))
	bool IsPointInside(const FVector& Point, float Margin = 0.0f) const;

	/** A random world point inside this area, at the height of its edge. */
	UFUNCTION(BlueprintPure, Category = "KzLib|Area")
	FVector GetRandomPointInside(int32 MaxAttempts = 100) const;

	/**
	 * The point inside this area nearest to a world point: the point itself when it is inside.
	 * @param bKeepInputZ Keeps the height of Point, instead of the component's.
	 * @param Margin How far from its edge the result stays. Where the area is too narrow for it, the result is on the edge.
	 */
	UFUNCTION(BlueprintPure, Category = "KzLib|Area", meta = (AdvancedDisplay = "bKeepInputZ,Margin"))
	FVector GetClosestPointOnArea(const FVector& Point, bool bKeepInputZ = true, float Margin = 0.0f) const;

	/** The corners of the area in world space, as the spline and the component are now. */
	const TArray<FVector>& GetPolygon() const;

	/** Rebuilds the polygon now. It already does by itself when the spline changes or the component moves. */
	UFUNCTION(BlueprintCallable, Category = "KzLib|Area")
	void CachePolygonData();

	virtual void UpdateSpline() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual bool CanEditChange(const FProperty* InProperty) const override;
#endif

private:
	void BuildPolygon() const;

	mutable TArray<FVector> CachedPolygon;
	mutable FBox CachedBounds;

	/** 1 when its corners go counterclockwise in X and Y, else -1. */
	mutable double CachedWinding = 1.0;

	/** Where the component was when the polygon was built. */
	mutable FTransform CachedTransform;

	/** The polygon is as the spline is now. */
	mutable bool bCached = false;
};