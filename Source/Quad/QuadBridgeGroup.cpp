#include "QuadBridgeGroup.h"
#include "OttoCharacter.h"
#include "QuadFootStepComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

AQuadBridgeGroup::AQuadBridgeGroup()
{
    PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PrePhysics;
    auto* Origin=CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));SetRootComponent(Origin);
    LeftBridge=CreateDefaultSubobject<UQuadBridgeMeshComponent>(TEXT("LeftBridge"));
    RightBridge=CreateDefaultSubobject<UQuadBridgeMeshComponent>(TEXT("RightBridge"));
    Button=CreateDefaultSubobject<UQuadBridgeMeshComponent>(TEXT("RedButton"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> White(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Red(TEXT("/Game/Interactables/Bridge/M_BridgeButton.M_BridgeButton"));
    for (UStaticMeshComponent* Surface : {LeftBridge.Get(),RightBridge.Get(),Button.Get()})
    {
        Surface->SetupAttachment(Origin);Surface->SetStaticMesh(Cube.Object);Surface->SetMobility(EComponentMobility::Movable);
        Surface->SetCollisionProfileName(TEXT("BlockAllDynamic"));Surface->SetSimulatePhysics(false);Surface->SetMaterial(0,White.Object);
    }
    for (UStaticMeshComponent* Surface : {LeftBridge.Get(),RightBridge.Get()})
    { Surface->ComponentTags.Add(TEXT("QuadWalkable"));Surface->ComponentTags.Add(TEXT("QuadBridgeSurface")); }
    Button->SetMaterial(0,Red.Object);Button->SetRelativeScale3D(FVector(.4f));
    ButtonRegion=CreateDefaultSubobject<USphereComponent>(TEXT("ButtonRegion"));ButtonRegion->SetupAttachment(Origin);
    ButtonRegion->SetCollisionEnabled(ECollisionEnabled::NoCollision);ButtonRegion->SetHiddenInGame(true);
}

void AQuadBridgeGroup::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);ApplyLayout(bPreviewClosed ? 1.f : 0.f);
}
void AQuadBridgeGroup::ApplyLayout(float Alpha)
{
    LeftBridge->SetRelativeScale3D(BridgeSize/100.f*LeftScale);RightBridge->SetRelativeScale3D(BridgeSize/100.f*RightScale);
    LeftBridge->SetRelativeRotation(LeftRotation);RightBridge->SetRelativeRotation(RightRotation);
    Button->SetRelativeScale3D(ButtonScale);Button->SetRelativeRotation(ButtonRotation);
    LeftBridge->SetRelativeLocation(FMath::Lerp(LeftStart,LeftClosed,Alpha));
    RightBridge->SetRelativeLocation(FMath::Lerp(RightStart,RightClosed,Alpha));
    Button->SetRelativeLocation(ButtonPosition);ButtonRegion->SetRelativeLocation(ButtonPosition);ButtonRegion->SetSphereRadius(ButtonRadius);
}
void AQuadBridgeGroup::BeginPlay()
{
    Super::BeginPlay();ApplyLayout(0.f);
    for (TActorIterator<APawn> It(GetWorld());It;++It)
        if (It->FindComponentByClass<UQuadFootStepComponent>()) It->AddTickPrerequisiteActor(this);
    for (TActorIterator<AOttoCharacter> It(GetWorld());It;++It) It->GetCharacterMovement()->AddTickPrerequisiteActor(this);
}
bool AQuadBridgeGroup::ContainsPilot(const AOttoCharacter* Pilot) const
{
    if (!Pilot) return false;
    const auto* Capsule=Pilot->GetCapsuleComponent();const FVector Center=Pilot->GetActorLocation();
    const FVector Target=ButtonRegion->GetComponentLocation();
    const float Segment=FMath::Max(0.f,Capsule->GetScaledCapsuleHalfHeight()-Capsule->GetScaledCapsuleRadius());
    const FVector Closest(Center.X,Center.Y,FMath::Clamp(Target.Z,Center.Z-Segment,Center.Z+Segment));
    return FVector::DistSquared(Target,Closest)<=FMath::Square(ButtonRegion->GetScaledSphereRadius()+Capsule->GetScaledCapsuleRadius());
}
bool AQuadBridgeGroup::TryActivate(AOttoCharacter* Pilot)
{
    if (!HasAuthority() || !Pilot || !Pilot->GetController() || !ContainsPilot(Pilot)) return false;
    if (!bActivated) { bActivated=true;Elapsed=0.f;Button->AddLocalOffset(FVector(-4,0,0));Pilot->BeginBridgeView(this); }
    return true;
}
void AQuadBridgeGroup::MoveBridge(UStaticMeshComponent* Surface,const FVector& RelativePoint)
{
    const FTransform Before=Surface->GetComponentTransform();FTransform After=Before;
    After.SetLocation(GetActorTransform().TransformPosition(RelativePoint));
    if (After.Equals(Before,.00001)) return;
    Surface->SetRelativeLocation(RelativePoint);
    for (TActorIterator<APawn> It(GetWorld());It;++It)
        if (auto* Feet=It->FindComponentByClass<UQuadFootStepComponent>())
            Feet->CarryPlantedSurface(Surface,Before,After);
    for (TActorIterator<AOttoCharacter> It(GetWorld());It;++It)
        if (It->GetMovementBase()==Surface) It->GetCharacterMovement()->AddTickPrerequisiteActor(this);
}
void AQuadBridgeGroup::Tick(float Dt)
{
    Super::Tick(Dt);if (!bActivated || bClosed) return;
    Elapsed+=FMath::Max(0.f,Dt);const float T=FMath::Clamp(Elapsed/FMath::Max(.1f,CloseSeconds),0.f,1.f);
    const float Alpha=FMath::SmoothStep(0.f,1.f,T);
    MoveBridge(LeftBridge,FMath::Lerp(LeftStart,LeftClosed,Alpha));MoveBridge(RightBridge,FMath::Lerp(RightStart,RightClosed,Alpha));
    bClosed=T>=1.f;if(bClosed) ClosedAtTime=GetWorld()->GetTimeSeconds();
}

#if WITH_EDITOR
void UQuadBridgeMeshComponent::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    if(auto* Bridge=Cast<AQuadBridgeGroup>(GetOwner()))
        Bridge->CaptureComponentLayout(this,Event.MemberProperty ? Event.MemberProperty->GetFName() : Event.GetPropertyName());
    Super::PostEditChangeProperty(Event);
}
void UQuadBridgeMeshComponent::PostEditComponentMove(bool bFinished)
{
    if(auto* Bridge=Cast<AQuadBridgeGroup>(GetOwner())) Bridge->CaptureComponentLayout(this);
    Super::PostEditComponentMove(bFinished);
}
void AQuadBridgeGroup::CaptureComponentLayout(USceneComponent* Component,FName Property)
{
    if(!Component || (GetWorld() && GetWorld()->IsGameWorld())) return;
    const bool Scale=Property.IsNone() || Property==TEXT("RelativeScale3D");
    const bool Rotation=Property.IsNone() || Property==TEXT("RelativeRotation");
    const bool Location=Property.IsNone() || Property==TEXT("RelativeLocation");
    if(!Scale && !Rotation && !Location) return;
    Modify();
    if(Component==LeftBridge || Component==RightBridge)
    {
        const bool Left=Component==LeftBridge;
        if(Scale)
        {
            FVector Value=Component->GetRelativeScale3D();
            for(int32 Axis=0;Axis<3;++Axis)
                Value[Axis]=FMath::IsNearlyZero(BridgeSize[Axis]) ? 1.f : Value[Axis]*100.f/BridgeSize[Axis];
            (Left ? LeftScale : RightScale)=Value;
        }
        if(Rotation) (Left ? LeftRotation : RightRotation)=Component->GetRelativeRotation();
        if(Location)
        {
            FVector& Point=bPreviewClosed ? (Left ? LeftClosed : RightClosed) : (Left ? LeftStart : RightStart);
            Point=Component->GetRelativeLocation();
        }
    }
    else if(Component==Button)
    {
        if(Scale) ButtonScale=Component->GetRelativeScale3D();
        if(Rotation) ButtonRotation=Component->GetRelativeRotation();
        if(Location) ButtonPosition=Component->GetRelativeLocation();
    }
}
#endif
