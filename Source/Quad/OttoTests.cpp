#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "OttoCharacter.h"
#include "QuadDeckComponent.h"
#include "QuadFootStepComponent.h"
#include "Components/BoxComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/AutomationTest.h"
#include "PaperFlipbook.h"
#include "PaperFlipbookComponent.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"

namespace
{
class FOttoWalkThrough final : public IAutomationLatentCommand
{
public:
    explicit FOttoWalkThrough(FAutomationTestBase& InTest) : Test(InTest) {}
    bool Update() override
    {
        if (FPlatformTime::Seconds() - Start > 90)
        {
            Test.AddError(TEXT("Otto PIE timed out"));
            return true;
        }
        UWorld* World = GEditor->PlayWorld;
        if (!World || !World->HasBegunPlay() || World->GetTimeSeconds() < Next) return false;
        APlayerController* PC = World->GetFirstPlayerController();
        TActorIterator<AOttoCharacter> It(World);
        if (!PC || !It)
        {
            Test.AddError(TEXT("Missing controller or Otto in test level"));
            return true;
        }
        AOttoCharacter* Otto = Original.IsValid() ? Original.Get() : *It;
        Original = Otto;
        auto Key = [PC](FKey K, bool Down)
        {
            PC->InputKey(FInputKeyParams(K, Down ? IE_Pressed : IE_Released, Down ? 1.0 : 0.0));
        };
        const FVector Here = Otto->GetActorLocation();
        const FVector Velocity = Otto->GetVelocity();
        auto* Visual = Otto->GetSprite();
        if (Stage==51 && PC->GetPawn()==Otto && World->GetTimeSeconds()-BlendStart<1.1)
            return false;
        if (Stage != 15 || World->GetTimeSeconds() >= AxisEnd)
            Test.AddInfo(FString::Printf(TEXT("Stage %d: %s, v=%s, %s, pawn=%s"), Stage, *Here.ToString(),
            *Velocity.ToString(), *GetNameSafe(Visual->GetFlipbook()), *GetNameSafe(PC->GetPawn())));
        Next = World->GetTimeSeconds() + 0.18;
        switch (Stage++)
        {
        case 0:
            Robot=PC->GetPawn();
            if (!Robot.IsValid() || !Robot->FindComponentByClass<UQuadFootStepComponent>())
            { Test.AddError(TEXT("Default pawn must be the mech")); return true; }
            Test.TestTrue(TEXT("Pilot stowed at start"),Otto->IsHidden());
            Key(EKeys::Gamepad_DPad_Up,true);
            Stage=30;
            break;
        case 30:
            Key(EKeys::Gamepad_DPad_Up,false);
            Test.TestTrue(TEXT("First up previews instead of deploying"),PC->GetPawn()==Robot.Get() && Otto->IsHidden() && Robot->FindComponentByClass<UQuadDeckComponent>()->IsPilotMarkerVisible());
            Stage=301;break;
        case 301:
            Key(EKeys::Gamepad_DPad_Up,true);Stage=302;break;
        case 302:
            Key(EKeys::Gamepad_DPad_Up,false);
            if (!Test.TestTrue(TEXT("Second up deploys character without requiring deck boarding"),PC->GetPawn()==Otto && !Otto->IsHidden())) return true;
            Origin=Here;
            Stage=31;
            break;
        case 31:
            Key(EKeys::Gamepad_DPad_Up,true);
            Stage=32;
            break;
        case 32:
            Key(EKeys::Gamepad_DPad_Up,false);
            Test.TestTrue(TEXT("Up switches to mech while character stays deployed"),PC->GetPawn()==Robot.Get() && !Otto->IsHidden());
            Stage=33;
            break;
        case 33:
            Key(EKeys::Gamepad_DPad_Up,true);
            Stage=34;
            break;
        case 34:
            Key(EKeys::Gamepad_DPad_Up,false);
            Test.TestTrue(TEXT("Up returns to deployed character on its original depth plane"),PC->GetPawn()==Otto && FMath::Abs(Here.X-Origin.X)<.2);
            {
                FVector Marker;Robot->FindComponentByClass<UQuadDeckComponent>()->GetPilotMarkerPoint(Otto,Marker);
                Otto->GetCharacterMovement()->StopMovementImmediately();Otto->SetActorLocation(Marker+FVector(0,500,0),false,nullptr,ETeleportType::TeleportPhysics);
            }
            Key(EKeys::Gamepad_DPad_Down,true);
            Stage=35;
            Next+=.5;
            break;
        case 35:
            Key(EKeys::Gamepad_DPad_Down,false);
            Test.TestTrue(TEXT("Actual Down respects recall range"),PC->GetPawn()==Otto && !Otto->IsHidden());
            Key(EKeys::Gamepad_DPad_Left,true);Stage=351;Next+=.6;break;
        case 351:
            Key(EKeys::Gamepad_DPad_Left,false);
            Test.TestTrue(TEXT("Actual Left recalls from outside range and restores mech control"),PC->GetPawn()==Robot.Get() && Otto->IsHidden());
            Key(EKeys::Gamepad_DPad_Up,true);
            Stage=40;
            break;
        case 40:
            Key(EKeys::Gamepad_DPad_Up,false);Stage=401;break;
        case 401:
            Key(EKeys::Gamepad_DPad_Up,true);Stage=402;break;
        case 402:
        {
            Key(EKeys::Gamepad_DPad_Up,false);
            Test.TestTrue(TEXT("Two up presses deploy again after recall"),PC->GetPawn()==Otto && !Otto->IsHidden());
            auto* FloorActor=World->SpawnActor<AActor>();
            auto* FloorBox=NewObject<UBoxComponent>(FloorActor);FloorActor->SetRootComponent(FloorBox);
            FloorBox->SetBoxExtent(FVector(100,2000,10));FloorBox->SetCollisionProfileName(TEXT("BlockAll"));FloorBox->RegisterComponent();
            FloorActor->SetActorLocation(FVector(Here.X,-2490,-130.5));
            Origin=FVector(Here.X,-2490,-120.5+Otto->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2);
            Otto->GetCharacterMovement()->SetPlaneConstraintOrigin(Origin);
            Otto->GetCharacterMovement()->StopMovementImmediately();
            Otto->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            Otto->SetActorLocation(Origin);
            Stage=1;
            break;
        }
        case 1:
            Key(EKeys::Tab, false);
            if (!Test.TestTrue(TEXT("Tab transfers control and view"), PC->GetPawn()==Otto && PC->GetViewTarget()==Otto)) return true;
            Next += 0.7;
            Stage = 20;
            break;
        case 20:
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Idle.png"),false,false);
            break;
        case 21:
            Stage = 2;
            Key(EKeys::D, true);
            Next += 0.17;
            break;
        case 2:
            Test.TestTrue(TEXT("Right along plane"), Here.Y > Origin.Y+10 && FMath::IsNearlyEqual(Here.X,Origin.X,0.2));
            Test.TestTrue(TEXT("12 frame walk"), Visual->GetFlipbook() && Visual->GetFlipbook()->GetNumFrames()==12);
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Walk.png"),false,false);
            Stage = 22;
            break;
        case 22:
            Stage = 3;
            Key(EKeys::D,false);
            Key(EKeys::A,true);
            break;
        case 3:
            Test.TestTrue(TEXT("Left mirrors sprite"), Velocity.Y < 0 && Visual->GetRelativeScale3D().X < 0);
            Key(EKeys::A,false);
            Key(EKeys::S,true);
            break;
        case 4:
        {
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Crouch.png"),false,false);
            Test.TestTrue(TEXT("Crouch"), Otto->bIsCrouched);
            Ceiling = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Ceiling.Get());
            Ceiling->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(80,90,8));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Ceiling->SetActorLocation(Here+FVector(0,0,80));
            Key(EKeys::S,false);
            break;
        }
        case 5:
            Test.TestTrue(TEXT("Can't stand under ceiling"), Otto->bIsCrouched);
            Ceiling->Destroy();
            break;
        case 6:
            Test.TestFalse(TEXT("Stand when clear"), Otto->bIsCrouched);
            Key(EKeys::SpaceBar,true);
            break;
        case 7:
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Jump.png"),false,false);
            Key(EKeys::SpaceBar,false);
            Test.TestTrue(TEXT("Jump"), Velocity.Z > 0 && Here.Z > Origin.Z+10);
            Stage = 23;
            break;
        case 23:
            Stage = 8;
            Key(EKeys::Tab,true);
            Next += 1.2;
            break;
        case 8:
            Key(EKeys::Tab,false);
            Test.TestTrue(TEXT("Tab cannot board in air"), PC->GetPawn()==Otto && PC->GetViewTarget()==Otto);
            Test.TestTrue(TEXT("Otto lands after rejected command"), Otto->GetCharacterMovement()->IsMovingOnGround());
            break;
        case 9: Key(EKeys::Tab,true); break;
        case 10:
            Key(EKeys::Tab,false);
            Key(EKeys::Gamepad_FaceButton_Right,true);
            break;
        case 11:
            Test.TestTrue(TEXT("Pad crouch"), Otto->bIsCrouched);
            Key(EKeys::Gamepad_FaceButton_Right,false);
            break;
        case 12:
            Key(EKeys::Gamepad_FaceButton_Bottom,true);
            break;
        case 13:
            Key(EKeys::Gamepad_FaceButton_Bottom,false);
            Test.TestTrue(TEXT("Pad jump"), Here.Z > Origin.Z+10);
            Next += 1.0;
            break;
        case 14:
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Left.png"),false,false);
            AxisEnd = World->GetTimeSeconds() + 0.5;
            break;
        case 15:
            if (World->GetTimeSeconds() < AxisEnd)
            {
                PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX,0.6,World->DeltaTimeSeconds,1,true));
                --Stage;
                Next = 0;
                break;
            }
            Test.TestTrue(TEXT("Partial stick controls speed"), Velocity.Y > 5 && Velocity.Y < 255);
            Test.TestTrue(TEXT("Partial stick slows clip"), Visual->GetPlayRate() < 1.f);
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX,0.0,World->DeltaTimeSeconds,1,true));
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Stick.png"),false,false);
            break;
        case 16:
        {
            auto* Wall = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Wall);
            Wall->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(70,10,150));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Wall->SetActorLocation(Here+FVector(0,85,0));
            Key(EKeys::D,true);
            Next += 0.45;
            break;
        }
        case 17:
        {
            Key(EKeys::D,false);
            Test.TestTrue(TEXT("Wall stops walk cycle"), FMath::Abs(Velocity.Y)<1 && Visual->GetFlipbook() && Visual->GetFlipbook()->GetNumFrames()==1);
            // Size the fixture from the spawned capsule, including instance scale.
            const FVector Spawn(-110,Origin.Y+400,300);
            auto* Ramp = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Ramp);
            Ramp->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(145,70,5));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Rotated = World->SpawnActor<AOttoCharacter>(Otto->GetClass(), Spawn, FRotator(0,90,0));
            if (!Test.TestTrue(TEXT("Second orientation spawns"), Rotated.IsValid())) return true;
            const float Height = Rotated->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            Ramp->SetActorLocationAndRotation(Spawn-FVector(0,0,Height+10),FRotator(-12,0,0));
            Rotated->GetCharacterMovement()->Velocity = FVector(-190,100,0);
            Rotated->GetCharacterMovement()->BrakingDecelerationWalking = 0;
            Rotated->GetCharacterMovement()->GroundFriction = 0;
            Next += 0.2;
            break;
        }
        case 18:
            if (Rotated.IsValid())
                Test.AddInfo(FString::Printf(TEXT("Slope: %s, %s, %s, half-height %.1f"),
                    *Rotated->GetActorLocation().ToString(), *Rotated->GetVelocity().ToString(),
                    *GetNameSafe(Rotated->GetMovementBase()), Rotated->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
            Test.TestTrue(TEXT("Rotated plane locks Y and allows X"), Rotated.IsValid()
                && Rotated->GetActorLocation().X < Origin.X-5
                && FMath::Abs(Rotated->GetActorLocation().Y-Origin.Y-400)<0.2);
            Test.TestTrue(TEXT("Rotated character walks up slope"), Rotated.IsValid()
                && Rotated->GetActorLocation().Z > 302
                && Rotated->GetCharacterMovement()->IsMovingOnGround());
            return true;
        }
        return false;
    }
private:
    FAutomationTestBase& Test;
    double Start = FPlatformTime::Seconds();
    double Next = 0.7;
    double AxisEnd = 0, BlendStart = 0;
    int32 Stage = 0;
    FVector SpawnPoint, Origin, CloseView, MidView;
    TWeakObjectPtr<UBoxComponent> Platform;
    TWeakObjectPtr<APawn> Robot;
    TWeakObjectPtr<UBoxComponent> Cabin, Foot;
    TWeakObjectPtr<AOttoCharacter> Original, Rotated;
    TWeakObjectPtr<AActor> Ceiling;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOttoPIETest, "Quad.Otto.MovementPIE",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOttoPIETest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Levels/Testing_QuadFootInteraction")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FOttoWalkThrough(*this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
