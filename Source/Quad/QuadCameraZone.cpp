#include "QuadCameraZone.h"
#include "QuadCameraZoneModifier.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
AQuadCameraZone::AQuadCameraZone()
{
    PrimaryActorTick.bCanEverTick=true;
    auto* Origin=CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));SetRootComponent(Origin);
    DetectionRegion=CreateDefaultSubobject<UBoxComponent>(TEXT("DetectionRegion"));DetectionRegion->SetupAttachment(Origin);
    DetectionRegion->InitBoxExtent(FVector(250,400,400));DetectionRegion->SetCollisionEnabled(ECollisionEnabled::NoCollision);DetectionRegion->SetHiddenInGame(true);
    CameraStartPoint=CreateDefaultSubobject<UArrowComponent>(TEXT("CameraStartPoint"));CameraStartPoint->SetupAttachment(Origin);
    CameraStartPoint->SetRelativeLocation(FVector(0,300,150));CameraStartPoint->SetHiddenInGame(true);
}
bool AQuadCameraZone::ContainsPawn(const APawn* Pawn) const
{
    if(!Pawn) return false;
    FVector Point=Pawn->GetActorLocation();
    if(auto* Mesh=Pawn->FindComponentByClass<USkeletalMeshComponent>())
        Point=Mesh->DoesSocketExist(TEXT("Pelvis")) ? Mesh->GetSocketLocation(TEXT("Pelvis")) : Mesh->GetComponentLocation();
    const FVector P=DetectionRegion->GetComponentTransform().InverseTransformPosition(Point);
    const FVector E=DetectionRegion->GetUnscaledBoxExtent();
    return FMath::Abs(P.X)<=E.X && FMath::Abs(P.Y)<=E.Y && FMath::Abs(P.Z)<=E.Z;
}
FVector AQuadCameraZone::GetWorldOffset() const
{
    return CameraStartPoint->GetComponentLocation()-DetectionRegion->GetComponentLocation();
}
void AQuadCameraZone::Tick(float Dt)
{
    Super::Tick(Dt);auto* PC=GetWorld()->GetFirstPlayerController();
    if(PC && PC->IsLocalController() && PC->PlayerCameraManager)
        if(!PC->PlayerCameraManager->FindCameraModifierByClass(UQuadCameraZoneModifier::StaticClass()))
            PC->PlayerCameraManager->AddNewCameraModifier(UQuadCameraZoneModifier::StaticClass());
}

bool AQuadCameraZone::TryTrigger()
{
    if(bTriggered) return false;
    bTriggered=true;SetActorTickEnabled(false);return true;
}
