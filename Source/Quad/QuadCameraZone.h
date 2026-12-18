#pragma once
#include "GameFramework/Actor.h"
#include "QuadCameraZone.generated.h"
class UBoxComponent;
class UArrowComponent;
UCLASS(Blueprintable)
class QUAD_API AQuadCameraZone : public AActor
{
    GENERATED_BODY()
public:
    AQuadCameraZone();
    virtual void Tick(float Dt) override;
    bool ContainsPawn(const APawn* Pawn) const;
    FVector GetWorldOffset() const;
    bool TryTrigger();
    bool HasTriggered() const { return bTriggered; }
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Camera")
    TObjectPtr<UBoxComponent> DetectionRegion;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Camera")
    TObjectPtr<UArrowComponent> CameraStartPoint;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Camera",meta=(ClampMin="0"))
    float PullBackDistance=1000.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Camera",meta=(ClampMin="0.01"))
    float BlendSeconds=3.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Camera",meta=(ClampMin="0.01"))
    float ExitBlendSeconds=3.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Camera",meta=(ClampMin="0"))
    float HoldSeconds=3.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Camera")
    int32 Priority=0;
private:
    bool bTriggered=false;
};
