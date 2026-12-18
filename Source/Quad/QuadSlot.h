#pragma once
#include "GameFramework/Actor.h"
#include "QuadSlot.generated.h"
class UStaticMeshComponent;
class UBoxComponent;
UCLASS(Blueprintable)
class QUAD_API AQuadSlot : public AActor
{
    GENERATED_BODY()
public:
    AQuadSlot();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool IsFeedbackActive() const { return FeedbackRemaining>0.f; }
    bool IsLockedFeedback() const { return bFeedbackLocked; }
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Slot")
    TObjectPtr<UStaticMeshComponent> Plate;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Slot")
    TObjectPtr<UBoxComponent> ContactRegion;
private:
    UPROPERTY(Transient) TObjectPtr<class ULineBatchComponent> FeedbackLines;
    UPROPERTY(Transient) TObjectPtr<class UQuadSlotFeedbackWidget> FeedbackWidget;
    TSet<TWeakObjectPtr<class AQuadFootMechanism>> LockedTubes;
    TWeakObjectPtr<class AQuadFootMechanism> FeedbackTube;
    float FeedbackRemaining=0.f;
    bool bFeedbackLocked=true;
    void ShowFeedback(class AQuadFootMechanism* Tube,bool Locked);
    void UpdateFeedback(float Dt);
};
