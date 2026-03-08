#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MarkerTypes.h"

#include "LighthouseMarkerActor.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class TINYSIMCESIUMVIEWER_API ALighthouseMarkerActor : public AActor
{
    GENERATED_BODY()

public:
    ALighthouseMarkerActor();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    void SetMarkerLengthMeters(float LengthMeters);
    void SetConfig(const FMarkerLighthouseConfig& InConfig);
    void SetLighthouseCoordinates(double LighthouseLatitudeDeg, double LighthouseLongitudeDeg);
    void SetViewerCoordinates(double ViewerLatitudeDeg, double ViewerLongitudeDeg);

private:
    FLinearColor ResolveSectorColor() const;

private:
    UPROPERTY(VisibleAnywhere, Category = "Lighthouse")
    USceneComponent* Root = nullptr;

    UPROPERTY(VisibleAnywhere, Category = "Lighthouse")
    UStaticMeshComponent* MarkerMesh = nullptr;

    UPROPERTY(VisibleAnywhere, Category = "Lighthouse")
    UPointLightComponent* MarkerLight = nullptr;

    UPROPERTY(EditAnywhere, Category = "Lighthouse", meta = (ClampMin = "0.0"))
    float LightHeightMeters = 3.0f;

    FMarkerLighthouseConfig Config;
    double LighthouseLatDeg = 0.0;
    double LighthouseLonDeg = 0.0;
    double ViewerLatDeg = 0.0;
    double ViewerLonDeg = 0.0;
    double LightPhaseSeconds = 0.0;
};
