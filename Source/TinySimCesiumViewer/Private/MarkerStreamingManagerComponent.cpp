#include "MarkerStreamingManagerComponent.h"

#include "CesiumGeoreference.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "LighthouseMarkerActor.h"
#include "ShipMarkerActor.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr double EarthRadiusMeters = 6371000.0;
}

UMarkerStreamingManagerComponent::UMarkerStreamingManagerComponent()
{
    PrimaryComponentTick.bCanEverTick = true;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderMesh.Succeeded())
    {
        StaticMarkerMesh = CylinderMesh.Object;
    }
}

void UMarkerStreamingManagerComponent::BeginPlay()
{
    Super::BeginPlay();

    if (!Georeference)
    {
        for (TActorIterator<ACesiumGeoreference> It(GetWorld()); It; ++It)
        {
            Georeference = *It;
            break;
        }
    }

    if (AActor* Owner = GetOwner())
    {
        StaticMarkersHism = NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner, TEXT("StaticMarkersHism"));
        if (StaticMarkersHism)
        {
            StaticMarkersHism->SetupAttachment(Owner->GetRootComponent());
            StaticMarkersHism->SetStaticMesh(StaticMarkerMesh);
            StaticMarkersHism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            StaticMarkersHism->SetCastShadow(false);
            StaticMarkersHism->RegisterComponent();
        }
    }
}

void UMarkerStreamingManagerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    for (TPair<FString, TObjectPtr<AShipMarkerActor>>& Pair : ActiveShipActors)
    {
        if (Pair.Value)
        {
            Pair.Value->Destroy();
        }
    }
    ActiveShipActors.Reset();

    for (TPair<FString, TObjectPtr<ALighthouseMarkerActor>>& Pair : ActiveLighthouseActors)
    {
        if (Pair.Value)
        {
            Pair.Value->Destroy();
        }
    }
    ActiveLighthouseActors.Reset();

    for (TObjectPtr<AShipMarkerActor>& PooledActor : InactiveShipActorPool)
    {
        if (PooledActor)
        {
            PooledActor->Destroy();
        }
    }
    InactiveShipActorPool.Reset();

    Super::EndPlay(EndPlayReason);
}

void UMarkerStreamingManagerComponent::TickComponent(
    float DeltaTime,
    ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    ProcessPendingDynamicUpdates();
    if (bSpatialIndexDirty)
    {
        RebuildSpatialIndex();
    }

    TimeUntilNextUpdateSeconds -= DeltaTime;
    if (TimeUntilNextUpdateSeconds > 0.0)
    {
        return;
    }
    TimeUntilNextUpdateSeconds = FMath::Max(0.05, UpdateIntervalSeconds);

    double ViewerLatDeg = 0.0;
    double ViewerLonDeg = 0.0;
    double ViewerAltM = 0.0;
    if (!ResolveViewerCoordinates(ViewerLatDeg, ViewerLonDeg, ViewerAltM))
    {
        return;
    }

    UpdateInterestSet(ViewerLatDeg, ViewerLonDeg, ViewerAltM);
    UpdateActiveFeatures(ViewerLatDeg, ViewerLonDeg);

    if (bSimpleStaticDirty)
    {
        RebuildSimpleStaticInstances();
        bSimpleStaticDirty = false;
    }
}

void UMarkerStreamingManagerComponent::SetGeoreference(ACesiumGeoreference* InGeoreference)
{
    Georeference = InGeoreference;
}

void UMarkerStreamingManagerComponent::LoadStaticSnapshot(const TArray<FMarkerFeatureStatic>& Features)
{
    for (const FMarkerFeatureStatic& Feature : Features)
    {
        StateStore.UpsertStaticFeature(Feature);
    }
    bSpatialIndexDirty = true;
}

void UMarkerStreamingManagerComponent::EnqueueDynamicUpdate(const FString& FeatureId, const FMarkerDynamicState& DynamicState)
{
    if (FeatureId.IsEmpty())
    {
        return;
    }
    PendingDynamicUpdates.Enqueue(TPair<FString, FMarkerDynamicState>(FeatureId, DynamicState));
}

bool UMarkerStreamingManagerComponent::ResolveViewerCoordinates(
    double& OutLatitudeDeg,
    double& OutLongitudeDeg,
    double& OutAltitudeM) const
{
    if (!Georeference || !GetOwner())
    {
        return false;
    }

    const FVector Llh = Georeference->TransformUnrealPositionToLongitudeLatitudeHeight(GetOwner()->GetActorLocation());
    OutLongitudeDeg = Llh.X;
    OutLatitudeDeg = Llh.Y;
    OutAltitudeM = Llh.Z;
    return IsMarkerLatLonValid(OutLatitudeDeg, OutLongitudeDeg);
}

double UMarkerStreamingManagerComponent::DistanceMetersApprox(
    double LatitudeADeg,
    double LongitudeADeg,
    double AltitudeAM,
    double LatitudeBDeg,
    double LongitudeBDeg,
    double AltitudeBM)
{
    const double Lat1 = FMath::DegreesToRadians(LatitudeADeg);
    const double Lon1 = FMath::DegreesToRadians(LongitudeADeg);
    const double Lat2 = FMath::DegreesToRadians(LatitudeBDeg);
    const double Lon2 = FMath::DegreesToRadians(LongitudeBDeg);

    const double DLat = Lat2 - Lat1;
    const double DLon = Lon2 - Lon1;
    const double SinDLat = FMath::Sin(DLat * 0.5);
    const double SinDLon = FMath::Sin(DLon * 0.5);
    const double AHarv = (SinDLat * SinDLat) + (FMath::Cos(Lat1) * FMath::Cos(Lat2) * SinDLon * SinDLon);
    const double C = 2.0 * FMath::Atan2(FMath::Sqrt(AHarv), FMath::Sqrt(FMath::Max(0.0, 1.0 - AHarv)));
    const double SurfaceMeters = EarthRadiusMeters * C;

    const double AltitudeDelta = AltitudeBM - AltitudeAM;
    return FMath::Sqrt((SurfaceMeters * SurfaceMeters) + (AltitudeDelta * AltitudeDelta));
}

void UMarkerStreamingManagerComponent::RebuildSpatialIndex()
{
    SpatialIndex.Rebuild(StateStore.GetAllStates(), SpatialCellSizeDeg);
    bSpatialIndexDirty = false;
}

void UMarkerStreamingManagerComponent::ProcessPendingDynamicUpdates()
{
    TPair<FString, FMarkerDynamicState> Item;
    while (PendingDynamicUpdates.Dequeue(Item))
    {
        if (StateStore.ApplyDynamicUpdate(Item.Key, Item.Value))
        {
            bSpatialIndexDirty = true;
        }
    }
}

void UMarkerStreamingManagerComponent::UpdateInterestSet(double ViewerLatitudeDeg, double ViewerLongitudeDeg, double ViewerAltitudeM)
{
    TSet<FString> RoughCandidateIds;
    SpatialIndex.QueryRough(ViewerLatitudeDeg, ViewerLongitudeDeg, DespawnRadiusMeters, RoughCandidateIds);

    TSet<FString> DesiredActiveIds;
    const TMap<FString, FMarkerFeatureRuntimeState>& AllStates = StateStore.GetAllStates();

    for (const FString& FeatureId : RoughCandidateIds)
    {
        const FMarkerFeatureRuntimeState* State = AllStates.Find(FeatureId);
        if (!State)
        {
            continue;
        }

        const double FeatureLat = State->Dynamic.bHasPose ? State->Dynamic.LatitudeDeg : State->Static.LatitudeDeg;
        const double FeatureLon = State->Dynamic.bHasPose ? State->Dynamic.LongitudeDeg : State->Static.LongitudeDeg;
        const double FeatureAlt = State->Dynamic.bHasPose ? State->Dynamic.AltitudeM : State->Static.AltitudeM;

        const double DistanceMeters =
            DistanceMetersApprox(ViewerLatitudeDeg, ViewerLongitudeDeg, ViewerAltitudeM, FeatureLat, FeatureLon, FeatureAlt);

        const bool bAlreadyActive = ActiveFeatureIds.Contains(FeatureId);
        if (DistanceMeters <= SpawnRadiusMeters || (bAlreadyActive && DistanceMeters <= DespawnRadiusMeters))
        {
            DesiredActiveIds.Add(FeatureId);
        }
    }

    int32 SpawnOps = 0;
    for (const FString& FeatureId : DesiredActiveIds)
    {
        if (SpawnOps >= MaxSpawnOperationsPerUpdate)
        {
            break;
        }
        if (ActiveFeatureIds.Contains(FeatureId))
        {
            continue;
        }
        if (const FMarkerFeatureRuntimeState* State = AllStates.Find(FeatureId))
        {
            ActivateFeature(FeatureId, *State);
            ++SpawnOps;
        }
    }

    int32 DespawnOps = 0;
    TArray<FString> CurrentActiveArray = ActiveFeatureIds.Array();
    for (const FString& FeatureId : CurrentActiveArray)
    {
        if (DespawnOps >= MaxDespawnOperationsPerUpdate)
        {
            break;
        }
        if (DesiredActiveIds.Contains(FeatureId))
        {
            continue;
        }
        DeactivateFeature(FeatureId);
        ++DespawnOps;
    }
}

void UMarkerStreamingManagerComponent::ActivateFeature(const FString& FeatureId, const FMarkerFeatureRuntimeState& State)
{
    ActiveFeatureIds.Add(FeatureId);

    switch (State.Static.FeatureType)
    {
        case EMarkerFeatureType::SimpleStatic:
            ActiveSimpleStaticIds.Add(FeatureId);
            bSimpleStaticDirty = true;
            return;

        case EMarkerFeatureType::MovingShip:
        {
            if (AShipMarkerActor* ShipActor = AcquireShipActor())
            {
                ShipActor->SetMarkerLengthMeters(State.Static.MarkerLengthM);
                ShipActor->SetActorTransform(BuildFeatureTransform(State));
                ActiveShipActors.Add(FeatureId, ShipActor);
            }
            return;
        }

        case EMarkerFeatureType::Lighthouse:
        {
            if (!GetWorld())
            {
                return;
            }

            TSubclassOf<ALighthouseMarkerActor> ClassToSpawn = LighthouseActorClass;
            if (!ClassToSpawn)
            {
                ClassToSpawn = ALighthouseMarkerActor::StaticClass();
            }

            FActorSpawnParameters SpawnParams;
            SpawnParams.Owner = GetOwner();
            if (ALighthouseMarkerActor* Lighthouse = GetWorld()->SpawnActor<ALighthouseMarkerActor>(
                    ClassToSpawn,
                    BuildFeatureTransform(State),
                    SpawnParams))
            {
                Lighthouse->SetMarkerLengthMeters(State.Static.MarkerLengthM);
                Lighthouse->SetConfig(State.Static.Lighthouse);
                Lighthouse->SetLighthouseCoordinates(State.Static.LatitudeDeg, State.Static.LongitudeDeg);
                ActiveLighthouseActors.Add(FeatureId, Lighthouse);
            }
            return;
        }

        default:
            return;
    }
}

void UMarkerStreamingManagerComponent::DeactivateFeature(const FString& FeatureId)
{
    ActiveFeatureIds.Remove(FeatureId);

    if (ActiveSimpleStaticIds.Remove(FeatureId) > 0)
    {
        bSimpleStaticDirty = true;
    }

    if (TObjectPtr<AShipMarkerActor>* ShipActor = ActiveShipActors.Find(FeatureId))
    {
        ReleaseShipActor(*ShipActor);
        ActiveShipActors.Remove(FeatureId);
    }

    if (TObjectPtr<ALighthouseMarkerActor>* LighthouseActor = ActiveLighthouseActors.Find(FeatureId))
    {
        if (*LighthouseActor)
        {
            (*LighthouseActor)->Destroy();
        }
        ActiveLighthouseActors.Remove(FeatureId);
    }
}

void UMarkerStreamingManagerComponent::UpdateActiveFeatures(double ViewerLatitudeDeg, double ViewerLongitudeDeg)
{
    const TMap<FString, FMarkerFeatureRuntimeState>& AllStates = StateStore.GetAllStates();

    for (TPair<FString, TObjectPtr<AShipMarkerActor>>& Pair : ActiveShipActors)
    {
        if (!Pair.Value)
        {
            continue;
        }
        if (const FMarkerFeatureRuntimeState* State = AllStates.Find(Pair.Key))
        {
            Pair.Value->SetActorTransform(BuildFeatureTransform(*State));
        }
    }

    for (TPair<FString, TObjectPtr<ALighthouseMarkerActor>>& Pair : ActiveLighthouseActors)
    {
        if (!Pair.Value)
        {
            continue;
        }
        if (const FMarkerFeatureRuntimeState* State = AllStates.Find(Pair.Key))
        {
            Pair.Value->SetActorTransform(BuildFeatureTransform(*State));
            Pair.Value->SetViewerCoordinates(ViewerLatitudeDeg, ViewerLongitudeDeg);
        }
    }
}

void UMarkerStreamingManagerComponent::RebuildSimpleStaticInstances()
{
    if (!StaticMarkersHism || !Georeference)
    {
        return;
    }

    StaticMarkersHism->ClearInstances();
    const TMap<FString, FMarkerFeatureRuntimeState>& AllStates = StateStore.GetAllStates();
    for (const FString& FeatureId : ActiveSimpleStaticIds)
    {
        if (const FMarkerFeatureRuntimeState* State = AllStates.Find(FeatureId))
        {
            StaticMarkersHism->AddInstance(BuildFeatureTransform(*State));
        }
    }
}

FTransform UMarkerStreamingManagerComponent::BuildFeatureTransform(const FMarkerFeatureRuntimeState& State) const
{
    if (!Georeference)
    {
        return FTransform::Identity;
    }

    const double LatitudeDeg = State.Dynamic.bHasPose ? State.Dynamic.LatitudeDeg : State.Static.LatitudeDeg;
    const double LongitudeDeg = State.Dynamic.bHasPose ? State.Dynamic.LongitudeDeg : State.Static.LongitudeDeg;
    const double AltitudeM = State.Dynamic.bHasPose ? State.Dynamic.AltitudeM : State.Static.AltitudeM;
    const double HeadingDeg = State.Dynamic.bHasPose ? State.Dynamic.HeadingDeg : 0.0;

    const FVector Llh(LongitudeDeg, LatitudeDeg, AltitudeM);
    const FVector UnrealPosition = Georeference->TransformLongitudeLatitudeHeightPositionToUnreal(Llh);
    const FRotator EastSouthUpRotation(0.0, HeadingDeg, 0.0);
    const FRotator UnrealRotation = Georeference->TransformEastSouthUpRotatorToUnreal(EastSouthUpRotation, UnrealPosition);
    return FTransform(UnrealRotation, UnrealPosition, FVector::OneVector);
}

AShipMarkerActor* UMarkerStreamingManagerComponent::AcquireShipActor()
{
    for (int32 Index = InactiveShipActorPool.Num() - 1; Index >= 0; --Index)
    {
        if (AShipMarkerActor* Existing = InactiveShipActorPool[Index])
        {
            InactiveShipActorPool.RemoveAtSwap(Index);
            Existing->SetActorHiddenInGame(false);
            Existing->SetActorEnableCollision(false);
            Existing->SetActorTickEnabled(false);
            return Existing;
        }
        InactiveShipActorPool.RemoveAtSwap(Index);
    }

    if (!GetWorld())
    {
        return nullptr;
    }

    TSubclassOf<AShipMarkerActor> ClassToSpawn = ShipActorClass;
    if (!ClassToSpawn)
    {
        ClassToSpawn = AShipMarkerActor::StaticClass();
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.Owner = GetOwner();
    return GetWorld()->SpawnActor<AShipMarkerActor>(ClassToSpawn, FTransform::Identity, SpawnParams);
}

void UMarkerStreamingManagerComponent::ReleaseShipActor(AShipMarkerActor* Actor)
{
    if (!Actor)
    {
        return;
    }
    Actor->SetActorHiddenInGame(true);
    InactiveShipActorPool.Add(Actor);
}
