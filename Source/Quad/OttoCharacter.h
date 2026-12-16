#pragma once

#include "CoreMinimal.h"
#include "PaperCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "OttoCharacter.generated.h"

class UCameraComponent;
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
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;

    UFUNCTION(BlueprintCallable, Category="Otto")
    void TogglePilot();
    void AssignPilot(APlayerController* ControllerOwner);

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
