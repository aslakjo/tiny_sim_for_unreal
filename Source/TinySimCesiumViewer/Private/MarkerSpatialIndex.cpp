#include "MarkerSpatialIndex.h"

namespace
{
    constexpr double MetersPerDegree = 111320.0;
}

void FMarkerSpatialIndex::Rebuild(const TMap<FString, FMarkerFeatureRuntimeState>& StatesById, double CellSizeDeg)
{
    ActiveCellSizeDeg = FMath::Max(0.01, CellSizeDeg);
    IdsByCell.Reset();

    for (const TPair<FString, FMarkerFeatureRuntimeState>& Pair : StatesById)
    {
        const FMarkerFeatureStatic& Feature = Pair.Value.Static;
        const FIntPoint Cell = ToCell(Feature.LatitudeDeg, Feature.LongitudeDeg, ActiveCellSizeDeg);
        IdsByCell.FindOrAdd(Cell).Add(Pair.Key);
    }
}

void FMarkerSpatialIndex::QueryRough(double LatitudeDeg, double LongitudeDeg, double RadiusMeters, TSet<FString>& OutIds) const
{
    OutIds.Reset();
    if (IdsByCell.Num() == 0)
    {
        return;
    }

    const double RadiusDeg = FMath::Max(0.0, RadiusMeters) / MetersPerDegree;
    const int32 CellRange = FMath::CeilToInt(RadiusDeg / ActiveCellSizeDeg);
    const FIntPoint CenterCell = ToCell(LatitudeDeg, LongitudeDeg, ActiveCellSizeDeg);

    for (int32 Y = CenterCell.Y - CellRange; Y <= CenterCell.Y + CellRange; ++Y)
    {
        for (int32 X = CenterCell.X - CellRange; X <= CenterCell.X + CellRange; ++X)
        {
            const FIntPoint Cell(X, Y);
            if (const TArray<FString>* Ids = IdsByCell.Find(Cell))
            {
                for (const FString& Id : *Ids)
                {
                    OutIds.Add(Id);
                }
            }
        }
    }
}

FIntPoint FMarkerSpatialIndex::ToCell(double LatitudeDeg, double LongitudeDeg, double CellSizeDeg)
{
    const int32 X = FMath::FloorToInt((LongitudeDeg + 180.0) / CellSizeDeg);
    const int32 Y = FMath::FloorToInt((LatitudeDeg + 90.0) / CellSizeDeg);
    return FIntPoint(X, Y);
}
