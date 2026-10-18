#include "SimPCGCityBuilder.h"
#include "SimRoad.h"
#include "SimCompanyDepot.h"
#include "SimServiceStation.h"
#include "SimSceneryChunk.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/BillboardComponent.h"

#if WITH_EDITOR
#include "PCGGraph.h"
#include "PCGNode.h"
#include "PCGComponent.h"
#include "PCGVolume.h"
#include "PCGCommon.h"
#include "PCGInputOutputSettings.h"
#include "Elements/PCGSurfaceSampler.h"
#include "Elements/PCGSplineSampler.h"
#include "Elements/PCGTransformPoints.h"
#include "Elements/PCGSelfPruning.h"
#include "Elements/PCGDifferenceElement.h"
#include "Elements/PCGStaticMeshSpawner.h"
#include "Elements/PCGDataFromActor.h"
#include "Elements/PCGTypedGetter.h"
#include "MeshSelectors/PCGMeshSelectorWeighted.h"
#include "Builders/CubeBuilder.h"
#include "ActorFactories/ActorFactory.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#endif

namespace
{
	const FName CityVolumeTag(TEXT("SimPCGCity"));
	const FName CoreTag(TEXT("SimCityCore"));
	const FName NoBuildTag(TEXT("SimNoBuild"));
}

ASimPCGCityBuilder::ASimPCGCityBuilder()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Icon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Icon")))
	{
		Icon->SetupAttachment(RootComponent);
	}
#endif
	bIsEditorOnlyActor = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) { BuildingMesh = Cube.Object; }

	CityRadius.Add(TEXT("Delhi"), 150000.f);
	CityRadius.Add(TEXT("Jaipur"), 120000.f);
	CityRadius.Add(TEXT("Agra"), 100000.f);
	CityRadius.Add(TEXT("Gurgaon"), 95000.f);
	CityRadius.Add(TEXT("Greater Noida"), 85000.f);
	CityRadius.Add(TEXT("Aligarh"), 70000.f);
	CityRadius.Add(TEXT("Mathura"), 65000.f);
	CityRadius.Add(TEXT("Alwar"), 65000.f);
	PinkCities.Add(TEXT("Jaipur"));
}

#if WITH_EDITOR

void ASimPCGCityBuilder::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	const FName P = Event.GetPropertyName();
	if (P == GET_MEMBER_NAME_CHECKED(ASimPCGCityBuilder, bBuildNow) && bBuildNow) { bBuildNow = false; Build(); }
	else if (P == GET_MEMBER_NAME_CHECKED(ASimPCGCityBuilder, bRegenerateNow) && bRegenerateNow) { bRegenerateNow = false; Regenerate(); }
	else if (P == GET_MEMBER_NAME_CHECKED(ASimPCGCityBuilder, bClearNow) && bClearNow) { bClearNow = false; Clear(); LastResult = TEXT("Cleared"); }
}

void ASimPCGCityBuilder::Clear()
{
	TArray<AActor*> Old;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It) { if (It->ActorHasTag(CityVolumeTag)) { Old.Add(*It); } }
	for (AActor* A : Old) { GetWorld()->EditorDestroyActor(A, true); }
}

void ASimPCGCityBuilder::TagNoBuildAreas()
{
	// depot yards / truck-stop pads (static meshes made by the map importer), depots and stations
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const bool bPad = It->IsA<AStaticMeshActor>() && It->ActorHasTag(TEXT("SimImported"));
		if ((bPad || It->IsA<ASimCompanyDepot>() || It->IsA<ASimServiceStation>()) && !It->ActorHasTag(NoBuildTag))
		{
			It->Modify();
			It->Tags.Add(NoBuildTag);
		}
	}
}

void ASimPCGCityBuilder::RemoveOldBlockCities()
{
	// the earlier C++ generator's city chunks would overlap the PCG cities
	TArray<AActor*> Old;
	for (TActorIterator<ASimSceneryChunk> It(GetWorld()); It; ++It)
	{
		if (It->GetActorLabel().StartsWith(TEXT("City_"))) { Old.Add(*It); }
	}
	for (AActor* A : Old) { GetWorld()->EditorDestroyActor(A, true); }
}

UPCGGraph* ASimPCGCityBuilder::MakeGraph(const FString& Name, bool bCore, const TArray<UMaterialInterface*>& Materials)
{
	const FString PackagePath = TEXT("/Game/Sim/PCG/") + Name;
	UPCGGraph* Graph = LoadObject<UPCGGraph>(nullptr, *(PackagePath + TEXT(".") + Name));
	if (!Graph)
	{
		UPackage* Package = CreatePackage(*PackagePath);
		Graph = NewObject<UPCGGraph>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
		FAssetRegistryModule::AssetCreated(Graph);
	}
	else
	{
		// rebuild from scratch so re-running gives the same graph
		TArray<UPCGNode*> Nodes = Graph->GetNodes();
		for (UPCGNode* N : Nodes) { Graph->RemoveNode(N); }
	}
	Graph->Modify();

	UPCGNode* In = Graph->GetInputNode();
	auto At = [](UPCGNode* N, int32 X, int32 Y) { N->PositionX = X; N->PositionY = Y; };

	// 1. points over the landscape inside the volume, one per block
	UPCGSurfaceSamplerSettings* Sampler = nullptr;
	UPCGNode* SamplerNode = Graph->AddNodeOfType(Sampler);
	const float Block = bCore ? CoreBlockSize : OuterBlockSize;
	Sampler->PointsPerSquaredMeter = 1.f / FMath::Square(Block / 100.f);
	Sampler->PointExtents = FVector(Block * 0.3f, Block * 0.3f, 100.f);
	Sampler->Looseness = 1.f;
	At(SamplerNode, 300, 0);
	// UE 5.8: the graph input only has "In" (the volume itself); landscape comes from its own node
	UPCGGetLandscapeSettings* GetLand = nullptr;
	UPCGNode* GetLandNode = Graph->AddNodeOfType(GetLand);
	GetLand->ActorSelector.ActorFilter = EPCGActorFilter::AllWorldActors;
	GetLand->ActorSelector.bSelectMultiple = true;
	At(GetLandNode, 0, -150);
	Graph->AddEdge(GetLandNode, PCGPinConstants::DefaultOutputLabel, SamplerNode, PCGSurfaceSamplerConstants::SurfaceLabel);
	Graph->AddEdge(In, PCGPinConstants::DefaultInputLabel, SamplerNode, PCGSurfaceSamplerConstants::BoundingShapeLabel);

	// 2. road centre lines -> fat points = "no build" strips
	UPCGGetSplineSettings* GetRoads = nullptr;
	UPCGNode* GetRoadsNode = Graph->AddNodeOfType(GetRoads);
	GetRoads->ActorSelector.ActorFilter = EPCGActorFilter::AllWorldActors;
	GetRoads->ActorSelector.ActorSelection = EPCGActorSelection::ByClass;
	GetRoads->ActorSelector.ActorSelectionClass = ASimRoad::StaticClass();
	GetRoads->ActorSelector.bSelectMultiple = true;
	GetRoads->Mode = EPCGGetDataFromActorMode::ParseActorComponents;
	At(GetRoadsNode, 0, 300);

	UPCGSplineSamplerSettings* RoadSampler = nullptr;
	UPCGNode* RoadSamplerNode = Graph->AddNodeOfType(RoadSampler);
	RoadSampler->SamplerParams.Dimension = EPCGSplineSamplingDimension::OnSpline;
	RoadSampler->SamplerParams.Mode = EPCGSplineSamplingMode::Distance;
	RoadSampler->SamplerParams.DistanceIncrement = 800.f;
	At(RoadSamplerNode, 300, 300);
	Graph->AddEdge(GetRoadsNode, PCGPinConstants::DefaultOutputLabel, RoadSamplerNode, PCGSplineSamplerConstants::SplineLabel);

	UPCGTransformPointsSettings* Widen = nullptr;
	UPCGNode* WidenNode = Graph->AddNodeOfType(Widen);
	Widen->bUniformScale = false;
	// spline points are 1 m boxes (extent 50); scale them to the clearance width
	Widen->ScaleMin = Widen->ScaleMax = FVector(RoadClearance / 50.f, RoadClearance / 50.f, 40.f);
	Widen->bAbsoluteScale = true;
	At(WidenNode, 600, 300);
	Graph->AddEdge(RoadSamplerNode, PCGPinConstants::DefaultOutputLabel, WidenNode, PCGPinConstants::DefaultInputLabel);

	// 3. yards / stations (and the city centre, for the outer ring) as no-build boxes
	auto GetTagged = [&](FName Tag, int32 Y) -> UPCGNode*
	{
		UPCGDataFromActorSettings* S = nullptr;
		UPCGNode* N = Graph->AddNodeOfType(S);
		S->ActorSelector.ActorFilter = EPCGActorFilter::AllWorldActors;
		S->ActorSelector.ActorSelection = EPCGActorSelection::ByTag;
		S->ActorSelector.ActorSelectionTag = Tag;
		S->ActorSelector.bSelectMultiple = true;
		S->Mode = EPCGGetDataFromActorMode::GetSinglePoint; // one box per actor = its bounds
		At(N, 300, Y);
		return N;
	};
	UPCGNode* YardsNode = GetTagged(NoBuildTag, 550);

	UPCGDifferenceSettings* Diff = nullptr;
	UPCGNode* DiffNode = Graph->AddNodeOfType(Diff);
	Diff->DensityFunction = EPCGDifferenceDensityFunction::Binary;
	At(DiffNode, 900, 0);
	Graph->AddEdge(SamplerNode, PCGPinConstants::DefaultOutputLabel, DiffNode, PCGDifferenceConstants::SourceLabel);
	Graph->AddEdge(WidenNode, PCGPinConstants::DefaultOutputLabel, DiffNode, PCGDifferenceConstants::DifferencesLabel);
	Graph->AddEdge(YardsNode, PCGPinConstants::DefaultOutputLabel, DiffNode, PCGDifferenceConstants::DifferencesLabel);
	if (!bCore)
	{
		UPCGNode* CoreNode = GetTagged(CoreTag, 750);
		Graph->AddEdge(CoreNode, PCGPinConstants::DefaultOutputLabel, DiffNode, PCGDifferenceConstants::DifferencesLabel);
	}

	// 4. no overlapping plots
	UPCGSelfPruningSettings* Prune = nullptr;
	UPCGNode* PruneNode = Graph->AddNodeOfType(Prune);
	At(PruneNode, 1200, 0);
	Graph->AddEdge(DiffNode, PCGPinConstants::DefaultOutputLabel, PruneNode, PCGPinConstants::DefaultInputLabel);

	// 5. building size. The cube's pivot is its centre, so half of each block sits
	//    underground: visible height = scale Z * 50 cm. That keeps slopes gap-free.
	UPCGTransformPointsSettings* Size = nullptr;
	UPCGNode* SizeNode = Graph->AddNodeOfType(Size);
	Size->bUniformScale = false;
	Size->bAbsoluteScale = true;
	const float Foot = Block / 100.f;
	Size->ScaleMin = FVector(Foot * 0.45f, Foot * 0.45f, bCore ? 24.f : 12.f);  // core 12 m+, outer 6 m+
	Size->ScaleMax = FVector(Foot * 0.75f, Foot * 0.75f, bCore ? 110.f : 32.f); // core up to 55 m
	Size->RotationMin = FRotator(0, -4, 0);
	Size->RotationMax = FRotator(0, 4, 0);
	At(SizeNode, 1500, 0);
	Graph->AddEdge(PruneNode, PCGPinConstants::DefaultOutputLabel, SizeNode, PCGPinConstants::DefaultInputLabel);

	// 6. spawn: one weighted entry per colour, all instanced
	UPCGStaticMeshSpawnerSettings* Spawn = nullptr;
	UPCGNode* SpawnNode = Graph->AddNodeOfType(Spawn);
	Spawn->SetMeshSelectorType(UPCGMeshSelectorWeighted::StaticClass());
	if (UPCGMeshSelectorWeighted* Sel = Cast<UPCGMeshSelectorWeighted>(Spawn->MeshSelectorParameters))
	{
		Sel->MeshEntries.Reset();
		for (UMaterialInterface* Mat : Materials)
		{
			FPCGMeshSelectorWeightedEntry E(BuildingMesh, 1);
			E.Descriptor.OverrideMaterials.Add(Mat);
			E.Descriptor.InstanceStartCullDistance = FMath::RoundToInt(CullDistance * 0.8f);
			E.Descriptor.InstanceEndCullDistance = FMath::RoundToInt(CullDistance);
			E.Descriptor.bCastShadow = true;
			Sel->MeshEntries.Add(E);
		}
	}
	Spawn->bApplyMeshBoundsToPoints = true;
	At(SpawnNode, 1800, 0);
	Graph->AddEdge(SizeNode, PCGPinConstants::DefaultOutputLabel, SpawnNode, PCGPinConstants::DefaultInputLabel);

	Graph->MarkPackageDirty();
	return Graph;
}

AActor* ASimPCGCityBuilder::SpawnCityVolume(const FVector& Centre, float HalfSize, UPCGGraph* Graph, int32 Seed, bool bCore, const FString& Label)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APCGVolume* Vol = GetWorld()->SpawnActor<APCGVolume>(Centre, FRotator::ZeroRotator, Params);
	if (!Vol) { return nullptr; }

	// give the volume a 200 cm cube brush, then scale it to the city
	UCubeBuilder* Cube = NewObject<UCubeBuilder>();
	Cube->X = Cube->Y = Cube->Z = 200.f;
	// creates the brush model + collision exactly like dragging a volume in from the editor
	UActorFactory::CreateBrushForVolumeActor(Vol, Cube);
	Vol->SetActorScale3D(FVector(HalfSize / 100.f, HalfSize / 100.f, 300.f)); // 600 m tall: covers any hill

	Vol->Tags.Add(CityVolumeTag);
	Vol->MarkPackageDirty(); // new actors must be dirty or Save All skips them
	if (bCore) { Vol->Tags.Add(CoreTag); }
	Vol->SetActorLabel(Label);
	Vol->SetFolderPath(TEXT("Map/PCGCities"));

	if (UPCGComponent* PCG = Vol->FindComponentByClass<UPCGComponent>())
	{
		PCG->SetGraph(Graph);
		PCG->Seed = Seed;
		// bake in the editor; never regenerate on phones
		PCG->GenerationTrigger = EPCGComponentGenerationTrigger::GenerateOnDemand;
	}
	return Vol;
}

void ASimPCGCityBuilder::Regenerate()
{
	int32 N = 0;
	for (TActorIterator<APCGVolume> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(CityVolumeTag)) { continue; }
		if (UPCGComponent* PCG = It->FindComponentByClass<UPCGComponent>()) { PCG->Generate(true); It->MarkPackageDirty(); ++N; }
	}
	LastResult = FString::Printf(TEXT("Regenerating %d PCG city volumes (runs in the background)"), N);
}

void ASimPCGCityBuilder::Build()
{
	Clear();
	RemoveOldBlockCities();
	TagNoBuildAreas();

	TArray<UMaterialInterface*> Normal;
	for (UMaterialInterface* M : BuildingMaterials) { if (M) { Normal.Add(M); } }
	if (Normal.Num() == 0) { Normal.Add(nullptr); }
	TArray<UMaterialInterface*> Pink;
	Pink.Add(PinkMaterial ? PinkMaterial.Get() : Normal[0]);

	UPCGGraph* Core = MakeGraph(TEXT("PCG_CityCore"), true, Normal);
	UPCGGraph* Outer = MakeGraph(TEXT("PCG_CityOuter"), false, Normal);
	UPCGGraph* PinkCore = MakeGraph(TEXT("PCG_CityCore_Pink"), true, Pink);
	UPCGGraph* PinkOuter = MakeGraph(TEXT("PCG_CityOuter_Pink"), false, Pink);

	int32 Cities = 0;
	for (TActorIterator<ASimRoadNode> It(GetWorld()); It; ++It)
	{
		if (It->CityName.IsEmpty()) { continue; }
		const FString Name = It->CityName.ToString();
		const float* R = CityRadius.Find(Name);
		const float Half = R ? *R : DefaultCityRadius;
		if (Half <= 0.f) { continue; } // hand-built city: skip
		const bool bPink = PinkCities.Contains(Name);
		const FVector C = It->GetActorLocation();
		const int32 Seed = (int32)GetTypeHash(Name);

		// core first, so the outer graph can cut it out
		SpawnCityVolume(C, Half * CoreFraction, bPink ? PinkCore : Core, Seed, true, TEXT("PCGCity_") + Name + TEXT("_Centre"));
		SpawnCityVolume(C, Half, bPink ? PinkOuter : Outer, Seed + 1, false, TEXT("PCGCity_") + Name);
		++Cities;
	}

	Regenerate();
	LastResult = FString::Printf(TEXT("Built 4 PCG graphs and %d cities (%d volumes); generating in the background"), Cities, Cities * 2);
	UE_LOG(LogTemp, Display, TEXT("SimPCGCityBuilder: %s"), *LastResult);
}

#endif
