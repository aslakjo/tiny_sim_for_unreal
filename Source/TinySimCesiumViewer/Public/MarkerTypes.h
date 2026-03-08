#pragma once

#include "CoreMinimal.h"
#include "MarkerTypes.generated.h"

UENUM(BlueprintType)
enum class EMarkerFeatureType : uint8
{
    SimpleStatic UMETA(DisplayName = "Simple Static"),
    MovingShip UMETA(DisplayName = "Moving Ship"),
    Lighthouse UMETA(DisplayName = "Lighthouse")
};

USTRUCT(BlueprintType)
struct FLighthouseSector
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Lighthouse")
    double StartDeg = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Lighthouse")
    double EndDeg = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Lighthouse")
    FLinearColor Color = FLinearColor::Red;
};

USTRUCT(BlueprintType)
struct FMarkerLighthouseConfig
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Lighthouse")
    FLinearColor BaseColor = FLinearColor::Red;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Lighthouse", meta = (ClampMin = "0.1"))
    float BlinkPeriodSeconds = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Lighthouse", meta = (ClampMin = "0.0"))
    float DutyCycle = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Lighthouse")
    TArray<FLighthouseSector> Sectors;
};

USTRUCT(BlueprintType)
struct FMarkerFeatureStatic
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    FString Id;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    EMarkerFeatureType FeatureType = EMarkerFeatureType::SimpleStatic;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    double LatitudeDeg = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    double LongitudeDeg = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    double AltitudeM = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    float MarkerLengthM = 5.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    FMarkerLighthouseConfig Lighthouse;
};

USTRUCT(BlueprintType)
struct FMarkerDynamicState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Dynamic")
    int64 TimestampMs = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Dynamic")
    bool bHasPose = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Dynamic")
    double LatitudeDeg = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Dynamic")
    double LongitudeDeg = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Dynamic")
    double AltitudeM = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Dynamic")
    double HeadingDeg = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Dynamic")
    double SpeedMps = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker|Dynamic")
    double TurnRateDegPerSec = 0.0;
};

USTRUCT(BlueprintType)
struct FMarkerFeatureRuntimeState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    FMarkerFeatureStatic Static;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marker")
    FMarkerDynamicState Dynamic;
};

inline bool IsMarkerLatLonValid(double LatitudeDeg, double LongitudeDeg)
{
    return LatitudeDeg >= -90.0
        && LatitudeDeg <= 90.0
        && LongitudeDeg >= -180.0
        && LongitudeDeg <= 180.0
        && FMath::IsFinite(LatitudeDeg)
        && FMath::IsFinite(LongitudeDeg);
}
