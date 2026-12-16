#include "QuadDeckComponent.h"
#include "OttoCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // Centimetres from the unmodified cover's flat centre. The lip is not walkable.
    const FVector FlatHalf(68.749,93.749,9.375);
    const FVector LipHalf(14.062,93.749,20.312);
    const FVector LipOffset(82.812,0,-10.937);
    const FVector CoverCenter(56.25,0,255.86415);
    constexpr float TravelSeconds = 1.15f;
}

UQuadDeckComponent::UQuadDeckComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Robot(TEXT("/Game/ArtRes/Meshes/QuadRobot/Deck/SKM_QuadDeck"));
    Shell = Robot.Object;
    for (const TCHAR* Name : {TEXT("Plate"),TEXT("Sleeve"),TEXT("Piston"),TEXT("Pin")})
    {
        ConstructorHelpers::FObjectFinder<UStaticMesh> Part(*FString::Printf(TEXT("/Game/ArtRes/Meshes/QuadRobot/Deck/SM_Deck%s"),Name));
        Parts.Add(Part.Object);
    }
    static ConstructorHelpers::FClassFinder<AOttoCharacter> Otto(TEXT("/Game/Otto/Blueprints/BP_OttoCharacter"));
    OttoClass = Otto.Class;
}

void UQuadDeckComponent::Install(USkeletalMeshComponent* InBody)
{
    Body = InBody;
    // The four-leg rig uses mesh-only Hip/Knee/Foot sockets. FBX and a shared
    // skeleton alone do not supply them. Mirror the original mesh on first use.
    if (const USkeletalMesh* Original = Body->GetSkeletalMeshAsset())
    {
        bool bAdded = false;
        for (const USkeletalMeshSocket* Socket : Original->GetMeshOnlySocketList())
        {
            if (Socket && !Shell->FindSocket(Socket->SocketName))
            {
                auto* Copy = DuplicateObject<USkeletalMeshSocket>(Socket,Shell.Get());
                Shell->GetMeshOnlySocketList().Add(Copy);
                bAdded = true;
            }
        }
        if (bAdded) Shell->RebuildSocketMap();
    }
    Body->SetSkeletalMesh(Shell, false);
    Last = Body->GetComponentTransform();
    auto AddPart = [this](int32 Index)
    {
        auto* Part = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
        Part->SetStaticMesh(Parts[Index]);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetMaterial(0,Body->GetMaterial(0));
        Part->RegisterComponent();
        return Part;
    };
    Plate = AddPart(0);
    for (int32 Index : {1,2,1,2,3}) Hardware.Add(AddPart(Index));
    Floor = NewObject<UBoxComponent>(GetOwner(),TEXT("QuadDeckFloor"),RF_Transient);
    Floor->SetupAttachment(Plate);
    Floor->InitBoxExtent(FlatHalf);
    Floor->ComponentTags.Add(TEXT("QuadWalkable"));
    Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Floor->SetCollisionResponseToAllChannels(ECR_Ignore);
    Floor->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    Floor->SetGenerateOverlapEvents(false);
    Floor->SetCanEverAffectNavigation(false);
    Floor->CanCharacterStepUpOn = ECB_Yes;
    Floor->RegisterComponent();
    AddTickPrerequisiteActor(GetOwner());
    Place();
}

FTransform UQuadDeckComponent::Pose(const FTransform& Base, float Progress) const
{
    const FVector Out = Base.GetUnitAxis(EAxis::Z);
    FVector Forward = Out.GetSafeNormal2D();
    if (Forward.IsNearlyZero()) Forward = Base.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    const FQuat Level = FRotationMatrix::MakeFromXZ(Forward,FVector::UpVector).ToQuat();
    // Clear the shell before rolling the original folded edge past the housing.
    const float Extend = FMath::SmoothStep(0.f,.55f,Progress);
    const float Turn = FMath::SmoothStep(.46f,1.f,Progress);
    const double Scale = Base.GetScale3D().GetAbsMax();
    const FVector Center = Base.TransformPosition(CoverCenter)
        + (Out * (143.0*Extend) - FVector::UpVector * (56.0*Turn*Out.Size2D())) * Scale;
    return FTransform(FQuat::Slerp(Base.GetRotation(),Level,Turn),Center,Base.GetScale3D());
}

void UQuadDeckComponent::Place()
{
    const FTransform Base = bParked ? Rest : Body->GetComponentTransform();
    const FTransform Panel = Pose(Base,Alpha);
    Plate->SetWorldTransform(Panel);
    Floor->SetCollisionEnabled(IsOpen() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    const float Scale = Base.GetScale3D().GetAbsMax();
    auto Link = [&](int32 Index,FVector A,FVector B)
    {
        auto* Part = Hardware[Index].Get();
        Part->SetVisibility(Alpha > .01f);
        if (Alpha > .01f)
            Part->SetWorldTransform(FTransform((B-A).Rotation(),A,FVector((B-A).Size()/100,Scale,Scale)));
    };
    auto Pivot = [&](double Y){ return Panel.TransformPosition(FVector(-51,Y,-17)); };
    for (int32 i=0;i<2;++i)
    {
        const double Y = i ? 53 : -53;
        // Keep the two rams below the walk surface even when the chassis rolls upside down.
        const FVector Mount = Base.TransformPosition(FVector(56.25,0,234));
        const FVector Arm = Panel.GetUnitAxis(EAxis::Y)*Y - FVector::UpVector*95.;
        FVector Start = Mount + FVector::VectorPlaneProject(Arm, Base.GetUnitAxis(EAxis::Z))*Scale;
        FVector End = Pivot(Y);
        Link(i*2,Start,FMath::Lerp(Start,End,.56));
        Link(i*2+1,FMath::Lerp(Start,End,.48),End);
    }
    Link(4,Pivot(-67),Pivot(67));
}

bool UQuadDeckComponent::Trace(const FTransform& A,const FTransform& B,FHitResult& Hit) const
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DeckSweep),false,GetOwner());
    const double Degrees = FMath::RadiansToDegrees(A.GetRotation().AngularDistance(B.GetRotation()));
    const int32 Steps = FMath::Max(1,FMath::CeilToInt(Degrees/2.0));
    FTransform Prev = A;
    for (int32 i=1;i<=Steps;++i)
    {
        FTransform Next;
        Next.Blend(A,B,double(i)/Steps);
        for (int32 Part=0; Part<2; ++Part)
        {
            const FVector Local = Part ? LipOffset : FVector::ZeroVector;
            const FVector Half = (Part ? LipHalf : FlatHalf)*B.GetScale3D().GetAbs();
            if (GetWorld()->SweepSingleByChannel(Hit,Prev.TransformPosition(Local),Next.TransformPosition(Local),
                Next.GetRotation(),ECC_Pawn,FCollisionShape::MakeBox(Half),Query))
                return true;
        }
        Prev = Next;
    }
    return false;
}

bool UQuadDeckComponent::Blocked(const FTransform& From,const FTransform& To,FHitResult& Hit) const
{
    return Alpha>0 && Trace(Pose(From,Alpha),Pose(To,Alpha),Hit);
}

void UQuadDeckComponent::Notify(const FString& Message)
{
    UE_LOG(LogTemp,Display,TEXT("Quad deck: %s"), *Message);
    if (GEngine) GEngine->AddOnScreenDebugMessage(714502,2.f,FColor::Orange,Message);
}

bool UQuadDeckComponent::Request(bool Open)
{
    if (IsMoving()) return false;
    const float Target = Open ? 1.f : 0.f;
    if (Target == Alpha) return true;
    const FTransform Base = Body->GetComponentTransform();
    FTransform Prev = Pose(Base,Alpha);
    FHitResult Hit;
    for (int32 i=1;i<=48;++i)
    {
        const FTransform Next = Pose(Base,FMath::Lerp(Alpha,Target,i/48.f));
        if (Trace(Prev,Next,Hit))
        {
            Notify(TEXT("空间不足"));
            return false;
        }
        Prev = Next;
    }
    Goal = Target;
    return true;
}

bool UQuadDeckComponent::IsStationary() const
{
    return StillTime >= .15f && Last.GetLocation().Equals(Body->GetComponentLocation(),.025)
        && Last.GetRotation().AngularDistance(Body->GetComponentQuat())<.00015;
}

void UQuadDeckComponent::Park()
{
    Rest = Body->GetComponentTransform();
    bParked = true;
    IdleStart = GetWorld()->GetTimeSeconds();
}

void UQuadDeckComponent::Resume()
{
    bParked = false;
    StillTime = 0;
}

FTransform UQuadDeckComponent::IdlePose() const
{
    FTransform Result = Rest;
    Result.AddToTranslation(FVector::UpVector * (1.3 * FMath::Sin((GetWorld()->GetTimeSeconds()-IdleStart)*2.1)));
    return Result;
}

bool UQuadDeckComponent::IsOccupiedBy(const AOttoCharacter* Otto) const
{
    return IsOpen() && Otto->GetMovementBase()==Floor && Otto->GetCharacterMovement()->IsMovingOnGround();
}

bool UQuadDeckComponent::FindExit(AOttoCharacter* Otto,FVector& Point) const
{
    const FTransform Panel = Pose(bParked ? Rest : Body->GetComponentTransform(),1.f);
    const auto* Capsule = Otto->GetCapsuleComponent();
    const float Half = Otto->GetClass()->GetDefaultObject<AOttoCharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()*Capsule->GetShapeScale();
    Point = Panel.TransformPosition(FVector(0,0,FlatHalf.Z)) + FVector::UpVector*(Half+2.15);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DeckExit),false,Otto);
    Query.AddIgnoredComponent(Floor);
    return !GetWorld()->OverlapBlockingTestByChannel(Point,FQuat::Identity,ECC_Pawn,
        FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Half),Query);
}

void UQuadDeckComponent::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Type,Tick);
    if (!Body) return;
    if (!bCheckedPilot && GetWorld()->GetFirstPlayerController() &&
        GetWorld()->GetFirstPlayerController()->GetPawn()==GetOwner())
    {
        bCheckedPilot = true;
        TActorIterator<AOttoCharacter> Existing(GetWorld());
        AOttoCharacter* Driver = Existing ? *Existing : nullptr;
        if (!Driver && OttoClass)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            Driver = GetWorld()->SpawnActor<AOttoCharacter>(OttoClass,GetOwner()->GetActorLocation(),FRotator::ZeroRotator,Params);
        }
        if (Driver) Driver->AssignPilot(GetWorld()->GetFirstPlayerController());
    }
    const FTransform Base = bParked ? Rest : Body->GetComponentTransform();
    // Body fitting converges asymptotically. Ignore sub-centimetre settling
    // at rest using velocities so acceptance does not depend on the frame rate.
    const double Time = FMath::Max(Dt,UE_SMALL_NUMBER);
    const double Speed = FVector::Distance(Last.GetLocation(),Base.GetLocation())/Time;
    const double TurnRate = FMath::RadiansToDegrees(Last.GetRotation().AngularDistance(Base.GetRotation()))/Time;
    StillTime = Speed<.5 && TurnRate<.2 ? StillTime+Dt : 0;
    Last = Base;
    if (IsMoving())
    {
        const float Next = FMath::FInterpConstantTo(Alpha,Goal,Dt,1.f/TravelSeconds);
        FHitResult Hit;
        if (Trace(Pose(Base,Alpha),Pose(Base,Next),Hit))
        {
            Notify(TEXT("空间不足"));
            // A moving obstacle entered an already checked path. Reverse if clear.
            const float Reverse = Goal==1.f ? 0.f : 1.f;
            Goal = Alpha;
            if (!bReturning)
            {
                bReturning = true;
                Request(Reverse>0);
            }
        }
        else
        {
            Alpha = Next;
            if (!IsMoving()) bReturning = false;
        }
    }
    Place();
}
