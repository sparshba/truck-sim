#include "SimSceneryChunk.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

ASimSceneryChunk::ASimSceneryChunk()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ASimSceneryChunk::AddInstance(UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& WorldTransform,
	bool bCollision, float CullDistance)
{
	if (!Mesh) { return; }

	UHierarchicalInstancedStaticMeshComponent* Batch = nullptr;
	for (UHierarchicalInstancedStaticMeshComponent* B : Batches)
	{
		if (B && B->GetStaticMesh() == Mesh && B->GetMaterial(0) == Material) { Batch = B; break; }
	}

	if (!Batch)
	{
		Batch = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		// "Instance" components are saved with the actor (and cooked), unlike transient ones
		Batch->CreationMethod = EComponentCreationMethod::Instance;
		Batch->SetMobility(EComponentMobility::Static);
		Batch->SetupAttachment(RootComponent);
		Batch->SetStaticMesh(Mesh);
		if (Material) { Batch->SetMaterial(0, Material); }
		Batch->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Batch->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		// fade out with distance: keeps phones fast
		Batch->SetCullDistances(FMath::RoundToInt(CullDistance * 0.8f), FMath::RoundToInt(CullDistance));
		Batch->bCastDynamicShadow = bCollision; // trees: no shadows (cheap); buildings: shadows
		AddInstanceComponent(Batch);
		Batch->RegisterComponent();
		Batches.Add(Batch);
	}
	Batch->AddInstance(WorldTransform, /*bWorldSpace*/ true);
}

int32 ASimSceneryChunk::GetInstanceCount() const
{
	int32 N = 0;
	for (const UHierarchicalInstancedStaticMeshComponent* B : Batches) { if (B) { N += B->GetInstanceCount(); } }
	return N;
}
