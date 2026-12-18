#include "QuadTube1.h"
#include "OttoCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/CapsuleComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

AQuadTube1::AQuadTube1()
{
    auto* TubeBody=GetMechanismBody();
    // Keep Hinge's engine Cube mesh, collision, rigid body and grip receiver.
    // Shape it into a thin rectangular pipe/bar; no imported collision dependency.
    TubeBody->SetRelativeScale3D(FVector(.14f,6.5f,2.6f));
    TubeBody->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    PilotSurface=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PilotSurface"));
    PilotSurface->SetupAttachment(TubeBody);
    PilotSurface->SetStaticMesh(TubeBody->GetStaticMesh());
    PilotSurface->SetVisibility(false);
    PilotSurface->SetHiddenInGame(true);
    PilotSurface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PilotSurface->SetCollisionResponseToAllChannels(ECR_Ignore);
    PilotSurface->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    PilotSurface->SetGenerateOverlapEvents(false);
    PilotSurface->ComponentTags.Add(TEXT("QuadWalkable"));
    LeftMouthRegion=CreateDefaultSubobject<USphereComponent>(TEXT("LeftMouthRegion"));
    RightMouthRegion=CreateDefaultSubobject<USphereComponent>(TEXT("RightMouthRegion"));
    for (USphereComponent* Region : {LeftMouthRegion.Get(),RightMouthRegion.Get()})
    {
        Region->SetupAttachment(TubeBody);
        Region->SetAbsolute(false,false,true);
        Region->SetSphereRadius(EntryDistance);
        Region->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Region->SetCollisionResponseToAllChannels(ECR_Ignore);
        Region->SetCollisionResponseToChannel(ECC_Pawn,ECR_Overlap);
        Region->SetGenerateOverlapEvents(true);
        Region->SetHiddenInGame(true);
        Region->SetVisibility(false);
    }
}

void AQuadTube1::BeginPlay()
{
    Super::BeginPlay();
    // Tube rotates freely around Hinge's existing axis; all other constraints remain.
    if (auto* Joint=FindComponentByClass<UPhysicsConstraintComponent>())
        Joint->SetAngularTwistLimit(EAngularConstraintMotion::ACM_Free,0.f);
    GetMechanismBody()->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    PilotSurface->SetStaticMesh(GetMechanismBody()->GetStaticMesh());
    UpdateMouthRegions();
}

void AQuadTube1::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    UpdateMouthRegions();
}

void AQuadTube1::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateMouthRegions();
}

FVector AQuadTube1::MouthPoint(int32 End) const
{
    const auto* TubeBody=GetMechanismBody();
    FVector Min,Max;TubeBody->GetLocalBounds(Min,Max);
    const float Sign=End==0 ? -1.f : 1.f;
    return TubeBody->GetComponentTransform().TransformPosition(FVector(0,End==0 ? Min.Y : Max.Y,0))
        +TubeBody->GetRightVector()*Sign*MouthStandOff+TubeBody->GetUpVector()*MouthHeight;
}

void AQuadTube1::UpdateMouthRegions()
{
    if (!LeftMouthRegion || !RightMouthRegion) return;
    LeftMouthRegion->SetWorldLocation(MouthPoint(0));
    RightMouthRegion->SetWorldLocation(MouthPoint(1));
    LeftMouthRegion->SetSphereRadius(EntryDistance);
    RightMouthRegion->SetSphereRadius(EntryDistance);
}

bool AQuadTube1::ContainsPilot(const AOttoCharacter* Pilot,int32 End) const
{
    const USphereComponent* Region=End==0 ? LeftMouthRegion.Get() : RightMouthRegion.Get();
    if (!Pilot || !Region) return false;
    const auto* Capsule=Pilot->GetCapsuleComponent();
    const FVector Center=Pilot->GetActorLocation();
    const FVector Sphere=MouthPoint(End);
    const float Segment=FMath::Max(0.f,Capsule->GetScaledCapsuleHalfHeight()-Capsule->GetScaledCapsuleRadius());
    const FVector Closest(Center.X,Center.Y,FMath::Clamp(Sphere.Z,Center.Z-Segment,Center.Z+Segment));
    return FVector::DistSquared(Sphere,Closest)<=FMath::Square(Region->GetScaledSphereRadius()+Capsule->GetScaledCapsuleRadius());
}
