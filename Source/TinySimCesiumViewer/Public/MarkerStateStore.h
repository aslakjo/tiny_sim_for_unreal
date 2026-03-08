#pragma once

#include "CoreMinimal.h"
#include "MarkerTypes.h"

class FMarkerStateStore
{
public:
    void Clear();

    void UpsertStaticFeature(const FMarkerFeatureStatic& Feature);
    bool ApplyDynamicUpdate(const FString& FeatureId, const FMarkerDynamicState& DynamicState);

    const TMap<FString, FMarkerFeatureRuntimeState>& GetAllStates() const { return StatesById; }
    bool GetState(const FString& FeatureId, FMarkerFeatureRuntimeState& OutState) const;

private:
    TMap<FString, FMarkerFeatureRuntimeState> StatesById;
};
