#pragma once
#include "GameFramework/Actor.h"
#include "Components/StaticMeshComponent.h"
#include "QuadBridgeGroup.generated.h"
// Save direct component edits before the editor reruns the owner's construction.
UCLASS()
class QUAD_API UQuadBridgeMeshComponent : public UStaticMeshComponent
{
    GENERATED_BODY()
#if WITH_EDITOR
public:
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
    virtual void PostEditComponentMove(bool bFinished) override;
#endif
};
class USphereComponent;
class AOttoCharacter;
UCLASS(Blueprintable)
class QUAD_API AQuadBridgeGroup : public AActor
{
    GENERATED_BODY()
public:
    AQuadBridgeGroup();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    bool ContainsPilot(const AOttoCharacter* Pilot) const;
    bool TryActivate(AOttoCharacter* Pilot);
#if WITH_EDITOR
    void CaptureComponentLayout(USceneComponent* Component,FName Property=NAME_None);
#endif
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout",meta=(MakeEditWidget="true"))
    FVector ButtonPosition=FVector(0,-550,220);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout",meta=(MakeEditWidget="true"))
    FVector LeftStart=FVector(0,-450,0);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout",meta=(MakeEditWidget="true"))
    FVector RightStart=FVector(0,450,0);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout",meta=(MakeEditWidget="true"))
    FVector LeftClosed=FVector(0,-200,0);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout",meta=(MakeEditWidget="true"))
    FVector RightClosed=FVector(0,200,0);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout")
    FVector BridgeSize=FVector(30,400,160);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge",meta=(ClampMin="0.1"))
    float CloseSeconds=1.5f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout")
    FVector LeftScale=FVector::OneVector;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout")
    FVector RightScale=FVector::OneVector;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout")
    FRotator LeftRotation=FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout")
    FRotator RightRotation=FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout")
    FVector ButtonScale=FVector(.4f);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge|Layout")
    FRotator ButtonRotation=FRotator::ZeroRotator;
    FVector GetCloseFocus() const { return GetActorTransform().TransformPosition((LeftClosed+RightClosed)*.5f); }
    double ClosedAtTime=-1.0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Bridge",meta=(ClampMin="20"))
    float ButtonRadius=180.f;
    UPROPERTY(EditAnywhere,Category="Bridge|Preview")
    bool bPreviewClosed=false;
    UPROPERTY(BlueprintReadOnly,Transient,Category="Bridge")
    bool bActivated=false;
    UPROPERTY(BlueprintReadOnly,Transient,Category="Bridge")
    bool bClosed=false;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Bridge")
    TObjectPtr<UStaticMeshComponent> LeftBridge;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Bridge")
    TObjectPtr<UStaticMeshComponent> RightBridge;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Bridge")
    TObjectPtr<UStaticMeshComponent> Button;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Bridge")
    TObjectPtr<USphereComponent> ButtonRegion;
private:
    float Elapsed=0.f;
    void ApplyLayout(float Alpha);
    void MoveBridge(UStaticMeshComponent* Surface,const FVector& RelativePoint);
};
