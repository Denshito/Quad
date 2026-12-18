#pragma once
#include "CoreMinimal.h"
class AOttoCharacter;
class AActor;
class UWorld;
namespace QuadTubePassage
{
    TArray<AActor*> GetTubes(UWorld* World);
    FVector MouthPoint(AActor* Tube,int32 End);
    bool ContainsPilot(AActor* Tube,const AOttoCharacter* Pilot,int32 End);
    bool ShowsPrompt(AActor* Tube);
}
