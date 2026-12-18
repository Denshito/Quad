#include "OttoCharacter.h"
#include "QuadDeckComponent.h"
#include "QuadTube1.h"
#include "QuadTubePassage.h"
#include "QuadBridgeGroup.h"
#include "QuadCameraZoneModifier.h"
#include "QuadTubePromptWidget.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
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
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInterface.h"

void UOttoMovementComponent::UpdateBasedMovement(float DeltaSeconds)
{
    const auto* Base = GetMovementBase();
    if (!Base || !Base->ComponentHasTag(TEXT("QuadWalkable")) || !bConstrainToPlane)
    {
        Super::UpdateBasedMovement(DeltaSeconds);
        return;
    }

    // A moving platform must not move the character's fixed depth plane.
    const bool bPreviousIgnoreRotation = bIgnoreBaseRotation;
    bIgnoreBaseRotation = true;
    const bool Bridge=Base->ComponentHasTag(TEXT("QuadBridgeSurface"));
    if (Bridge) SetPlaneConstraintEnabled(false);
    Super::UpdateBasedMovement(DeltaSeconds);
    if (Bridge) { if (UpdatedComponent) SetPlaneConstraintOrigin(UpdatedComponent->GetComponentLocation());SetPlaneConstraintEnabled(true); }
    bIgnoreBaseRotation = bPreviousIgnoreRotation;
}

AOttoCharacter::AOttoCharacter(const FObjectInitializer& Initializer)
    : Super(Initializer.SetDefaultSubobjectClass<UOttoMovementComponent>(ACharacter::CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<USoundBase> TubeSound(TEXT("/Game/Audio/Tube/S_TubeTransit.S_TubeTransit"));
    TubeTransitSound=TubeSound.Object;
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
        SwitchInput->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &AOttoCharacter::RecallPilot);
        SwitchInput->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, this, &AOttoCharacter::ForceRecallPilot);
        SwitchInput->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &AOttoCharacter::TogglePilot);
        Pilot->PushInputComponent(SwitchInput);
        if (Pilot->GetPawn()!=this) Stow();
    }
}

void AOttoCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    StopTubeAudio();
    if (TubePrompt) { TubePrompt->RemoveFromParent();TubePrompt=nullptr; }
    bTubeCameraHeld=false;bBridgeViewActive=false;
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
    if (bRecalling || bTubeTransit) return;
    if (Pilot.IsValid() && Pilot->GetPawn()==this) EnterMech();
    else ExitMech();
}

void AOttoCharacter::Stow()
{
    StopTubeAudio();
    bTubeCameraHeld=false;bBridgeViewActive=false;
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
    if (!Pilot.IsValid() || !HasAuthority() || bRecalling || bTubeTransit) return;
    APawn* Robot = Pilot->GetPawn();
    if (!Robot || Robot==this) return;
    Mech = Robot;
    Deck = Robot->FindComponentByClass<UQuadDeckComponent>();
    if (!Deck.IsValid()) return;
    if (!bDeployed)
    {
        if(!bDeployPreview)
        {
            bDeployPreview=true;Deck->SetPilotPreview(true);return;
        }
        FVector Point;
        if (!Deck->FindPilotExit(this,Point))
        {
            UQuadDeckComponent::Notify(TEXT("空间不足"));
            return;
        }
        auto* Motion = GetCharacterMovement();
        const FVector Normal = GetActorForwardVector().GetSafeNormal2D();
        Motion->SetPlaneConstraintNormal(Normal);
        Motion->SetPlaneConstraintOrigin(Point);
        Motion->SetPlaneConstraintEnabled(true);
        GetCapsuleComponent()->IgnoreActorWhenMoving(Robot,true);
        SetActorLocation(Point,false,nullptr,ETeleportType::TeleportPhysics);
        SetActorEnableCollision(true);
        SetActorHiddenInGame(false);
        Motion->SetMovementMode(MOVE_Falling);
        bDeployed = true;bDeployPreview=false;Deck->SetPilotPreview(false);
    }
    Deck->Park();
    Pilot->Possess(this);
    if (Pilot->GetPawn()!=this) { Deck->Resume(); return; }
    SetOttoInput(true);
    Pilot->SetViewTarget(this);
}

void AOttoCharacter::EnterMech()
{
    if (!Pilot.IsValid() || Pilot->GetPawn()!=this || !HasAuthority() || bRecalling || !Mech.IsValid()) return;
    bTubeCameraHeld=false;bBridgeViewActive=false;
    SetOttoInput(false);
    StopJumping();
    ConsumeMovementInputVector();
    GetCharacterMovement()->StopMovementImmediately();
    Pilot->Possess(Mech.Get());
    if (Pilot->GetPawn()==Mech.Get())
    {
        if (Deck.IsValid()) Deck->Resume();
        Pilot->SetViewTarget(Mech.Get());
    }
    else SetOttoInput(true);
}

void AOttoCharacter::RecallPilot() { BeginRecall(false); }
void AOttoCharacter::ForceRecallPilot() { BeginRecall(true); }
void AOttoCharacter::BeginRecall(bool Force)
{
    if (!Pilot.IsValid() || !HasAuthority() || bRecalling || (bTubeTransit && !Force)) return;
    if (!Mech.IsValid() && Pilot->GetPawn()!=this) Mech=Pilot->GetPawn();
    if (!Mech.IsValid()) return;
    Deck=Mech->FindComponentByClass<UQuadDeckComponent>();
    if (!bDeployed)
    {
        bDeployPreview=false;if(Deck.IsValid()) Deck->SetPilotPreview(false);
        Pilot->Possess(Mech.Get());
        if (Deck.IsValid()) Deck->Resume();
        return;
    }
    if(!Force && (!Deck.IsValid() || !Deck->IsPilotInMarker(this))) return;
    StopTubeAudio(true);TubeVisualVelocity=FVector::ZeroVector;
    bTubeCameraHeld=false;bBridgeViewActive=false;
    bTubeTransit=false;
    TransitTube.Reset();
    SetOttoInput(false);
    StopJumping();
    ConsumeMovementInputVector();
    SetBase(nullptr);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    GetCharacterMovement()->SetPlaneConstraintEnabled(false);
    SetActorEnableCollision(false);
    RecallStart=GetActorLocation();
    RecallElapsed=0.f;
    bRecalling=true;
}

void AOttoCharacter::UpdateBoarding(float Dt)
{
    if (!bRecalling) return;
    if (!Pilot.IsValid() || !Mech.IsValid())
    {
        bRecalling=bDeployed=false;
        Stow();
        return;
    }
    RecallElapsed+=FMath::Max(0.f,Dt);
    const float T=FMath::Clamp(RecallElapsed/.5f,0.f,1.f);
    const FVector Target=Deck.IsValid() ? Deck->PilotRecallPoint() : Mech->GetActorLocation();
    SetActorLocation(FMath::Lerp(RecallStart,Target,FMath::SmoothStep(0.f,1.f,T)),false,nullptr,ETeleportType::TeleportPhysics);
    if (T>=1.f)
    {
        Stow();
        bRecalling=bDeployed=false;
        Pilot->Possess(Mech.Get());
        if (Deck.IsValid()) Deck->Resume();
        Pilot->SetViewTarget(Mech.Get());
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

void AOttoCharacter::StartCrouch()
{
    if (bTubeTransit || bRecalling) return;
    const auto* PC=Cast<APlayerController>(GetController());
    if (PC && PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right) && TryWorldInteraction()) return;
    Crouch();
}
void AOttoCharacter::StopCrouch() { UnCrouch(); }

void AOttoCharacter::MoveSideways(const FInputActionValue& Value)
{
    if (bTubeTransit || bRecalling) return;
    const float Axis = Value.Get<float>();
    if (!FMath::IsNearlyZero(Axis)) Facing = FMath::Sign(Axis);
    AddMovementInput(Horizontal, Axis);
}

void AOttoCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateBoarding(DeltaSeconds);
    if (!bTubeTransit && !bRecalling)
        if (auto* PC=Cast<APlayerController>(GetController()))
            if (PC->IsLocalController() && PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) TryWorldInteraction();
    UpdateTubeTransit(DeltaSeconds);
    UpdateTubePrompt();
    if (!IsHidden()) UpdateVisual();
}

void AOttoCharacter::UpdateVisual()
{
    const FVector Velocity = bTubeTransit ? TubeVisualVelocity : GetVelocity();
    const float SideSpeed=FVector::DotProduct(Velocity,Horizontal);
    if (bTubeTransit && !FMath::IsNearlyZero(SideSpeed)) Facing=FMath::Sign(SideSpeed);
    const float Speed = bTubeTransit ? Velocity.Size() : FMath::Abs(SideSpeed);
    const bool bAir = !bTubeTransit && GetCharacterMovement()->IsFalling();
    const bool bWalking = bTubeTransit || (!bAir && Speed > 1.f);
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

bool AOttoCharacter::TryUseTube()
{
    if (bTubeTransit || bRecalling || !HasAuthority() || !GetController()) return false;
    AActor* Best=nullptr; int32 End=0; double Distance=DBL_MAX;
    for (AActor* Tube : QuadTubePassage::GetTubes(GetWorld()))
    {
        for (int32 Side=0;Side<2;++Side)
        {
            const double D=FVector::DistSquared(GetActorLocation(),QuadTubePassage::MouthPoint(Tube,Side));
            if (QuadTubePassage::ContainsPilot(Tube,this,Side) && D<Distance) { Best=Tube;End=Side;Distance=D; }
        }
    }
    if (!Best) return false;
    auto* Motion=GetCharacterMovement();
    const FVector Exit=ProjectToPilotPlane(QuadTubePassage::MouthPoint(Best,1-End));
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TubeExit),false,this);Query.AddIgnoredActor(Best);AddPilotBackdropToQuery(Query);
    if (GetWorld()->OverlapBlockingTestByChannel(Exit,FQuat::Identity,ECC_Pawn,
        TubeExitCollisionShape(),Query))
    { UQuadDeckComponent::Notify(TEXT("管道出口被挡住")); return true; }
    SetOttoInput(false);
    StopJumping();UnCrouch();ConsumeMovementInputVector();SetBase(nullptr);
    Motion->StopMovementImmediately();Motion->DisableMovement();
    SetActorEnableCollision(false);
    // Freeze the actual player view, without detaching or moving the follow camera.
    Super::CalcCamera(0.f,TubeHeldView);
    if (const auto* PC=Cast<APlayerController>(GetController()))
        if (PC->PlayerCameraManager && PC->GetViewTarget()==this)
        {
            TubeHeldView=PC->PlayerCameraManager->GetCameraCacheView();
            UQuadCameraZoneModifier::RemoveAppliedOffset(PC,TubeHeldView);
        }
    TubeCameraOffset=TubeHeldView.Location-GetActorLocation();
    TubeCameraDestination=Exit+TubeCameraOffset;
    TubeCameraUnlockTime=GetWorld()->GetTimeSeconds()+1.0;
    bBridgeViewActive=false;
    bTubeCameraHeld=true;
    TubeStart=GetActorLocation();TubeEntrance=End;TubeElapsed=0.f;TransitTube=Best;bTubeTransit=true;
    if (TubePrompt) TubePrompt->SetVisibility(ESlateVisibility::Collapsed);
    TubeVisualVelocity=(Exit-TubeStart)/AQuadTube1::TransitSeconds;
    StopTubeAudio();
    if (TubeTransitSound) TubeAudio=UGameplayStatics::SpawnSound2D(this,TubeTransitSound);
    UpdateVisual();
    return true;
}

void AOttoCharacter::FinishTubeTransit(const FVector& Point)
{
    StopTubeAudio(true);
    TubeVisualVelocity=FVector::ZeroVector;
    GetCharacterMovement()->SetPlaneConstraintOrigin(Point);
    SetActorLocation(Point,false,nullptr,ETeleportType::TeleportPhysics);
    bTubeTransit=false;TransitTube.Reset();
    SetActorEnableCollision(true);
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    SetOttoInput(true);
}

void AOttoCharacter::UpdateTubeTransit(float Dt)
{
    if (!bTubeTransit) return;
    if (!TransitTube.IsValid()) { bTubeCameraHeld=false;FinishTubeTransit(TubeStart);return; }
    StopJumping();ConsumeMovementInputVector();
    TubeElapsed+=FMath::Max(0.f,Dt);
    auto* Motion=GetCharacterMovement();
    const FVector Exit=ProjectToPilotPlane(QuadTubePassage::MouthPoint(TransitTube.Get(),1-TubeEntrance));
    TubeCameraDestination=Exit+TubeCameraOffset;
    const float T=FMath::Clamp(TubeElapsed/FMath::Max(.1f,AQuadTube1::TransitSeconds),0.f,1.f);
    const FVector Next=FMath::Lerp(TubeStart,Exit,T);
    TubeVisualVelocity=(Next-GetActorLocation())/FMath::Max(Dt,UE_SMALL_NUMBER);
    SetActorLocation(Next,false,nullptr,ETeleportType::TeleportPhysics);
    if (T>=1.f)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(TubeExit),false,this);Query.AddIgnoredActor(TransitTube.Get());AddPilotBackdropToQuery(Query);
        const bool Blocked=GetWorld()->OverlapBlockingTestByChannel(Exit,FQuat::Identity,ECC_Pawn,
            TubeExitCollisionShape(),Query);
        FinishTubeTransit(Blocked ? TubeStart : Exit);
        if (Blocked) UQuadDeckComponent::Notify(TEXT("管道出口被挡住"));
    }
}

void AOttoCharacter::BeginBridgeView(AQuadBridgeGroup* Bridge)
{
    if(!Bridge || !GetWorld()) return;
    Super::CalcCamera(0.f,BridgeOriginView);
    if(const auto* PC=Cast<APlayerController>(GetController()))
        if(PC->PlayerCameraManager && PC->GetViewTarget()==this)
        {
            BridgeOriginView=PC->PlayerCameraManager->GetCameraCacheView();
            UQuadCameraZoneModifier::RemoveAppliedOffset(PC,BridgeOriginView);
        }
    BridgeViewDistance=FMath::Max(200.f,FVector::Dist(BridgeOriginView.Location,GetActorLocation()));
    ViewBridge=Bridge;BridgeViewStart=GetWorld()->GetTimeSeconds();bBridgeViewActive=true;
    bTubeCameraHeld=false;
}

void AOttoCharacter::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    Super::CalcCamera(DeltaTime,OutResult);
    if(!GetWorld()) return;
    if(bBridgeViewActive)
    {
        if(auto* Bridge=ViewBridge.Get())
        {
            const double Now=GetWorld()->GetTimeSeconds();
            const float T=float(Now-BridgeViewStart);
            FMinimalViewInfo FocusView=BridgeOriginView;
            const float Distance=BridgeViewDistance;
            FocusView.Location=Bridge->GetCloseFocus()-BridgeOriginView.Rotation.Vector()*Distance;
            auto Ease=[](float A){return 1.f-FMath::Pow(1.f-FMath::Clamp(A,0.f,1.f),3.f);};
            if(T<1.f)
            {
                OutResult=BridgeOriginView;
                OutResult.Location=FMath::Lerp(BridgeOriginView.Location,FocusView.Location,Ease(T));return;
            }
            const double ReturnStart=FMath::Max(BridgeViewStart+1.0,Bridge->ClosedAtTime+.5);
            if(!Bridge->bClosed || Now<ReturnStart) {OutResult=FocusView;return;}
            const float BackT=float(Now-ReturnStart);
            if(BackT<1.f)
            {
                const FMinimalViewInfo Live=OutResult;OutResult=FocusView;
                OutResult.Location=FMath::Lerp(FocusView.Location,Live.Location,Ease(BackT));
                OutResult.Rotation=FQuat::Slerp(FocusView.Rotation.Quaternion(),Live.Rotation.Quaternion(),Ease(BackT)).Rotator();
                OutResult.FOV=FMath::Lerp(FocusView.FOV,Live.FOV,Ease(BackT));return;
            }
        }
        bBridgeViewActive=false;
    }
    if (!bTubeCameraHeld) return;
    const double ReturnElapsed=GetWorld()->GetTimeSeconds()-TubeCameraUnlockTime;
    if (ReturnElapsed<0.0) { OutResult=TubeHeldView;return; }
    if (ReturnElapsed<AQuadTube1::TransitSeconds-1.f)
    {
        // Reach the exit's normal follow view by t=2s, then wait there until the pilot arrives.
        const float T=FMath::Clamp(float(ReturnElapsed),0.f,1.f);
        const float Alpha=1.f-FMath::Pow(1.f-T,3.f);
        OutResult=TubeHeldView;
        OutResult.Location=FMath::Lerp(TubeHeldView.Location,TubeCameraDestination,Alpha);
        return;
    }
    bTubeCameraHeld=false;bBridgeViewActive=false;
}

void AOttoCharacter::StopTubeAudio(bool Fade)
{
    if (IsValid(TubeAudio))
    {
        if (Fade) TubeAudio->FadeOut(.08f,0.f);
        else TubeAudio->Stop();
    }
    TubeAudio=nullptr;
}

void AOttoCharacter::UpdateTubePrompt()
{
    auto* PC=Cast<APlayerController>(GetController());
    bool Show=false;
    if (PC && PC->IsLocalController() && !IsHidden() && !bTubeTransit && !bRecalling)
        for (AActor* Tube : QuadTubePassage::GetTubes(GetWorld()))
            if (QuadTubePassage::ShowsPrompt(Tube) && (QuadTubePassage::ContainsPilot(Tube,this,0) || QuadTubePassage::ContainsPilot(Tube,this,1))) { Show=true;break; }
    if (!Show && PC && PC->IsLocalController() && !IsHidden() && !bTubeTransit && !bRecalling)
        for (TActorIterator<AQuadBridgeGroup> It(GetWorld());It;++It)
            if (!It->bActivated && It->ContainsPilot(this)) { Show=true;break; }
    if (Show && !TubePrompt)
    {
        TubePrompt=CreateWidget<UQuadTubePromptWidget>(PC);
        TubePrompt->AddToPlayerScreen(20);
    }
    if (TubePrompt) TubePrompt->SetVisibility(Show ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

bool AOttoCharacter::IsTubePromptVisible() const
{
    return TubePrompt && TubePrompt->IsInViewport() && TubePrompt->GetVisibility()==ESlateVisibility::HitTestInvisible;
}

bool AOttoCharacter::TryWorldInteraction()
{
    if (bTubeTransit || bRecalling) return false;
    for (TActorIterator<AQuadBridgeGroup> It(GetWorld());It;++It)
        if (It->TryActivate(this)) return true;
    return TryUseTube();
}

void AOttoCharacter::SetPilotBackdrop(UPrimitiveComponent* Component)
{
    if(PilotBackdrop.Get()!=Component)
    {
        if(PilotBackdrop.IsValid()) GetCapsuleComponent()->IgnoreComponentWhenMoving(PilotBackdrop.Get(),false);
        PilotBackdrop=Component;
    }
    if(Component) GetCapsuleComponent()->IgnoreComponentWhenMoving(Component,true);
    if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Otto/Materials/M_OttoWallPlane.M_OttoWallPlane"))) GetSprite()->SetMaterial(0,Material);
    GetSprite()->SetTranslucentSortPriority(0);
}
FVector AOttoCharacter::ProjectToPilotPlane(const FVector& Point) const
{
    return PilotBackdrop.IsValid() ? FVector::PointPlaneProject(Point,GetCharacterMovement()->GetPlaneConstraintOrigin(),GetCharacterMovement()->GetPlaneConstraintNormal()) : Point;
}
void AOttoCharacter::AddPilotBackdropToQuery(FCollisionQueryParams& Query) const
{
    if(PilotBackdrop.IsValid()) Query.AddIgnoredComponent(PilotBackdrop.Get());
}

FCollisionShape AOttoCharacter::TubeExitCollisionShape() const
{
    const float Scale=FMath::Clamp(TubeExitClearanceScale,.5f,1.f);
    return FCollisionShape::MakeCapsule(GetCapsuleComponent()->GetScaledCapsuleRadius()*Scale,
        GetDefaultHalfHeight()*GetCapsuleComponent()->GetShapeScale()*Scale);
}
