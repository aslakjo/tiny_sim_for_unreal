#include "MarkerStateStore.h"

void FMarkerStateStore::Clear()
{
    StatesById.Reset();
}

void FMarkerStateStore::UpsertStaticFeature(const FMarkerFeatureStatic& Feature)
{
    if (Feature.Id.IsEmpty() || !IsMarkerLatLonValid(Feature.LatitudeDeg, Feature.LongitudeDeg))
    {
        return;
    }

    FMarkerFeatureRuntimeState& State = StatesById.FindOrAdd(Feature.Id);
    State.Static = Feature;
}

bool FMarkerStateStore::ApplyDynamicUpdate(const FString& FeatureId, const FMarkerDynamicState& DynamicState)
{
    FMarkerFeatureRuntimeState* Existing = StatesById.Find(FeatureId);
    if (!Existing)
    {
        return false;
    }

    if (DynamicState.bHasPose && !IsMarkerLatLonValid(DynamicState.LatitudeDeg, DynamicState.LongitudeDeg))
    {
        return false;
    }

    if (DynamicState.TimestampMs <= Existing->Dynamic.TimestampMs)
    {
        return false;
    }

    Existing->Dynamic = DynamicState;
    return true;
}

bool FMarkerStateStore::GetState(const FString& FeatureId, FMarkerFeatureRuntimeState& OutState) const
{
    if (const FMarkerFeatureRuntimeState* Existing = StatesById.Find(FeatureId))
    {
        OutState = *Existing;
        return true;
    }
    return false;
}
