#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimPCGCityBuilder.generated.h"

class UPCGGraph;
class UStaticMesh;
class UMaterialInterface;

/**
 *  Editor tool that sets up PCG cities.
 *
 *  "Build Now" does three things:
 *   1. creates/refreshes PCG graph assets in /Game/Sim/PCG
 *      (PCG_CityCore, PCG_CityOuter and pink versions for PinkCities).
 *      Open them in the PCG editor to tweak density, sizes and meshes by hand.
 *   2. places a PCG volume over every city (outer ring) plus a smaller one for
 *      the dense centre, sized from CityRadius.
 *   3. generates them. Results are baked into the level ("Generate On Demand"),
 *      so phones never run PCG while playing.
 *
 *  The graphs keep buildings off roads (ASimRoad splines) and off anything
 *  tagged "SimNoBuild" (depot yards, truck stops).
 */
UCLASS(NotBlueprintable)
class ASimPCGCityBuilder : public AActor
{
	GENERATED_BODY()

public:
	ASimPCGCityBuilder();

	/** city half-size in cm; cities not listed use DefaultCityRadius. Set 0 to skip a city. */
	UPROPERTY(EditAnywhere, Category="Cities") TMap<FString, float> CityRadius;
	UPROPERTY(EditAnywhere, Category="Cities", meta=(Units="cm")) float DefaultCityRadius = 55000.f;
	/** centre area as a fraction of the city size */
	UPROPERTY(EditAnywhere, Category="Cities") float CoreFraction = 0.35f;

	UPROPERTY(EditAnywhere, Category="Look") TObjectPtr<UStaticMesh> BuildingMesh;
	UPROPERTY(EditAnywhere, Category="Look") TArray<TObjectPtr<UMaterialInterface>> BuildingMaterials;
	UPROPERTY(EditAnywhere, Category="Look") TObjectPtr<UMaterialInterface> PinkMaterial;
	UPROPERTY(EditAnywhere, Category="Look") TArray<FString> PinkCities;

	/** keep buildings this far from a road's centre line, cm */
	UPROPERTY(EditAnywhere, Category="Rules", meta=(Units="cm")) float RoadClearance = 2200.f;
	UPROPERTY(EditAnywhere, Category="Rules", meta=(Units="cm")) float CoreBlockSize = 4000.f;
	UPROPERTY(EditAnywhere, Category="Rules", meta=(Units="cm")) float OuterBlockSize = 5500.f;
	UPROPERTY(EditAnywhere, Category="Rules", meta=(Units="cm")) float CullDistance = 400000.f;

	/** tick: (re)create graphs and city volumes, then generate */
	UPROPERTY(EditAnywhere, Category="Build") bool bBuildNow = false;
	/** tick: regenerate existing volumes only (after editing a graph) */
	UPROPERTY(EditAnywhere, Category="Build") bool bRegenerateNow = false;
	/** tick: remove all PCG city volumes and what they generated */
	UPROPERTY(EditAnywhere, Category="Build") bool bClearNow = false;

	UPROPERTY(VisibleAnywhere, Category="Build") FString LastResult;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;

private:
	void Build();
	void Regenerate();
	void Clear();
	void TagNoBuildAreas();
	void RemoveOldBlockCities();
	UPCGGraph* MakeGraph(const FString& Name, bool bCore, const TArray<UMaterialInterface*>& Materials);
	AActor* SpawnCityVolume(const FVector& Centre, float HalfSize, UPCGGraph* Graph, int32 Seed, bool bCore, const FString& Label);
#endif
};
