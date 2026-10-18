#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SimRoadNetwork.generated.h"

class ASimRoad;
class ASimRoadNode;

/** One road traversed in a route, with its travel direction */
USTRUCT(BlueprintType)
struct FSimRouteLeg
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) TObjectPtr<ASimRoad> Road = nullptr;
	/** true = driving EndNode -> StartNode */
	UPROPERTY(BlueprintReadOnly) bool bReverse = false;
	/** where on this road (in travel distance) the leg starts / ends */
	UPROPERTY(BlueprintReadOnly) float FromDistance = 0.f;
	UPROPERTY(BlueprintReadOnly) float ToDistance = 0.f;
};

USTRUCT(BlueprintType)
struct FSimRoute
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) TArray<FSimRouteLeg> Legs;
	/** Polyline for drawing on the minimap / world map */
	UPROPERTY(BlueprintReadOnly) TArray<FVector> Points;
	UPROPERTY(BlueprintReadOnly) float LengthCm = 0.f;
	/** Estimated drive time using speed limits, seconds */
	UPROPERTY(BlueprintReadOnly) float EtaSeconds = 0.f;

	bool IsValid() const { return Legs.Num() > 0; }
};

/**
 *  Builds a graph from every ASimRoad/ASimRoadNode in the world and
 *  answers shortest-route queries (A*, cost = travel time).
 */
UCLASS()
class USimRoadNetwork : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Re-scan the level (call after streaming in new map regions) */
	UFUNCTION(BlueprintCallable, Category="Roads")
	void Rebuild();

	UFUNCTION(BlueprintCallable, Category="Roads")
	FSimRoute FindRoute(const FVector& From, const FVector& To) const;

	/** Nearest road to a point; returns distance along it and the gap in cm */
	UFUNCTION(BlueprintCallable, Category="Roads")
	ASimRoad* FindNearestRoad(const FVector& Location, float& OutDistanceAlong, float& OutGap) const;

	/** Roads leaving a node (in either direction they can be driven) */
	void GetExits(const ASimRoadNode* Node, TArray<TPair<ASimRoad*, bool>>& OutExits) const;

	const TArray<TObjectPtr<ASimRoad>>& GetRoads() const { return Roads; }

	/** nodes that have a CityName (for the world map screen) */
	UFUNCTION(BlueprintCallable, Category="Roads")
	TArray<ASimRoadNode*> GetCities() const;

	/** every road as a polyline, for drawing the world map */
	UFUNCTION(BlueprintCallable, Category="Roads")
	TArray<FVector> GetRoadPolyline(ASimRoad* Road, float Spacing = 2000.f) const;

private:
	UPROPERTY() TArray<TObjectPtr<ASimRoad>> Roads;

	/** node -> (road, bReverse) pairs that start at that node */
	TMap<const ASimRoadNode*, TArray<TPair<ASimRoad*, bool>>> Adjacency;

	void AppendLegPoints(const FSimRouteLeg& Leg, TArray<FVector>& OutPoints) const;
};
