#include "ShipMarkerActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AShipMarkerActor::AShipMarkerActor()
{
    PrimaryActorTick.bCanEverTick = false;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShipMesh"));
    Mesh->SetupAttachment(Root);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
    if (ConeMesh.Succeeded())
    {
        Mesh->SetStaticMesh(ConeMesh.Object);
    }

    SetMarkerLengthMeters(12.0f);
}

void AShipMarkerActor::SetMarkerLengthMeters(float LengthMeters)
{
    const float ClampedLength = FMath::Max(1.0f, LengthMeters);
    const float Scale = ClampedLength / 100.0f;
    Mesh->SetRelativeScale3D(FVector(0.6f * Scale, 0.6f * Scale, 1.2f * Scale));
}
