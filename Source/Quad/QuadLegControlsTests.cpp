#if WITH_DEV_AUTOMATION_TESTS

#include "QuadFootStepComponent.h"
#include "QuadFootInteractionComponent.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Math/RotationMatrix.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadLegControlsTest, "Quad.Controls.LegModes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuadLegControlsTest::RunTest(const FString& Parameters)
{
	auto MakeStep = []()
	{
		auto* Step = NewObject<UQuadFootStepComponent>();
		Step->Legs.SetNum(4);
		for (auto& Leg : Step->Legs)
		{
			Leg.Planted = FTransform::Identity;
			Leg.Normal = FVector::UpVector;
			Leg.FootToContact = FQuat::Identity;
		}
		return Step;
	};
	auto Airborne = [](UQuadFootStepComponent* Step, EQuadFootPhase Phase = EQuadFootPhase::Aiming)
	{
		Step->Phase = Phase;
		Step->bFootAirborne = true;
	};
	auto Land = [](UQuadFootStepComponent* Step)
	{
		Step->Phase = EQuadFootPhase::Planted;
		Step->ActiveLegID = INDEX_NONE;
		Step->bFootAirborne = false;
		Step->ProcessControlRequests();
	};

	auto* Direct = MakeStep();
	Direct->CycleControlMode();
	Direct->ProcessControlRequests();
	TestTrue(TEXT("First cycle enables direct buttons"), Direct->ControlMode == EQuadLegControlMode::DirectButtons);
	Direct->HandleLegControlButton(0, true);
	Direct->ProcessControlRequests();
	TestEqual(TEXT("Direct request selects LU"), Direct->GetActiveLegID(), 0);
	Airborne(Direct, EQuadFootPhase::Raising);
	Direct->HandleLegControlButton(3, true);
	Direct->ProcessControlRequests();
	TestEqual(TEXT("No new leg lifts while the old leg is airborne"), Direct->GetActiveLegID(), 0);
	TestTrue(TEXT("Landing request survives the airborne Raising phase"), Direct->bControlLandingRequested);
	Direct->HandleLegControlButton(0, false);
	TestEqual(TEXT("Releasing the old button preserves the target"), Direct->PendingLegID, 3);
	Airborne(Direct);
	Direct->CandidateValid = false;
	Direct->ProcessControlRequests();
	Direct->ConfirmRequested = false; // A substep may consume an invalid candidate.
	Direct->ProcessControlRequests();
	TestTrue(TEXT("Invalid landing is retried"), Direct->ConfirmRequested && Direct->bControlLandingRequested);
	Land(Direct);
	TestEqual(TEXT("The latest target lifts after landing"), Direct->GetActiveLegID(), 3);
	Airborne(Direct);
	Direct->HandleLegControlButton(3, false);
	Direct->ProcessControlRequests();
	Land(Direct);
	TestEqual(TEXT("Releasing the controlling button plants without relifting"), Direct->GetActiveLegID(), INDEX_NONE);

	Direct->HandleLegControlButton(1, true);
	Direct->ProcessControlRequests();
	Airborne(Direct);
	Direct->HandleLegControlButton(2, true);
	Direct->HandleLegControlButton(2, false);
	TestEqual(TEXT("Releasing a pending target cancels its lift"), Direct->PendingLegID, INDEX_NONE);
	Land(Direct);
	TestEqual(TEXT("The old held button does not regain control"), Direct->GetActiveLegID(), INDEX_NONE);

	Direct->HandleLegControlButton(2, true);
	Direct->ProcessControlRequests();
	Direct->HandleLegControlButton(2, false);
	Direct->ProcessControlRequests();
	TestTrue(TEXT("A quick tap before takeoff cancels safely"), Direct->Phase == EQuadFootPhase::Planted);
	TestEqual(TEXT("Quick tap leaves no selected airborne leg"), Direct->GetActiveLegID(), INDEX_NONE);
	Direct->RequestFootSelection(0);
	TestEqual(TEXT("The left-stick Blueprint cannot select in direct mode"), Direct->GetActiveLegID(), INDEX_NONE);

	auto* Sequence = MakeStep();
	Sequence->CycleControlMode();
	Sequence->CycleControlMode();
	Sequence->ProcessControlRequests();
	TestTrue(TEXT("Repeated mode presses advance the pending mode"), Sequence->ControlMode == EQuadLegControlMode::Sequential);
	TestEqual(TEXT("Entering sequential mode does not lift a leg"), Sequence->GetActiveLegID(), INDEX_NONE);
	Sequence->HandleLegControlButton(2, true);
	Sequence->ProcessControlRequests();
	TestEqual(TEXT("First RB goes clockwise from LU to RU"), Sequence->GetActiveLegID(), 3);
	Airborne(Sequence);
	Sequence->ConfirmFootPlacement();
	TestFalse(TEXT("Legacy RB confirmation is ignored in sequential mode"), Sequence->ConfirmRequested);
	Sequence->HandleLegControlButton(2, true);
	Sequence->HandleLegControlButton(2, true);
	TestEqual(TEXT("Repeated RB updates the destination, skipping intermediate legs"), Sequence->PendingLegID, 1);
	Sequence->HandleLegControlButton(1, true);
	TestEqual(TEXT("LB reverses from the pending target"), Sequence->PendingLegID, 2);
	Land(Sequence);
	TestEqual(TEXT("Only the final target lifts"), Sequence->GetActiveLegID(), 2);
	Airborne(Sequence);
	Sequence->HandleLegControlButton(1, true);
	Sequence->HandleLegControlButton(3, true);
	TestEqual(TEXT("RT cancels a pending selection"), Sequence->PendingLegID, INDEX_NONE);
	Land(Sequence);
	TestEqual(TEXT("RT leaves all ordinary feet planted"), Sequence->GetActiveLegID(), INDEX_NONE);
	Sequence->HandleLegControlButton(2, true);
	Sequence->ProcessControlRequests();
	TestEqual(TEXT("After RT, RB continues from the last controlled leg"), Sequence->GetActiveLegID(), 1);
	Airborne(Sequence);
	Sequence->CycleControlMode();
	Sequence->ProcessControlRequests();
	TestTrue(TEXT("Mode stays sequential until the foot lands"), Sequence->ControlMode == EQuadLegControlMode::Sequential);
	TestTrue(TEXT("Status exposes the pending mode"), Sequence->GetControlModeLabel().Contains(TEXT("Land first")));
	Land(Sequence);
	TestTrue(TEXT("Third cycle enters alternating sticks"), Sequence->ControlMode == EQuadLegControlMode::AlternatingSticks);
	Sequence->CycleControlMode();
	Sequence->ProcessControlRequests();
	TestTrue(TEXT("Fourth cycle enters trigger variant"), Sequence->ControlMode == EQuadLegControlMode::AlternatingTriggers);
    Sequence->CycleControlMode();
    Sequence->ProcessControlRequests();
    TestTrue(TEXT("Fifth cycle enters heading-relative mode"), Sequence->ControlMode == EQuadLegControlMode::HeadingRelativeTriggers);
    Sequence->CycleControlMode();
    Sequence->ProcessControlRequests();
    TestTrue(TEXT("Sixth cycle enters dual stick selection"), Sequence->ControlMode == EQuadLegControlMode::DualStickSelect);
    Sequence->CycleControlMode();
    Sequence->ProcessControlRequests();
    TestTrue(TEXT("Seventh cycle enters dual direct buttons"), Sequence->ControlMode == EQuadLegControlMode::DualDirectButtons);
    Sequence->CycleControlMode(); Sequence->ProcessControlRequests();
    TestTrue(TEXT("Eighth cycle enters dual directional sticks"), Sequence->ControlMode == EQuadLegControlMode::DualDirectionalSticks);
    Sequence->CycleControlMode(); Sequence->ProcessControlRequests();
    TestTrue(TEXT("Ninth cycle returns to left stick"), Sequence->ControlMode == EQuadLegControlMode::LeftStick);
	Sequence->RequestFootSelection(1);
	TestEqual(TEXT("Legacy selection works again, including the same previous ID"), Sequence->GetActiveLegID(), 1);

	auto* Grip = MakeStep();
	Grip->Interaction = NewObject<UQuadFootInteractionComponent>();
	Grip->Interaction->Feet.SetNum(4);
	Grip->Interaction->Feet[0].GripMode = EQuadGripMode::Anchored;
	Grip->ControlMode = EQuadLegControlMode::DirectButtons;
	Grip->HandleLegControlButton(0, true);
	Grip->ProcessControlRequests();
	TestEqual(TEXT("Selecting a gripped leg only changes focus"), Grip->GetActiveLegID(), 0);
	TestTrue(TEXT("Gripped leg stays planted in the swing state machine"), Grip->Phase == EQuadFootPhase::Planted);
	Grip->HandleLegControlButton(0, false);
	Grip->ProcessControlRequests();
	Grip->CycleControlMode();
	Grip->ProcessControlRequests();
	TestTrue(TEXT("Button release and mode change preserve grip"), Grip->Interaction->Feet[0].GripMode == EQuadGripMode::Anchored);

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	World->DeltaTimeSeconds = 1.0f / 60.0f;
	APawn* Pawn = World->SpawnActor<APawn>();
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Pawn);
	PC->PlayerInput = NewObject<UEnhancedPlayerInput>(PC);
	auto* Raw = NewObject<UQuadFootStepComponent>(Pawn);
	Raw->Legs = MakeStep()->Legs;
	Raw->bShowControlMode = false;
	auto Poll = [&]()
	{
		const TArray<UInputComponent*> Stack;
		PC->PlayerInput->ProcessInputStack(Stack, 1.0f / 60.0f, false);
		Raw->PollControlInput();
		Raw->ProcessControlRequests();
	};
	auto Key = [&](const FKey& KeyCode, bool bDown)
	{
		PC->InputKey(FInputKeyParams(KeyCode, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0));
		Poll();
	};
	auto Trigger = [&](float Value)
	{
		PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftTriggerAxis, Value, 1.0f / 60.0f, 1));
		Poll();
	};
	Key(EKeys::Tab, true);
	TestTrue(TEXT("Raw Tab enters direct mode"), Raw->ControlMode == EQuadLegControlMode::DirectButtons);
	Poll();
	TestTrue(TEXT("Holding Tab does not repeat mode changes"), Raw->ControlMode == EQuadLegControlMode::DirectButtons);
	Key(EKeys::Tab, false);
	Trigger(0.1f);
	TestEqual(TEXT("Trigger below threshold does not lift"), Raw->GetActiveLegID(), INDEX_NONE);
	Trigger(0.7f);
	TestEqual(TEXT("Raw LT axis lifts RU above the threshold"), Raw->GetActiveLegID(), 3);
	Airborne(Raw, EQuadFootPhase::Raising);
	Trigger(0.0f);
	TestTrue(TEXT("Raw LT release requests landing during takeoff"), Raw->bControlLandingRequested);
	Land(Raw);
	Key(EKeys::Gamepad_LeftShoulder, true);
	TestEqual(TEXT("Raw LB selects RD after swapping left/right"), Raw->GetActiveLegID(), 2);
	Key(EKeys::Gamepad_LeftShoulder, false);
	Key(EKeys::Gamepad_RightShoulder, true);
	TestEqual(TEXT("Raw RB selects LD after swapping left/right"), Raw->GetActiveLegID(), 1);
	Key(EKeys::Gamepad_RightShoulder, false);
	PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightTriggerAxis, 0.7, 1.0f / 60.0f, 1));
	Poll();
	TestEqual(TEXT("Raw RT selects LU after swapping left/right"), Raw->GetActiveLegID(), 0);
	PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightTriggerAxis, 0.0, 1.0f / 60.0f, 1));
	Poll();
	Key(EKeys::Gamepad_DPad_Up, true);
	TestTrue(TEXT("Raw D-pad Up enters sequential mode"), Raw->ControlMode == EQuadLegControlMode::Sequential);
	Key(EKeys::Gamepad_DPad_Up, false);
	Key(EKeys::Gamepad_RightShoulder, true);
	TestEqual(TEXT("Raw RB still selects the clockwise leg in sequential mode"), Raw->GetActiveLegID(), 3);
	    Land(Raw);
    Raw->ControlMode = EQuadLegControlMode::AlternatingSticks;
    Key(EKeys::Gamepad_LeftThumbstick, true);
    TestEqual(TEXT("L3 first selects left front"), Raw->GetActiveLegID(), 3);
    Airborne(Raw);
    Key(EKeys::Gamepad_RightThumbstick, true);
    TestEqual(TEXT("Other side cannot lift while busy"), Raw->GetActiveLegID(), 3);
    Key(EKeys::Gamepad_RightThumbstick, false);
    Key(EKeys::Gamepad_LeftThumbstick, false);
    TestTrue(TEXT("L3 release requests landing"), Raw->bControlLandingRequested);
    Land(Raw);
    Key(EKeys::Gamepad_LeftThumbstick, true);
    TestEqual(TEXT("L3 alternates to left rear"), Raw->GetActiveLegID(), 2);    PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX, 0.75, 1.0f / 60.0f, 1));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftY, 0.75, 1.0f / 60.0f, 1));
    Poll();
    TestTrue(TEXT("Left stick retains its working axes"), Raw->AimInput.X > 0 && Raw->AimInput.Y > 0);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX, 0.0, 1.0f / 60.0f, 1));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftY, 0.0, 1.0f / 60.0f, 1));
    Poll();
    Key(EKeys::Gamepad_LeftThumbstick, false);
    Land(Raw);
    Key(EKeys::Gamepad_RightThumbstick, true);
    TestEqual(TEXT("R3 first selects right front independently"), Raw->GetActiveLegID(), 0);
    Key(EKeys::Gamepad_RightThumbstick, false);
    Land(Raw);
    Key(EKeys::Gamepad_RightThumbstick, true);
    TestEqual(TEXT("R3 alternates to right rear"), Raw->GetActiveLegID(), 1);
    Airborne(Raw);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightX, 0.75, 1.0f / 60.0f, 1));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightY, 0.75, 1.0f / 60.0f, 1));
    Poll();
    TestTrue(TEXT("Right stick keeps vertical correction with positive horizontal axis"), Raw->AimInput.X > 0 && Raw->AimInput.Y < 0);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightX, 0.0, 1.0f / 60.0f, 1));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightY, 0.0, 1.0f / 60.0f, 1));
    Poll();
    Raw->SetFootAimInput(FVector2D(1, 1));
    TestTrue(TEXT("Legacy Blueprint aim cannot override fourth mode"), Raw->AimInput.IsNearlyZero());
    Key(EKeys::Gamepad_RightThumbstick, false);
    Land(Raw);
	    Raw->ControlMode = EQuadLegControlMode::AlternatingTriggers;
    Raw->NextSideLeg[0] = 3; Raw->NextSideLeg[1] = 0;
    Poll();
    Key(EKeys::Gamepad_LeftThumbstick, true);
    TestEqual(TEXT("L3 does not lift in trigger variant"), Raw->GetActiveLegID(), INDEX_NONE);
    Key(EKeys::Gamepad_LeftThumbstick, false);
    Trigger(0.1f);
    TestEqual(TEXT("LT below threshold does not lift"), Raw->GetActiveLegID(), INDEX_NONE);
    Trigger(0.8f);
    TestEqual(TEXT("LT lifts left front"), Raw->GetActiveLegID(), 3);
    Airborne(Raw);
    Trigger(0.0f);
    TestTrue(TEXT("LT release requests landing"), Raw->bControlLandingRequested);
    Land(Raw);
    Trigger(0.8f);
    TestEqual(TEXT("LT alternates to left rear"), Raw->GetActiveLegID(), 2);
    Trigger(0.0f);
    Land(Raw);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightTriggerAxis, 0.8, 1.0f / 60.0f, 1));
    Poll();
    TestEqual(TEXT("RT lifts right front independently"), Raw->GetActiveLegID(), 0);
    Airborne(Raw);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightX, 0.75, 1.0f / 60.0f, 1));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightY, 0.75, 1.0f / 60.0f, 1));
    Poll();
    TestTrue(TEXT("Trigger variant preserves corrected right-stick axes"), Raw->AimInput.X > 0 && Raw->AimInput.Y < 0);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightTriggerAxis, 0.0, 1.0f / 60.0f, 1));
    Poll();
    TestTrue(TEXT("RT release requests landing"), Raw->bControlLandingRequested);
    Land(Raw);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightTriggerAxis, 0.8, 1.0f / 60.0f, 1));
    Poll();
    TestEqual(TEXT("RT alternates to right rear"), Raw->GetActiveLegID(), 1);
        TestEqual(TEXT("Exactly positive 45 stays unchanged"), Raw->HeadingQuarter(45), 0);
    TestEqual(TEXT("Exactly negative 45 stays unchanged"), Raw->HeadingQuarter(-45), 0);
    TestEqual(TEXT("Positive boundary crossed"), Raw->HeadingQuarter(45.1f), 1);
    TestEqual(TEXT("Negative boundary crossed"), Raw->HeadingQuarter(-45.1f), -1);
    TestEqual(TEXT("Exactly 135 retains first turn"), Raw->HeadingQuarter(135), 1);
    TestEqual(TEXT("Past 135 takes second turn"), Raw->HeadingQuarter(135.1f), 2);
    TestEqual(TEXT("Full revolution restores mapping"), Raw->HeadingQuarter(360), 0);
    const int32 Original[] = {3, 0, 1, 2};
    for (int32 Turn = -2; Turn <= 2; ++Turn)
    {
        Raw->HeadingTurn = Turn;
        for (int32 Slot = 0; Slot < 4; ++Slot)
            TestEqual(TEXT("Heading remaps all four logical slots"), Raw->ResolveHeadingLeg(Slot), Original[(Slot + Turn + 4) % 4]);
    }
    Land(Raw);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightTriggerAxis, 0.0, 1.0f / 60.0f, 1));
    Poll();
    Land(Raw);
    Raw->ControlMode = EQuadLegControlMode::HeadingRelativeTriggers;
    Raw->HeadingTurn = 1;
    Raw->NextHeadingSlot[0] = 0;
    Trigger(0.8f);
    TestEqual(TEXT("Positive body turn compensates with opposite slot rotation"), Raw->GetActiveLegID(), 0);
    Airborne(Raw);
    Raw->HeadingTurn = -1;
    TestEqual(TEXT("Midair heading changes do not replace active foot"), Raw->GetActiveLegID(), 0);
    Trigger(0.0f);
    TestEqual(TEXT("Released foot retains its controlling side"), Raw->ControllingSide, 0);
    TestTrue(TEXT("Heading mode release requests landing"), Raw->bControlLandingRequested);
        auto* Dual = MakeStep();
    Dual->ControlMode = EQuadLegControlMode::DualStickSelect;
    Dual->HandleDualSide(0, FVector2D(0, 0.1), false);
    TestEqual(TEXT("Centered stick does not select"), Dual->ActiveLegID, INDEX_NONE);
    Dual->HandleDualSide(0, FVector2D(0, -0.8), false);
    TestEqual(TEXT("Left up immediately selects logical left front"), Dual->ActiveLegID, 3);
    TestTrue(TEXT("Selection immediately supplies movement input"), !Dual->AimInput.IsNearlyZero());
    Airborne(Dual);
    Dual->SwingPose.SetLocation(FVector(100, 0, 50));
    Dual->HandleDualSide(0, FVector2D(0, -0.8), false);
    TestEqual(TEXT("Direction changes do not switch a selected foot"), Dual->ActiveLegID, 3);
    Dual->SwapDualState();
    Dual->HandleDualSide(1, FVector2D(0, -0.8), false);
    TestEqual(TEXT("Right down selects logical right rear independently"), Dual->ActiveLegID, 1);
    Airborne(Dual);
    Dual->SwingPose.SetLocation(FVector(-100, 0, 50));
    FTransform Target; FVector Contact, Normal; float Weight; bool Controlling;
    Dual->GetLegPose(3, Target, Contact, Normal, Weight, Controlling);
    TestTrue(TEXT("Other airborne foot is exposed to IK and excluded from support"), Controlling && Weight == 0 && Target.GetLocation().Equals(FVector(100, 0, 50)));
    Dual->HandleDualSide(1, FVector2D::ZeroVector, true);
    TestTrue(TEXT("Right trigger plants only right state"), Dual->bControlLandingRequested && !Dual->OtherSwing.bControlLandingRequested);
    Dual->SwapDualState();
    TestEqual(TEXT("Left foot remains active while right is planting"), Dual->ActiveLegID, 3);
    TestTrue(TEXT("Right landing state survives switching evaluation"), Dual->OtherSwing.bControlLandingRequested);
    Dual->HandleDualSide(0, FVector2D::ZeroVector, false);
    TestTrue(TEXT("Stick center stops motion without landing"), Dual->AimInput.IsNearlyZero() && !Dual->bControlLandingRequested);
    Dual->Phase = EQuadFootPhase::Planted; Dual->ActiveLegID = INDEX_NONE; Dual->bFootAirborne = false;
    Dual->HandleDualSide(0, FVector2D::ZeroVector, false);
    TestEqual(TEXT("Centered after landing stays idle"), Dual->ActiveLegID, INDEX_NONE);
    Dual->HandleDualSide(0, FVector2D(0, -0.8), false);
    TestEqual(TEXT("Held upper region reselects after landing"), Dual->ActiveLegID, 3);
    Dual->Phase = EQuadFootPhase::Planted; Dual->ActiveLegID = INDEX_NONE;
        Dual->HeadingTurn = 0;
    Dual->HandleDualSide(0, FVector2D(0, 0.8), false);
    TestEqual(TEXT("Opposite left-stick selection picks left rear"), Dual->ActiveLegID, 2);
    Dual->Phase = EQuadFootPhase::Planted; Dual->ActiveLegID = INDEX_NONE;
    Dual->HeadingTurn = 2;
    Dual->HandleDualSide(0, FVector2D(0, -0.8), false);
    TestEqual(TEXT("Remap cannot steal the other side's currently active physical foot"), Dual->ActiveLegID, INDEX_NONE);
        auto* Buttons = MakeStep();
    Buttons->ControlMode = EQuadLegControlMode::DualDirectButtons;
    Buttons->HandleDualButtonSide(0, FVector2D::ZeroVector, true, false);
    TestEqual(TEXT("LB selects corrected upper left foot"), Buttons->ActiveLegID, 2);
    Airborne(Buttons);
    Buttons->SwapDualState();
    Buttons->HandleDualButtonSide(1, FVector2D::ZeroVector, false, true);
    TestEqual(TEXT("RT selects corrected lower right foot simultaneously"), Buttons->ActiveLegID, 0);
    Airborne(Buttons);
    Buttons->HandleDualButtonSide(1, FVector2D::ZeroVector, true, false);
    TestTrue(TEXT("Switching buttons first lands old right foot"), Buttons->bControlLandingRequested && Buttons->ActiveLegID == 0);
    Land(Buttons);
    Buttons->HandleDualButtonSide(1, FVector2D::ZeroVector, true, false);
    TestEqual(TEXT("RB selects corrected upper right foot after landing"), Buttons->ActiveLegID, 1);
    Buttons->SwapDualState();
    Buttons->HandleDualButtonSide(0, FVector2D::ZeroVector, false, false);
    TestTrue(TEXT("LB release requests only left landing"), Buttons->bControlLandingRequested && !Buttons->OtherSwing.bControlLandingRequested);
    Land(Buttons);
    Buttons->HandleDualButtonSide(0, FVector2D::ZeroVector, false, true);
    TestEqual(TEXT("LT selects corrected lower left foot"), Buttons->ActiveLegID, 3);
        auto* Follow = MakeStep();
    Follow->ControlMode = EQuadLegControlMode::DualDirectButtons;
    const FVector Corners[] = {FVector(100,100,0), FVector(-100,100,0), FVector(-100,-100,0), FVector(100,-100,0)};
    for (int32 i=0; i<4; ++i)
    {
        Follow->Legs[i].Contact = Corners[i];
        Follow->Legs[i].NominalContact = Corners[i];
        Follow->Legs[i].LocalSole = FVector::ZeroVector;
    }
    const FTransform Body(FQuat::Identity, FVector(0,0,100));
    FTransform DesiredBody;
    TestTrue(TEXT("Mode8 initial four-foot fit is valid"), Follow->BuildMode8BodyTarget(Body, DesiredBody));
    TestTrue(TEXT("Entering mode8 preserves existing body height"), DesiredBody.GetLocation().Equals(Body.GetLocation(), 0.01));
    Follow->ActiveLegID = 3; Follow->bFootAirborne = true;
    Follow->AimStartSole = Corners[3]; Follow->BodyFollowStartSole = Corners[3]; Follow->LiftNormal = FVector::UpVector;
    Follow->SwingPose.SetLocation(Corners[3] + FVector(40,0,50));
    Follow->BuildMode8BodyTarget(Body, DesiredBody);
    TestTrue(TEXT("Left swing contributes one quarter planar movement"), FMath::IsNearlyEqual(DesiredBody.GetLocation().X, 10.0, 0.01));
    const FVector LeftResult = DesiredBody.GetLocation();
    Follow->SwapDualState();
    Follow->BuildMode8BodyTarget(Body, DesiredBody);
    TestTrue(TEXT("Right-state swing has identical body contribution"), DesiredBody.GetLocation().Equals(LeftResult,0.01));
    Follow->ActiveLegID = 0; Follow->bFootAirborne = true;
    Follow->AimStartSole = Corners[0]; Follow->BodyFollowStartSole = Corners[0]; Follow->LiftNormal = FVector::UpVector;
    Follow->SwingPose.SetLocation(Corners[0] + FVector(40,0,80));
    Follow->BuildMode8BodyTarget(Body, DesiredBody);
    TestTrue(TEXT("Two airborne feet contribute continuously, no freeze"), FMath::IsNearlyEqual(DesiredBody.GetLocation().X,20.0,0.01));
    TestTrue(TEXT("Lift height does not pull the torso upward"), FMath::IsNearlyEqual(DesiredBody.GetLocation().Z,100.0,0.01));
    Follow->SwingPose.SetLocation(Corners[0] + FVector(-40,0,80));
    Follow->BuildMode8BodyTarget(Body, DesiredBody);
    TestTrue(TEXT("Opposing planar movements cancel body translation"), FMath::IsNearlyZero(DesiredBody.GetLocation().X,0.01));
        auto* Start = MakeStep();
    Start->ControlMode = EQuadLegControlMode::DualDirectButtons;
    Start->Legs[3].LocalSole = FVector(2,3,-10);
    Start->Legs[3].Planted.SetLocation(FVector(500,-300,80));
    Start->AimStartSole = FVector(-9000,8000,1000);
    Start->BodyFollowStartSole = FVector(7000,6000,5000);
    Start->BeginFootSelection(3);
    TestTrue(TEXT("Every selection resets body-follow origin to current sole, ignoring stale aim state"),
        Start->BodyFollowStartSole.Equals(Start->SwingPose.TransformPosition(Start->Legs[3].LocalSole)));
    Follow->AimStartSole = FVector(99999,99999,99999);
    Follow->OtherSwing.AimStartSole = FVector(-99999,-99999,-99999);
    Follow->BuildMode8BodyTarget(Body, DesiredBody);
    TestTrue(TEXT("Lift-finish aim rebase cannot jump mode8 body follow"), FMath::IsNearlyZero(DesiredBody.GetLocation().X,0.01));
    for (const FVector TerrainNormal : {FVector::UpVector, FVector::ForwardVector})
    {
        auto* TerrainFollow = MakeStep();
        TerrainFollow->ControlMode = EQuadLegControlMode::DualDirectionalSticks;
        const FQuat Frame = FQuat::FindBetweenNormals(FVector::UpVector, TerrainNormal);
        for (int32 i = 0; i < 4; ++i)
        {
            TerrainFollow->Legs[i].Contact = Frame.RotateVector(Corners[i]);
            TerrainFollow->Legs[i].NominalContact = Corners[i];
            TerrainFollow->Legs[i].Normal = TerrainNormal;
            TerrainFollow->Legs[i].LocalSole = FVector::ZeroVector;
        }
        const FTransform TerrainBody(Frame, TerrainNormal * 100);
        FTransform TerrainTarget;
        TerrainFollow->BuildMode8BodyTarget(TerrainBody, TerrainTarget);
        TerrainFollow->ActiveLegID = 0;
        TerrainFollow->bFootAirborne = true;
        TerrainFollow->LiftNormal = TerrainNormal;
        TerrainFollow->BodyFollowStartSole = TerrainFollow->Legs[0].Contact;
        TerrainFollow->SwingPose.SetLocation(TerrainFollow->Legs[0].Contact + TerrainNormal * 120);
        TerrainFollow->BuildMode8BodyTarget(TerrainBody, TerrainTarget);
        TestTrue(TEXT("Pure swing clearance and an unknown gap never raise the torso"), TerrainTarget.Equals(TerrainBody, .01));
        TerrainFollow->OtherSwing.ActiveLegID = 1;
        TerrainFollow->OtherSwing.bFootAirborne = true;
        TerrainFollow->OtherSwing.LiftNormal = TerrainNormal;
        TerrainFollow->OtherSwing.BodyFollowStartSole = TerrainFollow->Legs[1].Contact;
        TerrainFollow->OtherSwing.SwingPose.SetLocation(TerrainFollow->Legs[1].Contact + TerrainNormal * 120);
        TerrainFollow->TerrainBodyHeight = TerrainFollow->OtherSwing.TerrainBodyHeight = 90;
        TerrainFollow->BuildMode8BodyTarget(TerrainBody, TerrainTarget);
        const FTransform Anticipated = TerrainTarget;
        TestTrue(TEXT("Two feet approaching a 90cm step raise the torso before landing"),
            FVector::DotProduct(TerrainTarget.GetLocation(), TerrainNormal) > 110);
        TestTrue(TEXT("Parallel surface normals still fit the height difference as tilt"),
            FVector::DotProduct(TerrainTarget.GetUnitAxis(EAxis::Z), TerrainNormal) < .99);
        TestTrue(TEXT("The fitted stance retains reference clearance above the terrain plane"),
            FMath::IsNearlyEqual(FVector::DotProduct(TerrainTarget.GetLocation() - TerrainNormal * 45,
                TerrainTarget.GetUnitAxis(EAxis::Z)), 100.0, .01));
        TerrainFollow->SwingPose.AddToTranslation(TerrainNormal * 40);
        TerrainFollow->BuildMode8BodyTarget(TerrainBody, TerrainTarget);
        TestTrue(TEXT("Extra foot lift clearance does not change terrain adaptation"), TerrainTarget.Equals(Anticipated, .01));
        TerrainFollow->bFootAirborne = TerrainFollow->OtherSwing.bFootAirborne = false;
        TerrainFollow->Legs[0].Contact += TerrainNormal * 90;
        TerrainFollow->Legs[1].Contact += TerrainNormal * 90;
        TerrainFollow->BuildMode8BodyTarget(TerrainBody, TerrainTarget);
        TestTrue(TEXT("Landing preserves the anticipated torso target without a height jump"), TerrainTarget.Equals(Anticipated, .01));
        for (int32 i = 0; i < 4; ++i) TerrainFollow->Legs[i].Contact = Frame.RotateVector(Corners[i]) + TerrainNormal * 90;
        TerrainFollow->BuildMode8BodyTarget(TerrainBody, TerrainTarget);
        TestTrue(TEXT("Four feet on the raised surface follow its full height"),
            FMath::IsNearlyEqual(FVector::DotProduct(TerrainTarget.GetLocation(), TerrainNormal), 190.0, .01));
        TestTrue(TEXT("Four coplanar contacts restore a level stance"), TerrainTarget.GetUnitAxis(EAxis::Z).Equals(TerrainNormal, .01));
        for (int32 i = 0; i < 4; ++i) TerrainFollow->Legs[i].Contact = Frame.RotateVector(Corners[i]) - TerrainNormal * (i < 2 ? 90 : 0);
        TerrainFollow->BuildMode8BodyTarget(TerrainBody, TerrainTarget);
        TestTrue(TEXT("A descending pair also lowers and tilts the torso"),
            FVector::DotProduct(TerrainTarget.GetLocation(), TerrainNormal) < 90
            && FVector::DotProduct(TerrainTarget.GetUnitAxis(EAxis::Z), TerrainNormal) < .99);
    }
    auto* Directional = MakeStep();
    Directional->ControlMode = EQuadLegControlMode::DualDirectionalSticks;
    const auto DirectionAt = [](double ClockwiseAngle)
    {
        const double Radians = FMath::DegreesToRadians(135.0 - ClockwiseAngle);
        return FVector2D(FMath::Cos(Radians), FMath::Sin(Radians));
    };
    TestEqual(TEXT("Mode9 upper-left matches mode8 LB"), Directional->SelectDirectionalLeg(FVector2D(-1, 1), INDEX_NONE), 2);
    TestEqual(TEXT("Mode9 upper-right matches mode8 RB"), Directional->SelectDirectionalLeg(FVector2D(1, 1), INDEX_NONE), 1);
    TestEqual(TEXT("Mode9 lower-right matches mode8 RT"), Directional->SelectDirectionalLeg(FVector2D(1, -1), INDEX_NONE), 0);
    TestEqual(TEXT("Mode9 lower-left matches mode8 LT"), Directional->SelectDirectionalLeg(FVector2D(-1, -1), INDEX_NONE), 3);
    for (int32 Turn = -2; Turn <= 2; ++Turn)
    {
        Directional->HeadingTurn = Turn;
        for (int32 ExcludedSlot = 0; ExcludedSlot < 4; ++ExcludedSlot)
        {
            int32 Counts[4] = {};
            const int32 ExcludedLeg = Directional->ResolveHeadingLeg(3 - ExcludedSlot);
            for (int32 Degree = 0; Degree < 360; ++Degree)
            {
                const int32 Leg = Directional->SelectDirectionalLeg(DirectionAt(Degree + 0.5), ExcludedLeg);
                ++Counts[Leg];
            }
            for (int32 Slot = 0; Slot < 4; ++Slot)
            {
                const int32 Expected = Slot == ExcludedSlot ? 0 : (Slot == (ExcludedSlot + 2) % 4 ? 90 : 135);
                TestEqual(TEXT("Every excluded slot and heading preserves 0/135/90/135 sectors"),
                    Counts[Directional->ResolveHeadingLeg(3 - Slot)], Expected);
            }
            TestEqual(TEXT("Excluded-sector midline assigns clockwise"),
                Directional->SelectDirectionalLeg(DirectionAt(ExcludedSlot * 90.0), ExcludedLeg),
                Directional->ResolveHeadingLeg(3 - (ExcludedSlot + 1) % 4));
        }
    }
    Directional->HeadingTurn = 0;
    TestEqual(TEXT("Four-sector boundary assigns clockwise"), Directional->SelectDirectionalLeg(DirectionAt(45), INDEX_NONE), 1);
    TestEqual(TEXT("Before boundary stays in original quadrant"), Directional->SelectDirectionalLeg(DirectionAt(44.99), INDEX_NONE), 2);
    TestEqual(TEXT("After boundary enters clockwise quadrant"), Directional->SelectDirectionalLeg(DirectionAt(45.01), INDEX_NONE), 1);
    Directional->HandleDirectionalSide(0, FVector2D(-0.8, 0.8), false);
    TestEqual(TEXT("Entering mode9 with held input cannot select"), Directional->ActiveLegID, INDEX_NONE);
    Directional->HandleDirectionalSide(0, FVector2D::ZeroVector, false);
    Directional->SwapDualState();
    Directional->HandleDirectionalSide(1, FVector2D::ZeroVector, false);
    Directional->HandleDirectionalSide(1, FVector2D(-0.8, -0.8), false);
    TestEqual(TEXT("Right receives initial quadrant first"), Directional->ActiveLegID, 2);
    TestTrue(TEXT("Selection supplies movement immediately"), !Directional->AimInput.IsNearlyZero());
    Directional->SwapDualState();
    Directional->HandleDirectionalSide(0, FVector2D(-0.8, 0.8), false);
    TestEqual(TEXT("Left falls back clockwise without stealing right reservation"), Directional->ActiveLegID, 1);
    TestEqual(TEXT("Right keeps its reserved foot during Raising"), Directional->OtherSwing.ActiveLegID, 2);
    Airborne(Directional);
    Directional->HandleDirectionalSide(0, FVector2D(0.8, -0.8), false);
    TestEqual(TEXT("Crossing sectors does not replace selected foot"), Directional->ActiveLegID, 1);
    Directional->HandleDirectionalSide(0, FVector2D::ZeroVector, false);
    TestTrue(TEXT("Center stops movement without landing or rearming"), Directional->AimInput.IsNearlyZero()
        && !Directional->bControlLandingRequested && !Directional->DirectionalSelectionArmed[0]);
    Directional->HandleDirectionalSide(0, FVector2D(0.8, -0.8), true);
    Directional->ProcessControlRequests();
    TestTrue(TEXT("LB requests only left landing and preserves invalid landing retry"), Directional->bControlLandingRequested
        && Directional->ConfirmRequested && !Directional->OtherSwing.bControlLandingRequested);
    Land(Directional);
    Directional->HandleDirectionalSide(0, FVector2D(0.8, -0.8), false);
    TestEqual(TEXT("Held stick cannot relift after landing"), Directional->ActiveLegID, INDEX_NONE);
    Directional->HandleDirectionalSide(0, FVector2D::ZeroVector, true);
    TestFalse(TEXT("Held landing key prevents rearming"), Directional->DirectionalSelectionArmed[0]);
    Directional->HandleDirectionalSide(0, FVector2D::ZeroVector, false);
    Directional->HandleDirectionalSide(0, FVector2D(0.2, 0), false);
    TestEqual(TEXT("Selection requires radial magnitude 0.35"), Directional->ActiveLegID, INDEX_NONE);
    Directional->HandleDirectionalSide(0, FVector2D(0.8, -0.8), false);
    TestEqual(TEXT("Center then fresh push selects another quadrant"), Directional->ActiveLegID, 0);
    Airborne(Directional);
    Directional->SwapDualState();
    Airborne(Directional);
    Directional->HandleDirectionalSide(1, FVector2D::ZeroVector, true);
    TestTrue(TEXT("RB requests right landing independently"), Directional->bControlLandingRequested
        && !Directional->OtherSwing.bControlLandingRequested);
    Directional->SwapDualState();
    Directional->HeadingTurn = 2;
    TestEqual(TEXT("Turning while active preserves left ownership"), Directional->ActiveLegID, 0);
    Directional->CycleControlMode();
    Directional->HandleDirectionalSide(0, FVector2D::ZeroVector, false);
    TestTrue(TEXT("Mode switch requests landing of the active side"), Directional->bControlLandingRequested);
    Land(Directional);
    Directional->HandleDirectionalSide(0, FVector2D(-0.8, 0.8), false);
    TestEqual(TEXT("Pending mode change prevents new selection"), Directional->ActiveLegID, INDEX_NONE);
    TestTrue(TEXT("Mode9 waits for both feet before switching"), Directional->bControlModeChangePending);
    Directional->OtherSwing.Phase = EQuadFootPhase::Planted;
    Directional->ProcessControlRequests();
    TestTrue(TEXT("Mode9 wraps to mode1 when both feet land"), Directional->ControlMode == EQuadLegControlMode::LeftStick);

    PC->PlayerInput = NewObject<UEnhancedPlayerInput>(PC);
    auto* RawDirectional = NewObject<UQuadFootStepComponent>(Pawn);
    RawDirectional->Legs = MakeStep()->Legs;
    RawDirectional->ControlMode = EQuadLegControlMode::DualDirectionalSticks;
    RawDirectional->bShowControlMode = false;
    RawDirectional->AdvanceDualFeet(0, 30, 140, 3, 145);
    const FKey AxisKeys[] = {EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY};
    const double AxisValues[] = {-0.8, 0.8, -0.8, -0.8};
    for (int32 i = 0; i < 4; ++i) PC->InputKey(FInputKeyParams(AxisKeys[i], AxisValues[i], 1.0f / 60.0f, 1));
    const TArray<UInputComponent*> EmptyStack;
    PC->PlayerInput->ProcessInputStack(EmptyStack, 1.0f / 60.0f, false);
    RawDirectional->AdvanceDualFeet(0, 30, 140, 3, 145);
    TestEqual(TEXT("Actual frame dispatch gives right priority"), RawDirectional->OtherSwing.ActiveLegID, 2);
    TestEqual(TEXT("Actual frame dispatch reallocates left sector before animation"), RawDirectional->ActiveLegID, 1);
    TestTrue(TEXT("Both frame-dispatched feet immediately receive their own inputs"),
        !RawDirectional->AimInput.IsNearlyZero() && !RawDirectional->OtherSwing.AimInput.IsNearlyZero());
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftShoulder, IE_Pressed, 1.0));
    PC->PlayerInput->ProcessInputStack(EmptyStack, 1.0f / 60.0f, false);
    RawDirectional->AdvanceDualFeet(0, 30, 140, 3, 145);
    TestTrue(TEXT("Raw LB only requests left landing"), RawDirectional->bControlLandingRequested && !RawDirectional->OtherSwing.bControlLandingRequested);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Pressed, 1.0));
    PC->PlayerInput->ProcessInputStack(EmptyStack, 1.0f / 60.0f, false);
    RawDirectional->AdvanceDualFeet(0, 30, 140, 3, 145);
    TestTrue(TEXT("Raw RB independently requests right landing"), RawDirectional->OtherSwing.bControlLandingRequested);
    RawDirectional->RecoveryClearance = 8.0f;
    RawDirectional->StepUpClearance = 15.0f;
    RawDirectional->OtherSwing.RecoveryClearance = 30.0f;
    RawDirectional->OtherSwing.StepUpClearance = 25.0f;
    RawDirectional->TerrainBodyHeight = 90.0f;
    RawDirectional->OtherSwing.TerrainBodyHeight = -90.0f;
    RawDirectional->SwapDualState();
    TestEqual(TEXT("Right recovery clearance is independent"), RawDirectional->RecoveryClearance, 30.0f);
    TestEqual(TEXT("Right step-up clearance is independent"), RawDirectional->StepUpClearance, 25.0f);
    TestEqual(TEXT("Right terrain body height is independent"), RawDirectional->TerrainBodyHeight, -90.0f);
    RawDirectional->SwapDualState();
    TestEqual(TEXT("Left recovery clearance survives swapping"), RawDirectional->RecoveryClearance, 8.0f);
    TestEqual(TEXT("Left step-up clearance survives swapping"), RawDirectional->StepUpClearance, 15.0f);
    TestEqual(TEXT("Left terrain body height survives swapping"), RawDirectional->TerrainBodyHeight, 90.0f);

    UClass* RobotClass = LoadClass<APawn>(nullptr, TEXT("/Game/Blueprints/Quadguy/BP_QuadGuy.BP_QuadGuy_C"));
    if (TestNotNull(TEXT("Real robot Blueprint is available for mode9 integration"), RobotClass))
    {
        APawn* Robot = World->SpawnActor<APawn>(RobotClass);
        auto* Step = Robot->FindComponentByClass<UQuadFootStepComponent>();
        auto* Mesh = Robot->FindComponentByClass<USkeletalMeshComponent>();
        if (TestNotNull(TEXT("Real robot has the step component"), Step)
            && TestNotNull(TEXT("Real robot has the skeletal mesh"), Mesh)
            && TestTrue(TEXT("Real robot sockets initialize"), Step->InitializeFootSteps(Mesh)))
        {
            FVector Center = FVector::ZeroVector;
            for (const auto& Leg : Step->Legs) Center += Leg.Contact / Step->Legs.Num();
            const FVector SurfaceNormal = Step->Legs[0].Normal;
            AActor* Platform = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Platform);
            Platform->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(1000, 1000, 20));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Platform->SetActorLocationAndRotation(Center - SurfaceNormal * 20, FRotationMatrix::MakeFromZ(SurfaceNormal).Rotator());
            TestTrue(TEXT("Robot initializes contacts on real collision"), Step->InitializeFootSteps(Mesh));
            PC->Possess(Robot);
            PC->PlayerInput = NewObject<UEnhancedPlayerInput>(PC);
            Step->ControlMode = EQuadLegControlMode::DualDirectionalSticks;
            Step->bShowControlMode = false;
            FVector2D Sticks[2] = {};
            auto Frames = [&](int32 Count)
            {
                for (int32 Frame = 0; Frame < Count; ++Frame)
                {
                    const double Values[] = {Sticks[0].X, Sticks[0].Y, Sticks[1].X, Sticks[1].Y};
                    for (int32 i = 0; i < 4; ++i) PC->InputKey(FInputKeyParams(AxisKeys[i], Values[i], 1.0f / 60.0f, 1));
                    PC->PlayerInput->ProcessInputStack(EmptyStack, 1.0f / 60.0f, false);
                    Step->AdvanceFootStep(1.0f / 60.0f, 30, 140, 3, 145);
                    Mesh->SetWorldTransform(Step->ResolveFootBodyPose(Mesh->GetComponentTransform()));
                }
            };
            Frames(1);
            Sticks[0] = FVector2D(-0.5, 0.5); Sticks[1] = FVector2D(-0.5, -0.5);
            Frames(1);
            TestEqual(TEXT("Real robot assigns the right foot first"), Step->OtherSwing.ActiveLegID, 2);
            TestEqual(TEXT("Real robot assigns the left fallback foot"), Step->ActiveLegID, 1);
            Sticks[0] = Sticks[1] = FVector2D::ZeroVector;
            Frames(80);
            TestTrue(TEXT("Two real robot legs finish lifting together"), Step->Phase == EQuadFootPhase::Aiming
                && Step->OtherSwing.Phase == EQuadFootPhase::Aiming && Step->bFootAirborne && Step->OtherSwing.bFootAirborne);
            const FVector BodyBefore = Mesh->GetComponentLocation();
            Sticks[0] = FVector2D(0.45, 0); Sticks[1] = FVector2D(0.45, 0);
            Frames(12);
            TestTrue(TEXT("Real dual-foot motion continues moving the torso"),
                !Mesh->GetComponentLocation().Equals(BodyBefore, 0.1));
            Sticks[0] = Sticks[1] = FVector2D::ZeroVector;
            Frames(3);
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftShoulder, IE_Pressed, 1.0));
            Frames(80);
            TestTrue(TEXT("Real LB landing leaves right foot in control"), Step->Phase == EQuadFootPhase::Planted
                && Step->OtherSwing.Phase == EQuadFootPhase::Aiming && Step->OtherSwing.ActiveLegID == 2);
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Pressed, 1.0));
            Frames(80);
            TestTrue(TEXT("Real RB completes the other landing"), Step->Phase == EQuadFootPhase::Planted
                && Step->OtherSwing.Phase == EQuadFootPhase::Planted);
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftShoulder, IE_Released, 0.0));
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Released, 0.0));
            Sticks[0] = FVector2D(-0.5, 0.5);
            Frames(1);
            TestEqual(TEXT("Real landing needs a subsequent neutral frame before reselecting"), Step->ActiveLegID, INDEX_NONE);
            Sticks[0] = FVector2D::ZeroVector; Frames(1);
            Sticks[0] = FVector2D(-0.5, 0.5); Frames(1);
            TestEqual(TEXT("Real robot can reselect after recentering"), Step->ActiveLegID, 2);
            Sticks[0] = FVector2D::ZeroVector;
            Frames(80);
            Step->CycleControlMode();
            Frames(80);
            TestTrue(TEXT("Real mode switch lands before returning to mode1"), Step->ControlMode == EQuadLegControlMode::LeftStick
                && Step->Phase == EQuadFootPhase::Planted && Step->OtherSwing.Phase == EQuadFootPhase::Planted);
        }
    }

    // Captured from mode 8 stalled at the edge of Cube15 in the user's PIE scene.
    if (RobotClass)
    {
        APawn* Robot = World->SpawnActor<APawn>(RobotClass);
        auto* Mesh = Robot->FindComponentByClass<USkeletalMeshComponent>();
        auto* Step = Robot->FindComponentByClass<UQuadFootStepComponent>();
        Step->InitializeFootSteps(Mesh);
        Step->ControlMode = EQuadLegControlMode::DualDirectButtons;
        Step->bMode8BodyCalibrated = true;
        Step->Mode8BodyOffset = FVector::ZeroVector;
        const FTransform CapturedBody = FTransform(FQuat(0.41024639051625, -0.5876053410268353, -0.40218881292053754, 0.5697912082743074), FVector(131.66473961218202, -2286.7186702164317, 1021.9767760030438), FVector(1, 1, 1));
        Mesh->SetWorldTransform(CapturedBody);
        Step->Legs[0].HipLocal = FVector(-68.7500318504609, -68.74993126534159, 18.36421830972597);
        Step->Legs[0].NominalContact = FVector(-363.57238323423985, -365.2124180206667, -9.715281930124547);
        Step->Legs[0].Contact = FVector(82.84719848632812, -2460.8057497416917, 740.42205597443);
        Step->Legs[0].Normal = FVector(-1,0,0);
        Step->Legs[0].Planted = FTransform(FQuat(-0.27181992051432535, 0.6527743134109288, -0.2718202451525096, 0.6527736061512495), FVector(59.76719848632809, -2464.4253377841414, 735.195567439768), FVector(1, 0.999999880790714, 0.9999999403953552));
        Step->Legs[0].UpperLength = 240.00003051757867;
        Step->Legs[0].LowerLength = 249.999938964844;
        Step->Legs[1].HipLocal = FVector(-68.75000227883072, 68.7500687346001, 18.364089305770065);
        Step->Legs[1].NominalContact = FVector(-364.7810587698472, 364.5252090705733, -9.052492467990618);
        Step->Legs[1].Contact = FVector(112.84716796875, -2261.830351666273, 1436.2122037172091);
        Step->Legs[1].Normal = FVector(-1,0,0);
        Step->Legs[1].Planted = FTransform(FQuat(-0.06979655722876218, -0.7037347581798087, -0.07023698538671354, -0.7035286750463019), FVector(90.43716796874997, -2260.454521651575, 1430.3004280304417), FVector(1.0000001192092896, 1.0000001192092896, 0.9999998807907104));
        Step->Legs[1].UpperLength = 240.0804748535159;
        Step->Legs[1].LowerLength = 250.0000152587894;
        Step->Legs[2].HipLocal = FVector(68.75007401510203, 68.75000864534832, 18.36407797014789);
        Step->Legs[2].NominalContact = FVector(363.48243665304756, 365.29253896115586, 10.59357595346978);
        Step->Legs[2].Contact = FVector(112.84716796875, -2555.971013028521, 1467.4149210626945);
        Step->Legs[2].Normal = FVector(-1,0,0);
        Step->Legs[2].Planted = FTransform(FQuat(0.5000002595802533, 0.4999993672041756, -0.4999999642736578, -0.5000004089412774), FVector(90.07716796874999, -2549.713116968843, 1468.6947792213452), FVector(0.9999997615814351, 0.9999998211860728, 0.999999880790714));
        Step->Legs[2].UpperLength = 260.00000000000034;
        Step->Legs[2].LowerLength = 229.9999389648441;
        Step->Legs[3].HipLocal = FVector(68.74993763195823, -68.74996846636313, 18.3642069740888);
        Step->Legs[3].NominalContact = FVector(364.67261952378334, -364.11233791588404, 12.134106539762683);
        Step->Legs[3].Contact = FVector(136.61506422094487, -2689.241570541505, 970.24248693322);
        Step->Legs[3].Normal = FVector(-1,0,0);
        Step->Legs[3].Planted = FTransform(FQuat(0.39739713428193413, 0.5848729069463872, -0.3973963512945805, -0.5848720717920659), FVector(115.38506422094487, -2683.575986335335, 972.9128344017706), FVector(0.9999998807906927, 0.999999940395341, 0.9999997615814387));
        Step->Legs[3].UpperLength = 260.00003051757864;
        Step->Legs[3].LowerLength = 230.00000000000026;
        {
            auto* Obstacle = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Obstacle);
            Obstacle->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(275, 500, 508.0220222473145));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Obstacle->SetActorLocation(FVector(411.6150642209449, -2222.331338548193, 682.1876174689814));
        }
        {
            auto* Obstacle = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Obstacle);
            Obstacle->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(377.15282440185547, 300.36630000000014, 452.42814999999996));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Obstacle->SetActorLocation(FVector(490, -2490.000011, 1540.415055));
        }
        {
            auto* Obstacle = World->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Obstacle);
            Obstacle->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(377.15280000000007, 178.4662127494812, 452.42814999999996));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Obstacle->SetActorLocation(FVector(460.00000000000006, -2500.000011, 710.4150549999999));
        }
        FTransform Desired;
        TestTrue(TEXT("Captured body has a valid terrain target"), Step->BuildMode8BodyTarget(CapturedBody, Desired));
        const FVector PelvisLocal = Mesh->GetSocketTransform(TEXT("Pelvis"), RTS_Component).GetLocation();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(QuadBodyEdgeRegression), false, Robot);
        const auto Torso = FCollisionShape::MakeSphere(35);
        TestTrue(TEXT("Captured direct body path really hits the step edge"), World->SweepTestByChannel(
            CapturedBody.TransformPosition(PelvisLocal), Desired.TransformPosition(PelvisLocal), FQuat::Identity, ECC_Visibility, Torso, Query));
        for (int32 Frame = 0; Frame < 180; ++Frame)
        {
            const FTransform Before = Mesh->GetComponentTransform();
            const FTransform Next = Step->ResolveFootBodyPose(Before);
            TestFalse(TEXT("Body correction never sweeps through terrain"), World->SweepTestByChannel(
                Before.TransformPosition(PelvisLocal), Next.TransformPosition(PelvisLocal), FQuat::Identity, ECC_Visibility, Torso, Query));
            Mesh->SetWorldTransform(Next);
        }
        const FVector Movement = Mesh->GetComponentLocation() - CapturedBody.GetLocation();
        TestTrue(TEXT("Captured mode8 torso climbs past the blocking edge"), Movement.Z > 100 && Movement.Y < -150 && Movement.X < -20);
        TestTrue(TEXT("Captured torso stays outside the raised platform"), !World->OverlapBlockingTestByChannel(
            Mesh->GetComponentTransform().TransformPosition(PelvisLocal), FQuat::Identity, ECC_Visibility, Torso, Query));
        for (int32 i=0; i<4; ++i)
        {
            const FVector Foot = Step->Legs[i].Planted.GetLocation();
            const double Distance = FVector::Dist(Mesh->GetComponentTransform().TransformPosition(Step->Legs[i].HipLocal), Foot);
            TestTrue(TEXT("Captured recovery preserves planted leg reach"), Distance <= Step->Legs[i].UpperLength + Step->Legs[i].LowerLength + 0.01);
        }
    }
    World->DestroyWorld(false);
	return true;
}

#endif
