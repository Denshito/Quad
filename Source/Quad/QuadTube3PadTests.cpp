#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "OttoCharacter.h"
#include "QuadTube3.h"
#include "QuadSlot.h"
#include "QuadSlotFeedbackWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Camera/PlayerCameraManager.h"
#include "PaperFlipbookComponent.h"
#include "PaperFlipbook.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
namespace {
class FTube3PadCourse final : public IAutomationLatentCommand
{
public:
    explicit FTube3PadCourse(FAutomationTestBase& T,FString Path=TEXT("/Game/Interactables/Tube3/BP_Tube3.BP_Tube3_C")):Test(T),TubeClassPath(MoveTemp(Path)){}
    bool Update() override
    {
        if (FPlatformTime::Seconds()-Started>60) {Test.AddError(TEXT("Tube pad test timeout"));return true;}
        UWorld* W=GEditor->PlayWorld;
        if (!W || !W->HasBegunPlay() || W->GetTimeSeconds()<Next) return false;
        auto* PC=W->GetFirstPlayerController();if(!PC)return false;
        if(Stage==0)
        {
            TActorIterator<AOttoCharacter> It(W);if(!It)return false;
            Otto=*It;
            UClass* C=LoadClass<AQuadTube3>(nullptr,*TubeClassPath);
            if(!Test.TestNotNull(TEXT("Rebuilt Tube Blueprint loads"),C))return true;
            Tube=W->SpawnActor<AQuadTube3>(C,FVector(-10000,-10000,10000),FRotator::ZeroRotator);
            Test.TestTrue(TEXT("Both Tube blueprints enable the entry prompt"),Tube->bShowEntryPrompt);
            auto* Slot=W->SpawnActor<AQuadSlot>();Slot->SetActorLocation(Tube->GetActorLocation());Slot->Tick(0);
            TArray<UUserWidget*> Feedback;UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W,Feedback,UQuadSlotFeedbackWidget::StaticClass(),false);
            Test.TestTrue(TEXT("Slot lock creates an on-screen feedback widget"),Feedback.Num()>0 && Feedback[0]->IsInViewport());
            if(Feedback.Num()>0)
            {
                auto* Label=Cast<UTextBlock>(Feedback[0]->GetWidgetFromName(TEXT("SlotMessage")));
                auto* Background=Cast<UBorder>(Feedback[0]->GetWidgetFromName(TEXT("SlotBackground")));
                Test.TestTrue(TEXT("Locked feedback uses white LOCKED! text on black"),Label && Background && Label->GetText().ToString()==TEXT("LOCKED!") && Label->GetColorAndOpacity().GetSpecifiedColor()==FLinearColor::White && Background->GetBrushColor()==FLinearColor::Black);
                Cast<UQuadSlotFeedbackWidget>(Feedback[0])->SetLockedMessage(false);
                Test.TestTrue(TEXT("Unlocked feedback uses black unlocked text on white"),Label && Background && Label->GetText().ToString()==TEXT("unlocked") && Label->GetColorAndOpacity().GetSpecifiedColor()==FLinearColor::Black && Background->GetBrushColor()==FLinearColor::White);
            }
            Slot->Destroy();
            PC->Possess(Otto.Get());Otto->SetActorHiddenInGame(false);Otto->SetActorEnableCollision(true);
            Place(0); Stage=1;Next=W->GetTimeSeconds()+.1;return false;
        }
        auto Key=[PC](FKey K,bool Down){PC->InputKey(FInputKeyParams(K,Down?IE_Pressed:IE_Released,Down?1.:0.));};
        switch(Stage++)
        {
        case 1:
            Test.TestTrue(TEXT("Outside the left mouth is inside its spherical region"),Tube->ContainsPilot(Otto.Get(),0));
            Test.TestTrue(TEXT("Tube shows entry prompt before transit"),Otto->IsTubePromptVisible()==Tube->bShowEntryPrompt);
            CameraBefore=PC->PlayerCameraManager->GetCameraLocation();
            CameraOffset=CameraBefore-Otto->GetActorLocation();
            Key(EKeys::Gamepad_FaceButton_Right,true);Next=W->GetTimeSeconds()+.12;break;
        case 2:
            Key(EKeys::Gamepad_FaceButton_Right,false);
            Test.TestTrue(TEXT("Actual gamepad B starts movement from outside, no keyboard/action call"),Otto->GetActorLocation().Y>StartY+20);
            Test.TestTrue(TEXT("Forward transit plays the right-facing walk animation"),Otto->GetSprite()->GetFlipbook() && Otto->GetSprite()->GetFlipbook()->GetName().Contains(TEXT("Walk")) && Otto->GetSprite()->GetRelativeScale3D().X>0);
            Test.TestFalse(TEXT("Entry prompt is hidden throughout transit"),Otto->IsTubePromptVisible());
            FrozenCamera=PC->PlayerCameraManager->GetCameraLocation();
            Test.TestTrue(TEXT("Camera freezes at the B press view"),FrozenCamera.Equals(CameraBefore,3.f));
            Stage=20;Next=W->GetTimeSeconds()+.35;break;
        case 20:
            Test.TestTrue(TEXT("Camera remains stationary while pilot travels"),PC->PlayerCameraManager->GetCameraLocation().Equals(FrozenCamera,.01));
            Stage=21;Next=W->GetTimeSeconds()+.9;break;
        case 21:
        {
            FMinimalViewInfo View;Otto->CalcCamera(0.f,View);
            const FVector Follow=Tube->MouthPoint(1)+CameraOffset;
            Test.TestTrue(TEXT("During the 1s return camera has moved away from frozen view"),FVector::Dist(View.Location,FrozenCamera)>100.f);
            Test.TestTrue(TEXT("Return camera is still between frozen and following positions"),FVector::Dist(View.Location,Follow)>.1f && FVector::Dist(View.Location,Follow)<FVector::Dist(FrozenCamera,Follow));
            Stage=22;Next=W->GetTimeSeconds()+.7;break;
        }
        case 22:
        {
            FMinimalViewInfo View;Otto->CalcCamera(0.f,View);
            Test.TestTrue(TEXT("Camera waits at exit before the pilot arrives"),View.Location.Equals(Tube->MouthPoint(1)+CameraOffset,5.f));
            Test.TestTrue(TEXT("Pilot is still automatically travelling during the final wait"),!Otto->GetCharacterMovement()->IsMovingOnGround() && !Otto->GetActorEnableCollision());
            Stage=3;Next=W->GetTimeSeconds()+.4;break;
        }
        case 3:
            Test.TestTrue(TEXT("Gamepad B arrives outside the right mouth"),FMath::Abs(Otto->GetActorLocation().Y-Tube->MouthPoint(1).Y)<2);
            Place(1);Next=W->GetTimeSeconds()+.1;break;
        case 4:
            Key(EKeys::Gamepad_FaceButton_Right,true);Next=W->GetTimeSeconds()+.12;break;
        case 5:
            Key(EKeys::Gamepad_FaceButton_Right,false);
            Test.TestTrue(TEXT("Reverse transit plays the left-facing walk animation"),Otto->GetSprite()->GetFlipbook() && Otto->GetSprite()->GetFlipbook()->GetName().Contains(TEXT("Walk")) && Otto->GetSprite()->GetRelativeScale3D().X<0);
            Test.TestTrue(TEXT("Right spherical region supports reverse gamepad transit"),Otto->GetActorLocation().Y<StartY-20);
            Next=W->GetTimeSeconds()+2.5;break;
        case 6:
            Test.TestTrue(TEXT("Reverse transit arrives outside left mouth"),FMath::Abs(Otto->GetActorLocation().Y-Tube->MouthPoint(0).Y)<2);
            Place(0);Key(EKeys::B,true);Next=W->GetTimeSeconds()+.2;break;
        case 7:
            Key(EKeys::B,false);
            Test.TestTrue(TEXT("Keyboard B does not trigger this interaction"),FMath::Abs(Otto->GetActorLocation().Y-StartY)<2);
            Test.TestTrue(TEXT("Trigger spheres stay hidden and non-blocking"),Tube->LeftMouthRegion->bHiddenInGame && Tube->LeftMouthRegion->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Ignore);
            Otto->SetActorLocation(Tube->GetActorLocation()+FVector(0,0,2000),false,nullptr,ETeleportType::TeleportPhysics);
            Stage=8;Next=W->GetTimeSeconds()+.1;break;
        case 8:
            Test.TestFalse(TEXT("Leaving Tube2 range hides its prompt"),Otto->IsTubePromptVisible());
            Tube->Destroy();return true;
        }
        return false;
    }
private:
    void Place(int End)
    {
        const FVector P=Tube->MouthPoint(End)+FVector(0,End==0?-80:80,0);
        Otto->SetBase(nullptr);Otto->GetCharacterMovement()->StopMovementImmediately();
        Otto->GetCharacterMovement()->SetPlaneConstraintNormal(FVector::ForwardVector);
        Otto->GetCharacterMovement()->SetPlaneConstraintOrigin(P);
        Otto->GetCharacterMovement()->SetPlaneConstraintEnabled(true);
        Otto->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
        Otto->GetCharacterMovement()->SetMovementMode(MOVE_Falling);StartY=P.Y;
    }
    FAutomationTestBase& Test;FString TubeClassPath;double Started=FPlatformTime::Seconds(),Next=.5;int Stage=0;double StartY=0;
    FVector CameraBefore,CameraOffset,FrozenCamera;
    TWeakObjectPtr<AOttoCharacter> Otto;TWeakObjectPtr<AQuadTube3> Tube;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTube3PadPIETest,"Quad.Interactables.Tube3PadPIE",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FTube3PadPIETest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Levels/Testing_QuadFootInteraction")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    ADD_LATENT_AUTOMATION_COMMAND(FTube3PadCourse(*this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());return true;
}
#endif
