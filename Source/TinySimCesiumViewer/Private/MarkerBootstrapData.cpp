#include "MarkerBootstrapData.h"

namespace
{
    constexpr double BaseLatDeg = 58.950469;
    constexpr double BaseLonDeg = 5.799607;
}

TArray<FMarkerFeatureStatic> MarkerBootstrapData::BuildInitialSnapshot()
{
    TArray<FMarkerFeatureStatic> Features;
    Features.Reserve(24);

    for (int32 Index = 0; Index < 12; ++Index)
    {
        const double AngleRad = (2.0 * PI * static_cast<double>(Index)) / 12.0;
        const double NorthMeters = 400.0 * FMath::Sin(AngleRad);
        const double EastMeters = 400.0 * FMath::Cos(AngleRad);

        FMarkerFeatureStatic Marker;
        Marker.Id = FString::Printf(TEXT("static_%02d"), Index);
        Marker.FeatureType = EMarkerFeatureType::SimpleStatic;
        Marker.LatitudeDeg = BaseLatDeg + (NorthMeters / 111320.0);
        Marker.LongitudeDeg = BaseLonDeg + (EastMeters / (111320.0 * FMath::Cos(FMath::DegreesToRadians(BaseLatDeg))));
        Marker.AltitudeM = 0.0;
        Marker.MarkerLengthM = 6.0f;
        Features.Add(Marker);
    }

    for (int32 Index = 0; Index < 6; ++Index)
    {
        const double AngleRad = (2.0 * PI * static_cast<double>(Index)) / 6.0;
        const double NorthMeters = 900.0 * FMath::Sin(AngleRad);
        const double EastMeters = 900.0 * FMath::Cos(AngleRad);

        FMarkerFeatureStatic Lighthouse;
        Lighthouse.Id = FString::Printf(TEXT("lighthouse_%02d"), Index);
        Lighthouse.FeatureType = EMarkerFeatureType::Lighthouse;
        Lighthouse.LatitudeDeg = BaseLatDeg + (NorthMeters / 111320.0);
        Lighthouse.LongitudeDeg = BaseLonDeg + (EastMeters / (111320.0 * FMath::Cos(FMath::DegreesToRadians(BaseLatDeg))));
        Lighthouse.AltitudeM = 0.0;
        Lighthouse.MarkerLengthM = 10.0f;
        Lighthouse.Lighthouse.BaseColor = FLinearColor::Red;
        Lighthouse.Lighthouse.BlinkPeriodSeconds = 1.5f;
        Lighthouse.Lighthouse.DutyCycle = 0.4f;

        FLighthouseSector GreenSector;
        GreenSector.StartDeg = 0.0;
        GreenSector.EndDeg = 120.0;
        GreenSector.Color = FLinearColor::Green;
        Lighthouse.Lighthouse.Sectors.Add(GreenSector);

        FLighthouseSector RedSector;
        RedSector.StartDeg = 120.0;
        RedSector.EndDeg = 240.0;
        RedSector.Color = FLinearColor::Red;
        Lighthouse.Lighthouse.Sectors.Add(RedSector);

        FLighthouseSector WhiteSector;
        WhiteSector.StartDeg = 240.0;
        WhiteSector.EndDeg = 360.0;
        WhiteSector.Color = FLinearColor::White;
        Lighthouse.Lighthouse.Sectors.Add(WhiteSector);

        Features.Add(Lighthouse);
    }

    for (int32 Index = 0; Index < 6; ++Index)
    {
        const double AngleRad = (2.0 * PI * static_cast<double>(Index)) / 6.0;
        const double NorthMeters = 1300.0 * FMath::Sin(AngleRad);
        const double EastMeters = 1300.0 * FMath::Cos(AngleRad);

        FMarkerFeatureStatic Ship;
        Ship.Id = FString::Printf(TEXT("ship_%02d"), Index);
        Ship.FeatureType = EMarkerFeatureType::MovingShip;
        Ship.LatitudeDeg = BaseLatDeg + (NorthMeters / 111320.0);
        Ship.LongitudeDeg = BaseLonDeg + (EastMeters / (111320.0 * FMath::Cos(FMath::DegreesToRadians(BaseLatDeg))));
        Ship.AltitudeM = 0.0;
        Ship.MarkerLengthM = 16.0f;
        Features.Add(Ship);
    }

    return Features;
}
