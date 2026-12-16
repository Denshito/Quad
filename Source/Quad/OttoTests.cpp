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
            Robot = PC->GetPawn();
            if (!Robot.IsValid() || !Robot->FindComponentByClass<UQuadFootStepComponent>())
            {
                Test.AddError(TEXT("Default pawn must be the mech"));
                return true;
            }
            if (!Test.TestEqual(TEXT("All four legs initialized on split mesh"),
                Robot->FindComponentByClass<UQuadFootStepComponent>()->GetNominalContacts().Num(),4)) return true;
            if (!Robot->FindComponentByClass<UQuadDeckComponent>()->IsStationary())
            {
                if (World->GetTimeSeconds()>4)
                {
                    Test.AddError(TEXT("Mech failed to settle after initialization"));
                    return true;
                }
                Stage = 0;
                break;
            }
            SpawnPoint = Here;
            Test.TestTrue(TEXT("Pilot stowed at start"),Otto->IsHidden());
            if (!Test.TestNotNull(TEXT("Installed deck"),Robot->FindComponentByClass<UQuadDeckComponent>())) return true;
            Stage = 30;
            Next += 1.6;
            Key(EKeys::Tab, true);
            break;
        case 30:
        {
            Key(EKeys::Tab,false);
            auto* Deck = Robot->FindComponentByClass<UQuadDeckComponent>();
            if (!Test.TestTrue(TEXT("Deployed and standing"), Deck && Deck->IsOccupiedBy(Otto) && PC->GetPawn()==Otto)) return true;
            Test.AddInfo(FString::Printf(TEXT("Deck floor %s, half-height %.2f radius %.2f"),
                *Otto->GetMovementBase()->GetComponentTransform().ToString(),Otto->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),Otto->GetCapsuleComponent()->GetScaledCapsuleRadius()));
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Deck.png"),false,false);
            Test.TestTrue(TEXT("Otto supports moving platforms"), Otto->GetCharacterMovement()->IsA<UOttoMovementComponent>());
            TInlineComponentArray<UBoxComponent*> Boxes(Robot.Get());
            int32 Count = 0;
            for (auto* Box : Boxes)
            {
                if (!Box->ComponentHasTag(TEXT("QuadWalkable"))) continue;
                if (Box==Otto->GetMovementBase()) { Platform=Box; continue; }
                ++Count;
                Test.TestTrue(TEXT("Only blocks pawn sweeps"), Box->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block
                    && Box->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Ignore);
                const FVector Center = Box->GetComponentLocation();
                const FVector Extent = Box->Bounds.BoxExtent;
                Test.AddInfo(FString::Printf(TEXT("Platform %s: %s extent %s"), *Box->GetAttachSocketName().ToString(),
                    *Center.ToString(), *Extent.ToString()));
                if (Box->GetAttachSocketName()==TEXT("cockpit") && Box->GetUnscaledBoxExtent().Y>150)
                    Cabin = Box;
                if (Box->GetAttachSocketName()==TEXT("foot_ru")) Foot = Box;
            }
            Test.TestEqual(TEXT("Four body and twelve limb boxes"), Count, 16);
            if (!Cabin.IsValid() || !Foot.IsValid()) return true;
            Origin = Here;
            Key(EKeys::D,true);
            Stage = 48;
            break;
        }
        case 48:
            Key(EKeys::D,false);
            Test.TestTrue(TEXT("Walk across deck"), Here.Y>Origin.Y+5 && Otto->GetMovementBase()==Platform.Get());
            Stage = 47;
            break;
        case 47:
            Key(EKeys::SpaceBar,true);
            Stage = 49;
            break;
        case 49:
        {
            Test.TestTrue(TEXT("Jump from deck"),Velocity.Z>0);
            Key(EKeys::SpaceBar,false);
            Key(EKeys::W,true);
            Stage = 56;
            Next += 1.2;
            break;
        }
        case 56:
            Key(EKeys::W,false);
            Test.TestTrue(TEXT("Airborne W ignored and land back on deck"), Otto->GetMovementBase()==Platform.Get() && PC->GetPawn()==Otto);
            Stage = 57;
            break;
        case 57:
            BlendStart = World->GetTimeSeconds();
            CloseView = PC->PlayerCameraManager->GetCameraLocation();
            Key(EKeys::W,true);
            Stage = 50;
            break;
        case 50:
            Key(EKeys::W,false);
            Test.TestTrue(TEXT("First half locks controls"),PC->GetPawn()==Otto && Otto->IsHidden());
            Next = 0;
            break;
        case 51:
            MidView = PC->PlayerCameraManager->GetCameraLocation();
            Test.AddInfo(FString::Printf(TEXT("First frame in mech %.3f s after W"),World->GetTimeSeconds()-BlendStart));
            Test.TestTrue(TEXT("Mid blend transfers control"),PC->GetPawn()==Robot.Get());
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/DeckBlend.png"),false,false);
            Next += .65;
            break;
        case 52:
        {
            const FVector FarView = PC->PlayerCameraManager->GetCameraLocation();
            const double Travel = FVector::Distance(CloseView,FarView);
            const double Ratio = FVector::Distance(CloseView,MidView)/FMath::Max(Travel,1.);
            Test.AddInfo(FString::Printf(TEXT("Camera travel %.1f cm, at handoff sample %.1f%%"),Travel,100.*Ratio));
            Test.TestTrue(TEXT("Camera still blending after handoff"),Travel>100 && FMath::Abs(Ratio-.5)<.12);
            Test.TestTrue(TEXT("Mech and open deck"), PC->GetViewTarget()==Robot.Get() && Platform->IsQueryCollisionEnabled());
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/DeckOpen.png"),false,false);
            Key(EKeys::G,true);
            Next += 1.35;
            break;
        }
        case 53:
            Key(EKeys::G,false);
            Test.TestTrue(TEXT("G stows"),!Platform->IsQueryCollisionEnabled() && !Robot->FindComponentByClass<UQuadDeckComponent>()->IsMoving());
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/DeckClosed.png"),false,false);
            Key(EKeys::Gamepad_DPad_Down,true);
            Next += 1.35;
            break;
        case 54:
            Key(EKeys::Gamepad_DPad_Down,false);
            Test.TestTrue(TEXT("Dpad deploys without exiting"),Platform->IsQueryCollisionEnabled() && PC->GetPawn()==Robot.Get());
            Key(EKeys::Gamepad_DPad_Up,true);
            Next += .35;
            break;
        case 55:
        {
            Key(EKeys::Gamepad_DPad_Up,false);
            Test.TestTrue(TEXT("Dpad exits onto open deck"),PC->GetPawn()==Otto && Otto->GetMovementBase()==Platform.Get());
            if (FApp::CanEverRender())
            {
                const FVector View = Here + FVector(-405,490,210);
                auto* Camera = World->SpawnActor<ACameraActor>(View,(Here+FVector(100,0,-38)-View).Rotation());
                Camera->GetCameraComponent()->SetFieldOfView(48);
                Camera->GetCameraComponent()->bConstrainAspectRatio = false;
                PC->SetViewTarget(Camera);
                Stage = 58;
                break;
            }
            Stage = 59;
            break;
        }
        case 58:
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/DeckSide.png"),false,false);
            break;
        case 59:
        {
            PC->SetViewTarget(Otto);
            Otto->GetCharacterMovement()->SetPlaneConstraintOrigin(SpawnPoint);
            Otto->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            Otto->SetActorLocation(SpawnPoint);
            Key(EKeys::D,true);
            Next += 1.22;
            Stage = 41;
            break;
        }
        case 41:
            Key(EKeys::D,false);
            break;
        case 42:
        {
            const auto* Support = Otto->GetMovementBase();
            Test.TestTrue(TEXT("Walk from the placed ledge onto an upper leg"),
                Support && Support->ComponentHasTag(TEXT("QuadWalkable")));
            Test.AddInfo(FString::Printf(TEXT("Walk from placed spawn lands on %s"),
                Support ? *Support->GetAttachSocketName().ToString() : TEXT("air")));
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Approach.png"),false,false);
            break;
        }
        case 43:
        {
            Stage = 31;
            const FVector Center = Cabin->GetComponentLocation();
            auto* Motion = Otto->GetCharacterMovement();
            Motion->StopMovementImmediately();
            Motion->SetMovementMode(MOVE_Falling);
            Otto->SetActorLocation(FVector(Here.X,Center.Y,Center.Z+Cabin->Bounds.BoxExtent.Z+150),false,nullptr,ETeleportType::TeleportPhysics);
            Next += 0.7;
            break;
        }
        case 31:
            Test.TestTrue(TEXT("Current plane lands on the cockpit"), Otto->GetMovementBase()==Cabin.Get());
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Cabin.png"),false,false);
            Origin = Here;
            break;
        case 32:
            Key(EKeys::Gamepad_DPad_Up,true);
            break;
        case 33:
            Test.TestTrue(TEXT("Cannot board on cabin roof"), PC->GetPawn()==Otto);
            Key(EKeys::Gamepad_DPad_Up,false);
            Stage = 36;
            Key(EKeys::SpaceBar,true);
            break;
        case 36:
            Test.TestTrue(TEXT("Jump off cabin"), Otto->GetMovementBase()==nullptr && Velocity.Z > 0);
            Key(EKeys::SpaceBar,false);
            Next += 2.0;
            break;
        case 37:
            Test.TestTrue(TEXT("Land back on cabin"), Otto->GetMovementBase()==Cabin.Get());
            Key(EKeys::D,true);
            Next += 0.5;
            break;
        case 38:
        {
            Key(EKeys::D,false);
            Test.TestTrue(TEXT("Walk off roof"), Otto->GetMovementBase()!=Cabin.Get());

            const FVector Point = Foot->GetComponentLocation()+FVector(0,0,Foot->Bounds.BoxExtent.Z+140);
            Otto->GetCharacterMovement()->StopMovementImmediately();
            Otto->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            Otto->GetCharacterMovement()->SetPlaneConstraintOrigin(Point);
            Otto->SetActorLocation(Point);
            Next += 0.65;
            break;
        }
        case 39:
            Test.AddInfo(FString::Printf(TEXT("Foot landing on %s"), *GetNameSafe(Otto->GetMovementBase())));
            if (FApp::CanEverRender()) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("OttoWork/Foot.png"),false,false);
            Test.TestTrue(TEXT("Stand on foot"), Otto->GetMovementBase()==Foot.Get());
            break;
        case 40:
        {
            // Keep the rest of the movement course independent of the designer's spawn point.
            Origin = FVector(-110,-2490,-120.5+Otto->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2);
            Otto->GetCharacterMovement()->SetPlaneConstraintOrigin(Origin);
            Otto->GetCharacterMovement()->StopMovementImmediately();
            Otto->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            Otto->SetActorLocation(Origin);
            Stage = 1;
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
