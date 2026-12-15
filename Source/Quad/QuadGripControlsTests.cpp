#if WITH_DEV_AUTOMATION_TESTS

#include "QuadFootStepComponent.h"
#include "QuadFootInteractionComponent.h"
#include "QuadFootExamples.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadGripControlsTest, "Quad.Controls.Grip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuadGripControlsTest::RunTest(const FString& Parameters)
{
    // This isolated world has no BeginPlay; allow reflected actor interface events.
    TGuardValue<bool> ScriptExecution(GAllowActorScriptExecutionInEditor, true);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    UClass* RobotClass = LoadClass<APawn>(nullptr, TEXT("/Game/Blueprints/Quadguy/BP_QuadGuy.BP_QuadGuy_C"));
    if (!TestNotNull(TEXT("Robot Blueprint loads"), RobotClass))
    {
        World->DestroyWorld(false);
        return false;
    }
    APawn* Robot = World->SpawnActor<APawn>(RobotClass);
    auto* Step = Robot->FindComponentByClass<UQuadFootStepComponent>();
    auto* Mesh = Robot->FindComponentByClass<USkeletalMeshComponent>();
    auto* Interaction = Robot->FindComponentByClass<UQuadFootInteractionComponent>();
    if (!TestNotNull(TEXT("Robot has interaction component"), Interaction)
        || !TestTrue(TEXT("Robot feet initialize"), Step && Step->InitializeFootSteps(Mesh)))
    {
        World->DestroyWorld(false);
        return false;
    }
    Step->bShowControlMode = false;
    auto* PC = World->SpawnActor<APlayerController>();
    PC->Possess(Robot);
    PC->PlayerInput = NewObject<UEnhancedPlayerInput>(PC);
    const TArray<UInputComponent*> EmptyStack;
    auto Key = [&](FKey KeyName, bool Down)
    {
        PC->InputKey(FInputKeyParams(KeyName, Down ? IE_Pressed : IE_Released, Down ? 1.0 : 0.0));
    };
    auto Frame = [&]()
    {
        PC->PlayerInput->ProcessInputStack(EmptyStack, 1.0f / 60.0f, false);
        Step->AdvanceDualFeet(0, 30, 140, 3, 145);
    };
    auto Settle = [&](int32 Side)
    {
        if (Side == 1) Step->SwapDualState();
        Step->bDualAdvancing = true;
        for (int32 FrameIndex = 0; FrameIndex < 120 && Step->Phase != EQuadFootPhase::Planted; ++FrameIndex)
            Step->AdvanceSingleFoot(1.0f / 60.0f, 30, 140, 3, 145);
        Step->bDualAdvancing = false;
        if (Side == 1) Step->SwapDualState();
    };
    auto Fixture = [&](int32 Leg, EQuadMechanismKind Kind)
    {
        auto* Actor = World->SpawnActor<AQuadFootMechanism>();
        Actor->Kind = Kind;
        Actor->SetActorScale3D(FVector(0.1));
        const FVector Sole = Step->Legs[Leg].Planted.TransformPosition(Step->Legs[Leg].LocalSole);
        Actor->SetActorRotation(FQuat::FindBetweenNormals(FVector::UpVector, Step->Legs[Leg].Normal));
        Actor->SetActorLocation(Sole - Step->Legs[Leg].Normal * 11);
        Actor->DispatchBeginPlay();
        return Actor;
    };
    // Use actual collision geometry and the actual raw gamepad polling path.
    auto* Left = Fixture(2, EQuadMechanismKind::Slider);
    auto* Right = Fixture(1, EQuadMechanismKind::Hinge);
    Key(EKeys::Gamepad_LeftThumbstick, true);
    Frame();
    TestTrue(TEXT("L3 alone cannot grab"), Interaction->GetGripMode(2) == EQuadGripMode::None);
    Key(EKeys::Gamepad_LeftThumbstick, false);
    Frame();
    Key(EKeys::Gamepad_LeftShoulder, true);
    Key(EKeys::Gamepad_RightShoulder, true);
    Key(EKeys::Gamepad_LeftThumbstick, true);
    Key(EKeys::Gamepad_RightThumbstick, true);
    Frame();
    TestTrue(TEXT("L3 requests landing before grabbing"), Step->Phase == EQuadFootPhase::Lowering);
    TestTrue(TEXT("No grip is established before landing"), Interaction->GetGripMode(2) == EQuadGripMode::None);
    Settle(0);
    Settle(1);
    TestTrue(TEXT("LB+L3 lands and grabs slider"), Interaction->GetGripMode(2) == EQuadGripMode::Anchored);
    TestTrue(TEXT("RB+R3 simultaneously grabs another object"), Interaction->GetGripMode(1) == EQuadGripMode::Anchored);
    TestTrue(TEXT("Landing grab creates a real landed contact"), Interaction->Feet[2].bContact);
    Frame();
    TestTrue(TEXT("Holding L3 does not repeatedly release"), Interaction->GetGripMode(2) == EQuadGripMode::Anchored);
    Key(EKeys::Gamepad_LeftShoulder, false);
    Frame();
    TestTrue(TEXT("Releasing LB keeps grip"), Interaction->GetGripMode(2) == EQuadGripMode::Anchored);
    TestEqual(TEXT("Released side no longer drives"), Step->DualDriveLeg[0], INDEX_NONE);
    TestEqual(TEXT("Other side keeps driving its selected grip"), Step->DualDriveLeg[1], 1);
    Step->HeadingTurn = 1;
    Step->HandleDualButtonSide(0, FVector2D(0.7, 0.4), true, false);
    TestEqual(TEXT("Body turning preserves grip selector ownership"), Step->DualDriveLeg[0], 2);
    const FVector2D LeftInput = Step->AimInput;
    Step->SwapDualState();
    Step->HandleDualButtonSide(1, FVector2D(-0.6, 0.2), true, false);
    TestTrue(TEXT("Right input is independent of left input"), !Step->AimInput.Equals(LeftInput));
    Step->SwapDualState();
    // Try another leg on the same receiver; ownership must stay with the first foot.
    const FQuadFootContact SavedContact = Interaction->Feet[2].GripContact;
    Interaction->CommitContact(0, SavedContact.Hit);
    Interaction->BeginGrip(0, Step->Legs[0].Planted, *Mesh);
    TestTrue(TEXT("Same object rejects a second foot"), Interaction->GetGripMode(0) == EQuadGripMode::None);
    TestTrue(TEXT("Rejected request keeps original grip"), Interaction->GetGripMode(2) == EQuadGripMode::Anchored);
    // Old Blueprint Y/Triangle entry cannot bypass the new combination.
    UQuadFootInteractionComponent::ToggleGripFor(Robot);
    TestTrue(TEXT("Legacy grab node cannot release"), Interaction->GetGripMode(2) == EQuadGripMode::Anchored);
    Key(EKeys::Gamepad_LeftThumbstick, false);
    Key(EKeys::Gamepad_RightThumbstick, false);
    Frame();
    Key(EKeys::Gamepad_LeftShoulder, true);
    Key(EKeys::Gamepad_LeftThumbstick, true);
    Frame();
    TestTrue(TEXT("Second LB+L3 releases"), Interaction->GetGripMode(2) == EQuadGripMode::None);
    TestTrue(TEXT("Release on an unchanged landed grip preserves the contact"), Interaction->Feet[2].bContact);
    TestTrue(TEXT("Left release does not release right"), Interaction->GetGripMode(1) == EQuadGripMode::Anchored);
    // An unselected lost target must still return through its own side's recovery.
    Key(EKeys::Gamepad_RightShoulder, false);
    Right->Destroy();
    Frame();
    Frame();
    TestTrue(TEXT("Destroyed target releases unselected grip"), Interaction->GetGripMode(1) == EQuadGripMode::None);
    TestEqual(TEXT("Right target loss starts right recovery"), Step->OtherSwing.ActiveLegID, 1);
    // Reset releases all ownership and starts from a clean stance.
    TestTrue(TEXT("Reinitialization succeeds after target loss"), Step->InitializeFootSteps(Mesh));
    for (int32 Slot : Step->GripSlots) TestEqual(TEXT("Reset clears selector ownership"), Slot, INDEX_NONE);
    Left->Destroy();
    for (EQuadMechanismKind Kind : {EQuadMechanismKind::Dial, EQuadMechanismKind::Detachable})
    {
        Step->InitializeFootSteps(Mesh);
        auto* Item = Fixture(2, Kind);
        auto* Body = Item->FindComponentByClass<UStaticMeshComponent>();
        Step->HandleDualButtonSide(0, FVector2D::ZeroVector, true, false);
        Step->ToggleSideGrip(0, 3, 145);
        Settle(0);
        TestTrue(TEXT("Dial and detachable use the same landing grab path"), Interaction->GetGripMode(2) == EQuadGripMode::Anchored);
        if (Interaction->GetGripMode(2) == EQuadGripMode::Anchored)
        {
            const auto& Foot = Interaction->Feet[2];
            const FVector Axis = IQuadFootInteractable::Execute_GetGripMotionAxis(Item,
                Foot.GripContact, Foot.GripID, Foot.GripTarget.TransformPosition(Step->Legs[2].LocalSole));
            TestTrue(TEXT("Mechanism supplies a normalized motion constraint"), FMath::IsNearlyEqual(Axis.Size(), 1.0));
            if (Kind == EQuadMechanismKind::Detachable)
            {
                // Exercise the existing reversal/constraint-break/carry transition.
                for (float Travel : {3.0f, -3.0f, 3.0f, -3.0f})
                {
                    Item->Travel = Travel;
                    Interaction->DriveGrip(2, Axis * 140.0f * FMath::Sign(Travel), 1.0f / 60.0f, *Mesh);
                }
                TestTrue(TEXT("Three reversals detach the pickup"), Item->Detached);
                TestTrue(TEXT("Detached pickup becomes carried"), Interaction->GetGripMode(2) == EQuadGripMode::Carrying);
                TestEqual(TEXT("Carried item attaches to the grabbing foot"), Body->GetAttachSocketName(), FName(TEXT("Foot2")));
                TestFalse(TEXT("Carried item disables physics"), Body->IsSimulatingPhysics());
            }
            Step->ToggleSideGrip(0, 3, 145);
            TestTrue(TEXT("Same combination releases dial/pickup"), Interaction->GetGripMode(2) == EQuadGripMode::None);
            if (Kind == EQuadMechanismKind::Detachable)
            {
                TestNull(TEXT("Dropped pickup detaches from the foot"), Body->GetAttachParent());
                TestTrue(TEXT("Dropped pickup restores physics"), Body->IsSimulatingPhysics());
            }
        }
        Item->Destroy();
    }
    Step->InitializeFootSteps(Mesh);
    auto* Plate = World->SpawnActor<AQuadPressurePlate>();
    auto* Surface = Plate->FindComponentByClass<UBoxComponent>();
    const FVector Sole = Step->Legs[2].Contact;
    Plate->SetActorRotation(FQuat::FindBetweenNormals(FVector::UpVector, Step->Legs[2].Normal));
    Plate->SetActorLocation(Sole - Step->Legs[2].Normal * 4);
    FHitResult PlateHit(Plate, Surface, Sole, Step->Legs[2].Normal);
    Interaction->CommitContact(2, PlateHit);
    TestTrue(TEXT("Actual landing presses the pressure plate"), Plate->Pressed);
    Step->HandleDualButtonSide(0, FVector2D::ZeroVector, true, false);
    Step->ToggleSideGrip(0, 3, 145);
    TestTrue(TEXT("Contact-only object rejects grip"), Interaction->GetGripMode(2) == EQuadGripMode::None);
    Settle(0);
    TestTrue(TEXT("Rejected grab preserves pressure contact"), Plate->Pressed);
    Step->HandleDualButtonSide(0, FVector2D(0.5, 0), true, false);
    TestTrue(TEXT("Ordinary fallback remains planted while selector stays held"), Step->Phase == EQuadFootPhase::Planted);
    TestFalse(TEXT("Fallback consumes the landing-grab request"), Step->GripLandingSlot != INDEX_NONE);
    Interaction->LeaveContact(2);
    TestFalse(TEXT("Leaving pressure contact releases plate"), Plate->Pressed);
    Plate->Destroy();
    Step->InitializeFootSteps(Mesh);
    auto* Rear = Fixture(3, EQuadMechanismKind::Slider);
    Step->HandleDualButtonSide(0, FVector2D::ZeroVector, false, true);
    Step->ToggleSideGrip(0, 3, 145);
    Settle(0);
    TestTrue(TEXT("LT+L3 grabs the rear selected foot"), Interaction->GetGripMode(3) == EQuadGripMode::Anchored);
    Step->HandleDualButtonSide(0, FVector2D::ZeroVector, true, true);
    TestEqual(TEXT("Pressing LB cannot steal a still-held LT grip"), Step->DualDriveLeg[0], 3);
    Step->HandleDualButtonSide(0, FVector2D::ZeroVector, true, false);
    TestEqual(TEXT("After releasing LT, LB selects the other foot"), Step->ActiveLegID, 2);
    Step->HandleDualButtonSide(0, FVector2D::ZeroVector, false, false);
    TestFalse(TEXT("Released airborne selector cannot trigger grab"), Step->DualSelectorHeld[0]);
    Step->HandleDualButtonSide(0, FVector2D::ZeroVector, true, false);
    TestTrue(TEXT("Original selector can be held again during landing correction"), Step->DualSelectorHeld[0]);
    Step->InitializeFootSteps(Mesh);
    Rear->Destroy();
    Step->HandleDualButtonSide(0, FVector2D::ZeroVector, true, false);
    Step->Phase = EQuadFootPhase::Aiming;
    Step->bFootAirborne = true;
    Step->SwingPose.AddToTranslation(Step->LiftNormal * 30);
    const FTransform BeforeFailedLanding = Step->SwingPose;
    Step->ToggleSideGrip(0, 3, 145);
    TestTrue(TEXT("No support leaves airborne pose unchanged"), Step->SwingPose.Equals(BeforeFailedLanding));
    TestTrue(TEXT("No support keeps ordinary aiming"), Step->Phase == EQuadFootPhase::Aiming);
    TestEqual(TEXT("No support does not queue a future grab"), Step->GripLandingSlot, INDEX_NONE);
    auto* LaterSurface = Fixture(2, EQuadMechanismKind::Slider);
    Step->bDualAdvancing = true;
    Step->AdvanceSingleFoot(1.0f / 60.0f, 30, 140, 3, 145);
    Step->bDualAdvancing = false;
    TestTrue(TEXT("A later surface does not activate the failed press"), Step->Phase == EQuadFootPhase::Aiming
        && Interaction->GetGripMode(2) == EQuadGripMode::None);
    Step->ToggleSideGrip(0, 3, 145);
    Settle(0);
    TestTrue(TEXT("Fresh press after moving over a slider lands and grabs from the air"),
        Interaction->GetGripMode(2) == EQuadGripMode::Anchored);
    Interaction->ResetFeet(4);
    LaterSurface->Destroy();

    // Hold LB across real input frames: a plain floor must plant once and stay planted.
    Key(EKeys::Gamepad_LeftThumbstick, false);
    Key(EKeys::Gamepad_LeftShoulder, false);
    Step->InitializeFootSteps(Mesh);
    Frame();
    auto* Floor = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Floor);
    Floor->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(80, 80, 5));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->RegisterComponent();
    const FVector Up = Step->Legs[2].Normal;
    Floor->SetActorRotation(FQuat::FindBetweenNormals(FVector::UpVector, Up));
    Floor->SetActorLocation(Step->Legs[2].Contact - Up * 5);
    auto TickInput = [&]()
    {
        PC->PlayerInput->ProcessInputStack(EmptyStack, 1.f / 60, false);
        Step->AdvanceDualFeet(1.f / 60, 30, 140, 3, 145);
    };
    Key(EKeys::Gamepad_LeftShoulder, true);
    for (int32 i = 0; i < 60; ++i) TickInput();
    TestTrue(TEXT("LB lifts before floor test"), Step->Phase == EQuadFootPhase::Aiming);
    Key(EKeys::Gamepad_LeftThumbstick, true);
    TickInput();
    Key(EKeys::Gamepad_LeftThumbstick, false);
    for (int32 i = 0; i < 60; ++i) TickInput();
    TestTrue(TEXT("Click over plain ground stays planted with LB held"),
        Step->Phase == EQuadFootPhase::Planted && Interaction->Feet[2].bContact
        && Interaction->Feet[2].Contact.Hit.GetComponent() == Box && Interaction->GetGripMode(2) == EQuadGripMode::None);
    Key(EKeys::Gamepad_LeftShoulder, false);
    TickInput();
    Key(EKeys::Gamepad_LeftShoulder, true);
    for (int32 i = 0; i < 60; ++i) TickInput();
    TestTrue(TEXT("Repressing LB lifts normally after ordinary landing"), Step->Phase == EQuadFootPhase::Aiming);

    // Only the left foot has a floor. Both swings must settle independently without a controller.
    Step->SwapDualState();
    Step->HandleDualButtonSide(1, FVector2D::ZeroVector, true, false);
    Step->Phase = EQuadFootPhase::Aiming;
    Step->bFootAirborne = true;
    Step->SwingPose.AddToTranslation(Step->LiftNormal * 30);
    const FTransform Unsupported = Step->SwingPose;
    Step->SwapDualState();
    PC->UnPossess();
    Step->BeginParking();
    for (int32 i=0; i<120; ++i) Step->AdvanceDualFeet(1.f/60, 30, 140, 3, 145);
    TestTrue(TEXT("Supported foot plants while Otto controls input"), Step->Phase == EQuadFootPhase::Planted);
    TestTrue(TEXT("Unsupported foot stays suspended without retries"), !Step->bParking[1]
        && Step->OtherSwing.Phase == EQuadFootPhase::Aiming && Step->OtherSwing.SwingPose.Equals(Unsupported));
    PC->Possess(Robot);
    Step->EndParking();
    Step->SwapDualState();
    Step->HandleDualButtonSide(1, FVector2D::ZeroVector, false, false);
    TestFalse(TEXT("No implicit retry after returning to mech"), Step->bControlLandingRequested);
    Step->HandleDualButtonSide(1, FVector2D(0.9,0), true, false);
    TestTrue(TEXT("Repossessed foot can aim again"), !Step->AimInput.IsNearlyZero());
    Step->SwapDualState();
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}

#endif
