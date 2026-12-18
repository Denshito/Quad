#pragma once

#include "CoreMinimal.h"
#include "PaperCharacter.h"
#include "Camera/CameraTypes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "OttoCharacter.generated.h"

class UCameraComponent;
class USoundBase;
class UAudioComponent;
class USpringArmComponent;
class UPaperFlipbook;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UCLASS()
class QUAD_API UOttoMovementComponent : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual void UpdateBasedMovement(float DeltaSeconds) override;
};

// Local X points into the scene. Local Y is screen right, regardless of facing.
UCLASS()
class QUAD_API AOttoCharacter : public APaperCharacter
{
    GENERATED_BODY()

public:
    AOttoCharacter(const FObjectInitializer& Initializer);
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

    UFUNCTION(BlueprintCallable, Category="Otto")
    void TogglePilot();
    void AssignPilot(APlayerController* ControllerOwner);
    void RecallPilot();
    void ForceRecallPilot();
    void SetPilotBackdrop(class UPrimitiveComponent* Component);
    FVector ProjectToPilotPlane(const FVector& Point) const;
    void AddPilotBackdropToQuery(FCollisionQueryParams& Query) const;
    bool TryUseTube();
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Otto|Tube",meta=(ClampMin="0.5",ClampMax="1.0"))
    float TubeExitClearanceScale=.85f;

    void BeginBridgeView(class AQuadBridgeGroup* Bridge);
    bool IsTubePromptVisible() const;
    bool IsAvailableForRecall() const { return bDeployed && !bRecalling && !bTubeTransit; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Otto")
    TObjectPtr<USpringArmComponent> CameraArm;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Otto")
    TObjectPtr<UCameraComponent> SideCamera;

    UPROPERTY(EditDefaultsOnly, Category="Otto|Input")
    TObjectPtr<UInputMappingContext> OttoContext;
    UPROPERTY(EditDefaultsOnly, Category="Otto|Input")
    TObjectPtr<UInputAction> MoveAction;
    UPROPERTY(EditDefaultsOnly, Category="Otto|Input")
    TObjectPtr<UInputAction> JumpAction;
    UPROPERTY(EditDefaultsOnly, Category="Otto|Input")
    TObjectPtr<UInputAction> CrouchAction;

    UPROPERTY(EditAnywhere, Category="Otto|Animation")
    TObjectPtr<UPaperFlipbook> Idle;
    UPROPERTY(EditAnywhere, Category="Otto|Animation")
    TObjectPtr<UPaperFlipbook> Walk;
    UPROPERTY(EditAnywhere, Category="Otto|Animation")
    TObjectPtr<UPaperFlipbook> JumpUp;
    UPROPERTY(EditAnywhere, Category="Otto|Animation")
    TObjectPtr<UPaperFlipbook> Fall;
    UPROPERTY(EditAnywhere, Category="Otto|Animation")
    TObjectPtr<UPaperFlipbook> CrouchIdle;
    UPROPERTY(EditAnywhere, Category="Otto|Animation")
    TObjectPtr<UPaperFlipbook> CrouchWalk;
    UPROPERTY(EditAnywhere, Category="Otto|Animation", meta=(ClampMin="1"))
    float WalkReferenceSpeed = 260.f;
    UPROPERTY(EditAnywhere, Category="Otto|Animation", meta=(ClampMin="0.01"))
    float OttoSpriteScale = 1.f;
    UPROPERTY(EditDefaultsOnly, Category="Otto|Tube")
    TObjectPtr<USoundBase> TubeTransitSound;

private:
    UPROPERTY(Transient)
    TObjectPtr<UInputComponent> SwitchInput;
    TWeakObjectPtr<APlayerController> Pilot;
    TWeakObjectPtr<APawn> Mech;
    FVector Horizontal = FVector::RightVector;
    float Facing = 1.f;

    void ExitMech();
    void EnterMech();
    void SwitchDeck();
    void UpdateBoarding(float Dt);
    void Stow();
    void BeginRecall(bool Force);
    struct FCollisionShape TubeExitCollisionShape() const;
    TWeakObjectPtr<class UPrimitiveComponent> PilotBackdrop;
    friend class FOttoPilotSwitchTest;
    friend class FQuadTubeTest;
    TWeakObjectPtr<AActor> TransitTube;
    bool bTubeTransit = false;
    UPROPERTY(Transient)
    TObjectPtr<class UQuadTubePromptWidget> TubePrompt;
    void UpdateTubePrompt();
    bool TryWorldInteraction();
    friend class FQuadBridgeTest;
    bool bBridgeViewActive=false;
    TWeakObjectPtr<class AQuadBridgeGroup> ViewBridge;
    double BridgeViewStart=0.0;
    FMinimalViewInfo BridgeOriginView;
    float BridgeViewDistance=200.f;
    bool bTubeCameraHeld = false;
    double TubeCameraUnlockTime = 0.0;
    FMinimalViewInfo TubeHeldView;
    FVector TubeCameraOffset=FVector::ZeroVector;
    FVector TubeCameraDestination=FVector::ZeroVector;
    int32 TubeEntrance = 0;
    float TubeElapsed = 0.f;
    FVector TubeStart = FVector::ZeroVector;
    FVector TubeVisualVelocity=FVector::ZeroVector;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> TubeAudio;
    void StopTubeAudio(bool Fade=false);
    void UpdateTubeTransit(float Dt);
    void FinishTubeTransit(const FVector& Point);
    bool bDeployed = false;
    bool bDeployPreview=false;
    bool bRecalling = false;
    FVector RecallStart = FVector::ZeroVector;
    float RecallElapsed = 0.f;
    bool bLeaving = false;
    bool bDriveEnabled = false;
    bool bAutomaticCamera = true;
    float BlendElapsed = -1.f;
    TWeakObjectPtr<class UQuadDeckComponent> Deck;
    void MoveSideways(const FInputActionValue& Value);
    void StartCrouch();
    void StopCrouch();
    void UpdateVisual();
    void SetOttoInput(bool bEnable);
};
