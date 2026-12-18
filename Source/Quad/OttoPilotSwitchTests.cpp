#if WITH_DEV_AUTOMATION_TESTS
#include "OttoCharacter.h"
#include "QuadDeckComponent.h"
#include "QuadFlat.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOttoPilotSwitchTest,"Quad.Otto.PilotSwitch",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FOttoPilotSwitchTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Robot=World->SpawnActor<APawn>();
    auto* Body=NewObject<USkeletalMeshComponent>(Robot);
    Robot->SetRootComponent(Body); Body->RegisterComponent();
    Body->SetWorldLocationAndRotation(FVector(0,0,500),FQuat(FVector::RightVector,-HALF_PI));
    auto* Deck=NewObject<UQuadDeckComponent>(Robot);Deck->RegisterComponent();Deck->Install(Body);
    auto* Wall=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);Box->SetBoxExtent(FVector(4,5000,5000));Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();Wall->SetActorLocation(FVector(100,0,500));
    auto* PC=World->SpawnActor<APlayerController>();PC->Possess(Robot);
    auto* Otto=World->SpawnActor<AOttoCharacter>();Otto->Pilot=PC;Otto->Mech=Robot;Otto->Deck=Deck;Otto->Stow();
    FVector Spawn;
    TestTrue(TEXT("Wall-side exit is available"),Deck->FindPilotExit(Otto,Spawn));
    TestTrue(TEXT("Pilot landing center sits twelve centimetres outside the wall"),FMath::Abs(Spawn.X-84.f)<.1f);
    Otto->TogglePilot();Deck->TickComponent(0,LEVELTICK_All,nullptr);
    Deck->PilotMarkerStart=World->GetTimeSeconds()-.5;Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestTrue(TEXT("First-up ui7 stays visible without blinking"),Deck->PilotMarkerMaterial->K2_GetScalarParameterValue(TEXT("MarkerOpacity"))>.99f && Deck->PilotMarkerMaterial->K2_GetTextureParameterValue(TEXT("MarkerTexture"))==Deck->PilotMarkerTexture);
    TestTrue(TEXT("First up only previews marker"),PC->GetPawn()==Robot && !Otto->bDeployed && Otto->bDeployPreview && Deck->IsPilotMarkerVisible());
    Otto->TogglePilot();Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Deployed pilot inside recall range shows marker outside Flat"),Deck->IsPilotMarkerVisible());
    TestTrue(TEXT("Landing moved left toward mech"),FMath::IsNearlyEqual(Deck->PilotRightOffset,290.f));
    TestTrue(TEXT("Second up deploys and possesses character"),PC->GetPawn()==Otto && Otto->bDeployed && !Otto->IsHidden());
    const FVector Location=Otto->GetActorLocation();
    const FVector Plane=Otto->GetCharacterMovement()->GetPlaneConstraintOrigin();
    TestTrue(TEXT("Tube destinations stay on inset pilot plane"),Otto->ProjectToPilotPlane(Location+FVector(-100,200,50)).Equals(Location+FVector(0,200,50),.01));
    TestTrue(TEXT("Backing wall is ignored by pilot movement"),Otto->GetCapsuleComponent()->GetMoveIgnoreComponents().Contains(Box));
    Otto->TogglePilot();
    TestTrue(TEXT("Second up possesses mech without stowing or teleporting"),PC->GetPawn()==Robot && !Otto->IsHidden() && Otto->GetActorLocation().Equals(Location));
    Otto->TogglePilot();
    TestTrue(TEXT("Third up returns to the same character and plane"),PC->GetPawn()==Otto && Otto->GetActorLocation().Equals(Location) && Otto->GetCharacterMovement()->GetPlaneConstraintOrigin().Equals(Plane));
    Otto->SetActorLocation(Location+FVector(0,500,0));Otto->RecallPilot();
    TestFalse(TEXT("Down cannot remotely recall character outside marker"),Otto->bRecalling);
    Otto->SetActorLocation(Location);
    TestTrue(TEXT("Invisible marker still accepts character inside"),Deck->IsPilotInMarker(Otto));
    auto* Flat=World->SpawnActor<AQuadFlat>();Flat->RegionOffset=FVector::ZeroVector;Flat->SetActorLocation(Spawn);Flat->OnConstruction(Flat->GetActorTransform());
    Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Flat detection reveals marker"),Deck->IsPilotMarkerVisible());
    TestTrue(TEXT("Inside recall range selects ui8"),Deck->PilotMarkerMaterial->K2_GetTextureParameterValue(TEXT("MarkerTexture"))==Deck->PilotRecallTexture);
    TestFalse(TEXT("Flat detection frame is always invisible"),Flat->DetectionRegion->IsVisible());
    Flat->SetActorLocation(Spawn+FVector(0,2000,0));Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Recall range keeps ui8 visible outside Flat"),Deck->IsPilotMarkerVisible());
    Otto->SetActorLocation(Location+FVector(0,500,0));Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestFalse(TEXT("Marker hides outside Flat and recall range"),Deck->IsPilotMarkerVisible());
    Flat->SetActorLocation(Spawn);Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Near Flat outside recall range selects ui8"),Deck->PilotMarkerMaterial->K2_GetTextureParameterValue(TEXT("MarkerTexture"))==Deck->PilotRecallTexture);
    Deck->PilotMarkerStart=World->GetTimeSeconds()-.5;Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Near Flat ui8 blinks off after 0.4 seconds"),Deck->PilotMarkerMaterial->K2_GetScalarParameterValue(TEXT("MarkerOpacity"))<.01f);
    Deck->PilotMarkerStart=World->GetTimeSeconds()-.85;Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Near Flat ui8 repeats after 0.8 seconds"),Deck->PilotMarkerMaterial->K2_GetScalarParameterValue(TEXT("MarkerOpacity"))>.99f);
    Otto->SetActorLocation(Location);Deck->PilotMarkerStart=World->GetTimeSeconds()-.5;Deck->TickComponent(0,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Recall-ready ui8 stays visible during blink off phase"),Deck->PilotMarkerMaterial->K2_GetScalarParameterValue(TEXT("MarkerOpacity"))>.99f);
    TestTrue(TEXT("Marker sits five centimetres behind character"),FMath::IsNearlyEqual(Deck->PilotMarkerMesh->GetComponentLocation().X,Location.X+5.f,.1f));
    TestTrue(TEXT("Marker art is reduced without shrinking recall range"),FMath::IsNearlyEqual(Deck->PilotMarkerMesh->GetComponentScale().X,1.28,.001));
    Otto->RecallPilot();Otto->UpdateBoarding(.25f);
    TestTrue(TEXT("Recall remains visible halfway and disables collisions"),Otto->bRecalling && !Otto->IsHidden() && !Otto->GetActorEnableCollision());
    Otto->TogglePilot();TestTrue(TEXT("Up cannot interrupt recall"),Otto->bRecalling);
    Otto->UpdateBoarding(.25f);
    TestTrue(TEXT("Recall finishes at half a second with mech possessed"),!Otto->bRecalling && !Otto->bDeployed && Otto->IsHidden() && PC->GetPawn()==Robot);
    TestTrue(TEXT("Recall reaches the current mech underside"),Otto->GetActorLocation().Equals(Deck->PilotRecallPoint(),.01));
    Otto->TogglePilot();Otto->TogglePilot();Otto->TogglePilot();Otto->RecallPilot();Otto->UpdateBoarding(.5f);
    TestTrue(TEXT("Recall also works while already controlling mech"),PC->GetPawn()==Robot && Otto->IsHidden() && !Otto->bDeployed);
    Otto->TogglePilot();Otto->TogglePilot();
    Otto->SetActorLocation(Location+FVector(0,500,0));Otto->ForceRecallPilot();Otto->UpdateBoarding(.5f);
    TestTrue(TEXT("Left forcibly recalls from outside range"),!Otto->bDeployed && Otto->IsHidden() && PC->GetPawn()==Robot);
    Otto->RecallPilot();TestTrue(TEXT("Down while stowed is harmless"),PC->GetPawn()==Robot && !Otto->bRecalling);
    const float Radius=Otto->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const FVector Probe(5000,0,0);auto* Obstacle=World->SpawnActor<AActor>();
    auto* Edge=NewObject<UBoxComponent>(Obstacle);Obstacle->SetRootComponent(Edge);
    Edge->SetBoxExtent(FVector(1));Edge->SetCollisionProfileName(TEXT("BlockAll"));Edge->RegisterComponent();
    Obstacle->SetActorLocation(Probe+FVector(0,Radius*.925,0));
    FCollisionQueryParams ExitQuery(SCENE_QUERY_STAT(TubeClearanceTest),false,Otto);
    TestTrue(TEXT("Original standing capsule overlaps narrow exit edge"),World->OverlapBlockingTestByChannel(Probe,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(Radius,Otto->GetDefaultHalfHeight()*Otto->GetCapsuleComponent()->GetShapeScale()),ExitQuery));
    TestFalse(TEXT("Reduced exit probe accepts narrow edge clearance"),World->OverlapBlockingTestByChannel(Probe,FQuat::Identity,ECC_Pawn,Otto->TubeExitCollisionShape(),ExitQuery));
    Obstacle->SetActorLocation(Probe);
    TestTrue(TEXT("Reduced exit probe still rejects an obstructed center"),World->OverlapBlockingTestByChannel(Probe,FQuat::Identity,ECC_Pawn,Otto->TubeExitCollisionShape(),ExitQuery));
    World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    return true;
}
#endif
