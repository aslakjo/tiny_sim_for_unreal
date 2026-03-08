#include "CesiumViewControllerActor.h"

#include "Cesium3DTileset.h"
#include "Components/PrimitiveComponent.h"
#include "CesiumGeoreference.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "MarkerBootstrapData.h"
#include "MarkerStreamingManagerComponent.h"
#include "PoseInterpolatorComponent.h"
#include "PoseWebSocketServer.h"
#include "WorldMarkerActor.h"

namespace
{
    constexpr double DefaultStartLatitudeDeg = 58.950469;
    constexpr double DefaultStartLongitudeDeg = 5.799607;
    constexpr double DefaultStartAltitudeM = 80.0;
    constexpr double DefaultStartRollDeg = 0.0;
    constexpr double DefaultStartPitchDeg = 0.0;
    // sender heading_deg=0 (north) corresponds to -90 ESU yaw after conversion.
    constexpr double DefaultStartHeadingDeg = -90.0;
}

ACesiumViewControllerActor::ACesiumViewControllerActor()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Root);

    Interpolator = CreateDefaultSubobject<UPoseInterpolatorComponent>(TEXT("PoseInterpolator"));
    MarkerStreamingManager = CreateDefaultSubobject<UMarkerStreamingManagerComponent>(TEXT("MarkerStreamingManager"));
}

void ACesiumViewControllerActor::BeginPlay()
{
    Super::BeginPlay();

    if (bAutoFindGeoreference && !CesiumGeoreference)
    {
        CesiumGeoreference = ResolveGeoreference();
    }
    if (MarkerStreamingManager)
    {
        MarkerStreamingManager->SetGeoreference(CesiumGeoreference);
        MarkerStreamingManager->LoadStaticSnapshot(MarkerBootstrapData::BuildInitialSnapshot());
    }

    FPoseSample InitialPose;
    InitialPose.LatitudeDeg = DefaultStartLatitudeDeg;
    InitialPose.LongitudeDeg = DefaultStartLongitudeDeg;
    InitialPose.AltitudeM = DefaultStartAltitudeM;
    InitialPose.RollDeg = DefaultStartRollDeg;
    InitialPose.PitchDeg = DefaultStartPitchDeg;
    InitialPose.HeadingDeg = DefaultStartHeadingDeg;
    ApplyPose(InitialPose);

    if (bConfigureCesiumTilesetPreload && GetWorld())
    {
        for (TActorIterator<ACesium3DTileset> It(GetWorld()); It; ++It)
        {
            ConfigureTilesetPreload(**It);
        }
    }
    ApplyGlobalShadowSettings();
    ApplyAtmosphereSettings();
    ApplyTilesetShadowSettings();
    SpawnTestMarkers();

    WebSocketServer = MakeUnique<FPoseWebSocketServer>();
    if (!WebSocketServer->Start(ListenPort))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to start pose websocket server on port %d."), ListenPort);
    }

    if (bEnableMarkerDeltaWebSocket)
    {
        MarkerWebSocketServer = MakeUnique<FMarkerWebSocketServer>();
        if (!MarkerWebSocketServer->Start(MarkerDeltaListenPort))
        {
            UE_LOG(LogTemp, Error, TEXT("Failed to start marker websocket server on port %d."), MarkerDeltaListenPort);
            MarkerWebSocketServer.Reset();
        }
    }
}

void ACesiumViewControllerActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (WebSocketServer.IsValid())
    {
        WebSocketServer->Stop();
        WebSocketServer.Reset();
    }
    if (MarkerWebSocketServer.IsValid())
    {
        MarkerWebSocketServer->Stop();
        MarkerWebSocketServer.Reset();
    }

    Super::EndPlay(EndPlayReason);
}

void ACesiumViewControllerActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    ApplyTilesetShadowSettings();

    if (WebSocketServer.IsValid())
    {
        WebSocketServer->Tick();

        FPoseSample Pose;
        while (WebSocketServer->DequeuePose(Pose))
        {
            Interpolator->PushPose(Pose);
        }
    }
    if (MarkerWebSocketServer.IsValid() && MarkerStreamingManager)
    {
        MarkerWebSocketServer->Tick();
        FMarkerDynamicUpdateMessage Update;
        while (MarkerWebSocketServer->DequeueUpdate(Update))
        {
            MarkerStreamingManager->EnqueueDynamicUpdate(Update.FeatureId, Update.DynamicState);
        }
    }

    FPoseSample InterpolatedPose;
    if (Interpolator->GetInterpolatedPose(
            InterpolatedPose,
            MinBlendSeconds,
            MaxBlendSeconds,
            SnapDistanceMeters,
            MaxExtrapolationSeconds))
    {
        ApplyPose(InterpolatedPose);
    }
}

void ACesiumViewControllerActor::ApplyPose(const FPoseSample& Pose)
{
    if (!CesiumGeoreference)
    {
        return;
    }

    const FVector LongitudeLatitudeHeight(Pose.LongitudeDeg, Pose.LatitudeDeg, Pose.AltitudeM);
    const FVector UnrealPosition = CesiumGeoreference->TransformLongitudeLatitudeHeightPositionToUnreal(LongitudeLatitudeHeight);
    const FRotator EastSouthUpRotation(Pose.PitchDeg, Pose.HeadingDeg, Pose.RollDeg);
    const FRotator UnrealRotation =
        CesiumGeoreference->TransformEastSouthUpRotatorToUnreal(EastSouthUpRotation, UnrealPosition);

    SetActorLocationAndRotation(UnrealPosition, UnrealRotation);
}

void ACesiumViewControllerActor::SpawnTestMarkers()
{
    if (!bSpawnTestMarkers || SpawnedTestMarkers.Num() > 0 || !CesiumGeoreference || !GetWorld())
    {
        return;
    }

    TSubclassOf<AWorldMarkerActor> ClassToSpawn = TestMarkerClass;
    if (!ClassToSpawn)
    {
        ClassToSpawn = AWorldMarkerActor::StaticClass();
    }

    const int32 MarkerCount = FMath::Max(1, TestMarkerCount);
    const double MetersPerDegLat = 111320.0;
    const double MetersPerDegLon = FMath::Max(1.0, MetersPerDegLat * FMath::Cos(FMath::DegreesToRadians(TestMarkerLatitudeDeg)));

    SpawnedTestMarkers.Reserve(MarkerCount);
    FActorSpawnParameters SpawnParams;
    SpawnParams.Owner = this;

    for (int32 MarkerIndex = 0; MarkerIndex < MarkerCount; ++MarkerIndex)
    {
        double MarkerLatDeg = TestMarkerLatitudeDeg;
        double MarkerLonDeg = TestMarkerLongitudeDeg;
        if (TestMarkerRadiusMeters > 0.0)
        {
            const double AngleRad =
                (PI * 0.5) + ((2.0 * PI * static_cast<double>(MarkerIndex)) / static_cast<double>(MarkerCount));
            const double EastMeters = TestMarkerRadiusMeters * FMath::Cos(AngleRad);
            const double NorthMeters = TestMarkerRadiusMeters * FMath::Sin(AngleRad);
            MarkerLatDeg += NorthMeters / MetersPerDegLat;
            MarkerLonDeg += EastMeters / MetersPerDegLon;
        }

        const FVector LongitudeLatitudeHeight(MarkerLonDeg, MarkerLatDeg, TestMarkerAltitudeM);
        const FVector UnrealPosition = CesiumGeoreference->TransformLongitudeLatitudeHeightPositionToUnreal(LongitudeLatitudeHeight);
        const FRotator EastSouthUpRotation(0.0, 0.0, 0.0);
        const FRotator UnrealRotation =
            CesiumGeoreference->TransformEastSouthUpRotatorToUnreal(EastSouthUpRotation, UnrealPosition);

        if (AWorldMarkerActor* SpawnedMarker =
                GetWorld()->SpawnActor<AWorldMarkerActor>(ClassToSpawn, UnrealPosition, UnrealRotation, SpawnParams))
        {
            SpawnedTestMarkers.Add(SpawnedMarker);
        }
    }
}

ACesiumGeoreference* ACesiumViewControllerActor::ResolveGeoreference() const
{
    if (!GetWorld())
    {
        return nullptr;
    }

    for (TActorIterator<ACesiumGeoreference> It(GetWorld()); It; ++It)
    {
        return *It;
    }

    return nullptr;
}

void ACesiumViewControllerActor::ConfigureTilesetPreload(ACesium3DTileset& Tileset) const
{
    Tileset.PreloadAncestors = bPreloadAncestors;
    Tileset.PreloadSiblings = bPreloadSiblings;
    Tileset.MaximumSimultaneousTileLoads = PreloadMaximumSimultaneousTileLoads;
    Tileset.LoadingDescendantLimit = PreloadLoadingDescendantLimit;
    Tileset.MaximumCachedBytes = PreloadMaximumCachedBytes;

    Tileset.EnableFrustumCulling = !bEnableOffscreenPreload;
    Tileset.EnforceCulledScreenSpaceError = bEnableOffscreenPreload;
    Tileset.CulledScreenSpaceError = OffscreenPreloadScreenSpaceError;
}

void ACesiumViewControllerActor::ApplyTilesetShadowSettings() const
{
    if (!bDisableCesiumTileShadows || !GetWorld())
    {
        return;
    }

    for (TActorIterator<ACesium3DTileset> It(GetWorld()); It; ++It)
    {
        TArray<UActorComponent*> Components;
        It->GetComponents(UPrimitiveComponent::StaticClass(), Components);
        for (UActorComponent* Component : Components)
        {
            if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
            {
                Primitive->SetCastShadow(false);
            }
        }
    }
}

void ACesiumViewControllerActor::ApplyGlobalShadowSettings() const
{
    if (!bDisableGlobalShadows || !GetWorld())
    {
        return;
    }

    if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
    {
        PlayerController->ConsoleCommand(TEXT("r.ShadowQuality 0"), true);
        PlayerController->ConsoleCommand(TEXT("r.ContactShadows 0"), true);
        PlayerController->ConsoleCommand(TEXT("r.CapsuleShadows 0"), true);
    }
}

void ACesiumViewControllerActor::ApplyAtmosphereSettings() const
{
    if (!bDisableAtmosphereAndFog || !GetWorld())
    {
        return;
    }

    if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
    {
        PlayerController->ConsoleCommand(TEXT("r.SkyAtmosphere 0"), true);
        PlayerController->ConsoleCommand(TEXT("r.Fog 0"), true);
        PlayerController->ConsoleCommand(TEXT("showflag.Atmosphere 0"), true);
    }
}
