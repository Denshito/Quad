#if WITH_DEV_AUTOMATION_TESTS

#include "QuadFootStepComponent.h"
#include "QuadFootInteractionComponent.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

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
    TestTrue(TEXT("Sixth cycle returns to left stick"), Sequence->ControlMode == EQuadLegControlMode::LeftStick);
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
    World->DestroyWorld(false);
	return true;
}

#endif
