#if WITH_DEV_AUTOMATION_TESTS
#include "QuadFootStepComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadPoseTest,"Quad.Pose.ReservesAndRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuadPoseTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    APawn* Robot=World->SpawnActor<APawn>();
    auto* S=NewObject<UQuadFootStepComponent>(Robot);
    S->RegisterComponent();
    S->Mesh=NewObject<USkeletalMeshComponent>(Robot);
    S->Mesh->RegisterComponent();
    const FTransform Origin=FTransform::Identity;
    FVector Fixed[4];
    for (int i=0;i<4;++i)
    {
        auto& L=S->Legs.AddDefaulted_GetRef();
        L.RadialLocal=FVector::ForwardVector.RotateAngleAxis(90.*i,FVector::UpVector);
        L.HipLocal=L.RadialLocal*45;
        L.Normal=FVector::UpVector;
        L.LocalSole=FVector::ZeroVector;
        L.UpperLength=L.LowerLength=100;
        L.Contact=L.HipLocal+L.RadialLocal*(i ? 120 : 20)-L.Normal*(i ? 80 : 38);
        Fixed[i]=L.NominalContact=L.Contact;
        L.Planted=FTransform(L.Contact);
    }
    const float Dt=1.f/60;
    TestFalse(TEXT("Folded leg starts trapped"),S->HasRoom(0,Origin,false));
    TestFalse(TEXT("Cannot worsen an existing knee violation"),S->BodyPath(Origin,FTransform(FVector(0,0,-4)),3,145));
    S->ActiveLegID=0;
    S->Phase=EQuadFootPhase::Raising;
    S->DualSelectorHeld[0]=true;
    S->StartRecovery(0,false);
    bool Multi=false;
    for (int n=0;n<180 && S->Plan.Recovery.Leg>=0;++n)
    {
        S->PredictFeet(Dt,150);
        S->CoordinatePose(Dt);
        Multi |= S->Plan.Recovery.Path.Num()>1;
        S->Mesh->SetWorldTransform(S->Plan.Result);
    }
    TestTrue(TEXT("Recovery uses multiple segments"),Multi);
    TestTrue(TEXT("Centered stick completes preparation"),S->Plan.Recovery.Leg<0);
    for (int i=0;i<4;++i)
    {
        TestTrue(TEXT("Anchors unchanged"),S->FootTarget(i).GetLocation().Equals(Fixed[i]));
        TestTrue(TEXT("Lift and travel remain feasible"),S->HasRoom(i,S->Plan.Result,false));
    }
    S->StartRecovery(0,false);
    S->DualSelectorHeld[0]=false;
    S->PredictFeet(Dt,150);
    TestTrue(TEXT("Release cancels pending search"),S->Plan.Recovery.Leg<0);
    S->Phase=EQuadFootPhase::Planted;
    S->ActiveLegID=INDEX_NONE;
    for (int n=0;n<120;++n)
    {
        S->PredictFeet(Dt,150);
        S->CoordinatePose(Dt);
        S->Mesh->SetWorldTransform(S->Plan.Result);
    }
    TestTrue(TEXT("Idle cabin settles and locks"),S->Plan.Settled);
    S->Mesh->SetWorldTransform(Origin);
    S->ActiveLegID=1;
    S->OtherSwing.ActiveLegID=3;
    S->Phase=S->OtherSwing.Phase=EQuadFootPhase::Aiming;
    S->bFootAirborne=S->OtherSwing.bFootAirborne=true;
    S->SwingPose=FTransform(FVector(0,244,0));
    S->OtherSwing.SwingPose=FTransform(FVector(0,-244,0));
    S->AimInput=FVector2D(1,0);
    S->OtherSwing.AimInput=FVector2D(-1,0);
    S->PredictFeet(Dt,150);
    TestTrue(TEXT("Mirrored intents"),S->Plan.Intent[1].Y>149 && S->Plan.Intent[3].Y<-149);
    TestTrue(TEXT("Balanced limiting at extension"),S->Plan.Filtered[1].Size()<20 &&
        S->Plan.Filtered[1].Equals(-S->Plan.Filtered[3],.01));
    S->bControlLandingRequested=true;
    S->AimInput.X=-1;
    S->PredictFeet(Dt,150);
    TestTrue(TEXT("Retreat remains free"),S->Plan.Filtered[1].Y<-149);
    S->ActiveLegID=INDEX_NONE;S->Phase=EQuadFootPhase::Planted;S->bFootAirborne=false;
    S->OtherSwing={};S->bMode8BodyCalibrated=false;S->Mesh->SetWorldTransform(Origin);
    for(int32 i=0;i<4;++i)
    {
        auto& L=S->Legs[i];L.Contact=L.NominalContact=L.HipLocal+L.RadialLocal*120-FVector::UpVector*80;
        L.Planted=FTransform(L.Contact);
    }
    FTransform Desired;S->BuildMode8BodyTarget(Origin,Desired);
    for(auto& L:S->Legs){L.Contact.Y+=10;L.Planted=FTransform(L.Contact);}
    TestTrue(TEXT("Translated supports produce a body target"),S->BuildMode8BodyTarget(Origin,Desired));
    const FTransform Damped=S->FollowTerrain(Origin,Dt);
    TestTrue(TEXT("Existing damping approaches rather than snaps to target"),Damped.GetLocation().Size()>0 && !Damped.Equals(Desired,.01));
    S->ToggleMovementDamping();
    TestTrue(TEXT("Undamped body reaches valid target in one frame"),S->FollowTerrain(Origin,Dt).Equals(Desired,.01));
    S->ToggleMovementDamping();
    TestTrue(TEXT("Restoring damping restores original follow response"),S->FollowTerrain(Origin,Dt).Equals(Damped,.01));
    return true;
}
#endif
