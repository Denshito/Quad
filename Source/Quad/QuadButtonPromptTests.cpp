#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "QuadButtonPromptZone.h"
#include "QuadTubePromptWidget.h"
#include "Camera/CameraComponent.h"
#include "OttoCharacter.h"
#include "Engine/Texture2D.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadPromptZoneTest,"Quad.UI.ButtonPrompt",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FQuadPromptZoneTest::RunTest(const FString&)
{
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    for(const TCHAR* Name:{TEXT("BP_upbuttonBP"),TEXT("_downbutton"),TEXT("BP_L3R3")})
    {
        const FString Path=FString::Printf(TEXT("/Game/Interactables/ButtonPrompts/%s.%s_C"),Name,Name);
        UClass* C=LoadClass<AQuadButtonPromptZone>(nullptr,*Path);TestNotNull(TEXT("Prompt Blueprint loads"),C);
        if(!C) continue;
        auto* Zone=W->SpawnActor<AQuadButtonPromptZone>(C);
        TestNotNull(TEXT("First animation frame loads"),Zone->GetFrameTexture(0));
        TestTrue(TEXT("Frames alternate every second"),Zone->GetFrameTexture(.1f)!=Zone->GetFrameTexture(1.1f));
        TestTrue(TEXT("Round trip repeats every two seconds"),Zone->GetFrameTexture(.05f)==Zone->GetFrameTexture(2.05f));
        TestTrue(TEXT("Blueprint uses requested image pair"),Zone->GetFrameTexture(0)->GetName()==(Zone->bL3R3 ? TEXT("T_uieee") : (Zone->bDownButton ? TEXT("T_uiccc") : TEXT("T_uiaaa"))));
        auto* Widget=NewObject<UQuadTubePromptWidget>();auto* Texture=Zone->GetFrameTexture(0);
        Widget->SetPromptTexture(Texture,true);const FVector2D Size=Widget->GetPromptSize();
        TestTrue(TEXT("Prompt preserves original PNG aspect ratio"),FMath::IsNearlyEqual(Size.X/Size.Y,double(Texture->GetSizeX())/Texture->GetSizeY(),.0001));
        TestTrue(TEXT("Each image stays on screen for a full second"),Zone->GetFrameTexture(.1f)==Zone->GetFrameTexture(.95f));
        auto* Pawn=W->SpawnActor<APawn>();auto* Root=NewObject<USceneComponent>(Pawn);Pawn->SetRootComponent(Root);Root->RegisterComponent();TestTrue(TEXT("Inside pawn is detected"),Zone->ContainsControlledPawn(Pawn));
        Pawn->SetActorLocation(FVector(2000,0,0));TestFalse(TEXT("Outside pawn is ignored"),Zone->ContainsControlledPawn(Pawn));
        Zone->SetActorRotation(FRotator(0,0,45));Zone->SetActorScale3D(FVector(1,2,1));
        Pawn->SetActorLocation(Zone->GetActorTransform().TransformPosition(FVector(0,300,0)));
        TestTrue(TEXT("Rotated and scaled detection follows actor"),Zone->ContainsControlledPawn(Pawn));Zone->Destroy();Pawn->Destroy();
    }
    W->DestroyWorld(false);GEngine->DestroyWorldContext(W);return true;
}
namespace {
class FPromptZoneCourse final : public IAutomationLatentCommand
{
public:
    explicit FPromptZoneCourse(FAutomationTestBase& T):Test(T){}
    bool Update() override
    {
        if(FPlatformTime::Seconds()-Start>30){Test.AddError(TEXT("Prompt PIE timeout"));return true;}
        UWorld* W=GEditor->PlayWorld;if(!W || !W->HasBegunPlay() || W->GetTimeSeconds()<Next)return false;
        auto* PC=W->GetFirstPlayerController();if(!PC || !PC->GetPawn())return false;
        if(Stage==0)
        {
            Robot=PC->GetPawn();
            auto* Camera=Robot->FindComponentByClass<UCameraComponent>();
            Test.TestTrue(TEXT("Mech has fixed exposure matching pilot"),Camera && Camera->PostProcessSettings.bOverride_AutoExposureMinBrightness && Camera->PostProcessSettings.bOverride_AutoExposureMaxBrightness && Camera->PostProcessSettings.AutoExposureMinBrightness==0.f && Camera->PostProcessSettings.AutoExposureMaxBrightness==0.f && Camera->PostProcessSettings.AutoExposureBias==0.f);
            Zone=W->SpawnActor<AQuadButtonPromptZone>();Zone->RegionExtent=FVector(3000);Zone->OnConstruction(Zone->GetActorTransform());
            Zone->SetActorLocation(Robot->GetActorLocation());
            Human=W->SpawnActor<AOttoCharacter>(LoadClass<AOttoCharacter>(nullptr,TEXT("/Game/Otto/Blueprints/BP_OttoCharacter.BP_OttoCharacter_C")));Human->GetCharacterMovement()->DisableMovement();Human->SetActorLocation(Robot->GetActorLocation()+FVector(10000,0,0));
            Stage=1;Next=W->GetTimeSeconds()+.2;return false;
        }
        switch(Stage++)
        {
        case 1:
            Test.TestTrue(TEXT("Controlling mech inside zone displays hint"),Zone->IsPromptVisible());
            PC->Possess(Human.Get());Next=W->GetTimeSeconds()+.2;break;
        case 2:
            Test.TestTrue(TEXT("Started one-shot finishes even after control switches"),Zone->IsPromptVisible());
            Human->SetActorLocation(Zone->GetActorLocation());Next=W->GetTimeSeconds()+.2;break;
        case 3:
            Test.TestTrue(TEXT("Controlled human entering displays hint"),Zone->IsPromptVisible());
            Human->SetActorLocation(Zone->GetActorLocation()+FVector(10000,0,0));Next=W->GetTimeSeconds()+.2;break;
        case 4:
            PC->Possess(Robot.Get());Next=W->GetTimeSeconds()+2.;break;
        case 5:
            Test.TestTrue(TEXT("Normal button continues after first round"),Zone->IsPromptVisible());
            Next=W->GetTimeSeconds()+3.5;break;
        case 6:
            Test.TestFalse(TEXT("Hint hides after three two-second rounds"),Zone->IsPromptVisible());
            Test.TestTrue(TEXT("Triggered hint is permanently consumed"),Zone->HasTriggered());
            Test.TestFalse(TEXT("Consumed hint stops checking range"),Zone->IsActorTickEnabled());
            Zone->Tick(.2f);Test.TestFalse(TEXT("Staying or reentering cannot replay hint"),Zone->IsPromptVisible());
            Human->Destroy();Zone->Destroy();return true;
        }
        return false;
    }
private:
    FAutomationTestBase& Test;double Start=FPlatformTime::Seconds(),Next=.5;int Stage=0;
    TWeakObjectPtr<APawn> Robot;TWeakObjectPtr<AOttoCharacter> Human;TWeakObjectPtr<AQuadButtonPromptZone> Zone;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadPromptZonePIETest,"Quad.UI.ButtonPromptPIE",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FQuadPromptZonePIETest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Levels/Testing_QuadFootInteraction")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));ADD_LATENT_AUTOMATION_COMMAND(FPromptZoneCourse(*this));ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());return true;
}
#endif
