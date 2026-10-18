#include "SimMapImporter.h"
#include "SimRoad.h"
#include "SimCompanyDepot.h"
#include "SimTrafficLight.h"
#include "SimServiceStation.h"
#include "SimWorldSettings.h"
#include "SimSceneryChunk.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/BillboardComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/ConstructorHelpers.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "LandscapeProxy.h"
#include "LandscapeSubsystem.h"
#include "IImageWrapper.h"
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/WorldPartitionEditorLoaderAdapter.h"
#include "WorldPartition/LoaderAdapter/LoaderAdapterShape.h"
#include "SimTrafficLight.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"

namespace
{
	const FName ImportTag(TEXT("SimImported"));
}

ASimMapImporter::ASimMapImporter()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Icon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Icon")))
	{
		Icon->SetupAttachment(RootComponent);
	}
#endif
	bIsEditorOnlyActor = true; // not needed in the shipped game

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cube.Succeeded()) { RoadMesh = Cube.Object; BuildingMesh = Cube.Object; }
	if (Sphere.Succeeded()) { TreeCrownMesh = Sphere.Object; }
	if (Cylinder.Succeeded()) { TreeTrunkMesh = Cylinder.Object; }

	// rough city sizes (game cm) for the Golden Triangle; others use DefaultCityRadius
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
void ASimMapImporter::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	const FName Prop = Event.GetPropertyName();
	if (Prop == GET_MEMBER_NAME_CHECKED(ASimMapImporter, bImportNow) && bImportNow)
	{
		bImportNow = false;
		RunImport();
	}
	else if (Prop == GET_MEMBER_NAME_CHECKED(ASimMapImporter, bLoadWholeMapNow) && bLoadWholeMapNow)
	{
		bLoadWholeMapNow = false;
		LoadWholeMap();
	}
	else if (Prop == GET_MEMBER_NAME_CHECKED(ASimMapImporter, bCreateTerrainNow) && bCreateTerrainNow)
	{
		bCreateTerrainNow = false;
		CreateTerrain();
	}
	else if (Prop == GET_MEMBER_NAME_CHECKED(ASimMapImporter, bBuildSceneryNow) && bBuildSceneryNow)
	{
		bBuildSceneryNow = false;
		BuildScenery();
	}
	else if (Prop == GET_MEMBER_NAME_CHECKED(ASimMapImporter, bClearSceneryNow) && bClearSceneryNow)
	{
		bClearSceneryNow = false;
		ClearScenery();
		LastResult = TEXT("Scenery cleared");
	}
	else if (Prop == GET_MEMBER_NAME_CHECKED(ASimMapImporter, bClearNow) && bClearNow)
	{
		bClearNow = false;
		ClearImported();
		LastResult = TEXT("Cleared");
	}
}
#endif

void ASimMapImporter::ClearImported()
{
	TArray<AActor*> ToDelete;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(ImportTag)) { ToDelete.Add(*It); }
	}
	for (AActor* A : ToDelete)
	{
#if WITH_EDITOR
		GetWorld()->EditorDestroyActor(A, true);
#else
		A->Destroy();
#endif
	}
}

float ASimMapImporter::GroundZ(float X, float Y) const
{
	// hit the landscape/terrain only, not roads we've already placed
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SimImportGround), true);
	for (TActorIterator<ASimRoad> It(GetWorld()); It; ++It) { Params.AddIgnoredActor(*It); }
	for (TActorIterator<ASimSceneryChunk> It(GetWorld()); It; ++It) { Params.AddIgnoredActor(*It); }
	const FVector Start(X, Y, 2000000.f), End(X, Y, -2000000.f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params))
	{
		return Hit.ImpactPoint.Z;
	}
	return 0.f;
}

void ASimMapImporter::RunImport()
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *JsonFile.FilePath))
	{
		LastResult = FString::Printf(TEXT("Can't read %s"), *JsonFile.FilePath);
		return;
	}
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		LastResult = TEXT("Invalid JSON");
		return;
	}

	ClearImported();
	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const float CentreOffset = RoadLift - RoadThickness * 0.5f;

	// ---- nodes ----
	TMap<int32, ASimRoadNode*> Nodes;
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("nodes")))
	{
		const TSharedPtr<FJsonObject> N = V->AsObject();
		const float X = N->GetNumberField(TEXT("x")), Y = N->GetNumberField(TEXT("y"));
		ASimRoadNode* Node = World->SpawnActor<ASimRoadNode>(FVector(X, Y, GroundZ(X, Y) + CentreOffset), FRotator::ZeroRotator, Params);
		if (!Node) { continue; }
		const FString City = N->GetStringField(TEXT("city"));
		Node->CityName = FText::FromString(City);
		Node->Tags.Add(ImportTag);
		Node->MarkPackageDirty(); // new actors must be dirty or Save All skips them
#if WITH_EDITOR
		Node->SetActorLabel(City.IsEmpty() ? FString::Printf(TEXT("Junction_%d"), (int32)N->GetNumberField(TEXT("id"))) : FString::Printf(TEXT("City_%s"), *City));
		Node->SetFolderPath(TEXT("Map/Nodes"));
#endif
		Nodes.Add((int32)N->GetNumberField(TEXT("id")), Node);
	}

	// ---- roads ----
	int32 RoadCount = 0;
	double TotalCm = 0.0;
	TMap<ASimRoadNode*, FVector> FirstDirAtCity;
	TMap<ASimRoadNode*, int32> Degree;
	TSet<ASimRoadNode*> FastJunctions; // expressway interchanges
	TArray<ASimRoad*> SpawnedRoads;
	for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("roads")))
	{
		const TSharedPtr<FJsonObject> R = V->AsObject();
		ASimRoadNode* A = Nodes.FindRef((int32)R->GetNumberField(TEXT("a")));
		ASimRoadNode* B = Nodes.FindRef((int32)R->GetNumberField(TEXT("b")));
		if (!A || !B) { continue; }

		// densify the polyline so the road follows hills between OSM points
		TArray<FVector2D> Poly;
		for (const TSharedPtr<FJsonValue>& P : R->GetArrayField(TEXT("points")))
		{
			const TArray<TSharedPtr<FJsonValue>>& XY = P->AsArray();
			Poly.Add(FVector2D(XY[0]->AsNumber(), XY[1]->AsNumber()));
		}
		TArray<FVector> Points;
		for (int32 i = 0; i + 1 < Poly.Num(); ++i)
		{
			const float SegLen = FVector2D::Distance(Poly[i], Poly[i + 1]);
			TotalCm += SegLen;
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(SegLen / SampleSpacing));
			for (int32 s = 0; s < Steps; ++s)
			{
				const FVector2D P = FMath::Lerp(Poly[i], Poly[i + 1], (float)s / Steps);
				Points.Add(FVector(P.X, P.Y, GroundZ(P.X, P.Y) + CentreOffset));
			}
		}
		const FVector2D Last = Poly.Last();
		Points.Add(FVector(Last.X, Last.Y, GroundZ(Last.X, Last.Y) + CentreOffset));
		if (Points.Num() < 2) { continue; }

		ASimRoad* Road = World->SpawnActor<ASimRoad>(Points[0], FRotator::ZeroRotator, Params);
		if (!Road) { continue; }
		Road->StartNode = A;
		Road->EndNode = B;
		Road->LanesPerDirection = (int32)R->GetNumberField(TEXT("lanes"));
		Road->SpeedLimitKmh = R->GetNumberField(TEXT("speed"));
		Road->RoadMesh = RoadMesh;
		Road->RoadMaterial = RoadMaterial;
		Road->TileLength = TileLength;
		Road->MeshThicknessScale = RoadThickness / FMath::Max(1.f, RoadMesh ? RoadMesh->GetBounds().BoxExtent.Z * 2.f : 100.f);
		Road->SurfaceZOffset = RoadThickness * 0.5f;
		Road->Tags.Add(ImportTag);
		Road->MarkPackageDirty(); // new actors must be dirty or Save All skips them
		Road->SetPathPoints(Points);
#if WITH_EDITOR
		Road->SetActorLabel(FString::Printf(TEXT("Road_%s_%s"), *A->GetActorLabel(), *B->GetActorLabel()));
		Road->SetFolderPath(TEXT("Map/Roads"));
#endif
		++RoadCount;
		SpawnedRoads.Add(Road);
		Degree.FindOrAdd(A)++;
		Degree.FindOrAdd(B)++;
		if (Road->SpeedLimitKmh >= NoLightsAtSpeed) { FastJunctions.Add(A); FastJunctions.Add(B); }

		// remember a road direction at each city, to line the depot up with it
		if (!A->CityName.IsEmpty() && !FirstDirAtCity.Contains(A)) { FirstDirAtCity.Add(A, (Points[1] - Points[0]).GetSafeNormal2D()); }
		if (!B->CityName.IsEmpty() && !FirstDirAtCity.Contains(B)) { FirstDirAtCity.Add(B, (Points[Points.Num() - 2] - Points.Last()).GetSafeNormal2D()); }
	}

	// ---- one company depot beside each city, off the road ----
	int32 DepotCount = 0;
	if (bSpawnDepots)
	{
		for (const auto& Pair : FirstDirAtCity)
		{
			const FVector Dir = Pair.Value.IsNearlyZero() ? FVector::ForwardVector : Pair.Value;
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir); // to the right of the road
			const FVector2D P2(Pair.Key->GetActorLocation() + Side * 6000.f);
			const FVector Loc(P2.X, P2.Y, GroundZ(P2.X, P2.Y) + 5.f);
			ASimCompanyDepot* Depot = World->SpawnActor<ASimCompanyDepot>(Loc, Dir.Rotation(), Params);
			if (!Depot) { continue; }
			SpawnPad(Loc, Dir.Rotation().Yaw, 7000.f, 5000.f, TEXT("Yard_") + Pair.Key->CityName.ToString());
			Depot->CityName = Pair.Key->CityName;
			Depot->CompanyName = FText::FromString(Pair.Key->CityName.ToString() + TEXT(" Freight Hub"));
			Depot->Tags.Add(ImportTag);
			Depot->MarkPackageDirty(); // new actors must be dirty or Save All skips them
#if WITH_EDITOR
			Depot->SetActorLabel(TEXT("Depot_") + Pair.Key->CityName.ToString());
			Depot->SetFolderPath(TEXT("Map/Depots"));
#endif
			++DepotCount;
		}
	}

	// ---- traffic lights at real junctions ----
	int32 LightCount = 0;
	for (const auto& Pair : Degree)
	{
		if (Pair.Value < TrafficLightMinRoads || FastJunctions.Contains(Pair.Key)) { continue; }
		ASimTrafficLight* Light = World->SpawnActor<ASimTrafficLight>(Pair.Key->GetActorLocation(), FRotator::ZeroRotator, Params);
		if (!Light) { continue; }
		Light->Junction = Pair.Key;
		Light->Tags.Add(ImportTag);
		Light->MarkPackageDirty(); // new actors must be dirty or Save All skips them
#if WITH_EDITOR
		Light->SetActorLabel(TEXT("Lights_") + Pair.Key->GetActorLabel());
		Light->SetFolderPath(TEXT("Map/TrafficLights"));
#endif
		++LightCount;
	}

	// ---- truck stops (dhabas) along long roads, on the kerb side ----
	int32 StopCount = 0;
	if (TruckStopSpacing > 0.f)
	{
		const float Side = USimWorldSettings::LeftHandTraffic() ? -1.f : 1.f;
		// distance carries over from road to road, so short pieces still get stops
		float Carry = TruckStopSpacing * 0.5f;
		for (ASimRoad* Road : SpawnedRoads)
		{
			const float Len = Road->GetLength();
			// Carry = road driven since the last stop. Keep stops 30 m clear of junction ends.
			TArray<float> Spots;
			float Next = FMath::Max(3000.f, TruckStopSpacing - Carry);
			while (Next < Len - 3000.f) { Spots.Add(Next); Next += TruckStopSpacing; }
			Carry = Spots.Num() ? Len - Spots.Last() : Carry + Len;
			for (const float D : Spots)
			{
				const USplineComponent* Sp = Road->GetSpline();
				const FVector C = Sp->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
				const FVector Dir = Sp->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World).GetSafeNormal2D();
				const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir);
				const FVector2D P2(C + Right * Side * (Road->GetRoadWidth() * 0.5f + 2500.f));
				const FVector Ground(P2.X, P2.Y, GroundZ(P2.X, P2.Y));
				SpawnPad(Ground, Dir.Rotation().Yaw, 4500.f, 2400.f, FString::Printf(TEXT("DhabaPad_%d"), StopCount + 1));
				ASimServiceStation* Stop = World->SpawnActor<ASimServiceStation>(Ground + FVector(0, 0, 400.f), Dir.Rotation(), Params);
				if (!Stop) { continue; }
				Stop->StationName = FText::FromString(FString::Printf(TEXT("Highway Dhaba %d"), StopCount + 1));
				Stop->bHasFuel = true;
				Stop->bHasSleep = true;
				Stop->bHasRepair = (StopCount % 2 == 0); // every other stop has a mechanic
				Stop->Tags.Add(ImportTag);
				Stop->MarkPackageDirty(); // new actors must be dirty or Save All skips them
#if WITH_EDITOR
				Stop->SetActorLabel(FString::Printf(TEXT("Dhaba_%d"), StopCount + 1));
				Stop->SetFolderPath(TEXT("Map/TruckStops"));
#endif
				++StopCount;
			}
		}
	}

	LastResult = FString::Printf(TEXT("Imported %d nodes, %d roads (%.1f km), %d depots, %d traffic lights, %d truck stops"),
		Nodes.Num(), RoadCount, TotalCm / 100000.0, DepotCount, LightCount, StopCount);
	UE_LOG(LogTemp, Display, TEXT("SimMapImporter: %s"), *LastResult);
}

void ASimMapImporter::CreateTerrain()
{
#if WITH_EDITOR
	// ---- read the 16-bit heightmap ----
	TArray<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *HeightmapFile.FilePath))
	{
		LastResult = FString::Printf(TEXT("Can't read %s"), *HeightmapFile.FilePath);
		return;
	}
	IImageWrapperModule& Images = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	TSharedPtr<IImageWrapper> Png = Images.CreateImageWrapper(EImageFormat::PNG);
	TArray<uint8> Raw;
	if (!Png.IsValid() || !Png->SetCompressed(FileData.GetData(), FileData.Num()) || !Png->GetRaw(ERGBFormat::Gray, 16, Raw))
	{
		LastResult = TEXT("Heightmap must be a 16-bit grayscale PNG");
		return;
	}
	const int32 Width = Png->GetWidth(), Height = Png->GetHeight();

	// Unreal sizes: (components * sections * quads) + 1. 2 sections of 63 quads = 126 per component
	constexpr int32 QuadsPerSection = 63, SectionsPerComponent = 2;
	constexpr int32 QuadsPerComponent = QuadsPerSection * SectionsPerComponent;
	if ((Width - 1) % QuadsPerComponent != 0 || (Height - 1) % QuadsPerComponent != 0)
	{
		LastResult = FString::Printf(TEXT("Heightmap %dx%d isn't a landscape size (use 2017, 4033, ...)"), Width, Height);
		return;
	}

	TArray<uint16> Heights;
	Heights.SetNumUninitialized(Width * Height);
	FMemory::Memcpy(Heights.GetData(), Raw.GetData(), Heights.Num() * sizeof(uint16));

	// ---- remove an older landscape made by this tool ----
	TArray<AActor*> OldTerrain;
	for (TActorIterator<ALandscapeProxy> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("SimTerrain"))) { OldTerrain.Add(*It); }
	}
	for (AActor* A : OldTerrain) { GetWorld()->EditorDestroyActor(A, true); }

	// ---- spawn + import, the same way the Landscape editor's "Import" does ----
	ALandscape* Landscape = GetWorld()->SpawnActor<ALandscape>(LandscapeLocation, FRotator::ZeroRotator);
	Landscape->SetActorRelativeScale3D(LandscapeScale);
	Landscape->LandscapeMaterial = LandscapeMaterial;
	Landscape->Tags.Add(TEXT("SimTerrain"));

	TMap<FGuid, TArray<uint16>> HeightData;
	HeightData.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> LayerData;
	LayerData.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	Landscape->Import(FGuid::NewGuid(), 0, 0, Width - 1, Height - 1, SectionsPerComponent, QuadsPerSection,
		HeightData, *HeightmapFile.FilePath, LayerData, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());
	Landscape->SetActorLabel(TEXT("Terrain"));
	Landscape->SetFolderPath(TEXT("Map"));

	ULandscapeInfo* Info = Landscape->GetLandscapeInfo();
	if (Info)
	{
		Info->UpdateLayerInfoMap(Landscape);
		// split into streaming proxies so phones only load nearby terrain
		if (GetWorld()->GetWorldPartition())
		{
			if (ULandscapeSubsystem* LS = GetWorld()->GetSubsystem<ULandscapeSubsystem>())
			{
				LS->ChangeGridSize(Info, FMath::Max(1, GridSizeInComponents));
			}
		}
	}

	for (TActorIterator<ALandscapeProxy> It(GetWorld()); It; ++It) { It->MarkPackageDirty(); }
	const int32 Components = ((Width - 1) / QuadsPerComponent) * ((Height - 1) / QuadsPerComponent);
	LastResult = FString::Printf(TEXT("Terrain %dx%d created (%d components, %.1f km wide)"),
		Width, Height, Components, (Width - 1) * LandscapeScale.X / 100000.0);
	UE_LOG(LogTemp, Display, TEXT("SimMapImporter: %s"), *LastResult);
#endif
}

AActor* ASimMapImporter::SpawnPad(const FVector& Center, float Yaw, float SizeX, float SizeY, const FString& Label)
{
	if (!RoadMesh) { return nullptr; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// same embankment trick as roads: thick slab, top 20 cm above the ground
	const FVector Ext = RoadMesh->GetBounds().BoxExtent * 2.f;
	const float Thick = 200.f;
	AStaticMeshActor* Pad = GetWorld()->SpawnActor<AStaticMeshActor>(Center + FVector(0, 0, 20.f - Thick * 0.5f), FRotator(0, Yaw, 0), Params);
	if (!Pad) { return nullptr; }
	Pad->GetStaticMeshComponent()->SetStaticMesh(RoadMesh);
	Pad->GetStaticMeshComponent()->SetMaterial(0, PadMaterial ? PadMaterial.Get() : RoadMaterial.Get());
	Pad->SetActorScale3D(FVector(SizeX / Ext.X, SizeY / Ext.Y, Thick / Ext.Z));
	Pad->Tags.Add(ImportTag);
	Pad->MarkPackageDirty(); // new actors must be dirty or Save All skips them
	Pad->Tags.Add(TEXT("SimNoBuild")); // PCG cities keep clear of yards
#if WITH_EDITOR
	Pad->SetActorLabel(Label);
	Pad->SetFolderPath(TEXT("Map/Pads"));
#endif
	return Pad;
}

// ======================= scenery =======================

namespace
{
	const FName SceneryTag(TEXT("SimScenery"));

	/** road samples bucketed in a grid, for fast "how far is the nearest road" queries */
	struct FRoadIndex
	{
		struct FSample { FVector2D P; FVector2D Dir; float HalfWidth; };
		static constexpr float Cell = 5000.f;
		TMap<FIntPoint, TArray<FSample>> Grid;
		TArray<FSample> All;

		static FIntPoint Key(const FVector2D& P) { return FIntPoint(FMath::FloorToInt(P.X / Cell), FMath::FloorToInt(P.Y / Cell)); }

		void Add(const FSample& S) { Grid.FindOrAdd(Key(S.P)).Add(S); All.Add(S); }

		/** distance from P to the nearest road edge (negative = on the road); also returns that road's direction */
		float Clearance(const FVector2D& P, FVector2D* OutDir = nullptr) const
		{
			float Best = 1e9f;
			const FIntPoint K = Key(P);
			for (int32 dx = -1; dx <= 1; ++dx)
			for (int32 dy = -1; dy <= 1; ++dy)
			{
				if (const TArray<FSample>* Cell2 = Grid.Find(K + FIntPoint(dx, dy)))
				{
					for (const FSample& S : *Cell2)
					{
						const float D = FVector2D::Distance(P, S.P) - S.HalfWidth;
						if (D < Best) { Best = D; if (OutDir) { *OutDir = S.Dir; } }
					}
				}
			}
			return Best;
		}
	};
}

void ASimMapImporter::ClearScenery()
{
	TArray<AActor*> ToDelete;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(SceneryTag)) { ToDelete.Add(*It); }
	}
	for (AActor* A : ToDelete)
	{
#if WITH_EDITOR
		GetWorld()->EditorDestroyActor(A, true);
#else
		A->Destroy();
#endif
	}
}

void ASimMapImporter::BuildScenery()
{
	ClearScenery();
	UWorld* World = GetWorld();
	FRandomStream Rng(RandomSeed);

	// ---- index roads ----
	FRoadIndex Roads;
	FBox2D Bounds(ForceInit);
	for (TActorIterator<ASimRoad> It(World); It; ++It)
	{
		const USplineComponent* Sp = It->GetSpline();
		const float Len = Sp->GetSplineLength();
		const float Half = It->GetRoadWidth() * 0.5f;
		for (float D = 0.f; D <= Len; D += 500.f)
		{
			const FVector P = Sp->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
			const FVector Dir = Sp->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
			Roads.Add({ FVector2D(P), FVector2D(Dir).GetSafeNormal(), Half });
			Bounds += FVector2D(P);
		}
	}
	if (Roads.All.Num() == 0) { LastResult = TEXT("No roads - run Import first"); return; }

	// ---- yards (depots, dhabas) are no-build zones ----
	TArray<FBox2D> Yards;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		if (!It->ActorHasTag(ImportTag)) { continue; }
		const FBox B = It->GetComponentsBoundingBox().ExpandBy(1500.f);
		Yards.Add(FBox2D(FVector2D(B.Min), FVector2D(B.Max)));
	}
	auto InYard = [&Yards](const FVector2D& P) { for (const FBox2D& Y : Yards) { if (Y.IsInside(P)) { return true; } } return false; };

	// ---- cities ----
	struct FCity { FVector2D C; float R; FString Name; };
	TArray<FCity> Cities;
	for (TActorIterator<ASimRoadNode> It(World); It; ++It)
	{
		if (It->CityName.IsEmpty()) { continue; }
		const FString Name = It->CityName.ToString();
		const float* R = CityRadius.Find(Name);
		Cities.Add({ FVector2D(It->GetActorLocation()), R ? *R : DefaultCityRadius, Name });
	}
	auto CityAt = [&Cities](const FVector2D& P, float Pad) -> const FCity*
	{
		for (const FCity& C : Cities) { if (FVector2D::Distance(P, C.C) < C.R + Pad) { return &C; } }
		return nullptr;
	};

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto MakeChunk = [&](const FVector2D& Where, const FString& Label) -> ASimSceneryChunk*
	{
		ASimSceneryChunk* Chunk = World->SpawnActor<ASimSceneryChunk>(FVector(Where.X, Where.Y, GroundZ(Where.X, Where.Y)), FRotator::ZeroRotator, Params);
		Chunk->Tags.Add(SceneryTag);
		Chunk->MarkPackageDirty(); // new actors must be dirty or Save All skips them
#if WITH_EDITOR
		Chunk->SetActorLabel(Label);
		Chunk->SetFolderPath(TEXT("Map/Scenery"));
#endif
		return Chunk;
	};

	// countryside squares, created on demand
	TMap<FIntPoint, ASimSceneryChunk*> Country;
	auto CountryChunk = [&](const FVector2D& P) -> ASimSceneryChunk*
	{
		const FIntPoint K(FMath::FloorToInt(P.X / ChunkSize), FMath::FloorToInt(P.Y / ChunkSize));
		if (ASimSceneryChunk** Found = Country.Find(K)) { return *Found; }
		ASimSceneryChunk* C = MakeChunk(FVector2D((K.X + 0.5f) * ChunkSize, (K.Y + 0.5f) * ChunkSize), FString::Printf(TEXT("Country_%d_%d"), K.X, K.Y));
		Country.Add(K, C);
		return C;
	};

	auto PickTreeMat = [&]() -> UMaterialInterface* { return TreeMaterials.Num() ? TreeMaterials[Rng.RandRange(0, TreeMaterials.Num() - 1)].Get() : nullptr; };
	int32 TreeCount = 0;
	auto PlaceTree = [&](ASimSceneryChunk* Chunk, const FVector2D& P, float Size)
	{
		const float Z = GroundZ(P.X, P.Y);
		const float TrunkH = 250.f * Size;
		const float Crown = 500.f * Size * Rng.FRandRange(0.8f, 1.3f);
		// basic shapes are 100 cm; the cylinder's pivot is at its centre
		Chunk->AddInstance(TreeTrunkMesh, TrunkMaterial, FTransform(FRotator::ZeroRotator, FVector(P.X, P.Y, Z + TrunkH * 0.5f), FVector(0.35f * Size, 0.35f * Size, TrunkH / 100.f)), false, TreeCullDistance);
		Chunk->AddInstance(TreeCrownMesh, PickTreeMat(), FTransform(FRotator(0, Rng.FRandRange(0, 360), 0), FVector(P.X, P.Y, Z + TrunkH + Crown * 0.35f), FVector(Crown / 100.f, Crown / 100.f, Crown * 0.7f / 100.f)), false, TreeCullDistance);
		++TreeCount;
	};

	// ---- buildings ----
	int32 BuildingCount = 0;
	for (const FCity& City : Cities)
	{
		ASimSceneryChunk* Chunk = MakeChunk(City.C, TEXT("City_") + City.Name);
		const bool bPink = PinkCities.Contains(City.Name);
		const bool bBig = City.R >= 90000.f;

		// line the street grid up with the nearest road so blocks face it
		FVector2D GridDir(1, 0);
		Roads.Clearance(City.C, &GridDir);
		const FVector2D Across(-GridDir.Y, GridDir.X);
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(GridDir.Y, GridDir.X));
		const int32 Steps = FMath::CeilToInt(City.R / BlockSize);

		for (int32 i = -Steps; i <= Steps; ++i)
		for (int32 j = -Steps; j <= Steps; ++j)
		{
			const FVector2D Local(i * BlockSize + Rng.FRandRange(-0.15f, 0.15f) * BlockSize, j * BlockSize + Rng.FRandRange(-0.15f, 0.15f) * BlockSize);
			const float T = Local.Size() / City.R; // 0 centre .. 1 edge
			if (T > 1.f || Rng.FRand() > 0.85f - 0.55f * T * T) { continue; } // denser in the middle
			const FVector2D P = City.C + GridDir * Local.X + Across * Local.Y;
			if (Roads.Clearance(P) < BuildingSetback || InYard(P)) { continue; }

			const float FootX = Rng.FRandRange(0.45f, 0.75f) * BlockSize;
			const float FootY = Rng.FRandRange(0.45f, 0.75f) * BlockSize;
			const float Centre = FMath::Square(1.f - T);
			float Height = Rng.FRandRange(600.f, 1400.f) + Centre * Rng.FRandRange(0.f, bBig ? 5000.f : 1800.f);
			if (bBig && T < 0.25f && Rng.FRand() < 0.15f) { Height += Rng.FRandRange(3000.f, 7000.f); } // a few towers downtown

			UMaterialInterface* Mat = bPink && PinkCityMaterial ? PinkCityMaterial.Get()
				: (BuildingMaterials.Num() ? BuildingMaterials[Rng.RandRange(0, BuildingMaterials.Num() - 1)].Get() : nullptr);
			const float Z = GroundZ(P.X, P.Y) - 100.f; // sink a little so slopes don't show gaps
			Chunk->AddInstance(BuildingMesh, Mat,
				FTransform(FRotator(0, Yaw, 0), FVector(P.X, P.Y, Z + Height * 0.5f), FVector(FootX / 100.f, FootY / 100.f, Height / 100.f)),
				true, BuildingCullDistance);
			++BuildingCount;

			// a few street trees between blocks
			if (Rng.FRand() < 0.15f)
			{
				const FVector2D TP = P + GridDir * BlockSize * 0.5f;
				if (Roads.Clearance(TP) > 300.f) { PlaceTree(Chunk, TP, Rng.FRandRange(0.8f, 1.2f)); }
			}
		}
	}

	// ---- trees along highways (both verges), outside cities ----
	for (int32 s = 0; s < Roads.All.Num(); s += FMath::Max(1, FMath::RoundToInt(RoadsideTreeSpacing / 500.f)))
	{
		const FRoadIndex::FSample& S = Roads.All[s];
		const FVector2D Right(-S.Dir.Y, S.Dir.X);
		for (const float Side : { -1.f, 1.f })
		{
			if (Rng.FRand() < 0.35f) { continue; } // natural gaps
			const FVector2D P = S.P + Right * Side * (S.HalfWidth + Rng.FRandRange(800.f, 1800.f)) + S.Dir * Rng.FRandRange(-400.f, 400.f);
			if (Roads.Clearance(P) < 500.f || InYard(P) || CityAt(P, -20000.f)) { continue; }
			PlaceTree(CountryChunk(P), P, Rng.FRandRange(0.8f, 1.4f));
		}
	}

	// ---- groves scattered over the countryside ----
	const FBox2D Area = Bounds.ExpandBy(20000.f);
	for (int32 g = 0; g < GroveCount; ++g)
	{
		const FVector2D C(Rng.FRandRange(Area.Min.X, Area.Max.X), Rng.FRandRange(Area.Min.Y, Area.Max.Y));
		if (CityAt(C, 5000.f)) { continue; }
		const int32 N = Rng.RandRange(4, 22);
		for (int32 t = 0; t < N; ++t)
		{
			const FVector2D P = C + FVector2D(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f)) * 6000.f;
			if (Roads.Clearance(P) < 800.f || InYard(P)) { continue; }
			PlaceTree(CountryChunk(P), P, Rng.FRandRange(0.7f, 1.5f));
		}
	}

	for (TActorIterator<ASimSceneryChunk> It(World); It; ++It) { It->MarkPackageDirty(); }
	LastResult = FString::Printf(TEXT("Scenery: %d buildings in %d cities, %d trees in %d countryside chunks"),
		BuildingCount, Cities.Num(), TreeCount, Country.Num());
	UE_LOG(LogTemp, Display, TEXT("SimMapImporter: %s"), *LastResult);
}

void ASimMapImporter::LoadWholeMap()
{
#if WITH_EDITOR
	UWorldPartition* WP = GetWorld()->GetWorldPartition();
	if (!WP) { LastResult = TEXT("Not a World Partition map - everything is already loaded"); return; }

	// same as drawing a huge "loaded region" in the World Partition window
	const FBox Everything(FVector(-5e7, -5e7, -1e6), FVector(5e7, 5e7, 1e6));
	UWorldPartitionEditorLoaderAdapter* Adapter = WP->CreateEditorLoaderAdapter<FLoaderAdapterShape>(GetWorld(), Everything, TEXT("Whole Map"));
	Adapter->GetLoaderAdapter()->SetUserCreated(true);
	Adapter->GetLoaderAdapter()->Load();

	// network actors now default to "always loaded"; touch them so Save All writes that
	int32 Touched = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->IsA<ASimRoad>() || It->IsA<ASimRoadNode>() || It->IsA<ASimCompanyDepot>() || It->IsA<ASimServiceStation>() || It->IsA<ASimTrafficLight>())
		{
			It->Modify();
			It->SetIsSpatiallyLoaded(false);
			++Touched;
		}
	}
	LastResult = FString::Printf(TEXT("Loaded the whole map; %d network actors set to always-loaded (Save All to keep)"), Touched);
#endif
}
