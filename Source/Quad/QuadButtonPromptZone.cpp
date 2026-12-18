#include "QuadButtonPromptZone.h"
#include "QuadTubePromptWidget.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"
AQuadButtonPromptZone::AQuadButtonPromptZone()
{
    PrimaryActorTick.bCanEverTick=true;
    Region=CreateDefaultSubobject<UBoxComponent>(TEXT("PromptRegion"));SetRootComponent(Region);
    Region->SetBoxExtent(RegionExtent);Region->SetCollisionEnabled(ECollisionEnabled::NoCollision);Region->SetHiddenInGame(true);
    for(const TCHAR* Name:{TEXT("aaa"),TEXT("bbb"),TEXT("ccc"),TEXT("ddd"),TEXT("eee"),TEXT("fff")})
    {
        ConstructorHelpers::FObjectFinder<UTexture2D> Texture(*FString::Printf(TEXT("/Game/UI/ButtonPrompts/T_ui%s.T_ui%s"),Name,Name));Frames.Add(Texture.Object);
    }
}
void AQuadButtonPromptZone::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);Region->SetBoxExtent(RegionExtent.GetAbs());
}
bool AQuadButtonPromptZone::ContainsControlledPawn(const APawn* Pawn) const
{
    if(!Pawn) return false;
    FVector Point=Pawn->GetActorLocation();
    if(auto* Mesh=Pawn->FindComponentByClass<USkeletalMeshComponent>())
        Point=Mesh->DoesSocketExist(TEXT("Pelvis")) ? Mesh->GetSocketLocation(TEXT("Pelvis")) : Mesh->GetComponentLocation();
    const FVector Local=Region->GetComponentTransform().InverseTransformPosition(Point);
    const FVector Half=Region->GetUnscaledBoxExtent();
    return FMath::Abs(Local.X)<=Half.X && FMath::Abs(Local.Y)<=Half.Y && FMath::Abs(Local.Z)<=Half.Z;
}
UTexture2D* AQuadButtonPromptZone::GetFrameTexture(float Elapsed) const
{
    const int32 Frame=(FMath::Fmod(FMath::Max(0.f,Elapsed),2.f)<1.f ? 0 : 1)+(bL3R3 ? 4 : (bDownButton ? 2 : 0));
    return Frames.IsValidIndex(Frame) ? Frames[Frame].Get() : nullptr;
}
bool AQuadButtonPromptZone::IsPromptVisible() const
{
    return PromptWidget && PromptWidget->IsVisible();
}
void AQuadButtonPromptZone::BeginOneShot(APawn* Pawn)
{
    if(bConsumed || !Pawn) return;
    auto* PC=Cast<APlayerController>(Pawn->GetController());if(!PC || !PC->IsLocalController()) return;
    bConsumed=true;bDisplayActive=true;DisplayElapsed=0.f;
    if(!PromptWidget && PC->GetLocalPlayer())
    {
        PromptWidget=CreateWidget<UQuadTubePromptWidget>(PC);
        PromptWidget->SetPromptTexture(GetFrameTexture(0),true);PromptWidget->AddToPlayerScreen(20);
    }
    if(PromptWidget) PromptWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
}
void AQuadButtonPromptZone::NotifyTubeFootReselected(APawn* Pawn)
{
    if(!Pawn) return;
    AQuadButtonPromptZone* Best=nullptr;double Distance=TNumericLimits<double>::Max();
    for(TActorIterator<AQuadButtonPromptZone> It(Pawn->GetWorld());It;++It)
    {
        if(!It->bL3R3 || It->bConsumed || !It->ContainsControlledPawn(Pawn)) continue;
        const double D=FVector::DistSquared(It->GetActorLocation(),Pawn->GetActorLocation());
        if(D<Distance){Distance=D;Best=*It;}
    }
    if(Best) Best->BeginOneShot(Pawn);
}
void AQuadButtonPromptZone::Tick(float Dt)
{
    Super::Tick(Dt);
    if(bDisplayActive)
    {
        DisplayElapsed+=FMath::Max(0.f,Dt);
        if(DisplayElapsed>=(bL3R3 ? 2.f : 6.f))
        {
            bDisplayActive=false;
            if(PromptWidget) PromptWidget->SetVisibility(ESlateVisibility::Collapsed);
            SetActorTickEnabled(false);return;
        }
        if(PromptWidget) PromptWidget->SetPromptTexture(GetFrameTexture(DisplayElapsed),true);
        return;
    }
    if(bConsumed || bL3R3) return;
    auto* PC=GetWorld()->GetFirstPlayerController();auto* Pawn=PC ? PC->GetPawn() : nullptr;
    if(!PC || !PC->IsLocalController() || !ContainsControlledPawn(Pawn)) return;
    for(TActorIterator<AQuadButtonPromptZone> It(GetWorld());It;++It)
    {
        if(*It==this || It->bConsumed || It->bL3R3 || !It->ContainsControlledPawn(Pawn)) continue;
        const double A=FVector::DistSquared(Pawn->GetActorLocation(),GetActorLocation());
        const double B=FVector::DistSquared(Pawn->GetActorLocation(),It->GetActorLocation());
        if(B<A || (FMath::IsNearlyEqual(A,B) && It->GetPathName()<GetPathName())) return;
    }
    BeginOneShot(Pawn);
}
void AQuadButtonPromptZone::EndPlay(const EEndPlayReason::Type Reason)
{
    if(PromptWidget){PromptWidget->RemoveFromParent();PromptWidget=nullptr;}
    Super::EndPlay(Reason);
}
