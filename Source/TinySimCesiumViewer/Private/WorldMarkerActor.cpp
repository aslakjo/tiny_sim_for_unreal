#include "WorldMarkerActor.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AWorldMarkerActor::AWorldMarkerActor()
{
    PrimaryActorTick.bCanEverTick = false;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    MarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MarkerMesh"));
    MarkerMesh->SetupAttachment(Root);
    MarkerMesh->SetRelativeScale3D(FVector(0.25f, 0.25f, 1.5f));
    MarkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderMesh.Succeeded())
    {
        MarkerMesh->SetStaticMesh(CylinderMesh.Object);
    }

    MarkerLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MarkerLight"));
    MarkerLight->SetupAttachment(Root);
    MarkerLight->SetIntensity(1500.0f);
    MarkerLight->SetAttenuationRadius(1500.0f);
    MarkerLight->SetLightColor(FLinearColor::Red.ToFColor(true));
}

void AWorldMarkerActor::BeginPlay()
{
    Super::BeginPlay();

    const float LightHeightCm = FMath::Max(0.0f, LightHeightMeters) * 100.0f;
    MarkerLight->SetRelativeLocation(FVector(0.0f, 0.0f, LightHeightCm));
    MarkerLight->SetLightColor(LightColor.ToFColor(true));
    MarkerLight->SetVisibility(true);
    bLightOn = true;

    if (BlinkIntervalSeconds > 0.0f)
    {
        GetWorldTimerManager().SetTimer(
            BlinkTimerHandle,
            this,
            &AWorldMarkerActor::ToggleBlink,
            BlinkIntervalSeconds,
            true);
    }
}

void AWorldMarkerActor::ToggleBlink()
{
    bLightOn = !bLightOn;
    MarkerLight->SetVisibility(bLightOn);
}
