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

    auto* Default = MakeStep();
    TestEqual(TEXT("Mode 8 keeps its serialized value"), static_cast<uint8>(Default->ControlMode), static_cast<uint8>(7));
    TestEqual(TEXT("Initial heading boundary keeps its sector"), UQuadFootStepComponent::HeadingQuarter(45), 0);
    TestEqual(TEXT("Positive quarter turn remaps new selections"), UQuadFootStepComponent::HeadingQuarter(46), 1);
    TestEqual(TEXT("Negative quarter turn remaps new selections"), UQuadFootStepComponent::HeadingQuarter(-46), -1);
    TestTrue(TEXT("Mode 8 is the only default"), Default->ControlMode == EQuadLegControlMode::DualDirectButtons);
    Default->CycleControlMode();
    Default->RequestFootSelection(0);
    Default->SetFootAimInput(FVector2D(1, 1));
    Default->ConfirmFootPlacement();
    TestEqual(TEXT("Legacy Blueprint input cannot select a foot"), Default->ActiveLegID, INDEX_NONE);
    TestTrue(TEXT("Legacy mode switching cannot change Mode 8"), Default->ControlMode == EQuadLegControlMode::DualDirectButtons);
    TestTrue(TEXT("Legacy aim and plant do not interfere"), Default->AimInput.IsNearlyZero() && !Default->ConfirmRequested);

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    World->DeltaTimeSeconds = 1.0f / 60.0f;
    APawn* Pawn = World->SpawnActor<APawn>();
    APlayerController* PC = World->SpawnActor<APlayerController>();
    PC->Possess(Pawn);
    PC->PlayerInput = NewObject<UEnhancedPlayerInput>(PC);
    auto* Raw = NewObject<UQuadFootStepComponent>(Pawn);
    Raw->Legs = MakeStep()->Legs;
    Raw->bShowControlMode = false;
    const TArray<UInputComponent*> EmptyStack;
    auto PollFrame = [&]() {
        PC->PlayerInput->ProcessInputStack(EmptyStack, 1.0f / 60.0f, false);
        Raw->AdvanceDualFeet(0, 30, 140, 3, 145);
    };
    PC->InputKey(FInputKeyParams(EKeys::Tab, IE_Pressed, 1.0));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_DPad_Up, IE_Pressed, 1.0));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftShoulder, IE_Pressed, 1.0));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Pressed, 1.0));
    PollFrame();
    TestEqual(TEXT("Raw LB selects left front"), Raw->ActiveLegID, 2);
    TestEqual(TEXT("Raw RB selects right front simultaneously"), Raw->OtherSwing.ActiveLegID, 1);
    TestTrue(TEXT("Tab and D-pad cannot switch the control scheme"), Raw->ControlMode == EQuadLegControlMode::DualDirectButtons);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftShoulder, IE_Released, 0.0));
    PollFrame();
    TestTrue(TEXT("Raw LB release requests left landing only"), Raw->bControlLandingRequested && !Raw->OtherSwing.bControlLandingRequested);
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Released, 0.0));
    PollFrame();
    TestTrue(TEXT("Raw RB release requests right landing"), Raw->OtherSwing.bControlLandingRequested);
    PC->InputKey(FInputKeyParams(EKeys::Tab, IE_Released, 0.0));
    PC->InputKey(FInputKeyParams(EKeys::Gamepad_DPad_Up, IE_Released, 0.0));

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
    auto* Held = MakeStep();
    Held->HandleDualButtonSide(0, FVector2D::ZeroVector, true, false);
    Airborne(Held);
    Held->HandleDualButtonSide(0, FVector2D::ZeroVector, true, true);
    TestTrue(TEXT("Same-side rear press cannot steal a held front foot"), Held->ActiveLegID == 2 && !Held->bControlLandingRequested);
    Held->HeadingTurn = 1;
    Held->HandleDualButtonSide(0, FVector2D::ZeroVector, true, false);
    TestEqual(TEXT("Heading remap does not replace the held physical foot"), Held->ActiveLegID, 2);
    Held->HandleDualButtonSide(0, FVector2D::ZeroVector, false, false);
    TestTrue(TEXT("No support keeps a release request available for correction"), Held->bControlLandingRequested);
    Held->HandleDualButtonSide(0, FVector2D(0.5, 0), false, false);
    TestTrue(TEXT("Released foot can still be adjusted before valid landing"), !Held->AimInput.IsNearlyZero());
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
        TerrainFollow->ControlMode = EQuadLegControlMode::DualDirectButtons;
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

    UClass* RobotClass = LoadClass<APawn>(nullptr, TEXT("/Game/Blueprints/Quadguy/BP_QuadGuy.BP_QuadGuy_C"));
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
	    auto* HeadingUI = MakeStep();
    HeadingUI->Legs[0].NominalContact = FVector(100,100,0);
    HeadingUI->Legs[1].NominalContact = FVector(-100,100,0);
    HeadingUI->Legs[2].NominalContact = FVector(-100,-100,0);
    HeadingUI->Legs[3].NominalContact = FVector(100,-100,0);
    const FVector Expected[] = {FVector(-1,0,0),FVector(0,-1,0),FVector(1,0,0),FVector(0,1,0)};
    for (int32 Turn=0; Turn<4; ++Turn)
    {
        HeadingUI->HeadingTurn = Turn;
        TestTrue(TEXT("UI arrow points between mapped LB and RB for each quarter"),
            HeadingUI->GetOperationForward(FTransform::Identity,FVector::UpVector).Equals(Expected[Turn],0.001));
    }
    HeadingUI->HeadingTurn = 0;
    const FTransform Rotated(FQuat(FVector::UpVector,FMath::DegreesToRadians(20.0f)));
    TestTrue(TEXT("Arrow follows continuous body rotation within a control sector"),
        HeadingUI->GetOperationForward(Rotated,FVector::UpVector).Equals(Rotated.TransformVectorNoScale(Expected[0]),0.001));
    HeadingUI->Legs[2].Contact = FVector(9000,8000,7000);
    TestTrue(TEXT("Moving an individual foot does not steer the UI arrow"),
        HeadingUI->GetOperationForward(FTransform::Identity,FVector::UpVector).Equals(Expected[0],0.001));
    return true;
}

#endif
