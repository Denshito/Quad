#if WITH_DEV_AUTOMATION_TESTS
#include "QuadTube3.h"
#include "QuadTube1.h"
#include "QuadSlot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadTube3Test,"Quad.Interactables.Tube3",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FQuadTube3Test::RunTest(const FString&)
{
    TGuardValue<bool> ScriptExecution(GAllowActorScriptExecutionInEditor,true);
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    UClass* Class=LoadClass<AQuadTube3>(nullptr,TEXT("/Game/Interactables/Tube3/BP_Tube3.BP_Tube3_C"));
    TestNotNull(TEXT("Tube3 Blueprint loads"),Class);
    auto* Tube=W->SpawnActor<AQuadTube3>(Class ? Class : AQuadTube3::StaticClass());Tube->DispatchBeginPlay();
    TestFalse(TEXT("Tube3 does not inherit Tube1"),Tube->IsA<AQuadTube1>());
    auto* Body=Tube->GetMechanismBody();auto* Joint=Tube->FindComponentByClass<UPhysicsConstraintComponent>();
    TestTrue(TEXT("Tube3 rotation is locked on all axes"),Joint->ConstraintInstance.GetAngularTwistMotion()==ACM_Locked && Joint->ConstraintInstance.GetAngularSwing1Motion()==ACM_Locked && Joint->ConstraintInstance.GetAngularSwing2Motion()==ACM_Locked);
    TestTrue(TEXT("Tube3 translates freely in wall plane with depth locked"),Joint->ConstraintInstance.GetLinearXMotion()==LCM_Locked && Joint->ConstraintInstance.GetLinearYMotion()==LCM_Free && Joint->ConstraintInstance.GetLinearZMotion()==LCM_Free);
    FQuadFootContact Contact;Contact.Quad=W->SpawnActor<APawn>();Contact.LegID=0;Contact.Hit=FHitResult(Tube,Body,FVector(7,0,0),FVector::ForwardVector);
    TestTrue(TEXT("Tube3 accepts foot grip"),Tube->TryBeginGrip_Implementation(Contact,1).Mode==EQuadGripMode::Anchored);
    auto* Material=Body->GetBodyInstance()->GetSimplePhysicalMaterial();
    TestTrue(TEXT("Tube3 has no static or sliding friction"),Material && Material->Friction==0.f && Material->StaticFriction==0.f);
    TestTrue(TEXT("Tube3 has no linear damping"),FMath::IsNearlyZero(Body->GetLinearDamping()));
    const FVector FreeFootVelocity(0,560,420);
    const FVector SpeedStart=Body->GetComponentLocation();
    Tube->DriveGrip_Implementation(Contact,1,FreeFootVelocity,1.f/60.f);
    TestTrue(TEXT("Fast free-foot command is applied immediately without former 160cm cap"),Body->GetPhysicsLinearVelocity().Equals(FreeFootVelocity,.01));
    ++GFrameCounter;W->Tick(LEVELTICK_All,1.f/60.f);
    TestTrue(TEXT("Physical translation matches free foot distance on the first frame"),(Body->GetComponentLocation()-SpeedStart).Equals(FreeFootVelocity/60.f,.15));
    Tube->DriveGrip_Implementation(Contact,1,-FreeFootVelocity,1.f/60.f);
    TestTrue(TEXT("Direction reversal has no inertial resistance"),Body->GetPhysicsLinearVelocity().Equals(-FreeFootVelocity,.01));
    Tube->DriveGrip_Implementation(Contact,1,FVector::ZeroVector,1.f/60.f);
    TestTrue(TEXT("Centering stick stops immediately"),Body->GetPhysicsLinearVelocity().IsNearlyZero(.01));
    const FTransform Before=Body->GetComponentTransform();
    for(int i=0;i<60;++i){Tube->DriveGrip_Implementation(Contact,1,FVector(0,140,80),1.f/60.f);++GFrameCounter;W->Tick(LEVELTICK_All,1.f/60.f);}
    TestTrue(TEXT("Physical grip translates in both wall-plane directions"),Body->GetComponentLocation().Y>Before.GetLocation().Y+10 && Body->GetComponentLocation().Z>Before.GetLocation().Z+5);
    TestTrue(TEXT("Translation never rotates tube or drifts into wall"),Body->GetComponentQuat().AngularDistance(Before.GetRotation())<.002 && FMath::Abs(Body->GetComponentLocation().X-Before.GetLocation().X)<.1);
    Tube->EndGrip_Implementation(Contact,1,EQuadGripEndReason::Released);
    TestTrue(TEXT("Releasing interaction leaves no residual drift"),Body->GetPhysicsLinearVelocity().IsNearlyZero(.01));
    auto* Slot=W->SpawnActor<AQuadSlot>();Slot->SetActorLocation(Body->GetComponentLocation());Slot->Tick(0);
    TestTrue(TEXT("Actual slot collision locks Tube3"),Tube->bSlotLocked && !Body->IsSimulatingPhysics());
    const FTransform Locked=Body->GetComponentTransform();
    TestTrue(TEXT("Locked Tube3 remains grabbable for manual unlock"),Tube->TryBeginGrip_Implementation(Contact,2).Mode==EQuadGripMode::Anchored);
    Tube->DriveGrip_Implementation(Contact,2,FVector(0,160,0),.3);
    TestTrue(TEXT("Horizontal shake cannot unlock or move a locked tube"),Tube->bSlotLocked && Body->GetComponentLocation().Equals(Locked.GetLocation(),.01));
    Tube->DriveGrip_Implementation(Contact,2,FVector(0,0,160),.2);
    TestTrue(TEXT("First upward excursion gives small visible motion but stays locked"),Tube->bSlotLocked && Body->GetComponentLocation().Z>Locked.GetLocation().Z+3 && FVector::Dist(Body->GetComponentLocation(),Locked.GetLocation())<=6.01);
    Tube->DriveGrip_Implementation(Contact,2,FVector(0,0,-160),.4);
    TestTrue(TEXT("One up-down reversal unlocks Tube3"),!Tube->bSlotLocked && Body->IsSimulatingPhysics());
    Tube->Tick(0);Slot->Tick(0);
    TestTrue(TEXT("Still overlapping slot cannot immediately relock"),!Tube->bSlotLocked && !Tube->IsSlotArmed());
    Tube->EndGrip_Implementation(Contact,2,EQuadGripEndReason::Released);
    Body->SetWorldLocation(Slot->GetActorLocation()+FVector(0,386,0),false,nullptr,ETeleportType::TeleportPhysics);Tube->Tick(0);Slot->Tick(0);
    TestTrue(TEXT("Partial overlap does not rearm lock"),!Tube->IsSlotArmed() && !Tube->bSlotLocked);
    Body->SetWorldLocation(Slot->GetActorLocation()+FVector(0,500,0),false,nullptr,ETeleportType::TeleportPhysics);Tube->Tick(0);Slot->Tick(0);
    TestTrue(TEXT("Fully clearing slot rearms but does not lock in empty space"),Tube->IsSlotArmed() && !Tube->bSlotLocked);
    Body->SetWorldLocation(Slot->GetActorLocation(),false,nullptr,ETeleportType::TeleportPhysics);Slot->Tick(0);
    TestTrue(TEXT("New contact after complete separation locks again"),Tube->bSlotLocked);
    Tube->TryBeginGrip_Implementation(Contact,3);Tube->DriveGrip_Implementation(Contact,3,FVector(0,0,-160),.2);Tube->EndGrip_Implementation(Contact,3,EQuadGripEndReason::Released);
    TestTrue(TEXT("Canceling an incomplete shake keeps tube locked"),Tube->bSlotLocked && Body->GetComponentLocation().Equals(Slot->GetActorLocation(),.01));
    for(int32 Cycle=0;Cycle<6;++Cycle)
    {
        const int32 Grip=100+Cycle;
        TestTrue(TEXT("Every relock permits a fresh unlock grip"),Tube->TryBeginGrip_Implementation(Contact,Grip).Mode==EQuadGripMode::Anchored);
        Tube->DriveGrip_Implementation(Contact,Grip,FVector(0,0,160),.2);
        Tube->DriveGrip_Implementation(Contact,Grip,FVector(0,0,-160),.4);
        Slot->Tick(0);
        TestTrue(TEXT("Every cycle unlocks and shows unlocked feedback"),!Tube->bSlotLocked && Slot->IsFeedbackActive() && !Slot->IsLockedFeedback());
        Body->SetWorldLocation(Slot->GetActorLocation()+FVector(0,500,0),false,nullptr,ETeleportType::TeleportPhysics);Tube->Tick(0);
        Body->SetWorldLocation(Slot->GetActorLocation(),false,nullptr,ETeleportType::TeleportPhysics);Slot->Tick(0);
        TestTrue(TEXT("Relock clears the active grip and shows locked feedback"),Tube->bSlotLocked && Slot->IsFeedbackActive() && Slot->IsLockedFeedback());
        Slot->Tick(1.1f);
        TestFalse(TEXT("Feedback expires and does not retrigger while locked"),Slot->IsFeedbackActive());
    }
    W->DestroyWorld(false);GEngine->DestroyWorldContext(W);return true;
}
#endif
