#pragma once
#include "GameFramework/Actor.h"
#include "QuadButtonPromptZone.generated.h"
class UBoxComponent;
class UTexture2D;
class UQuadTubePromptWidget;
UCLASS(Blueprintable)
class QUAD_API AQuadButtonPromptZone : public AActor
{
    GENERATED_BODY()
public:
    AQuadButtonPromptZone();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float Dt) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool ContainsControlledPawn(const APawn* Pawn) const;
    UTexture2D* GetFrameTexture(float Elapsed) const;
    bool IsPromptVisible() const;
    bool HasTriggered() const { return bConsumed; }
    static void NotifyTubeFootReselected(APawn* Pawn);
private:
    void BeginOneShot(APawn* Pawn);
    bool bConsumed=false,bDisplayActive=false;
    float DisplayElapsed=0.f;
public:
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Prompt")
    TObjectPtr<UBoxComponent> Region;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Prompt")
    FVector RegionExtent=FVector(250,350,350);
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Prompt")
    bool bDownButton=false;
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Prompt")
    bool bL3R3=false;
private:
    UPROPERTY(Transient) TObjectPtr<UQuadTubePromptWidget> PromptWidget;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Frames;
};
