#include "QuadSlot.h"
#include "QuadFootExamples.h"
#include "QuadSlotFeedbackWidget.h"
#include "Components/LineBatchComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "UObject/ConstructorHelpers.h"

AQuadSlot::AQuadSlot()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    auto* Origin=CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));SetRootComponent(Origin);
    Plate=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OrangePlate"));Plate->SetupAttachment(Origin);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Orange(TEXT("/Game/Interactables/Slot/M_Slot.M_Slot"));
    Plate->SetStaticMesh(Cube.Object);Plate->SetMaterial(0,Orange.Object);
    Plate->SetRelativeScale3D(FVector(.08f,1.2f,1.2f));
    // The catch must not physically repel the hinge before it can touch the slot.
    Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ContactRegion=CreateDefaultSubobject<UBoxComponent>(TEXT("ContactRegion"));ContactRegion->SetupAttachment(Origin);
    ContactRegion->SetBoxExtent(FVector(6.f,62.f,62.f));
    ContactRegion->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ContactRegion->SetHiddenInGame(true);
}

void AQuadSlot::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);UpdateFeedback(DeltaSeconds);
    for(auto It=LockedTubes.CreateIterator();It;++It)
    {
        auto* Tube=It->Get();
        if(!Tube) It.RemoveCurrent();
        else if(!Tube->bSlotLocked){ShowFeedback(Tube,false);It.RemoveCurrent();}
    }
    // Query directly: Hinge did not enable overlap notifications, and its settings
    // should remain unchanged. The query sees its real collision geometry.
    TArray<FOverlapResult> Hits;
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    Objects.AddObjectTypesToQuery(ECC_WorldStatic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(QuadSlotContact),false,this);
    GetWorld()->OverlapMultiByObjectType(Hits,ContactRegion->GetComponentLocation(),ContactRegion->GetComponentQuat(),Objects,
        FCollisionShape::MakeBox(ContactRegion->GetScaledBoxExtent()),Query);
    for (const FOverlapResult& Hit : Hits)
        if (auto* Hinge=Cast<AQuadFootMechanism>(Hit.GetActor()))
            if (Hit.GetComponent()==Hinge->GetMechanismBody() && Hinge->LockAtSlot())
            {
                LockedTubes.Add(Hinge);ShowFeedback(Hinge,true);
            }
}

void AQuadSlot::ShowFeedback(AQuadFootMechanism* Tube,bool Locked)
{
    FeedbackTube=Tube;bFeedbackLocked=Locked;FeedbackRemaining=1.f;
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!FeedbackWidget && PC && PC->GetLocalPlayer())
    {
        FeedbackWidget=CreateWidget<UQuadSlotFeedbackWidget>(PC);FeedbackWidget->AddToPlayerScreen(30);
    }
    if(FeedbackWidget) FeedbackWidget->SetLockedMessage(Locked);
    UpdateFeedback(0.f);
}
void AQuadSlot::UpdateFeedback(float Dt)
{
    FeedbackRemaining=FMath::Max(0.f,FeedbackRemaining-FMath::Max(0.f,Dt));
    if(FeedbackLines) FeedbackLines->Flush();
    if(FeedbackRemaining<=0.f)
    {
        if(FeedbackWidget) FeedbackWidget->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }
    if(!FeedbackLines)
    {
        FeedbackLines=NewObject<ULineBatchComponent>(this,NAME_None,RF_Transient);FeedbackLines->RegisterComponent();FeedbackLines->SetComponentTickEnabled(false);
    }
    const FTransform Pose=ContactRegion->GetComponentTransform();const FVector Half=ContactRegion->GetUnscaledBoxExtent();
    FVector Corners[8];for(int32 i=0;i<8;++i) Corners[i]=Pose.TransformPosition(FVector((i&1)?Half.X:-Half.X,(i&2)?Half.Y:-Half.Y,(i&4)?Half.Z:-Half.Z));
    TArray<FBatchedLine> Edges;
    for(int32 i=0;i<8;++i) for(int32 Bit:{1,2,4}) if(!(i&Bit)) Edges.Emplace(Corners[i],Corners[i|Bit],FLinearColor::White,-1.f,2.f,SDPG_Foreground);
    FeedbackLines->DrawLines(Edges);FeedbackLines->UpdateBounds();
    if(FeedbackWidget && FeedbackTube.IsValid()) FeedbackWidget->FollowWorldPoint(FeedbackTube->GetMechanismBody()->GetComponentLocation());
}
void AQuadSlot::EndPlay(const EEndPlayReason::Type Reason)
{
    if(FeedbackWidget){FeedbackWidget->RemoveFromParent();FeedbackWidget=nullptr;}
    if(FeedbackLines){FeedbackLines->DestroyComponent();FeedbackLines=nullptr;}
    Super::EndPlay(Reason);
}
