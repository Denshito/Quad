#if WITH_DEV_AUTOMATION_TESTS
#include "QuadDeckComponent.h"
#include "OttoCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuadDeckTest, "Quad.Deck.Mechanism",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuadDeckTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Robot = World->SpawnActor<APawn>();
    auto* Body = NewObject<USkeletalMeshComponent>(Robot);
    Robot->SetRootComponent(Body);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->RegisterComponent();
    auto* Deck = NewObject<UQuadDeckComponent>(Robot);
    Deck->RegisterComponent();
    Deck->Install(Body);
    auto Step = [&] {
        Deck->TickComponent(1.f/30,LEVELTICK_All,&Deck->PrimaryComponentTick);
    };
    auto Animate = [&] {
        for (int i=0;i<40;++i) Step();
    };
    const FQuat Wall(FVector::RightVector,-HALF_PI);
    Body->SetWorldRotation(Wall);
    Step();
    TestFalse(TEXT("Moving body cannot exit"), Deck->IsStationary());
    Animate();
    TestTrue(TEXT("Stationary even without supporting feet"), Deck->IsStationary());
    const FTransform Closed = Deck->Plate->GetComponentTransform();
    auto* Obstacle = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Obstacle);
    Obstacle->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(4));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->RegisterComponent();
    Obstacle->SetActorLocation(Closed.GetLocation()+FVector(-42,0,32));
    TestFalse(TEXT("Intermediate obstruction rejects deployment"), Deck->Request(true));
    TestFalse(TEXT("No pending command"), Deck->IsMoving());
    Obstacle->SetActorLocation(FVector(5000));
    for (int i=0;i<20;++i)
    {
        if (!TestTrue(TEXT("Deploy"),Deck->Request(true))) return false;
        TestFalse(TEXT("Reject overlapping command"),Deck->Request(false));
        Animate();
        TestTrue(TEXT("Floor enabled"),Deck->IsOpen() && Deck->Floor->IsQueryCollisionEnabled());
        Deck->Request(false);
        Animate();
        TestTrue(TEXT("No drift"),Closed.Equals(Deck->Plate->GetComponentTransform(),.001));
    }
    Deck->Request(true);
    Animate();
    FQuat Previous = Deck->Plate->GetComponentQuat();
    for (int i=0;i<=720;++i)
    {
        const float Radians = FMath::DegreesToRadians(float(360-FMath::Abs(360-i)));
        Body->SetWorldRotation(Wall*FQuat(FVector::UpVector,Radians));
        Step();
        const FQuat Current = Deck->Plate->GetComponentQuat();
        if (!TestTrue(TEXT("Continuous level through inverted wall stance"),
            Current.GetUpVector().Z>.99999 && Current.AngularDistance(Previous)<.02)) return false;
        Previous = Current;
    }
    // Start closed in each orientation too. Turning with a deployed deck
    // alone would not exercise interpolation from an inverted chassis.
    for (const int Roll : {90,180,270,0})
    {
        Deck->Request(false);
        Animate();
        Body->SetWorldRotation(Wall*FQuat(FVector::UpVector,FMath::DegreesToRadians(double(Roll))));
        Step();
        TestTrue(TEXT("Can deploy at this roll"),Deck->Request(true));
        Animate();
        TestTrue(TEXT("Level after deployment"), Deck->IsOpen() && Deck->Floor->GetUpVector().Z>.99999);
    }
    auto* Otto = World->SpawnActor<AOttoCharacter>();
    FVector Spawn;
    TestTrue(TEXT("Clear exit"),Deck->FindExit(Otto,Spawn));
    Obstacle->SetActorLocation(Spawn+FVector(0,0,65));
    TestFalse(TEXT("Headroom blocked independently of floor"),Deck->FindExit(Otto,Spawn));
    Obstacle->SetActorLocation(Deck->Floor->GetComponentLocation()+FVector(0,106,0));
    const FTransform Base = Body->GetComponentTransform();
    auto Blocked = [&](FVector Delta) {
        FTransform Target = Base;
        Target.AddToTranslation(Delta);
        FHitResult Hit;
        return Deck->Blocked(Base,Target,Hit);
    };
    TestTrue(TEXT("Edge blocks approach"),Blocked(FVector(0,35,0)));
    TestFalse(TEXT("Retreat allowed"),Blocked(FVector(0,-35,0)));
    TestFalse(TEXT("Parallel motion allowed"),Blocked(FVector(35,0,0)));
    return true;
}
#endif
