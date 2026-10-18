#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimMapImporter.generated.h"

class UStaticMesh;
class ASimRoadNode;

/**
 *  Editor tool: place one in a level that already has the landscape, set
 *  JsonFile (made by tools/osm_to_sim.py), then tick "Import Now".
 *  Spawns every road node, road (following the terrain) and a depot per city.
 *  Re-importing replaces what the previous import created.
 */
UCLASS(NotBlueprintable)
class ASimMapImporter : public AActor
{
	GENERATED_BODY()

public:
	ASimMapImporter();

	/** road-graph JSON from tools/osm_to_sim.py */
	UPROPERTY(EditAnywhere, Category="Import", meta=(FilePathFilter="json"))
	FFilePath JsonFile;

	/** mesh repeated along roads (a 1 m cube works as a placeholder) */
	UPROPERTY(EditAnywhere, Category="Import")
	TObjectPtr<UStaticMesh> RoadMesh;

	UPROPERTY(EditAnywhere, Category="Import")
	TObjectPtr<UMaterialInterface> RoadMaterial;

	/** distance between terrain samples along roads, cm */
	UPROPERTY(EditAnywhere, Category="Import", meta=(Units="cm"))
	float SampleSpacing = 1000.f;

	/** road surface height above the terrain, cm */
	UPROPERTY(EditAnywhere, Category="Import", meta=(Units="cm"))
	float RoadLift = 40.f;

	/** length of each road mesh tile, cm */
	UPROPERTY(EditAnywhere, Category="Import", meta=(Units="cm"))
	float TileLength = 2500.f;

	/** road slab thickness; most of it sits under the ground like an embankment, so hills never poke through */
	UPROPERTY(EditAnywhere, Category="Import", meta=(Units="cm"))
	float RoadThickness = 300.f;

	UPROPERTY(EditAnywhere, Category="Import")
	bool bSpawnDepots = true;

	/** junctions touching a road this fast are treated as flyovers (no lights), km/h */
	UPROPERTY(EditAnywhere, Category="Import")
	float NoLightsAtSpeed = 80.f;

	/** traffic lights where this many roads (or more) meet */
	UPROPERTY(EditAnywhere, Category="Import")
	int32 TrafficLightMinRoads = 3;

	/** one truck stop (dhaba) per this much road, cm. 0 = none */
	UPROPERTY(EditAnywhere, Category="Import", meta=(Units="cm"))
	float TruckStopSpacing = 500000.f;

	/** surface for depot yards and truck-stop pads (defaults to RoadMaterial) */
	UPROPERTY(EditAnywhere, Category="Import")
	TObjectPtr<UMaterialInterface> PadMaterial;

	// ---- terrain ----

	/** 16-bit grayscale PNG from tools/make_heightmap.py */
	UPROPERTY(EditAnywhere, Category="Terrain", meta=(FilePathFilter="png"))
	FFilePath HeightmapFile;

	/** values printed by make_heightmap.py (also in *_import.json) */
	UPROPERTY(EditAnywhere, Category="Terrain")
	FVector LandscapeLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category="Terrain")
	FVector LandscapeScale = FVector(100.f, 100.f, 100.f);

	UPROPERTY(EditAnywhere, Category="Terrain")
	TObjectPtr<UMaterialInterface> LandscapeMaterial;

	/** World Partition streaming cell size, in landscape components */
	UPROPERTY(EditAnywhere, Category="Terrain")
	int32 GridSizeInComponents = 2;

	/** tick to build the landscape from HeightmapFile (replaces a previous one) */
	UPROPERTY(EditAnywhere, Category="Terrain")
	bool bCreateTerrainNow = false;

	/** tick to load every part of this World Partition map in the editor (and re-save network actors) */
	UPROPERTY(EditAnywhere, Category="Import")
	bool bLoadWholeMapNow = false;

	/** tick to run the import (it unticks itself) */
	UPROPERTY(EditAnywhere, Category="Import")
	bool bImportNow = false;

	/** tick to delete everything a previous import created */
	UPROPERTY(EditAnywhere, Category="Import")
	bool bClearNow = false;

	// ---- scenery (cities, trees) ----

	UPROPERTY(EditAnywhere, Category="Scenery") TObjectPtr<UStaticMesh> BuildingMesh;
	UPROPERTY(EditAnywhere, Category="Scenery") TObjectPtr<UStaticMesh> TreeCrownMesh;
	UPROPERTY(EditAnywhere, Category="Scenery") TObjectPtr<UStaticMesh> TreeTrunkMesh;

	/** random pick per building */
	UPROPERTY(EditAnywhere, Category="Scenery") TArray<TObjectPtr<UMaterialInterface>> BuildingMaterials;
	/** Jaipur-style sandstone, used for cities in PinkCities */
	UPROPERTY(EditAnywhere, Category="Scenery") TObjectPtr<UMaterialInterface> PinkCityMaterial;
	UPROPERTY(EditAnywhere, Category="Scenery") TArray<FString> PinkCities;
	UPROPERTY(EditAnywhere, Category="Scenery") TArray<TObjectPtr<UMaterialInterface>> TreeMaterials;
	UPROPERTY(EditAnywhere, Category="Scenery") TObjectPtr<UMaterialInterface> TrunkMaterial;

	/** city radius in cm; cities not listed use DefaultCityRadius */
	UPROPERTY(EditAnywhere, Category="Scenery") TMap<FString, float> CityRadius;
	UPROPERTY(EditAnywhere, Category="Scenery", meta=(Units="cm")) float DefaultCityRadius = 55000.f;
	/** spacing of the city block grid */
	UPROPERTY(EditAnywhere, Category="Scenery", meta=(Units="cm")) float BlockSize = 4500.f;
	/** keep buildings this far from the road edge */
	UPROPERTY(EditAnywhere, Category="Scenery", meta=(Units="cm")) float BuildingSetback = 1200.f;

	UPROPERTY(EditAnywhere, Category="Scenery", meta=(Units="cm")) float RoadsideTreeSpacing = 1800.f;
	UPROPERTY(EditAnywhere, Category="Scenery") int32 GroveCount = 450;

	/** draw distance, cm */
	UPROPERTY(EditAnywhere, Category="Scenery", meta=(Units="cm")) float BuildingCullDistance = 400000.f;
	UPROPERTY(EditAnywhere, Category="Scenery", meta=(Units="cm")) float TreeCullDistance = 150000.f;
	/** size of countryside streaming squares */
	UPROPERTY(EditAnywhere, Category="Scenery", meta=(Units="cm")) float ChunkSize = 200000.f;
	UPROPERTY(EditAnywhere, Category="Scenery") int32 RandomSeed = 1947;

	/** tick to (re)generate cities and trees */
	UPROPERTY(EditAnywhere, Category="Scenery") bool bBuildSceneryNow = false;
	UPROPERTY(EditAnywhere, Category="Scenery") bool bClearSceneryNow = false;

	/** result of the last run */
	UPROPERTY(VisibleAnywhere, Category="Import")
	FString LastResult;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

private:
	void RunImport();
	void LoadWholeMap();
	void CreateTerrain();
	void ClearImported();
	void BuildScenery();
	void ClearScenery();
	float GroundZ(float X, float Y) const;
	AActor* SpawnPad(const FVector& Center, float Yaw, float SizeX, float SizeY, const FString& Label);
};
