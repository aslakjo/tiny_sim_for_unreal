#pragma once

#include "Components/ActorComponent.h"
#include "Containers/Queue.h"
#include "MarkerSpatialIndex.h"
#include "MarkerStateStore.h"

#include "MarkerStreamingManagerComponent.generated.h"

class ACesiumGeoreference;
class ALighthouseMarkerActor;
class AShipMarkerActor;
class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

UCLASS(ClassGroup = (TinySim), meta = (BlueprintSpawnableComponent))
class TINYSIMCESIUMVIEWER_API UMarkerStreamingManagerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UMarkerStreamingManagerComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(
        float DeltaTime,
        ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

    void SetGeoreference(ACesiumGeoreference* InGeoreference);
    void LoadStaticSnapshot(const TArray<FMarkerFeatureStatic>& Features);
    void EnqueueDynamicUpdate(const FString& FeatureId, const FMarkerDynamicState& DynamicState);

private:
    bool ResolveViewerCoordinates(double& OutLatitudeDeg, double& OutLongitudeDeg, double& OutAltitudeM) const;
    static double DistanceMetersApprox(
        double LatitudeADeg,
        double LongitudeADeg,
        double AltitudeAM,
        double LatitudeBDeg,
        double LongitudeBDeg,
        double AltitudeBM);

    void RebuildSpatialIndex();
    void ProcessPendingDynamicUpdates();
    void UpdateInterestSet(double ViewerLatitudeDeg, double ViewerLongitudeDeg, double ViewerAltitudeM);
    void ActivateFeature(const FString& FeatureId, const FMarkerFeatureRuntimeState& State);
    void DeactivateFeature(const FString& FeatureId);
    void UpdateActiveFeatures(double ViewerLatitudeDeg, double ViewerLongitudeDeg);
    void RebuildSimpleStaticInstances();
    FTransform BuildFeatureTransform(const FMarkerFeatureRuntimeState& State) const;

    AShipMarkerActor* AcquireShipActor();
    void ReleaseShipActor(AShipMarkerActor* Actor);

private:
    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    double SpawnRadiusMeters = 20000.0;

    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    double DespawnRadiusMeters = 24000.0;

    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    double UpdateIntervalSeconds = 0.5;

    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    int32 MaxSpawnOperationsPerUpdate = 64;

    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    int32 MaxDespawnOperationsPerUpdate = 128;

    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    double SpatialCellSizeDeg = 0.05;

    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    TSubclassOf<AShipMarkerActor> ShipActorClass;

    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    TSubclassOf<ALighthouseMarkerActor> LighthouseActorClass;

    UPROPERTY(EditAnywhere, Category = "Marker Streaming")
    UStaticMesh* StaticMarkerMesh = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<ACesiumGeoreference> Georeference = nullptr;

    UPROPERTY(Transient)
    TObjectPtr<UHierarchicalInstancedStaticMeshComponent> StaticMarkersHism = nullptr;

    UPROPERTY(Transient)
    TMap<FString, TObjectPtr<AShipMarkerActor>> ActiveShipActors;

    UPROPERTY(Transient)
    TMap<FString, TObjectPtr<ALighthouseMarkerActor>> ActiveLighthouseActors;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AShipMarkerActor>> InactiveShipActorPool;

    TSet<FString> ActiveFeatureIds;
    TSet<FString> ActiveSimpleStaticIds;
    FMarkerStateStore StateStore;
    FMarkerSpatialIndex SpatialIndex;

    TQueue<TPair<FString, FMarkerDynamicState>, EQueueMode::Mpsc> PendingDynamicUpdates;
    bool bSpatialIndexDirty = true;
    bool bSimpleStaticDirty = false;
    double TimeUntilNextUpdateSeconds = 0.0;
};
