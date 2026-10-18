#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimSceneryChunk.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

/**
 *  A patch of generated scenery (a city or a countryside square).
 *  Each mesh+material pair is one instanced component, so thousands of
 *  buildings/trees render in a handful of draw calls. World Partition
 *  streams chunks in and out by location.
 */
UCLASS(NotBlueprintable)
class ASimSceneryChunk : public AActor
{
	GENERATED_BODY()

public:
	ASimSceneryChunk();

	/** add one instance; creates the instanced component for this mesh/material on first use */
	void AddInstance(UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& WorldTransform,
		bool bCollision, float CullDistance);

	int32 GetInstanceCount() const;

private:
	UPROPERTY(VisibleAnywhere, Category="Scenery")
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Batches;
};
