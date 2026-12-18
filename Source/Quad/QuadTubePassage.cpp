#include "QuadTubePassage.h"
#include "QuadTube1.h"
#include "QuadTube3.h"
#include "EngineUtils.h"
namespace QuadTubePassage
{
TArray<AActor*> GetTubes(UWorld* World)
{
    TArray<AActor*> Result;
    for(TActorIterator<AQuadFootMechanism> It(World);It;++It)
        if(It->IsA<AQuadTube1>() || It->IsA<AQuadTube3>()) Result.Add(*It);
    return Result;
}
FVector MouthPoint(AActor* Tube,int32 End)
{
    if(auto* T=Cast<AQuadTube1>(Tube)) return T->MouthPoint(End);
    if(auto* T=Cast<AQuadTube3>(Tube)) return T->MouthPoint(End);
    return FVector::ZeroVector;
}
bool ContainsPilot(AActor* Tube,const AOttoCharacter* Pilot,int32 End)
{
    if(auto* T=Cast<AQuadTube1>(Tube)) return T->ContainsPilot(Pilot,End);
    if(auto* T=Cast<AQuadTube3>(Tube)) return T->ContainsPilot(Pilot,End);
    return false;
}
bool ShowsPrompt(AActor* Tube)
{
    if(auto* T=Cast<AQuadTube1>(Tube)) return T->bShowEntryPrompt;
    if(auto* T=Cast<AQuadTube3>(Tube)) return T->bShowEntryPrompt;
    return false;
}
}
