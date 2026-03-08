#include "PoseViewerGameModeBase.h"

#include "CesiumViewControllerActor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

void APoseViewerGameModeBase::BeginPlay()
{
    Super::BeginPlay();

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    for (TActorIterator<ACesiumViewControllerActor> It(World); It; ++It)
    {
        APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0);
        if (PlayerController)
        {
            PlayerController->SetViewTarget(*It);
        }
        return;
    }

    TSubclassOf<ACesiumViewControllerActor> ClassToSpawn = ViewControllerClass;
    if (!ClassToSpawn)
    {
        ClassToSpawn = ACesiumViewControllerActor::StaticClass();
    }

    ACesiumViewControllerActor* SpawnedActor = World->SpawnActor<ACesiumViewControllerActor>(ClassToSpawn);
    if (SpawnedActor)
    {
        APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0);
        if (PlayerController)
        {
            PlayerController->SetViewTarget(SpawnedActor);
        }
    }
}
