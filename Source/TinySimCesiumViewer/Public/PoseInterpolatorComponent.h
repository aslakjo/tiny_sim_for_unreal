#pragma once

#include "Components/ActorComponent.h"
#include "PoseTypes.h"

#include "PoseInterpolatorComponent.generated.h"

UCLASS(ClassGroup = (TinySim), meta = (BlueprintSpawnableComponent))
class TINYSIMCESIUMVIEWER_API UPoseInterpolatorComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPoseInterpolatorComponent();

    void PushPose(const FPoseSample& Pose);
    bool GetInterpolatedPose(
        FPoseSample& OutPose,
        double MinBlendSeconds,
        double MaxBlendSeconds,
        double SnapDistanceMeters,
        double MaxExtrapolationSeconds) const;

private:
    static FPoseSample InterpolatePose(const FPoseSample& A, const FPoseSample& B, double Alpha);
    static double AngleLerpShortest(double A, double B, double Alpha);
    static double DistanceMetersApprox(const FPoseSample& A, const FPoseSample& B);

private:
    bool bHasPose = false;
    FPoseSample PreviousPose;
    FPoseSample NextPose;
    double NextPoseReceivedSeconds = 0.0;
    double BlendDurationSeconds = 0.15;
};
