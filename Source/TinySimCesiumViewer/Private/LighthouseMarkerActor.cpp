#include "LighthouseMarkerActor.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    double NormalizeHeadingDeg(double AngleDeg)
    {
        return FRotator::ClampAxis(AngleDeg);
    }

    bool IsBearingInSector(double BearingDeg, double StartDeg, double EndDeg)
    {
        const double B = NormalizeHeadingDeg(BearingDeg);
        const double Start = NormalizeHeadingDeg(StartDeg);
        const double End = NormalizeHeadingDeg(EndDeg);
        if (Start <= End)
        {
            return B >= Start && B <= End;
        }
        return B >= Start || B <= End;
    }
}

ALighthouseMarkerActor::ALighthouseMarkerActor()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    MarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LighthouseMesh"));
    MarkerMesh->SetupAttachment(Root);
    MarkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MarkerMesh->SetCastShadow(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderMesh.Succeeded())
    {
        MarkerMesh->SetStaticMesh(CylinderMesh.Object);
    }

    MarkerLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LighthouseLight"));
    MarkerLight->SetupAttachment(Root);
    MarkerLight->SetIntensity(2500.0f);
    MarkerLight->SetAttenuationRadius(2500.0f);
    MarkerLight->SetCastShadows(false);

    Config.BaseColor = FLinearColor::Red;
    Config.BlinkPeriodSeconds = 1.0f;
    Config.DutyCycle = 0.5f;
}

void ALighthouseMarkerActor::BeginPlay()
{
    Super::BeginPlay();
    MarkerLight->SetRelativeLocation(FVector(0.0f, 0.0f, FMath::Max(0.0f, LightHeightMeters) * 100.0f));
}

void ALighthouseMarkerActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const float Period = FMath::Max(0.1f, Config.BlinkPeriodSeconds);
    LightPhaseSeconds = FMath::Fmod(LightPhaseSeconds + DeltaSeconds, static_cast<double>(Period));
    const float DutyCycle = FMath::Clamp(Config.DutyCycle, 0.0f, 1.0f);
    const bool bLightOn = (LightPhaseSeconds / Period) <= DutyCycle;

    const FLinearColor SectorColor = ResolveSectorColor();
    MarkerLight->SetLightColor(SectorColor.ToFColor(true));
    MarkerLight->SetVisibility(bLightOn);
}

void ALighthouseMarkerActor::SetMarkerLengthMeters(float LengthMeters)
{
    const float ClampedLength = FMath::Max(1.0f, LengthMeters);
    const float Scale = ClampedLength / 100.0f;
    MarkerMesh->SetRelativeScale3D(FVector(0.3f * Scale, 0.3f * Scale, 1.4f * Scale));
}

void ALighthouseMarkerActor::SetConfig(const FMarkerLighthouseConfig& InConfig)
{
    Config = InConfig;
}

void ALighthouseMarkerActor::SetLighthouseCoordinates(double LighthouseLatitudeDeg, double LighthouseLongitudeDeg)
{
    LighthouseLatDeg = LighthouseLatitudeDeg;
    LighthouseLonDeg = LighthouseLongitudeDeg;
}

void ALighthouseMarkerActor::SetViewerCoordinates(double ViewerLatitudeDeg, double ViewerLongitudeDeg)
{
    ViewerLatDeg = ViewerLatitudeDeg;
    ViewerLonDeg = ViewerLongitudeDeg;
}

FLinearColor ALighthouseMarkerActor::ResolveSectorColor() const
{
    if (Config.Sectors.Num() == 0)
    {
        return Config.BaseColor;
    }

    const FVector2D Delta(
        ViewerLonDeg - LighthouseLonDeg,
        ViewerLatDeg - LighthouseLatDeg);

    const double BearingDeg = NormalizeHeadingDeg(FMath::RadiansToDegrees(FMath::Atan2(Delta.X, Delta.Y)));
    for (const FLighthouseSector& Sector : Config.Sectors)
    {
        if (IsBearingInSector(BearingDeg, Sector.StartDeg, Sector.EndDeg))
        {
            return Sector.Color;
        }
    }
    return Config.BaseColor;
}
