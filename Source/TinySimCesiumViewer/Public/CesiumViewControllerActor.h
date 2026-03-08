#pragma once

#include "Camera/CameraComponent.h"
#include "GameFramework/Actor.h"
#include "MarkerWebSocketServer.h"
#include "PoseWebSocketServer.h"

#include "CesiumViewControllerActor.generated.h"

class ACesiumGeoreference;
class ACesium3DTileset;
class AWorldMarkerActor;
class UMarkerStreamingManagerComponent;
class UPoseInterpolatorComponent;

UCLASS()
class TINYSIMCESIUMVIEWER_API ACesiumViewControllerActor : public AActor
{
    GENERATED_BODY()

public:
    ACesiumViewControllerActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

private:
    void ApplyPose(const struct FPoseSample& Pose);
    void SpawnTestMarkers();
    ACesiumGeoreference* ResolveGeoreference() const;
    void ConfigureTilesetPreload(ACesium3DTileset& Tileset) const;
    void ApplyTilesetShadowSettings() const;
    void ApplyGlobalShadowSettings() const;
    void ApplyAtmosphereSettings() const;

private:
    UPROPERTY(VisibleAnywhere, Category = "Pose Viewer")
    USceneComponent* Root;

    UPROPERTY(VisibleAnywhere, Category = "Pose Viewer")
    UCameraComponent* Camera;

    UPROPERTY(VisibleAnywhere, Category = "Pose Viewer")
    UPoseInterpolatorComponent* Interpolator;

    UPROPERTY(VisibleAnywhere, Category = "Pose Viewer")
    UMarkerStreamingManagerComponent* MarkerStreamingManager;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Network")
    int32 ListenPort = 65521;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Network")
    bool bEnableMarkerDeltaWebSocket = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Network")
    int32 MarkerDeltaListenPort = 65522;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Smoothing", meta = (ClampMin = "0.01"))
    double MinBlendSeconds = 0.05;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Smoothing", meta = (ClampMin = "0.01"))
    double MaxBlendSeconds = 0.5;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Smoothing", meta = (ClampMin = "1.0"))
    double SnapDistanceMeters = 2000.0;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Smoothing", meta = (ClampMin = "0.0"))
    double MaxExtrapolationSeconds = 0.2;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium")
    bool bAutoFindGeoreference = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium")
    ACesiumGeoreference* CesiumGeoreference = nullptr;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Preload")
    bool bConfigureCesiumTilesetPreload = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Preload")
    bool bPreloadSiblings = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Preload")
    bool bPreloadAncestors = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Preload")
    bool bEnableOffscreenPreload = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Preload", meta = (ClampMin = "0.0"))
    double OffscreenPreloadScreenSpaceError = 64.0;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Preload", meta = (ClampMin = "0"))
    int32 PreloadMaximumSimultaneousTileLoads = 24;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Preload", meta = (ClampMin = "0"))
    int32 PreloadLoadingDescendantLimit = 64;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Preload", meta = (ClampMin = "0"))
    int64 PreloadMaximumCachedBytes = 536870912;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Cesium|Rendering")
    bool bDisableCesiumTileShadows = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Rendering")
    bool bDisableGlobalShadows = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Rendering")
    bool bDisableAtmosphereAndFog = false;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Markers")
    bool bSpawnTestMarkers = true;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Markers")
    TSubclassOf<AWorldMarkerActor> TestMarkerClass;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Markers")
    double TestMarkerLatitudeDeg = 58.950469;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Markers")
    double TestMarkerLongitudeDeg = 5.799607;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Markers")
    double TestMarkerAltitudeM = 0.0;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Markers", meta = (ClampMin = "1", ClampMax = "64"))
    int32 TestMarkerCount = 1;

    UPROPERTY(EditAnywhere, Category = "Pose Viewer|Markers", meta = (ClampMin = "0.0"))
    double TestMarkerRadiusMeters = 150.0;

    UPROPERTY(Transient)
    TArray<TObjectPtr<AWorldMarkerActor>> SpawnedTestMarkers;

    TUniquePtr<FPoseWebSocketServer> WebSocketServer;
    TUniquePtr<FMarkerWebSocketServer> MarkerWebSocketServer;
};
