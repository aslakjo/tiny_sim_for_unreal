#pragma once

#include "CoreMinimal.h"
#include "MarkerTypes.h"

class FMarkerSpatialIndex
{
public:
    void Rebuild(const TMap<FString, FMarkerFeatureRuntimeState>& StatesById, double CellSizeDeg);
    void QueryRough(double LatitudeDeg, double LongitudeDeg, double RadiusMeters, TSet<FString>& OutIds) const;

private:
    static FIntPoint ToCell(double LatitudeDeg, double LongitudeDeg, double CellSizeDeg);

private:
    double ActiveCellSizeDeg = 0.1;
    TMap<FIntPoint, TArray<FString>> IdsByCell;
};
