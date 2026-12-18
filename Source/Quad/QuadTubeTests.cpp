#if WITH_DEV_AUTOMATION_TESTS
#include "QuadTube1.h"
#include "OttoCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadTubeTest,"Quad.Interactables.Tube1",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FQuadTubeTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    UClass* TubeClass=LoadClass<AQuadTube1>(nullptr,TEXT("/Game/Interactables/Tube1/BP_Tube1.BP_Tube1_C"));
    if (!TestNotNull(TEXT("Tube1 Blueprint loads"),TubeClass)) { World->DestroyWorld(false);GEngine->DestroyWorldContext(World);return false; }
    auto* Tube=World->SpawnActor<AQuadTube1>(TubeClass);
    auto* Otto=World->SpawnActor<AOttoCharacter>();
    auto* PC=World->SpawnActor<APlayerController>();PC->Possess(Otto);
    auto* Motion=Otto->GetCharacterMovement();
    Motion->SetPlaneConstraintNormal(FVector::ForwardVector);
    Motion->SetPlaneConstraintOrigin(Tube->MouthPoint(0));Motion->SetPlaneConstraintEnabled(true);
    TestTrue(TEXT("Physical hinge ignores character collision"),Tube->GetMechanismBody()->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Ignore);
    TestTrue(TEXT("Character stands on query-only surface without loading the rotor"),Tube->PilotSurface->GetCollisionEnabled()==ECollisionEnabled::QueryOnly && !Tube->PilotSurface->IsSimulatingPhysics() && Tube->PilotSurface->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);
    for (int32 End=0;End<2;++End)
    {
        const FVector Start=Tube->MouthPoint(End),Exit=Tube->MouthPoint(1-End);
        Otto->SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
        TestTrue(TEXT("Both mouths accept entry"),Otto->TryUseTube());
        TestFalse(TEXT("Repeated B cannot restart an active transit"),Otto->TryUseTube());
        Otto->UpdateTubeTransit(1.1f);
        TestTrue(TEXT("Halfway transit is linear and non-colliding"),Otto->GetActorLocation().Equals((Start+Exit)*.5,.1) && !Otto->GetActorEnableCollision());
        Otto->UpdateTubeTransit(1.1f);
        TestTrue(TEXT("Arrival restores movement at opposite mouth"),!Otto->bTubeTransit && Otto->GetActorEnableCollision() && Motion->IsFalling() && Otto->GetActorLocation().Equals(Exit,.1));
    }
    auto* Obstacle=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Obstacle);Obstacle->SetRootComponent(Box);Box->SetBoxExtent(FVector(40));Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();Obstacle->SetActorLocation(Tube->MouthPoint(1));
    Otto->SetActorLocation(Tube->MouthPoint(0));
    TestTrue(TEXT("Blocked exit consumes interaction"),Otto->TryUseTube());
    TestFalse(TEXT("Blocked exit does not launch transit"),Otto->bTubeTransit);
    Obstacle->Destroy();
    TestTrue(TEXT("Cleared exit accepts transit"),Otto->TryUseTube());
    Otto->UpdateTubeTransit(.2f);
    auto* Robot=World->SpawnActor<APawn>();Otto->Pilot=PC;Otto->Mech=Robot;Otto->bDeployed=true;
    Otto->RecallPilot();TestTrue(TEXT("Recall is ignored during the 2.2 second transit"),Otto->bTubeTransit && !Otto->bRecalling && PC->GetPawn()==Otto);
    Otto->TogglePilot();TestTrue(TEXT("Control switching is ignored during transit"),PC->GetPawn()==Otto);
    Otto->UpdateTubeTransit(2.f);
    TestTrue(TEXT("Arrival is at the exit sphere center"),Otto->GetActorLocation().Equals(Tube->MouthPoint(1),.01));
    Otto->RecallPilot();Otto->UpdateBoarding(.5f);TestTrue(TEXT("Recall outside mech marker stays unavailable after transit"),!Otto->IsHidden() && PC->GetPawn()==Otto);
    FQuadFootContact Contact;Contact.Quad=Robot;Contact.LegID=0;Contact.Hit=FHitResult(Tube,Tube->GetMechanismBody(),FVector(130,0,0),FVector::ForwardVector);
    TestTrue(TEXT("Tube retains hinge foot-grip interface"),Tube->TryBeginGrip_Implementation(Contact,1).Mode==EQuadGripMode::Anchored);
    Tube->EndGrip_Implementation(Contact,1,EQuadGripEndReason::Released);
    World->DestroyWorld(false);GEngine->DestroyWorldContext(World);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadTubeFreeRotationTest,"Quad.Interactables.TubeFreeRotation",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FQuadTubeFreeRotationTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Tube=World->SpawnActor<AQuadTube1>();Tube->DispatchBeginPlay();
    auto* Joint=Tube->FindComponentByClass<UPhysicsConstraintComponent>();
    TestTrue(TEXT("Tube twist is free"),Joint->ConstraintInstance.GetAngularTwistMotion()==EAngularConstraintMotion::ACM_Free);
    TestTrue(TEXT("Tube pivot cannot translate"),Joint->ConstraintInstance.GetLinearXMotion()==ELinearConstraintMotion::LCM_Locked && Joint->ConstraintInstance.GetLinearYMotion()==ELinearConstraintMotion::LCM_Locked && Joint->ConstraintInstance.GetLinearZMotion()==ELinearConstraintMotion::LCM_Locked);
    TestTrue(TEXT("Tube still rotates around only its original axis"),Joint->ConstraintInstance.GetAngularSwing1Motion()==EAngularConstraintMotion::ACM_Locked && Joint->ConstraintInstance.GetAngularSwing2Motion()==EAngularConstraintMotion::ACM_Locked);
    auto* Hinge=World->SpawnActor<AQuadFootMechanism>(FVector(5000,0,0),FRotator::ZeroRotator);Hinge->Kind=EQuadMechanismKind::Hinge;Hinge->DispatchBeginPlay();
    TestTrue(TEXT("Ordinary Hinge retains its angular limit"),Hinge->FindComponentByClass<UPhysicsConstraintComponent>()->ConstraintInstance.GetAngularTwistMotion()==EAngularConstraintMotion::ACM_Limited);
    auto* Body=Tube->GetMechanismBody();
    for (float Sign : {1.f,-1.f})
    {
        double Accumulated=0;
        for (int32 i=0;i<180;++i)
        {
            const FQuat Before=Body->GetComponentQuat();
            Body->SetPhysicsAngularVelocityInDegrees(FVector(180.f*Sign,0,0));
            // Physics advances once per engine frame, even in an isolated test world.
            ++GFrameCounter;
            World->Tick(LEVELTICK_All,1.f/60.f);
            Accumulated+=FMath::UnwindRadians((Body->GetComponentQuat()*Before.Inverse()).GetTwistAngle(FVector::ForwardVector));
        }
        AddInfo(FString::Printf(TEXT("Tube rotation sign=%.0f accumulated=%.3f velocity=%s pose=%s"),Sign,Accumulated,*Body->GetPhysicsAngularVelocityInDegrees().ToString(),*Body->GetComponentQuat().ToString()));
        TestTrue(TEXT("Tube can complete more than one full turn in either direction"),Accumulated*Sign>2*PI);
    }
    Tube->LockAtSlot();const FTransform Locked=Body->GetComponentTransform();
    for (int32 i=0;i<10;++i) World->Tick(LEVELTICK_All,1.f/60.f);
    TestTrue(TEXT("Slot locking still stops a freely rotating Tube"),Tube->bSlotLocked && !Body->IsSimulatingPhysics() && Locked.Equals(Body->GetComponentTransform(),.001));
    World->DestroyWorld(false);GEngine->DestroyWorldContext(World);return true;
}
#endif
