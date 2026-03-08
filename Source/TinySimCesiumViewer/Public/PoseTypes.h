#pragma once

#include "CoreMinimal.h"
#include "PoseTypes.generated.h"

USTRUCT(BlueprintType)
struct FPoseSample
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Pose")
    int64 TimestampMs = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Pose")
    double LatitudeDeg = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Pose")
    double LongitudeDeg = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Pose")
    double AltitudeM = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Pose")
    double RollDeg = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Pose")
    double PitchDeg = 0.0;

    UPROPERTY(BlueprintReadOnly, Category = "Pose")
    double HeadingDeg = 0.0;
};

inline bool IsPoseSampleFinite(const FPoseSample& Pose)
{
    return FMath::IsFinite(Pose.LatitudeDeg)
        && FMath::IsFinite(Pose.LongitudeDeg)
        && FMath::IsFinite(Pose.AltitudeM)
        && FMath::IsFinite(Pose.RollDeg)
        && FMath::IsFinite(Pose.PitchDeg)
        && FMath::IsFinite(Pose.HeadingDeg);
}

inline bool IsPoseSampleRangeValid(const FPoseSample& Pose)
{
    return Pose.LatitudeDeg >= -90.0
        && Pose.LatitudeDeg <= 90.0
        && Pose.LongitudeDeg >= -180.0
        && Pose.LongitudeDeg <= 180.0;
}
