#pragma once

#include "GameFramework/GameModeBase.h"

#include "PoseViewerGameModeBase.generated.h"

class ACesiumViewControllerActor;

UCLASS()
class TINYSIMCESIUMVIEWER_API APoseViewerGameModeBase : public AGameModeBase
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;

private:
    UPROPERTY(EditDefaultsOnly, Category = "Pose Viewer")
    TSubclassOf<ACesiumViewControllerActor> ViewControllerClass;
};
