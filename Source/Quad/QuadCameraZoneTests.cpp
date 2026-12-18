#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "QuadCameraZone.h"
#include "QuadCameraZoneModifier.h"
#include "OttoCharacter.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadCameraZoneTest,"Quad.Camera.Region",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FQuadCameraZoneTest::RunTest(const FString&)
{
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    auto* Zone=W->SpawnActor<AQuadCameraZone>();
    Zone->DetectionRegion->SetRelativeLocation(FVector(0,50,10));Zone->CameraStartPoint->SetRelativeLocation(FVector(0,250,90));
    const FVector Shift(0,200,80);TestTrue(TEXT("Offset equals marker minus region center"),Zone->GetWorldOffset().Equals(Shift));
    Zone->PullBackDistance=1000;
    auto* Modifier=NewObject<UQuadCameraZoneModifier>();const FRotator View(0,0,0);
    const FVector Goal=Shift-FVector(1000,0,0);
    TestTrue(TEXT("Entry starts without jumping"),Modifier->EvaluateOffset(0,Zone,View).IsNearlyZero());
    TestTrue(TEXT("Zone is consumed immediately to prevent duplicate triggers"),Zone->HasTriggered());
    TestTrue(TEXT("Entry starts slowly"),Modifier->EvaluateOffset(.3,Zone,View).Equals(Goal*.028,.001));
    TestTrue(TEXT("Entry reaches halfway at 1.5 seconds"),Modifier->EvaluateOffset(1.5,Zone,View).Equals(Goal*.5,.001));
    TestTrue(TEXT("Entry slows toward its end"),Modifier->EvaluateOffset(2.7,Zone,View).Equals(Goal*.972,.001));
    TestTrue(TEXT("Entry finishes at 3 seconds"),Modifier->EvaluateOffset(3,Zone,View).Equals(Goal,.001));
    TestTrue(TEXT("Full offset holds even after leaving the region"),Modifier->EvaluateOffset(5.9,nullptr,View).Equals(Goal,.001));
    TestTrue(TEXT("Automatic return begins after 3 second hold"),Modifier->EvaluateOffset(6,Zone,View).Equals(Goal,.001));
    TestTrue(TEXT("Return also starts slowly"),Modifier->EvaluateOffset(6.3,Zone,View).Equals(Goal*.972,.001));
    TestTrue(TEXT("Return reaches halfway at 7.5 seconds"),Modifier->EvaluateOffset(7.5,Zone,View).Equals(Goal*.5,.001));
    TestTrue(TEXT("Return slows toward its end"),Modifier->EvaluateOffset(8.7,Zone,View).Equals(Goal*.028,.001));
    TestTrue(TEXT("Automatic return completes at 9 seconds while still inside"),Modifier->EvaluateOffset(9,Zone,View).IsNearlyZero(.001));
    TestTrue(TEXT("Staying in or reentering a consumed region never restarts"),Modifier->EvaluateOffset(15,Zone,View).IsNearlyZero(.001));
    TestFalse(TEXT("Triggered region stops its actor tick"),Zone->IsActorTickEnabled());
    auto* TurnedZone=W->SpawnActor<AQuadCameraZone>();TurnedZone->CameraStartPoint->SetRelativeLocation(Shift);TurnedZone->PullBackDistance=1000;
    auto* Turned=NewObject<UQuadCameraZoneModifier>();Turned->EvaluateOffset(0,TurnedZone,FRotator(0,90,0));
    TestTrue(TEXT("Pullback follows camera backward direction"),Turned->EvaluateOffset(3,TurnedZone,FRotator(0,90,0)).Equals(Shift-FVector(0,1000,0),.001));
    auto* Pawn=W->SpawnActor<APawn>();auto* Root=NewObject<USceneComponent>(Pawn);Pawn->SetRootComponent(Root);Root->RegisterComponent();
    TestTrue(TEXT("Pawn inside region is detected"),Zone->ContainsPawn(Pawn));Pawn->SetActorLocation(FVector(5000));
    TestFalse(TEXT("Pawn outside region is ignored"),Zone->ContainsPawn(Pawn));
    Zone->SetActorRotation(FRotator(0,0,30));Zone->SetActorScale3D(FVector(1,2,1));
    TestTrue(TEXT("Authoring rotation and scale transform the offset vector"),Zone->GetWorldOffset().Equals(Zone->GetActorTransform().TransformVector(Shift),.001));
    W->DestroyWorld(false);GEngine->DestroyWorldContext(W);return true;
}
namespace {
class FCameraRegionCourse final : public IAutomationLatentCommand
{
public:
    explicit FCameraRegionCourse(FAutomationTestBase& T):Test(T){}
    bool Update() override
    {
        if(FPlatformTime::Seconds()-Started>40){Test.AddError(TEXT("Camera region timeout"));return true;}
        UWorld* W=GEditor->PlayWorld;if(!W || !W->HasBegunPlay() || W->GetTimeSeconds()<Next)return false;
        auto* PC=W->GetFirstPlayerController();if(!PC || !PC->PlayerCameraManager)return false;
        if(Stage==0)
        {
            Robot=PC->GetPawn();
            Human=W->SpawnActor<AOttoCharacter>(LoadClass<AOttoCharacter>(nullptr,TEXT("/Game/Otto/Blueprints/BP_OttoCharacter.BP_OttoCharacter_C")));
            Human->GetCharacterMovement()->DisableMovement();Human->SetActorLocation(FVector(-10000,-10000,10000));PC->Possess(Human.Get());Human->GetCharacterMovement()->DisableMovement();
            UClass* C=LoadClass<AQuadCameraZone>(nullptr,TEXT("/Game/Interactables/Camera/BP_camera.BP_camera_C"));
            if(!Test.TestNotNull(TEXT("BP_camera loads"),C))return true;
            Zone=W->SpawnActor<AQuadCameraZone>(C,Human->GetActorLocation(),FRotator::ZeroRotator);
            Zone->DetectionRegion->SetBoxExtent(FVector(3000));Zone->CameraStartPoint->SetRelativeLocation(FVector(0,120,80));Zone->PullBackDistance=1000;
            Stage=1;Next=W->GetTimeSeconds()+.4;return false;
        }
        auto* Modifier=Cast<UQuadCameraZoneModifier>(PC->PlayerCameraManager->FindCameraModifierByClass(UQuadCameraZoneModifier::StaticClass()));
        if(!Test.TestNotNull(TEXT("Camera modifier is installed"),Modifier))return true;
        switch(Stage++)
        {
        case 1:
            Test.TestTrue(TEXT("Entry produces partial offset during transition"),Modifier->GetAppliedOffset().Size()>1);
            CameraBefore=PC->PlayerCameraManager->GetCameraLocation();Human->AddActorWorldOffset(FVector(0,100,0));Next=W->GetTimeSeconds()+.2;break;
        case 2:
            Test.TestTrue(TEXT("Camera keeps following moving subject during 3 second blend"),PC->PlayerCameraManager->GetCameraLocation().Y-CameraBefore.Y>80);
            Next=W->GetTimeSeconds()+2.7;break;
        case 3:
        {
            FMinimalViewInfo Live;Human->CalcCamera(0,Live);const FVector Goal=Zone->GetWorldOffset()-Live.Rotation.Vector()*1000.f;
            Test.TestTrue(TEXT("Camera offset settles at authored vector plus pullback"),Modifier->GetAppliedOffset().Equals(Goal,1));
            Test.TestTrue(TEXT("Final camera equals live follow view plus additive offset"),PC->PlayerCameraManager->GetCameraLocation().Equals(Live.Location+Goal,2));
            Full=Modifier->GetAppliedOffset();PC->Possess(Robot.Get());Next=W->GetTimeSeconds()+1.5;break;
        }
        case 4:
            Test.TestTrue(TEXT("Leaving region during hold preserves full offset"),FMath::IsNearlyEqual(Modifier->GetAppliedOffset().Size(),Full.Size(),1.));
            PC->Possess(Human.Get());Human->GetCharacterMovement()->DisableMovement();Next=W->GetTimeSeconds()+2.6;break;
        case 5:
            Test.TestTrue(TEXT("Return starts automatically even after reentering"),Modifier->GetAppliedOffset().Size()<Full.Size() && Modifier->GetAppliedOffset().Size()>0);
            Next=W->GetTimeSeconds()+2.;break;
        case 6:
            Test.TestTrue(TEXT("Camera restores normal follow after complete sequence"),Modifier->GetAppliedOffset().IsNearlyZero(.01));
            Human->AddActorWorldOffset(FVector(0,10000,0));Next=W->GetTimeSeconds()+.2;break;
        case 7:
            Human->SetActorLocation(Zone->GetActorLocation());Next=W->GetTimeSeconds()+1.;break;
        case 8:
            Test.TestTrue(TEXT("Reentry after one-shot does not activate again"),Modifier->GetAppliedOffset().IsNearlyZero(.01) && Zone->HasTriggered());
            Test.TestFalse(TEXT("Camera zone stops checking after activation"),Zone->IsActorTickEnabled());
            PC->Possess(Robot.Get());Human->Destroy();Zone->Destroy();return true;
        }
        return false;
    }
private:
    FAutomationTestBase& Test;double Started=FPlatformTime::Seconds(),Next=.5;int Stage=0;
    FVector CameraBefore,Full;
    TWeakObjectPtr<APawn> Robot;TWeakObjectPtr<AOttoCharacter> Human;TWeakObjectPtr<AQuadCameraZone> Zone;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadCameraZonePIETest,"Quad.Camera.RegionPIE",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FQuadCameraZonePIETest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Levels/Testing_QuadFootInteraction")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));ADD_LATENT_AUTOMATION_COMMAND(FCameraRegionCourse(*this));ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());return true;
}
#endif
