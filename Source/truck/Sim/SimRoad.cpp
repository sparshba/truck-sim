#include "SimRoad.h"
#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/BillboardComponent.h"
#include "Engine/StaticMesh.h"
#include "SimWorldSettings.h"

ASimRoadNode::ASimRoadNode()
{
#if WITH_EDITORONLY_DATA
	// GPS/jobs/traffic need the whole network: never stream this actor out
	bIsSpatiallyLoaded = false;
#endif
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Icon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Icon")))
	{
		Icon->SetupAttachment(RootComponent);
	}
#endif
}

ASimRoad::ASimRoad()
{
#if WITH_EDITORONLY_DATA
	// GPS/jobs/traffic need the whole network: never stream this actor out
	bIsSpatiallyLoaded = false;
#endif
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
	Spline->SetMobility(EComponentMobility::Static);
}

void ASimRoad::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SnapEndsToNodes();
	RebuildMeshes();
}

void ASimRoad::SnapEndsToNodes()
{
	// keep spline ends glued to their nodes so the graph and the visuals match
	const int32 Last = Spline->GetNumberOfSplinePoints() - 1;
	if (Last < 1) { return; }
	if (StartNode) { Spline->SetLocationAtSplinePoint(0, StartNode->GetActorLocation(), ESplineCoordinateSpace::World, false); }
	if (EndNode)   { Spline->SetLocationAtSplinePoint(Last, EndNode->GetActorLocation(), ESplineCoordinateSpace::World, false); }
	Spline->UpdateSpline();
}

void ASimRoad::RebuildMeshes()
{
	// remove previous tiles (found on the actor, so this also works after a level reload)
	TArray<USplineMeshComponent*> Old;
	GetComponents(Old);
	for (USplineMeshComponent* S : Old) { S->DestroyComponent(); }
	Segments.Reset();

	if (!RoadMesh) { return; }

	const float MeshLen = TileLength > 0.f ? TileLength : RoadMesh->GetBounds().BoxExtent.X * 2.f;
	const float Total = Spline->GetSplineLength();
	if (MeshLen < 1.f || Total < 1.f) { return; }

	const int32 Count = FMath::Max(1, FMath::RoundToInt(Total / MeshLen));
	const float Step = Total / Count; // stretch tiles slightly so they fit exactly

	for (int32 i = 0; i < Count; ++i)
	{
		const float D0 = i * Step;
		const float D1 = (i + 1) * Step;

		USplineMeshComponent* SM = NewObject<USplineMeshComponent>(this);
		// treated like construction-script components: saved with the level and cooked
		SM->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		SM->SetMobility(EComponentMobility::Static);
		SM->SetStaticMesh(RoadMesh);
		if (RoadMaterial) { SM->SetMaterial(0, RoadMaterial); }
		SM->SetupAttachment(Spline);
		SM->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		if (bAutoWidth)
		{
			const float MeshWidth = FMath::Max(1.f, RoadMesh->GetBounds().BoxExtent.Y * 2.f);
			const FVector2D Scale(GetRoadWidth() / MeshWidth, MeshThicknessScale);
			SM->SetStartScale(Scale, false);
			SM->SetEndScale(Scale, false);
		}

		const FVector P0 = Spline->GetLocationAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local);
		const FVector P1 = Spline->GetLocationAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local);
		const FVector T0 = Spline->GetTangentAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local).GetClampedToMaxSize(Step);
		const FVector T1 = Spline->GetTangentAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local).GetClampedToMaxSize(Step);
		SM->SetStartAndEnd(P0, T0, P1, T1, false);
		SM->SetStartRoll(FMath::DegreesToRadians(Spline->GetRollAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local)), false);
		SM->SetEndRoll(FMath::DegreesToRadians(Spline->GetRollAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local)), false);
		SM->RegisterComponent();
		Segments.Add(SM);
	}
}

float ASimRoad::GetLength() const
{
	return Spline->GetSplineLength();
}

FVector ASimRoad::GetLanePoint(int32 Lane, bool bReverse, float Distance) const
{
	const float Len = GetLength();
	const float D = FMath::Clamp(bReverse ? Len - Distance : Distance, 0.f, Len);
	const FVector Center = Spline->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
	const FVector Right = Spline->GetRightVectorAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);

	Lane = FMath::Clamp(Lane, 0, LanesPerDirection - 1);
	float Offset;
	if (bOneWay)
	{
		// lanes spread around the center line
		Offset = ((LanesPerDirection - 1) * 0.5f - Lane) * LaneWidth;
	}
	else
	{
		// forward lanes sit on the driving side of the spline. Lane 0 = outermost (slow lane)
		Offset = (LanesPerDirection - Lane - 0.5f) * LaneWidth;
		if (USimWorldSettings::LeftHandTraffic()) { Offset = -Offset; }
	}
	return Center + Right * (bReverse ? -Offset : Offset) + FVector(0.f, 0.f, SurfaceZOffset);
}

FVector ASimRoad::GetLaneDirection(bool bReverse, float Distance) const
{
	const float Len = GetLength();
	const float D = FMath::Clamp(bReverse ? Len - Distance : Distance, 0.f, Len);
	const FVector Dir = Spline->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
	return bReverse ? -Dir : Dir;
}

float ASimRoad::GetDistanceClosestTo(const FVector& WorldLocation) const
{
	const float Key = Spline->FindInputKeyClosestToWorldLocation(WorldLocation);
	return Spline->GetDistanceAlongSplineAtSplineInputKey(Key);
}

void ASimRoad::SetPathPoints(const TArray<FVector>& WorldPoints)
{
	Spline->ClearSplinePoints(false);
	for (const FVector& P : WorldPoints)
	{
		Spline->AddSplinePoint(P, ESplineCoordinateSpace::World, false);
	}
	Spline->UpdateSpline();
	RebuildMeshes();
}
