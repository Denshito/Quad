#include "OttoCharacter.h"
#include "QuadFootStepComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputMappingContext.h"
#include "PaperFlipbook.h"
#include "PaperFlipbookComponent.h"

void UOttoMovementComponent::UpdateBasedMovement(float DeltaSeconds)
{
    const auto* Base = GetMovementBase();
    if (!Base || !Base->ComponentHasTag(TEXT("QuadWalkable")) || !bConstrainToPlane)
    {
        Super::UpdateBasedMovement(DeltaSeconds);
        return;
    }

    // Only platform motion may shift depth. Keep the camera upright and
    // resume planar locomotion at the actual swept position, even on exit.
    const bool bPreviousIgnoreRotation = bIgnoreBaseRotation;
    bIgnoreBaseRotation = true;
    SetPlaneConstraintEnabled(false);
    Super::UpdateBasedMovement(DeltaSeconds);
    if (UpdatedComponent) SetPlaneConstraintOrigin(UpdatedComponent->GetComponentLocation());
    SetPlaneConstraintEnabled(true);
    bIgnoreBaseRotation = bPreviousIgnoreRotation;
}

AOttoCharacter::AOttoCharacter(const FObjectInitializer& Initializer)
    : Super(Initializer.SetDefaultSubobjectClass<UOttoMovementComponent>(ACharacter::CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = false;
    GetCapsuleComponent()->InitCapsuleSize(32.f, 82.f);
    UCharacterMovementComponent* Motion = GetCharacterMovement();
    Motion->bRunPhysicsWithNoController = true;
    Motion->GetNavAgentPropertiesRef().bCanCrouch = true;
    Motion->SetCrouchedHalfHeight(49.f);
    Motion->MaxWalkSpeed = 260.f;
    Motion->MaxWalkSpeedCrouched = 120.f;
    Motion->JumpZVelocity = 500.f;
    Motion->AirControl = 0.6f;
    Motion->BrakingDecelerationWalking = 2000.f;
    GetSprite()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetSprite()->SetRelativeRotation(FRotator(0, 90, 0));

    CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(GetRootComponent());
    CameraArm->TargetArmLength = 850.f;
    CameraArm->TargetOffset.Z = 35.f;
    CameraArm->bDoCollisionTest = false;
    SideCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("SideCamera"));
    SideCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    SideCamera->FieldOfView = 55.f;
    SideCamera->PostProcessSettings.bOverride_MotionBlurAmount = true;
    SideCamera->PostProcessSettings.MotionBlurAmount = 0.f;
    // Prevent eye adaptation from bleaching the unlit sprite against a dark wall.
    auto& Post = SideCamera->PostProcessSettings;
    Post.bOverride_AutoExposureMinBrightness = Post.bOverride_AutoExposureMaxBrightness = true;
    Post.AutoExposureMinBrightness = Post.AutoExposureMaxBrightness = 0.f;
    Post.bOverride_AutoExposureBias = true;
    Post.AutoExposureBias = 0.f;
}

void AOttoCharacter::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    UpdateVisual();
}

void AOttoCharacter::BeginPlay()
{
    Super::BeginPlay();
    const FRotator Orientation(0, GetActorRotation().Yaw, 0);
    SetActorRotation(Orientation);
    Horizontal = GetActorRightVector();
    auto* Motion = GetCharacterMovement();
    Motion->SetPlaneConstraintOrigin(GetActorLocation());
    Motion->SetPlaneConstraintNormal(GetActorForwardVector());
    Motion->SetPlaneConstraintEnabled(true);

    // Keep the switch on the controller stack when possession recreates pawn input.
    Pilot = GetWorld()->GetFirstPlayerController();
    if (Pilot.IsValid() && Pilot->IsLocalController())
    {
        SwitchInput = NewObject<UInputComponent>(this);
        SwitchInput->RegisterComponent();
        SwitchInput->Priority = 100;
        SwitchInput->BindKey(EKeys::Tab, IE_Pressed, this, &AOttoCharacter::TogglePilot);
        SwitchInput->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &AOttoCharacter::TogglePilot);
        Pilot->PushInputComponent(SwitchInput);
    }
}

void AOttoCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Pilot.IsValid() && SwitchInput)
    {
        Pilot->PopInputComponent(SwitchInput);
        SetOttoInput(false);
    }
    Super::EndPlay(Reason);
}

void AOttoCharacter::SetOttoInput(bool bEnable)
{
    if (!Pilot.IsValid() || !OttoContext) return;
    if (auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Pilot->GetLocalPlayer()))
    {
        if (bEnable) Input->AddMappingContext(OttoContext, 100);
        else Input->RemoveMappingContext(OttoContext);
    }
}

void AOttoCharacter::TogglePilot()
{
    if (!Pilot.IsValid() || !HasAuthority()) return;
    APawn* Current = Pilot->GetPawn();
    const bool bEnter = Current != this;
    APawn* Robot = bEnter ? Current : Mech.Get();
    if (!IsValid(Robot)) return;
    auto* Step = Robot->FindComponentByClass<UQuadFootStepComponent>();
    if (!Step) return;

    APawn* Target = bEnter ? this : Robot;
    Pilot->Possess(Target);
    if (Pilot->GetPawn() != Target) return;
    Mech = Robot;
    if (bEnter)
    {
        Step->BeginParking();
    }
    else
    {
        Step->EndParking();
        StopJumping();
        UnCrouch();
        ConsumeMovementInputVector();
    }
    SetOttoInput(bEnter);
    Pilot->SetViewTarget(Target);
}

void AOttoCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    auto* Enhanced = Cast<UEnhancedInputComponent>(Input);
    if (!ensure(Enhanced && MoveAction && JumpAction && CrouchAction)) return;
    Enhanced->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AOttoCharacter::MoveSideways);
    Enhanced->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
    Enhanced->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
    Enhanced->BindAction(CrouchAction, ETriggerEvent::Started, this, &AOttoCharacter::StartCrouch);
    Enhanced->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AOttoCharacter::StopCrouch);
}

void AOttoCharacter::StartCrouch() { Crouch(); }
void AOttoCharacter::StopCrouch() { UnCrouch(); }

void AOttoCharacter::MoveSideways(const FInputActionValue& Value)
{
    const float Axis = Value.Get<float>();
    if (!FMath::IsNearlyZero(Axis)) Facing = FMath::Sign(Axis);
    AddMovementInput(Horizontal, Axis);
}

void AOttoCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateVisual();
}

void AOttoCharacter::UpdateVisual()
{
    const FVector Velocity = GetVelocity();
    const float Speed = FMath::Abs(FVector::DotProduct(Velocity, Horizontal));
    const bool bAir = GetCharacterMovement()->IsFalling();
    const bool bWalking = !bAir && Speed > 1.f;
    UPaperFlipbook* Clip = bWalking ? Walk : Idle;
    bool bCompress = false;
    if (bAir)
    {
        Clip = Velocity.Z > 0.f ? JumpUp : Fall;
    }
    else if (bIsCrouched)
    {
        UPaperFlipbook* Low = bWalking ? CrouchWalk : CrouchIdle;
        if (Low) Clip = Low;
        else bCompress = true;
    }
    auto* Visual = GetSprite();
    const float Height = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
    Visual->SetRelativeLocation(FVector(0, 0, -Height));
    Visual->SetRelativeScale3D(FVector(Facing, 1, bCompress ? Height / GetDefaultHalfHeight() : 1.f) * OttoSpriteScale);
    Visual->SetFlipbook(Clip ? Clip : Idle.Get());
    Visual->SetPlayRate(bWalking ? Speed / FMath::Max(1.f, WalkReferenceSpeed) : 1.f);
}
