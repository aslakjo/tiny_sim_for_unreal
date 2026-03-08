#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "ShipMarkerActor.generated.h"

class UStaticMeshComponent;

UCLASS()
class TINYSIMCESIUMVIEWER_API AShipMarkerActor : public AActor
{
    GENERATED_BODY()

public:
    AShipMarkerActor();
    void SetMarkerLengthMeters(float LengthMeters);

private:
    UPROPERTY(VisibleAnywhere, Category = "Ship Marker")
    USceneComponent* Root = nullptr;

    UPROPERTY(VisibleAnywhere, Category = "Ship Marker")
    UStaticMeshComponent* Mesh = nullptr;
};
