#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "WorldMarkerActor.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class TINYSIMCESIUMVIEWER_API AWorldMarkerActor : public AActor
{
    GENERATED_BODY()

public:
    AWorldMarkerActor();
    virtual void BeginPlay() override;

private:
    void ToggleBlink();

private:
    UPROPERTY(VisibleAnywhere, Category = "Marker")
    USceneComponent* Root = nullptr;

    UPROPERTY(VisibleAnywhere, Category = "Marker")
    UStaticMeshComponent* MarkerMesh = nullptr;

    UPROPERTY(VisibleAnywhere, Category = "Marker")
    UPointLightComponent* MarkerLight = nullptr;

    UPROPERTY(EditAnywhere, Category = "Marker|Light", meta = (ClampMin = "0.1"))
    float BlinkIntervalSeconds = 0.5f;

    UPROPERTY(EditAnywhere, Category = "Marker|Light", meta = (ClampMin = "0.0"))
    float LightHeightMeters = 3.0f;

    UPROPERTY(EditAnywhere, Category = "Marker|Light")
    FLinearColor LightColor = FLinearColor::Red;

    bool bLightOn = true;
    FTimerHandle BlinkTimerHandle;
};
