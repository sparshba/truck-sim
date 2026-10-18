#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimRoad.generated.h"

class USplineComponent;
class USplineMeshComponent;
class UStaticMesh;
class ASimRoadNode;

/**
 *  Intersection / road end. Roads connect node-to-node; GPS and traffic
 *  pathfind over this graph. Place one at every junction and dead end.
 */
UCLASS(Blueprintable)
class ASimRoadNode : public AActor
{
	GENERATED_BODY()
public:
	ASimRoadNode();

	/** Optional display name, e.g. a city name for the world map */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road")
	FText CityName;
};

/**
 *  A road segment drawn with a spline. Repeats RoadMesh along the spline
 *  (spline meshes) and stores lane data for GPS and AI traffic.
 *  Spline direction = "forward" lanes; reverse lanes run the other way.
 */
UCLASS(Blueprintable)
class ASimRoad : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	USplineComponent* Spline;

public:
	ASimRoad();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Mesh tile that gets bent along the spline (X = forward) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road")
	TObjectPtr<UStaticMesh> RoadMesh;

	/** optional material override for the road mesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road")
	TObjectPtr<UMaterialInterface> RoadMaterial;

	/** stretch the mesh sideways to the road's full width (good for simple/placeholder meshes) */
	UPROPERTY(EditAnywhere, Category="Road")
	bool bAutoWidth = true;

	/** extra width beyond the lanes (shoulders), cm */
	UPROPERTY(EditAnywhere, Category="Road", meta=(Units="cm"))
	float ShoulderWidth = 250.f;

	/** vertical scale of the mesh (0.2 makes a 1 m cube a 20 cm slab) */
	UPROPERTY(EditAnywhere, Category="Road")
	float MeshThicknessScale = 0.2f;

	/** height of the driving surface above the spline (spline runs through the slab's middle) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road", meta=(Units="cm"))
	float SurfaceZOffset = 0.f;

	/** total paved width, cm */
	UFUNCTION(BlueprintPure, Category="Road")
	float GetRoadWidth() const { return LanesPerDirection * (bOneWay ? 1 : 2) * LaneWidth + ShoulderWidth * 2.f; }

	/** replace the spline with these world points (used by the map importer) */
	void SetPathPoints(const TArray<FVector>& WorldPoints);

	/** Length of one mesh tile along the spline, cm. 0 = use mesh bounds */
	UPROPERTY(EditAnywhere, Category="Road", meta=(Units="cm"))
	float TileLength = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road")
	TObjectPtr<ASimRoadNode> StartNode;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road")
	TObjectPtr<ASimRoadNode> EndNode;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road", meta=(ClampMin=1))
	int32 LanesPerDirection = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road", meta=(Units="cm"))
	float LaneWidth = 375.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road")
	bool bOneWay = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Road", meta=(Units="km/h"))
	float SpeedLimitKmh = 80.f;

	UFUNCTION(BlueprintPure, Category="Road")
	USplineComponent* GetSpline() const { return Spline; }

	UFUNCTION(BlueprintPure, Category="Road")
	float GetLength() const;

	/**
	 *  World point on a lane. Lane 0 = rightmost forward lane (right-hand traffic).
	 *  bReverse = lanes going EndNode -> StartNode; Distance is measured along travel.
	 */
	UFUNCTION(BlueprintPure, Category="Road")
	FVector GetLanePoint(int32 Lane, bool bReverse, float Distance) const;

	UFUNCTION(BlueprintPure, Category="Road")
	FVector GetLaneDirection(bool bReverse, float Distance) const;

	/** Closest distance along the spline to a world location */
	UFUNCTION(BlueprintPure, Category="Road")
	float GetDistanceClosestTo(const FVector& WorldLocation) const;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> Segments;

	void SnapEndsToNodes();
	void RebuildMeshes();
};
