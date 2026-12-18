#include "QuadCameraZoneModifier.h"
#include "QuadCameraZone.h"
#include "Components/BoxComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "EngineUtils.h"
UQuadCameraZoneModifier::UQuadCameraZoneModifier()
{
    Priority=200;
}
FVector UQuadCameraZoneModifier::EvaluateOffset(double Now,AQuadCameraZone* Zone,const FRotator& ViewRotation)
{
    if(!bSequenceActive && Zone && Zone->TryTrigger())
    {
        TargetOffset=Zone->GetWorldOffset();TargetPullBack=Zone->PullBackDistance;
        EnterSeconds=FMath::Max(.01f,Zone->BlendSeconds);HoldSeconds=FMath::Max(0.f,Zone->HoldSeconds);
        ReturnSeconds=FMath::Max(.01f,Zone->ExitBlendSeconds);SequenceStart=Now;bSequenceActive=true;
    }
    float Weight=0.f;
    if(bSequenceActive)
    {
        const float Elapsed=FMath::Max(0.f,float(Now-SequenceStart));
        if(Elapsed<EnterSeconds) Weight=FMath::SmoothStep(0.f,1.f,Elapsed/EnterSeconds);
        else if(Elapsed<EnterSeconds+HoldSeconds) Weight=1.f;
        else if(Elapsed<EnterSeconds+HoldSeconds+ReturnSeconds)
            Weight=1.f-FMath::SmoothStep(0.f,1.f,(Elapsed-EnterSeconds-HoldSeconds)/ReturnSeconds);
        else bSequenceActive=false;
    }
    AppliedOffset=(TargetOffset-ViewRotation.Vector()*TargetPullBack)*Weight;
    return AppliedOffset;
}
bool UQuadCameraZoneModifier::ModifyCamera(float Dt,FMinimalViewInfo& View)
{
    auto* PC=CameraOwner ? CameraOwner->GetOwningPlayerController() : nullptr;
    auto* Pawn=PC ? PC->GetPawn() : nullptr;
    if(!GetWorld()) return false;
    AQuadCameraZone* Best=nullptr;double Distance=TNumericLimits<double>::Max();
    if(Pawn && !bSequenceActive) for(TActorIterator<AQuadCameraZone> It(GetWorld());It;++It)
    {
        if(It->HasTriggered() || !It->ContainsPawn(Pawn)) continue;
        const double D=FVector::DistSquared(It->DetectionRegion->GetComponentLocation(),Pawn->GetActorLocation());
        if(!Best || It->Priority>Best->Priority || (It->Priority==Best->Priority && D<Distance)) {Best=*It;Distance=D;}
    }
    // Add to this frame's live follow view, never to last frame's modified location.
    View.Location+=EvaluateOffset(GetWorld()->GetTimeSeconds(),Best,View.Rotation);
    return false;
}
void UQuadCameraZoneModifier::RemoveAppliedOffset(const APlayerController* PC,FMinimalViewInfo& View)
{
    if(PC && PC->PlayerCameraManager)
        if(auto* M=Cast<UQuadCameraZoneModifier>(PC->PlayerCameraManager->FindCameraModifierByClass(StaticClass())))
            View.Location-=M->GetAppliedOffset();
}
