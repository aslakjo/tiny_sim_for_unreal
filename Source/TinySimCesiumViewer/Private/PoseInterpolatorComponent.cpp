#include "PoseInterpolatorComponent.h"

#include "HAL/PlatformTime.h"

UPoseInterpolatorComponent::UPoseInterpolatorComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UPoseInterpolatorComponent::PushPose(const FPoseSample& Pose)
{
    const double NowSeconds = FPlatformTime::Seconds();

    if (!bHasPose)
    {
        bHasPose = true;
        PreviousPose = Pose;
        NextPose = Pose;
        NextPoseReceivedSeconds = NowSeconds;
        BlendDurationSeconds = 0.15;
        return;
    }

    const FPoseSample LastTargetPose = NextPose;
    const double PreviousBlendSeconds = FMath::Max(BlendDurationSeconds, KINDA_SMALL_NUMBER);
    const double PreviousAlpha = FMath::Clamp((NowSeconds - NextPoseReceivedSeconds) / PreviousBlendSeconds, 0.0, 1.0);
    PreviousPose = InterpolatePose(PreviousPose, NextPose, PreviousAlpha);
    NextPose = Pose;

    const double DeltaTimestampSeconds =
        FMath::Max(0.0, static_cast<double>(Pose.TimestampMs - LastTargetPose.TimestampMs) / 1000.0);
    BlendDurationSeconds = DeltaTimestampSeconds;
    NextPoseReceivedSeconds = NowSeconds;
}

bool UPoseInterpolatorComponent::GetInterpolatedPose(
    FPoseSample& OutPose,
    double MinBlendSeconds,
    double MaxBlendSeconds,
    double SnapDistanceMeters,
    double MaxExtrapolationSeconds) const
{
    if (!bHasPose)
    {
        return false;
    }

    const double BlendSeconds = FMath::Clamp(BlendDurationSeconds, MinBlendSeconds, MaxBlendSeconds);
    const double DistanceMeters = DistanceMetersApprox(PreviousPose, NextPose);
    if (DistanceMeters >= SnapDistanceMeters)
    {
        OutPose = NextPose;
        return true;
    }

    const double NowSeconds = FPlatformTime::Seconds();
    const double RawAlpha = BlendSeconds <= KINDA_SMALL_NUMBER
        ? 1.0
        : FMath::Max((NowSeconds - NextPoseReceivedSeconds) / BlendSeconds, 0.0);
    const double MaxPredictedAlpha = 1.0 + (FMath::Max(MaxExtrapolationSeconds, 0.0) / BlendSeconds);
    const double Alpha = FMath::Min(RawAlpha, MaxPredictedAlpha);

    OutPose = InterpolatePose(PreviousPose, NextPose, Alpha);
    return true;
}

FPoseSample UPoseInterpolatorComponent::InterpolatePose(const FPoseSample& A, const FPoseSample& B, double Alpha)
{
    FPoseSample OutPose = B;
    OutPose.LatitudeDeg = FMath::Lerp(A.LatitudeDeg, B.LatitudeDeg, Alpha);
    OutPose.LongitudeDeg = FMath::Lerp(A.LongitudeDeg, B.LongitudeDeg, Alpha);
    OutPose.AltitudeM = FMath::Lerp(A.AltitudeM, B.AltitudeM, Alpha);
    OutPose.RollDeg = AngleLerpShortest(A.RollDeg, B.RollDeg, Alpha);
    OutPose.PitchDeg = AngleLerpShortest(A.PitchDeg, B.PitchDeg, Alpha);
    OutPose.HeadingDeg = AngleLerpShortest(A.HeadingDeg, B.HeadingDeg, Alpha);
    return OutPose;
}

double UPoseInterpolatorComponent::AngleLerpShortest(double A, double B, double Alpha)
{
    const double Delta = FMath::FindDeltaAngleDegrees(A, B);
    return A + (Delta * Alpha);
}

double UPoseInterpolatorComponent::DistanceMetersApprox(const FPoseSample& A, const FPoseSample& B)
{
    constexpr double EarthRadiusMeters = 6371000.0;
    const double Lat1 = FMath::DegreesToRadians(A.LatitudeDeg);
    const double Lon1 = FMath::DegreesToRadians(A.LongitudeDeg);
    const double Lat2 = FMath::DegreesToRadians(B.LatitudeDeg);
    const double Lon2 = FMath::DegreesToRadians(B.LongitudeDeg);

    const double DLat = Lat2 - Lat1;
    const double DLon = Lon2 - Lon1;
    const double SinDLat = FMath::Sin(DLat * 0.5);
    const double SinDLon = FMath::Sin(DLon * 0.5);
    const double AHarv = (SinDLat * SinDLat) + (FMath::Cos(Lat1) * FMath::Cos(Lat2) * SinDLon * SinDLon);
    const double C = 2.0 * FMath::Atan2(FMath::Sqrt(AHarv), FMath::Sqrt(FMath::Max(0.0, 1.0 - AHarv)));
    const double SurfaceMeters = EarthRadiusMeters * C;

    const double AltitudeDelta = B.AltitudeM - A.AltitudeM;
    return FMath::Sqrt((SurfaceMeters * SurfaceMeters) + (AltitudeDelta * AltitudeDelta));
}
