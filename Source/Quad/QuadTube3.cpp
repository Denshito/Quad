#include "QuadTube3.h"
#include "QuadSlot.h"
#include "QuadFootInteractionComponent.h"
#include "QuadFootStepComponent.h"
#include "OttoCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/World.h"
#include "EngineUtils.h"
AQuadTube3::AQuadTube3()
{
    Kind=EQuadMechanismKind::Slider;
    auto* TubeBody=GetMechanismBody();TubeBody->SetRelativeScale3D(FVector(.14,6.5,2.6));
    TubeBody->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);TubeBody->SetLinearDamping(0.f);
    CenterBand=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CenterBand"));CenterBand->SetupAttachment(TubeBody);
    CenterBand->SetStaticMesh(TubeBody->GetStaticMesh());CenterBand->SetRelativeScale3D(FVector(1.12,.12,1.08));
    CenterBand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PilotSurface=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PilotSurface"));PilotSurface->SetupAttachment(TubeBody);
    PilotSurface->SetStaticMesh(TubeBody->GetStaticMesh());PilotSurface->SetVisibility(false);PilotSurface->SetHiddenInGame(true);
    PilotSurface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);PilotSurface->SetCollisionResponseToAllChannels(ECR_Ignore);
    PilotSurface->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);PilotSurface->ComponentTags.Add(TEXT("QuadWalkable"));
    LeftMouthRegion=CreateDefaultSubobject<USphereComponent>(TEXT("LeftMouthRegion"));RightMouthRegion=CreateDefaultSubobject<USphereComponent>(TEXT("RightMouthRegion"));
    for(auto* Region:{LeftMouthRegion.Get(),RightMouthRegion.Get()})
    {
        Region->SetupAttachment(TubeBody);Region->SetAbsolute(false,false,true);Region->SetSphereRadius(EntryDistance);
        Region->SetCollisionEnabled(ECollisionEnabled::NoCollision);Region->SetCollisionResponseToAllChannels(ECR_Ignore);Region->SetHiddenInGame(true);Region->SetVisibility(false);
    }
}
void AQuadTube3::BeginPlay()
{
    Super::BeginPlay();PlaneNormal=GetMechanismBody()->GetForwardVector();ConfigureSlide();UpdateMouths();
}
void AQuadTube3::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);Kind=EQuadMechanismKind::Slider;UpdateMouths();
}
void AQuadTube3::ConfigureSlide()
{
    auto* TubeBody=GetMechanismBody();auto* Joint=FindComponentByClass<UPhysicsConstraintComponent>();
    Joint->SetWorldLocationAndRotation(TubeBody->GetComponentLocation(),TubeBody->GetComponentQuat());
    Joint->SetLinearXLimit(ELinearConstraintMotion::LCM_Locked,0);
    Joint->SetLinearYLimit(ELinearConstraintMotion::LCM_Free,0);Joint->SetLinearZLimit(ELinearConstraintMotion::LCM_Free,0);
    Joint->SetAngularTwistLimit(EAngularConstraintMotion::ACM_Locked,0);
    Joint->SetAngularSwing1Limit(EAngularConstraintMotion::ACM_Locked,0);Joint->SetAngularSwing2Limit(EAngularConstraintMotion::ACM_Locked,0);
    if(!SlideMaterial)
    {
        SlideMaterial=NewObject<UPhysicalMaterial>(this,NAME_None,RF_Transient);
        SlideMaterial->Friction=0.f;SlideMaterial->StaticFriction=0.f;
        SlideMaterial->bOverrideFrictionCombineMode=true;SlideMaterial->FrictionCombineMode=EFrictionCombineMode::Min;
        SlideMaterial->Restitution=0.f;
    }
    TubeBody->SetPhysMaterialOverride(SlideMaterial);
    TubeBody->SetSimulatePhysics(true);TubeBody->SetEnableGravity(false);TubeBody->SetLinearDamping(0.f);
    Joint->SetConstrainedComponents(nullptr,NAME_None,TubeBody,NAME_None);Joint->InitComponentConstraint();
}
bool AQuadTube3::LockAtSlot()
{
    if(bSlotLocked || !bSlotArmed) return false;
    auto* TubeBody=GetMechanismBody();LockedPose=TubeBody->GetComponentTransform();bSlotLocked=true;
    TubeBody->SetPhysicsLinearVelocity(FVector::ZeroVector);TubeBody->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    FindComponentByClass<UPhysicsConstraintComponent>()->BreakConstraint();TubeBody->SetSimulatePhysics(false);
    TubeBody->SetWorldTransform(LockedPose,false,nullptr,ETeleportType::TeleportPhysics);
    if(auto* Quad=Driver.Get()) if(auto* Interaction=Quad->FindComponentByClass<UQuadFootInteractionComponent>()) Interaction->EndGripsForLockedReceiver(this);
    Driver.Reset();DriverLeg=INDEX_NONE;DriverGrip=0;Wiggle=0;FirstExcursion=0;return true;
}
FQuadGrip AQuadTube3::TryBeginGrip_Implementation(const FQuadFootContact& Contact,int32 GripID)
{
    FQuadGrip Result;
    if(Driver.IsValid() || !IsValid(Contact.Quad) || Contact.Hit.GetComponent()!=GetMechanismBody() || GripID<=0) return Result;
    // Tube3 owns one grip state. The base mechanism's private grip cache is not used.
    Driver=Contact.Quad;DriverLeg=Contact.LegID;DriverGrip=GripID;
    Wiggle=0;FirstExcursion=0;ExcursionTime=GetWorld()->GetTimeSeconds();
    Result.Mode=EQuadGripMode::Anchored;Result.Anchor=GetMechanismBody();return Result;
}

FVector AQuadTube3::GetGripMotionAxis_Implementation(const FQuadFootContact&,int32,FVector)
{
    return FVector::ZeroVector;
}
void AQuadTube3::MoveLockedBody(const FVector& Location)
{
    auto* TubeBody=GetMechanismBody();const FTransform Before=TubeBody->GetComponentTransform();
    TubeBody->SetWorldLocation(Location,true);
    const FTransform After=TubeBody->GetComponentTransform();
    for(TActorIterator<APawn> It(GetWorld());It;++It)
        if(auto* Step=It->FindComponentByClass<UQuadFootStepComponent>()) Step->CarryPlantedSurface(TubeBody,Before,After);
}
EQuadGripMode AQuadTube3::DriveGrip_Implementation(const FQuadFootContact& Contact,int32 GripID,FVector Velocity,float Dt)
{
    if(Driver.Get()!=Contact.Quad || DriverLeg!=Contact.LegID || DriverGrip!=GripID || !Driver.IsValid()) return EQuadGripMode::None;
    auto* TubeBody=GetMechanismBody();const FVector Command=FVector::VectorPlaneProject(Velocity,PlaneNormal);
    if(bSlotLocked)
    {
        const FVector Up=FVector::VectorPlaneProject(FVector::UpVector,PlaneNormal).GetSafeNormal();
        const float Speed=FVector::DotProduct(Command.GetClampedToMaxSize(SlideSpeed),Up)*.15f;
        MoveLockedBody(LockedPose.GetLocation()+Up*FMath::Clamp(Wiggle+Speed*FMath::Max(0.f,Dt),-LockedWiggleLimit,LockedWiggleLimit));
        Wiggle=FVector::DotProduct(TubeBody->GetComponentLocation()-LockedPose.GetLocation(),Up);
        const double Now=GetWorld()->GetTimeSeconds();if(Now-ExcursionTime>2.) FirstExcursion=0;
        const int32 Side=FMath::Abs(Wiggle)>=UnlockExcursion ? FMath::Sign(Wiggle) : 0;
        if(Side && !FirstExcursion){FirstExcursion=Side;ExcursionTime=Now;}
        else if(Side && Side!=FirstExcursion)
        {
            bSlotLocked=false;bSlotArmed=false;FirstExcursion=0;ConfigureSlide();
        }
    }
    else
    {
        // Match the exact free-foot command: no speed cap, acceleration ramp or damping.
        TubeBody->SetPhysicsLinearVelocity(Command);
    }
    return EQuadGripMode::Anchored;
}
void AQuadTube3::EndGrip_Implementation(const FQuadFootContact& Contact,int32 GripID,EQuadGripEndReason Reason)
{
    if(Driver.Get()==Contact.Quad && DriverLeg==Contact.LegID && DriverGrip==GripID)
    {
        if(bSlotLocked) MoveLockedBody(LockedPose.GetLocation());
        else GetMechanismBody()->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Driver.Reset();DriverLeg=INDEX_NONE;DriverGrip=0;FirstExcursion=0;Wiggle=0;
    }

}
bool AQuadTube3::TouchesAnySlot() const
{
    for(TActorIterator<AQuadSlot> It(GetWorld());It;++It)
        if(GetMechanismBody()->OverlapComponent(It->ContactRegion->GetComponentLocation(),It->ContactRegion->GetComponentQuat(),FCollisionShape::MakeBox(It->ContactRegion->GetScaledBoxExtent()))) return true;
    return false;
}
void AQuadTube3::Tick(float Dt)
{
    Super::Tick(Dt);UpdateMouths();
    if(!bSlotLocked && !bSlotArmed && !TouchesAnySlot()) bSlotArmed=true;
}
FVector AQuadTube3::MouthPoint(int32 End) const
{
    auto* TubeBody=GetMechanismBody();FVector Min,Max;TubeBody->GetLocalBounds(Min,Max);
    return TubeBody->GetComponentTransform().TransformPosition(FVector(0,End ? Max.Y : Min.Y,0))
        +TubeBody->GetRightVector()*(End ? MouthStandOff : -MouthStandOff)+TubeBody->GetUpVector()*MouthHeight;
}
void AQuadTube3::UpdateMouths()
{
    if(!LeftMouthRegion || !RightMouthRegion) return;
    LeftMouthRegion->SetWorldLocation(MouthPoint(0));RightMouthRegion->SetWorldLocation(MouthPoint(1));
    LeftMouthRegion->SetSphereRadius(EntryDistance);RightMouthRegion->SetSphereRadius(EntryDistance);
}
bool AQuadTube3::ContainsPilot(const AOttoCharacter* Pilot,int32 End) const
{
    if(!Pilot) return false;const auto* Capsule=Pilot->GetCapsuleComponent();const FVector P=Pilot->GetActorLocation();
    const FVector Mouth=MouthPoint(End);const float Half=FMath::Max(0.f,Capsule->GetScaledCapsuleHalfHeight()-Capsule->GetScaledCapsuleRadius());
    const FVector Closest(P.X,P.Y,FMath::Clamp(Mouth.Z,P.Z-Half,P.Z+Half));
    return FVector::DistSquared(Closest,Mouth)<=FMath::Square(EntryDistance+Capsule->GetScaledCapsuleRadius());
}
