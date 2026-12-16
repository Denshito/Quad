#if WITH_DEV_AUTOMATION_TESTS

#include "QuadFootStepComponent.h"
#include "QuadIKMathLibrary.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Math/RotationMatrix.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadTerrainRecoveryTest, "Quad.FootStep.TerrainAndRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuadTerrainRecoveryTest::RunTest(const FString& Parameters)
{
    UClass* RobotClass = LoadClass<APawn>(nullptr, TEXT("/Game/Blueprints/Quadguy/BP_QuadGuy.BP_QuadGuy_C"));
    if (!TestNotNull(TEXT("Robot asset loads"), RobotClass)) return false;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->DeltaTimeSeconds = 1.0f / 60.0f;
    APawn* Robot = World->SpawnActor<APawn>(RobotClass);
    auto* Mesh = Robot->FindComponentByClass<USkeletalMeshComponent>();
    auto* Step = Robot->FindComponentByClass<UQuadFootStepComponent>();
    if (!TestNotNull(TEXT("Robot mesh"), Mesh) || !TestNotNull(TEXT("Robot foot component"), Step)
        || !TestTrue(TEXT("Robot initializes"), Step->InitializeFootSteps(Mesh))) return false;
    Robot->SetActorTickEnabled(false);
    auto* PC = World->SpawnActor<APlayerController>();
    PC->Possess(Robot);
    const FTransform Initial = Mesh->GetComponentTransform();
    FVector Contacts[4], SurfaceNormal;
    FTransform Pose;
    float Weight;
    bool Controlling;
    for (int32 i = 0; i < 4; ++i) Step->GetLegPose(i, Pose, Contacts[i], SurfaceNormal, Weight, Controlling);
    const FVector Direction = FVector::VectorPlaneProject(FVector(0, -1, 0), SurfaceNormal).GetSafeNormal();
    const FRotator Basis = FRotationMatrix::MakeFromXZ(Direction, SurfaceNormal).Rotator();
    auto Block = [&](FVector Center, FVector Extent)
    {
        AActor* Actor = World->SpawnActor<AActor>();
        auto* Box = NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Actor->SetActorLocationAndRotation(Center, Basis);
    };
    auto Advance = [&](int32 Count, float MaxBend = 145.0f)
    {
        for (int32 Frame = 0; Frame < Count; ++Frame) Step->AdvanceSingleFoot(1.0f / 60.0f, 30, 150, 3, MaxBend);
    };
    auto FootPose = [&](int32 Leg)
    {
        FTransform Result; FVector Point, Normal; float W; bool Selected;
        Step->GetLegPose(Leg, Result, Point, Normal, W, Selected);
        return Result;
    };

    // Reproduce the historical extended/folded/blocked fixtures without editor-only helpers.
    for (int32 Case = 0; Case < 3; ++Case)
    {
        const FVector Shift = SurfaceNormal * (3000 + Case * 2500);
        FTransform Transform = Initial;
        Transform.AddToTranslation(Shift);
        Mesh->SetWorldTransform(Transform);
        FVector Center = FVector::ZeroVector;
        for (const FVector& Contact : Contacts) Center += (Contact + Shift) / 4;
        Block(Center - SurfaceNormal * 12, FVector(850, 850, 12));
        Step->InitializeFootSteps(Mesh);
        const int32 Leg = 1;
        FVector Contact, Normal;
        Step->GetLegPose(Leg, Pose, Contact, Normal, Weight, Controlling);
        const FVector LocalSole = Pose.InverseTransformPosition(Contact);
        const FVector Hip = Mesh->GetSocketLocation(TEXT("Hip1"));
        const FVector Knee = Mesh->GetSocketLocation(TEXT("Knee1"));
        const FVector Bone = Mesh->GetSocketLocation(TEXT("Foot1"));
        const double A = FVector::Distance(Hip, Knee), B = FVector::Distance(Knee, Bone);
        const double Wanted = Case == 1 ? FMath::Sqrt(A*A + B*B + 2*A*B*FMath::Cos(FMath::DegreesToRadians(92.0))) : A+B+2;
        const FVector Facing = (Pose.GetLocation() - Hip).GetSafeNormal();
        Mesh->AddWorldOffset(Facing * (FVector::Distance(Pose.GetLocation(), Hip) - Wanted));
        if (Case == 2) Block(Contact + Normal * 5, FVector(330, 330, 4));
        // Exercise the shared planner with the real skeleton and selector input.
        const auto OriginalLegs = Step->Legs;
        const FTransform Trapped = Mesh->GetComponentTransform();
        PC->PlayerInput = NewObject<UEnhancedPlayerInput>(PC);
        PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Pressed, 1.0));
        const TArray<UInputComponent*> Stack;
        for (int Frame = 0; Frame < 150; ++Frame)
        {
            PC->PlayerInput->ProcessInputStack(Stack, 1.f/60, false);
            Step->AdvanceFootStep(1.f/60, 30, 150, 3, 90);
            Mesh->SetWorldTransform(Step->ResolveFootBodyPose(Mesh->GetComponentTransform()));
            if (Step->OtherSwing.Phase == EQuadFootPhase::Aiming) break;
        }
        if (Case < 2)
        {
            TestTrue(*FString::Printf(TEXT("Mode 8 recovery case %d lifts selected leg: %s"), Case, *Step->Plan.Reason),
                Step->OtherSwing.ActiveLegID == Leg && Step->OtherSwing.Phase == EQuadFootPhase::Aiming
                && (FootPose(Leg).TransformPosition(LocalSole)-Contact).Dot(Normal) >= 7.9);
        }
        else TestTrue(TEXT("Obstructed lift remains anchored"), FootPose(Leg).Equals(Pose,.01));
        for (int i=0; i<4; ++i)
            if (i!=Leg) TestTrue(TEXT("Mode 8 support remains pinned"),FootPose(i).Equals(OriginalLegs[i].Planted,.001));
        PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Released, 0.0));
        Mesh->SetWorldTransform(Transform);
        Step->InitializeFootSteps(Mesh);
        // The overhead obstruction was added after probing the original ground.
        Step->Legs = OriginalLegs;
        Mesh->SetWorldTransform(Trapped);
        Step->BeginFootSelection(Leg);
        Advance(140, 90);
        if (Case == 2)
        {
            TestTrue(TEXT("Blocked recovery stays at the original contact"), Step->Phase == EQuadFootPhase::Planted
                && FootPose(Leg).GetLocation().Equals(Pose.GetLocation(), 0.01));
            Step->ConfirmFootPlacementInternal();
            TestEqual(TEXT("Blocked lift can be cancelled"), Step->GetActiveLegID(), INDEX_NONE);
            continue;
        }
        const FString Name = Case == 0 ? TEXT("Extended") : TEXT("Folded");
        if (!TestTrue(*FString::Printf(TEXT("%s limit recovers to aiming: %s"), *Name, *Step->LiftDiagnostic),
            Step->Phase == EQuadFootPhase::Aiming)) continue;
        const FTransform Recovered = FootPose(Leg);
        TestTrue(*FString::Printf(TEXT("%s recovery retains clearance"), *Name),
            FVector::DotProduct(Recovered.TransformPosition(LocalSole) - Contact, Normal) >= 7.9);
        TestTrue(*FString::Printf(TEXT("%s uses the reference-stance recovery route"), *Name),
            Step->LiftDiagnostic.Contains(TEXT("recovery toward reference stance")));
        for (FVector2D Input : {FVector2D(.3, 0), FVector2D(-.3, 0), FVector2D(0, .3), FVector2D(0, -.3)})
        {
            Step->UpdateFootAimInput(Input);
            Advance(6, 90);
            if (FVector::Distance(FootPose(Leg).GetLocation(), Recovered.GetLocation()) > 2) break;
        }
        TestTrue(*FString::Printf(TEXT("%s recovered leg can still move"), *Name),
            FVector::Distance(FootPose(Leg).GetLocation(), Recovered.GetLocation()) > 2);
        Step->UpdateFootAimInput(FVector2D::ZeroVector);
        Advance(3, 90);
        Step->ConfirmFootPlacementInternal();
        Advance(100, 90);
        TestEqual(*FString::Printf(TEXT("%s recovered leg lands"), *Name), Step->GetActiveLegID(), INDEX_NONE);
    }

    // A real 72 cm gap, 90 cm rise/drop, and an absent far bank.
    for (int32 Case = 0; Case < 4; ++Case)
    {
        const FVector Shift = SurfaceNormal * (13000 + Case * 2500);
        FTransform Transform = Initial;
        Transform.AddToTranslation(Shift);
        Mesh->SetWorldTransform(Transform);
        const int32 Leg = 1;
        const FVector Anchor = Contacts[Leg] + Shift;
        for (int32 i = 0; i < 4; ++i)
            if (i != Leg) Block(Contacts[i] + Shift - SurfaceNormal * 14, FVector(34, 34, 14));
        auto Platform = [&](double Start, double End, double Bottom, double Top)
        {
            Block(Anchor + Direction * ((Start+End)*.5) + SurfaceNormal * ((Bottom+Top)*.5),
                FVector((End-Start)*.5, 70, (Top-Bottom)*.5));
        };
        const double Spacing = Case == 1 ? 72 : Case == 2 ? 30 : Case == 3 ? 72 : 0;
        const double Height = Case == 0 ? 90 : Case == 2 ? -90 : 0;
        Platform(-65, 28, -20, 0);
        if (Case != 3) Platform(28 + Spacing, 175, FMath::Min(-20.0, Height-20), Height);
        Step->InitializeFootSteps(Mesh);
        FVector Contact, Normal;
        Step->GetLegPose(Leg, Pose, Contact, Normal, Weight, Controlling);
        const FVector LocalSole = Pose.InverseTransformPosition(Contact);
        auto Sole = [&]() { return FootPose(Leg).TransformPosition(LocalSole); };
        FVector ViewLocation;
        FRotator ViewRotation;
        PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
        const FRotationMatrix View(ViewRotation);
        FVector U, V;
        UQuadIKMathLibrary::BuildSurfaceBasis(Normal, View.GetUnitAxis(EAxis::Y), View.GetUnitAxis(EAxis::Z), Mesh->GetRightVector(), U, V);
        const FVector2D Stick(FVector::DotProduct(Direction, U) * .7, -FVector::DotProduct(Direction, V) * .7);
        Step->BeginFootSelection(Leg);
        Advance(60);
        auto AimTo = [&](double Target, bool Forward)
        {
            Step->UpdateFootAimInput(Forward ? Stick : -Stick);
            for (int32 Frame = 0; Frame < 240; ++Frame)
            {
                const double Travel = FVector::DotProduct(Sole() - Anchor, Direction);
                if (Forward ? Travel >= Target : Travel <= Target) break;
                Advance(1);
            }
            Step->UpdateFootAimInput(FVector2D::ZeroVector);
            Advance(3);
        };
        if (Spacing > 0)
        {
            AimTo(50, true);
            TestTrue(TEXT("Foot can move into the unsupported gap"), FVector::DotProduct(Sole() - Anchor, Direction) >= 49);
            TestFalse(TEXT("Gap has no valid landing candidate"), Step->CandidateValid);
            Step->ConfirmFootPlacementInternal();
            Advance(20);
            TestEqual(TEXT("Landing over empty space is rejected"), Step->GetActiveLegID(), Leg);
        }
        if (Case == 3)
        {
            AimTo(15, false);
            TestTrue(TEXT("Foot can retreat when the far bank is absent"), Step->CandidateValid);
        }
        else
        {
            AimTo(28 + Spacing + 22, true);
            TestTrue(TEXT("Foot can reach the high/gap/drop destination"),
                FVector::DotProduct(Sole() - Anchor, Direction) >= 27 + Spacing + 22);
            TestTrue(TEXT("Destination support becomes a valid landing"), Step->CandidateValid);
        }
        Step->ConfirmFootPlacementInternal();
        Advance(100);
        TestEqual(TEXT("Foot lands on real support after traversal"), Step->GetActiveLegID(), INDEX_NONE);
        Step->GetLegPose(Leg, Pose, Contact, Normal, Weight, Controlling);
        TestTrue(TEXT("Landing respects the actual platform height"),
            FMath::Abs(FVector::DotProduct(Contact - Anchor, SurfaceNormal) - Height) < .2);

        if (Case == 0 || Case == 2)
        {
            // Exercise the real Mode 8 frame loop, including torso fitting and its safety clamps.
            Mesh->SetWorldTransform(Transform);
            Step->InitializeFootSteps(Mesh);
            Step->ControlMode = EQuadLegControlMode::DualDirectButtons;
            Step->bShowControlMode = false;
            PC->PlayerInput = NewObject<UEnhancedPlayerInput>(PC);
            FVector2D RightStick = FVector2D::ZeroVector;
            const FKey Keys[] = {EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY};
            const TArray<UInputComponent*> EmptyStack;
            auto BodyFrames = [&](int32 Count)
            {
                for (int32 Frame = 0; Frame < Count; ++Frame)
                {
                    const double Values[] = {0, 0, RightStick.X, RightStick.Y};
                    for (int32 i = 0; i < 4; ++i) PC->InputKey(FInputKeyParams(Keys[i], Values[i], 1.0f / 60.0f, 1));
                    PC->PlayerInput->ProcessInputStack(EmptyStack, 1.0f / 60.0f, false);
                    Step->AdvanceFootStep(1.0f / 60.0f, 30, 150, 3, 145);
                    Mesh->SetWorldTransform(Step->ResolveFootBodyPose(Mesh->GetComponentTransform()));
                }
            };
            BodyFrames(1);
            const FVector BodyStart = Mesh->GetComponentLocation();
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Pressed, 1.0));
            BodyFrames(1);
            FTransform SelectedPose; FVector SelectedContact, SelectedNormal; float SelectedWeight; bool Selected;
            Step->GetLegPose(Leg, SelectedPose, SelectedContact, SelectedNormal, SelectedWeight, Selected);
            TestTrue(TEXT("Mode 8 selects the fixture's traversing leg"), Selected);
            RightStick = FVector2D::ZeroVector;
            BodyFrames(80);
            RightStick = Stick;
            for (int32 Frame = 0; Frame < 300; ++Frame)
            {
                if (FVector::DotProduct(Sole() - Anchor, Direction) >= 28 + Spacing + 22) break;
                BodyFrames(1);
            }
            RightStick = FVector2D::ZeroVector;
            BodyFrames(3);
            TestTrue(*FString::Printf(TEXT("Mode 8 reaches the %g cm terrain with the torso following"), Height),
                FVector::DotProduct(Sole() - Anchor, Direction) >= 27 + Spacing + 22);
            const double BeforeLandingHeight = FVector::DotProduct(Mesh->GetComponentLocation() - BodyStart, SurfaceNormal);
            if (Case == 0) TestTrue(TEXT("Mode 8 raises its torso before the high foot lands"), BeforeLandingHeight > 5);
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightShoulder, IE_Released, 0.0));
            BodyFrames(120);
            TestTrue(TEXT("Mode 8 terrain crossing lands with body constraints enabled"), Step->OtherSwing.Phase == EQuadFootPhase::Planted);
            const double BodyHeight = FVector::DotProduct(Mesh->GetComponentLocation() - BodyStart, SurfaceNormal);
            AddInfo(FString::Printf(TEXT("Terrain %.1f body %.1f tilt %.5f reason %s hit %s"),Height,BodyHeight,Mesh->GetUpVector().Dot(SurfaceNormal),*Step->Plan.Reason,*GetNameSafe(Step->Plan.Block.GetActor())));
            TestTrue(TEXT("Mode 8 torso follows the sign of the terrain height"), Height > 0 ? BodyHeight > 5 : BodyHeight < -5);
            TestTrue(TEXT("Mode 8 adapts torso tilt on staggered parallel supports"),
                FVector::DotProduct(Mesh->GetUpVector(), SurfaceNormal) < .999);
        }
    }
    return true;
}

#endif
