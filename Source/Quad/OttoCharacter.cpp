#include "OttoCharacter.h"
#include "QuadDeckComponent.h"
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
}

void AOttoCharacter::AssignPilot(APlayerController* ControllerOwner)
{
    if (SwitchInput) return;
    // Keep the switch on the controller stack when possession recreates pawn input.
    Pilot = ControllerOwner;
    if (Pilot.IsValid() && Pilot->IsLocalController())
    {
        SwitchInput = NewObject<UInputComponent>(this);
        SwitchInput->RegisterComponent();
        SwitchInput->Priority = 100;
        SwitchInput->BindKey(EKeys::Tab, IE_Pressed, this, &AOttoCharacter::ExitMech);
        SwitchInput->BindKey(EKeys::W, IE_Pressed, this, &AOttoCharacter::EnterMech);
        SwitchInput->BindKey(EKeys::G, IE_Pressed, this, &AOttoCharacter::SwitchDeck);
        SwitchInput->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &AOttoCharacter::SwitchDeck);
        SwitchInput->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &AOttoCharacter::TogglePilot);
        Pilot->PushInputComponent(SwitchInput);
        if (Pilot->GetPawn()!=this) Stow();
    }
}

void AOttoCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Pilot.IsValid() && SwitchInput)
    {
        if (BlendElapsed >= 0) Pilot->bAutoManageActiveCameraTarget = bAutomaticCamera;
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
    if (Pilot.IsValid() && Pilot->GetPawn()==this) EnterMech();
    else ExitMech();
}

void AOttoCharacter::Stow()
{
    StopJumping();
    UnCrouch();
    ConsumeMovementInputVector();
    SetBase(nullptr);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    SetActorHiddenInGame(true);
}

void AOttoCharacter::SwitchDeck()
{
    if (!Pilot.IsValid() || !HasAuthority() || bLeaving || !Pilot->GetPawn()) return;
    if (auto* Current = Pilot->GetPawn()->FindComponentByClass<UQuadDeckComponent>())
        Current->Request(!Current->IsOpen());
}

void AOttoCharacter::ExitMech()
{
    if (!Pilot.IsValid() || !HasAuthority() || bLeaving || BlendElapsed>=0) return;
    APawn* Robot = Pilot->GetPawn();
    if (!Robot || Robot==this) return;
    Deck = Robot->FindComponentByClass<UQuadDeckComponent>();
    if (!Deck.IsValid() || Deck->IsMoving()) return;
    if (!Deck->IsStationary())
    {
        UQuadDeckComponent::Notify(TEXT("机甲尚未稳定"));
        return;
    }
    FVector Point;
    if (!Deck->FindExit(this,Point))
    {
        UQuadDeckComponent::Notify(TEXT("空间不足"));
        return;
    }
    if (!Deck->Request(true)) return;
    Mech = Robot;
    Deck->Park();
    bLeaving = true;
}

void AOttoCharacter::EnterMech()
{
    if (!Pilot.IsValid() || Pilot->GetPawn()!=this || !HasAuthority() || BlendElapsed>=0 ||
        !Mech.IsValid() || !Deck.IsValid() || !Deck->IsOccupiedBy(this)) return;
    SetOttoInput(false);
    Stow();
    BlendElapsed = 0;
    bDriveEnabled = false;
    bAutomaticCamera = Pilot->bAutoManageActiveCameraTarget;
    Pilot->bAutoManageActiveCameraTarget = false;
    Pilot->SetViewTargetWithBlend(Mech.Get(),1.f,VTBlend_EaseInOut,2.f,true);
}

void AOttoCharacter::UpdateBoarding(float Dt)
{
    if (!Pilot.IsValid() || !Mech.IsValid() || !Deck.IsValid()) return;
    if (bLeaving && !Deck->IsMoving())
    {
        bLeaving = false;
        FVector Point;
        if (!Deck->IsOpen() || !Deck->FindExit(this,Point) || Pilot->GetPawn()!=Mech.Get())
        {
            Deck->Resume();
            UQuadDeckComponent::Notify(TEXT("空间不足"));
            return;
        }
        auto* Motion = GetCharacterMovement();
        Motion->SetPlaneConstraintOrigin(Point);
        SetActorLocation(Point,false,nullptr,ETeleportType::TeleportPhysics);
        Motion->SetMovementMode(MOVE_Falling);
        if (bIsCrouched) Motion->UnCrouch(false);
        SetActorEnableCollision(true);
        SetActorHiddenInGame(false);
        // Uncrouching can shift the capsule up. The clearance query used a standing capsule.
        SetActorLocation(Point,false,nullptr,ETeleportType::TeleportPhysics);
        Pilot->Possess(this);
        if (Pilot->GetPawn()!=this)
        {
            Stow();
            Deck->Resume();
            return;
        }
        SetOttoInput(true);
        Pilot->SetViewTarget(this);
    }
    if (BlendElapsed < 0) return;
    BlendElapsed += Dt;
    if (!bDriveEnabled && BlendElapsed>=.5f)
    {
        Pilot->Possess(Mech.Get());
        if (Pilot->GetPawn()!=Mech.Get())
        {
            Pilot->SetViewTarget(this);
            Pilot->bAutoManageActiveCameraTarget = bAutomaticCamera;
            BlendElapsed = -1;
            bLeaving = true;
            return;
        }
        bDriveEnabled = true;
        Deck->Resume();
    }
    if (BlendElapsed>=1.f)
    {
        Pilot->bAutoManageActiveCameraTarget = bAutomaticCamera;
        BlendElapsed = -1;
    }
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
    UpdateBoarding(DeltaSeconds);
    if (!IsHidden()) UpdateVisual();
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
