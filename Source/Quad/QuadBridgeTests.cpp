#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "QuadBridgeGroup.h"
#include "QuadSelectedLegComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "QuadFootStepComponent.h"
#include "QuadFootInteractable.h"
#include "QuadDeckComponent.h"
#include "OttoCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadBridgeEditorTransformTest,"Quad.Interactables.BridgeEditorTransforms",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FQuadBridgeEditorTransformTest::RunTest(const FString&)
{
    UWorld* W=UWorld::CreateWorld(EWorldType::Editor,false);
    GEngine->CreateNewWorldContext(EWorldType::Editor).SetCurrentWorld(W);
    UClass* Class=LoadClass<AQuadBridgeGroup>(nullptr,TEXT("/Game/Interactables/Bridge/BP_BridgeGroup.BP_BridgeGroup_C"));
    TestNotNull(TEXT("Existing bridge Blueprint loads"),Class);
    auto* Bridge=W->SpawnActor<AQuadBridgeGroup>(Class ? Class : AQuadBridgeGroup::StaticClass());
    auto* Mesh=Cast<UQuadBridgeMeshComponent>(Bridge->LeftBridge);
    TestNotNull(TEXT("Bridge uses an editor-aware component"),Mesh);
    if(Mesh)
    {
        const FVector Scale(.6,8,1.2);const FRotator Rotation(0,0,37);
        Mesh->SetRelativeScale3D(Scale);
        FPropertyChangedEvent ScaleEvent(FindFProperty<FProperty>(USceneComponent::StaticClass(),TEXT("RelativeScale3D")),EPropertyChangeType::ValueSet);
        Mesh->PostEditChangeProperty(ScaleEvent);
        Bridge->RerunConstructionScripts();
        TestTrue(TEXT("Details scale survives releasing edit and reconstruction"),Bridge->LeftBridge->GetRelativeScale3D().Equals(Scale,.001));
        Mesh=Cast<UQuadBridgeMeshComponent>(Bridge->LeftBridge);Mesh->SetRelativeRotation(Rotation);
        FPropertyChangedEvent RotationEvent(FindFProperty<FProperty>(USceneComponent::StaticClass(),TEXT("RelativeRotation")),EPropertyChangeType::ValueSet);
        Mesh->PostEditChangeProperty(RotationEvent);Bridge->RerunConstructionScripts();
        TestTrue(TEXT("Details rotation survives releasing edit and reconstruction"),Bridge->LeftBridge->GetRelativeRotation().Equals(Rotation,.001));
        const FVector Point(20,-700,60);Bridge->LeftBridge->SetRelativeLocation(Point);
        Cast<UQuadBridgeMeshComponent>(Bridge->LeftBridge)->PostEditComponentMove(true);Bridge->RerunConstructionScripts();
        TestTrue(TEXT("Viewport transform edits update stored start point"),Bridge->LeftStart.Equals(Point,.001));
        Bridge->bPreviewClosed=true;Bridge->RerunConstructionScripts();
        const FVector ClosedPoint(20,-300,60);Bridge->LeftBridge->SetRelativeLocation(ClosedPoint);
        Cast<UQuadBridgeMeshComponent>(Bridge->LeftBridge)->PostEditComponentMove(true);Bridge->RerunConstructionScripts();
        TestTrue(TEXT("Closed preview edits update closed point independently"),Bridge->LeftClosed.Equals(ClosedPoint,.001) && Bridge->LeftStart.Equals(Point,.001));
        Bridge->LeftScale=FVector(1,3,1);Bridge->LeftRotation=FRotator(0,0,12);Bridge->RerunConstructionScripts();
        TestTrue(TEXT("Actor layout parameters remain editable"),Bridge->LeftBridge->GetRelativeScale3D().Equals(Bridge->BridgeSize/100.f*Bridge->LeftScale,.001) && Bridge->LeftBridge->GetRelativeRotation().Equals(Bridge->LeftRotation,.001));
    }
    W->DestroyWorld(false);GEngine->DestroyWorldContext(W);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadBridgeTest,"Quad.Interactables.Bridge",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FQuadBridgeTest::RunTest(const FString&)
{
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false);GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    auto* Bridge=W->SpawnActor<AQuadBridgeGroup>();Bridge->DispatchBeginPlay();
    auto* PC=W->SpawnActor<APlayerController>();auto* Otto=W->SpawnActor<AOttoCharacter>();PC->Possess(Otto);
    Otto->SetActorLocation(FVector(10000,0,0));TestFalse(TEXT("Remote button press does nothing"),Bridge->TryActivate(Otto));
    auto* Robot=W->SpawnActor<APawn>();auto* Step=NewObject<UQuadFootStepComponent>(Robot);Step->RegisterComponent();Step->Legs.SetNum(4);
    const FVector Offsets[]={FVector(0,-80,-40),FVector(0,80,-40),FVector(0,80,40),FVector(0,-80,40)};
    for (int i=0;i<4;++i)
    {
        auto& L=Step->Legs[i];L.Contact=FVector(15,-450,0)+Offsets[i];L.Planted=FTransform(L.Contact);L.Normal=FVector::ForwardVector;L.NominalContact=Offsets[i];
        L.LastConfirmedHit=FHitResult(Bridge,Bridge->LeftBridge,L.Contact,L.Normal);
    }
    auto* Body=NewObject<USkeletalMeshComponent>(Robot);Robot->SetRootComponent(Body);Body->RegisterComponent();Body->SetWorldLocation(FVector(0,-450,0));
    auto* Deck=NewObject<UQuadDeckComponent>(Robot);Deck->RegisterComponent();Deck->Install(Body);Step->Deck=Deck;Deck->Park();
    const FVector ParkedBefore=Deck->IdlePose().GetLocation();
    FTransform BeforePose,AfterPose;TestTrue(TEXT("Initial planted support fits a body pose"),Step->BuildMode8BodyTarget(FTransform::Identity,BeforePose));
    Otto->SetActorLocation(Bridge->GetActorTransform().TransformPosition(Bridge->ButtonPosition));
    TestTrue(TEXT("Pilot in spherical region activates bridge"),Bridge->TryActivate(Otto));
    Bridge->Tick(.75f);
    const float HalfY=Bridge->LeftBridge->GetRelativeLocation().Y;
    TestTrue(TEXT("Both bridge halves move toward their endpoints together"),HalfY>Bridge->LeftStart.Y && HalfY<Bridge->LeftClosed.Y && Bridge->RightBridge->GetRelativeLocation().Y<Bridge->RightStart.Y);
    Bridge->TryActivate(Otto);Bridge->Tick(.75f);
    TestTrue(TEXT("Repeated press does not restart closing"),Bridge->bClosed);
    TestTrue(TEXT("Bridge halves reach designer endpoints"),Bridge->LeftBridge->GetRelativeLocation().Equals(Bridge->LeftClosed) && Bridge->RightBridge->GetRelativeLocation().Equals(Bridge->RightClosed));
    for(int i=0;i<4;++i)TestTrue(TEXT("Planted foot preserves its point on moving bridge"),Step->Legs[i].Contact.Equals(FVector(15,-200,0)+Offsets[i],.01));
    TestTrue(TEXT("Updated contacts still fit a moving body"),Step->BuildMode8BodyTarget(FTransform::Identity,AfterPose));
    TestTrue(TEXT("Body target follows carried support"),(AfterPose.GetLocation()-BeforePose.GetLocation()).Equals(FVector(0,250,0),.1));
    TestTrue(TEXT("Parked mech also follows moving support while pilot operates button"),FMath::Abs(Deck->IdlePose().GetLocation().Y-ParkedBefore.Y-250.f)<.1f);
    FHitResult Hit;FCollisionQueryParams Query(SCENE_QUERY_STAT(BridgeLandingTest),false,Otto);
    TestTrue(TEXT("Closed bridge blocks normal foot probes"),W->LineTraceSingleByChannel(Hit,FVector(100,-200,0),FVector(-100,-200,0),ECC_Visibility,Query) && Hit.GetComponent()==Bridge->LeftBridge);
    TestFalse(TEXT("Bridge is an ordinary surface, not a grip mechanism"),Bridge->Implements<UQuadFootInteractable>());
    auto* Layout=W->SpawnActor<AQuadBridgeGroup>();
    Layout->LeftScale=FVector(1,2,.5);Layout->RightScale=FVector(2,.5,1);
    Layout->LeftRotation=FRotator(0,0,35);Layout->RightRotation=FRotator(0,0,-20);
    Layout->OnConstruction(Layout->GetActorTransform());
    TestTrue(TEXT("Independent bridge scale applies in editor preview"),Layout->LeftBridge->GetRelativeScale3D().Equals(Layout->BridgeSize/100.f*Layout->LeftScale));
    TestTrue(TEXT("Independent bridge rotations apply in editor preview"),Layout->LeftBridge->GetRelativeRotation().Equals(Layout->LeftRotation,.01) && Layout->RightBridge->GetRelativeRotation().Equals(Layout->RightRotation,.01));
    Layout->bPreviewClosed=true;Layout->OnConstruction(Layout->GetActorTransform());
    TestTrue(TEXT("Closed preview keeps customized transforms"),Layout->LeftBridge->GetRelativeLocation().Equals(Layout->LeftClosed) && Layout->LeftBridge->GetRelativeRotation().Equals(Layout->LeftRotation,.01));
    Otto->BeginBridgeView(Bridge);
    const FMinimalViewInfo Origin=Otto->BridgeOriginView;
    const FVector Goal=Bridge->GetCloseFocus()-Origin.Rotation.Vector()*Otto->BridgeViewDistance;
    FMinimalViewInfo View;
    Otto->BridgeViewStart=W->GetTimeSeconds()-.5;
    Otto->CalcCamera(0,View);
    TestTrue(TEXT("Bridge camera eases out over one second"),View.Location.Equals(FMath::Lerp(Origin.Location,Goal,.875f),.1));
    Otto->BridgeViewStart=W->GetTimeSeconds()-1.1;Bridge->ClosedAtTime=W->GetTimeSeconds();
    Otto->CalcCamera(0,View);
    TestTrue(TEXT("Camera frames close point from a distance"),View.Location.Equals(Goal,.1) && FVector::DotProduct((Bridge->GetCloseFocus()-View.Location).GetSafeNormal(),View.Rotation.Vector())>.999);
    TestTrue(TEXT("Camera waits after closure"),Otto->bBridgeViewActive);
    Bridge->ClosedAtTime=W->GetTimeSeconds()-1.;Otto->BridgeViewStart=W->GetTimeSeconds()-3.;
    Otto->CalcCamera(0,View);
    TestTrue(TEXT("Return animation is still active halfway through"),Otto->bBridgeViewActive);
    Bridge->ClosedAtTime=W->GetTimeSeconds()-1.6;Otto->CalcCamera(0,View);
    TestFalse(TEXT("Camera releases back to normal character follow"),Otto->bBridgeViewActive);
    auto* Selected=NewObject<UQuadSelectedLegComponent>(Robot);Selected->RegisterComponent();
    Selected->Mesh=Body;Selected->FootStep=Step;
    Selected->DirectionDisc=NewObject<UStaticMeshComponent>(Robot);Selected->DirectionDisc->RegisterComponent();
    Selected->DirectionOverlay=NewObject<UStaticMeshComponent>(Robot);Selected->DirectionOverlay->RegisterComponent();
    auto* OverlayMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/UI/MechDirection/M_ControlOverlay.M_ControlOverlay"));
    TestNotNull(TEXT("New ui5 overlay material loads"),OverlayMaterial);
    Selected->DirectionOverlayMaterial=UMaterialInstanceDynamic::Create(OverlayMaterial,Selected);
    Selected->UpdateDirectionDisc(0);
    TestFalse(TEXT("Overlay stays hidden before control direction changes"),Selected->DirectionOverlay->IsVisible());
    Step->HeadingTurn=(Step->HeadingTurn+1)%4;Selected->UpdateDirectionDisc(.15f);Selected->UpdateDirectionDisc(0);
    TestTrue(TEXT("Direction change fades overlay in"),Selected->DirectionOverlay->IsVisible());
    TestTrue(TEXT("Overlay is in front of mech"),FVector::DotProduct(Selected->DirectionOverlay->GetComponentLocation()-Body->GetComponentLocation(),Selected->LastDiscNormal)>0);
    Selected->UpdateDirectionDisc(.9f);Selected->UpdateDirectionDisc(0);
    TestFalse(TEXT("Overlay expires after one second"),Selected->DirectionOverlay->IsVisible());
    TestTrue(TEXT("Original direction disc keeps its independent duration"),Selected->DirectionDisc->IsVisible());
    Step->HeadingTurn=(Step->HeadingTurn+1)%4;Selected->UpdateDirectionDisc(.2f);Selected->UpdateDirectionDisc(0);
    TestTrue(TEXT("Another control direction change restarts overlay"),Selected->DirectionOverlay->IsVisible());
    W->DestroyWorld(false);GEngine->DestroyWorldContext(W);return true;
}
namespace {
class FBridgePadCourse final : public IAutomationLatentCommand
{
public:
    explicit FBridgePadCourse(FAutomationTestBase& T):Test(T){}
    bool Update() override
    {
        if(FPlatformTime::Seconds()-Started>45){Test.AddError(TEXT("Bridge PIE timeout"));return true;}
        UWorld* W=GEditor->PlayWorld;if(!W||!W->HasBegunPlay()||W->GetTimeSeconds()<Next)return false;
        auto* PC=W->GetFirstPlayerController();if(!PC)return false;
        if(Stage==0)
        {
            TActorIterator<AOttoCharacter> It(W);if(!It)return false;Otto=*It;
            UClass* C=LoadClass<AQuadBridgeGroup>(nullptr,TEXT("/Game/Interactables/Bridge/BP_BridgeGroup.BP_BridgeGroup_C"));
            if(!Test.TestNotNull(TEXT("Bridge BP loads"),C))return true;
            Bridge=W->SpawnActor<AQuadBridgeGroup>(C,FVector(-10000,-10000,10000),FRotator::ZeroRotator);
            PC->Possess(Otto.Get());Otto->SetActorHiddenInGame(false);Otto->SetActorEnableCollision(true);Otto->SetBase(nullptr);
            const FVector P=Bridge->LeftBridge->GetComponentLocation()+FVector(0,0,80+Otto->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+3);
            Otto->GetCharacterMovement()->SetPlaneConstraintOrigin(P);Otto->GetCharacterMovement()->StopMovementImmediately();Otto->GetCharacterMovement()->SetMovementMode(MOVE_Falling);Otto->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
            Stage=1;Next=W->GetTimeSeconds()+.45;return false;
        }
        switch(Stage++)
        {
        case 1:
            Test.TestTrue(TEXT("Pilot stands on bridge before activation"),Otto->GetMovementBase()==Bridge->LeftBridge);
            Test.TestTrue(TEXT("Bridge button shows B prompt"),Otto->IsTubePromptVisible());
            Start=Otto->GetActorLocation();Local=Bridge->LeftBridge->GetComponentTransform().InverseTransformPosition(Start);
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_FaceButton_Right,IE_Pressed,1.));Next=W->GetTimeSeconds()+.4;break;
        case 2:
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_FaceButton_Right,IE_Released,0.));
            Test.TestTrue(TEXT("Actual gamepad B closes the bridge"),Bridge->bActivated && !Bridge->bClosed);
            Test.TestTrue(TEXT("Standing character is carried by moving bridge"),Otto->GetActorLocation().Y>Start.Y+5 && Otto->GetMovementBase()==Bridge->LeftBridge);
            Test.TestTrue(TEXT("Character preserves relative support position"),FMath::Abs(Bridge->LeftBridge->GetComponentTransform().InverseTransformPosition(Otto->GetActorLocation()).Y-Local.Y)<2);
            Next=W->GetTimeSeconds()+1.6;break;
        case 3:
            Test.TestTrue(TEXT("Bridge closes with character still standing"),Bridge->bClosed && Otto->GetMovementBase()==Bridge->LeftBridge);
            Test.TestFalse(TEXT("Button prompt disappears after activation"),Otto->IsTubePromptVisible());Bridge->Destroy();return true;
        }
        return false;
    }
private:
    FAutomationTestBase& Test;double Started=FPlatformTime::Seconds(),Next=.5;int Stage=0;FVector Start,Local;
    TWeakObjectPtr<AOttoCharacter> Otto;TWeakObjectPtr<AQuadBridgeGroup> Bridge;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBridgePadPIETest,"Quad.Interactables.BridgePadPIE",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBridgePadPIETest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Levels/Testing_QuadFootInteraction")));
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));ADD_LATENT_AUTOMATION_COMMAND(FBridgePadCourse(*this));ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());return true;
}
#endif
