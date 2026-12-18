#pragma once

#include "Components/ActorComponent.h"
#include "QuadSelectedLegComponent.generated.h"

class UQuadFootStepComponent;
class ULineBatchComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UQuadDirectionWidget;

UCLASS(meta = (BlueprintSpawnableComponent))
class QUAD_API UQuadSelectedLegComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQuadSelectedLegComponent();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Direction Disc")
    bool bShowDirectionDisc = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Direction Disc", meta=(ClampMin="1"))
    float DirectionDiscWidth = 1000.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Direction Disc")
    float DirectionDiscWallOffset = 20.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Direction Disc")
    float DirectionDiscAngleOffset = 0.0f;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Quad|Direction Overlay")
    float DirectionOverlayWidth=1300.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Quad|Direction Overlay")
    float DirectionOverlayFrontOffset=600.f;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    friend class FQuadBridgeTest;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> DirectionDisc;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> DirectionOverlay;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DirectionOverlayMaterial;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> DirectionDiscMaterial;
    UPROPERTY(Transient)
    TObjectPtr<UQuadDirectionWidget> DirectionHUD;
    bool bDiscHeadingInitialized = false;
    int32 LastDiscHeadingTurn = 0;
    float DiscElapsed = -1.0f;
    FVector DiscStartForward = FVector::ForwardVector;
    FVector DiscPreviousForward = FVector::ForwardVector;
    FVector LastDiscNormal = FVector::ZeroVector;
    void UpdateDirectionDisc(float DeltaTime);
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<ULineBatchComponent> Lines;

	UPROPERTY(Transient)
	TObjectPtr<UQuadFootStepComponent> FootStep;
};
