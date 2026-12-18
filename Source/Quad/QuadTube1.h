#pragma once
#include "QuadFootExamples.h"
#include "QuadTube1.generated.h"

class USphereComponent;
class AOttoCharacter;

// Same implementation and defaults as the existing Hinge mechanism.
UCLASS(Blueprintable)
class QUAD_API AQuadHinge : public AQuadFootMechanism
{
    GENERATED_BODY()
public:
    AQuadHinge() { Kind=EQuadMechanismKind::Hinge; }
};

UCLASS(Blueprintable)
class QUAD_API AQuadTube1 : public AQuadHinge
{
    GENERATED_BODY()
public:
    AQuadTube1();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tube")
    bool bShowEntryPrompt=false;
    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
    bool ContainsPilot(const AOttoCharacter* Pilot, int32 End) const;
    FVector MouthPoint(int32 End) const;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tube")
    float HalfLength = 325.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tube", meta=(ClampMin="35"))
    float MouthStandOff = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tube")
    float MouthHeight = -28.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tube", meta=(ClampMin="10"))
    float EntryDistance = 180.f;
    static constexpr float TransitSeconds = 2.2f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tube")
    TObjectPtr<UStaticMeshComponent> PilotSurface;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tube")
    TObjectPtr<USphereComponent> LeftMouthRegion;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tube")
    TObjectPtr<USphereComponent> RightMouthRegion;
private:
    void UpdateMouthRegions();
};
