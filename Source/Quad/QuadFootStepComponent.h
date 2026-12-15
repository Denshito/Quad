#pragma once

#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "QuadFootStepComponent.generated.h"

class USkeletalMeshComponent;
class UQuadFootInteractionComponent;

UENUM(BlueprintType)
enum class EQuadLegControlMode : uint8
{
	// Reflection requires a zero entry; this is not a selectable control scheme.
	None = 0 UMETA(Hidden),
	// Preserve the serialized value used by existing Mode 8 assets.
	DualDirectButtons = 7
};

UENUM(BlueprintType)
enum class EQuadFootPhase : uint8
{
	Planted,
	Raising,
	Aiming,
	Lowering,
	PreparingLift,
	Returning
};

UCLASS(ClassGroup=(Quad), meta=(BlueprintSpawnableComponent))
class QUAD_API UQuadFootStepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	// Continue only the swings that were active at the moment of handoff.
	void BeginParking();
	void EndParking();
	UFUNCTION(BlueprintCallable, Category="Quad|Foot Step")
	bool InitializeFootSteps(USkeletalMeshComponent* SkeletalMesh);

	UFUNCTION(BlueprintCallable, Category="Quad|Foot Step", meta=(DeprecatedFunction, DeprecationMessage="Mode 8 reads both sticks and shoulder buttons directly; this legacy node does nothing."))
	void RequestFootSelection(int32 RequestedID);

	UFUNCTION(BlueprintCallable, Category="Quad|Foot Step", meta=(DeprecatedFunction, DeprecationMessage="Mode 8 reads both sticks and shoulder buttons directly; this legacy node does nothing."))
	void SetFootAimInput(FVector2D Input);

	UFUNCTION(BlueprintCallable, Category="Quad|Foot Step", meta=(DeprecatedFunction, DeprecationMessage="Mode 8 reads both sticks and shoulder buttons directly; this legacy node does nothing."))
	void ConfirmFootPlacement();

	UFUNCTION(BlueprintCallable, Category="Quad|Controls", meta=(DeprecatedFunction, DeprecationMessage="Mode 8 reads both sticks and shoulder buttons directly; this legacy node does nothing."))
	void CycleControlMode();

	UFUNCTION(BlueprintCallable, Category="Quad|Controls", meta=(DeprecatedFunction, DeprecationMessage="Mode 8 reads shoulder buttons directly; this legacy node does nothing."))
	void HandleLegControlButton(int32 LegID, bool bPressed);

	UFUNCTION(BlueprintPure, Category="Quad|Controls")
	FString GetControlModeLabel() const;

	UPROPERTY(BlueprintReadOnly, Category="Quad|Controls")
	EQuadLegControlMode ControlMode = EQuadLegControlMode::DualDirectButtons;


	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Controls", meta=(ClampMin="0.01", ClampMax="1.0"))
	float TriggerPressThreshold = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Controls")
	bool bShowControlMode = true;

	UFUNCTION(BlueprintCallable, Category="Quad|Foot Step")
	void AdvanceFootStep(float DeltaSeconds, float LiftClearance, float MoveSpeed, float MinKneeBend, float MaxKneeBend);

	UFUNCTION(BlueprintPure, Category="Quad|Foot Step")
	void GetLegPose(int32 LegID, FTransform& Target, FVector& Contact, FVector& Normal, float& Weight, bool& IsControlling) const;

	UFUNCTION(BlueprintPure, Category="Quad|Foot Step")
	FTransform ResolveFootBodyPose(const FTransform& SupportPose) const;

	UFUNCTION(BlueprintPure, Category="Quad|Foot Step")
	int32 GetActiveLegID() const;

	void ToggleFocusedGrip();

	UFUNCTION(BlueprintPure, Category="Quad|Foot Step")
	TArray<FVector> GetNominalContacts() const;

	UPROPERTY(BlueprintReadOnly, Category="Quad|Foot Step")
	EQuadFootPhase Phase = EQuadFootPhase::Planted;

	UPROPERTY(BlueprintReadOnly, Category="Quad|Foot Step")
	bool CandidateValid = false;

	UPROPERTY(BlueprintReadOnly, Category="Quad|Foot Step")
	FString LiftDiagnostic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Foot Step", meta=(ClampMin="1"))
	float ProbeDistance = 60.0f;


	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Foot Step", meta=(ClampMin="1"))
	float TerrainProbeRise = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quad|Foot Step", meta=(ClampMin="1"))
	float TerrainProbeDrop = 125.0f;

private:
	friend class FQuadLegControlsTest;
	friend class FQuadTerrainRecoveryTest;
	friend class FQuadGripControlsTest;

    static int32 HeadingQuarter(float Degrees);
    int32 ResolveHeadingLeg(int32 LogicalSlot) const;
    void UpdateHeadingMapping();
    TWeakObjectPtr<USceneComponent> HeadingSource;
    FVector InitialHeading = FVector::ForwardVector;
    FVector InitialHeadingUp = FVector::UpVector;
    int32 HeadingTurn = 0;
	void UpdateFootAimInput(FVector2D Input);
	void ProcessControlRequests();
	void BeginFootSelection(int32 RequestedID);
	void ConfirmFootPlacementInternal();
	bool bControlLandingRequested = false;
	int32 GripLandingSlot = INDEX_NONE;

	struct FLeg
	{
		FVector HipLocal;
		FVector RadialLocal;
		FVector NominalContact;
		FVector LocalSole;
		float UpperLength;
		float LowerLength;
		FQuat FootToContact;
		FTransform Planted;
		FVector Contact;
		FVector Normal;
		FHitResult LastConfirmedHit;
	};

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UQuadFootInteractionComponent> Interaction;

	TArray<FLeg> Legs;
	int32 ActiveLegID = INDEX_NONE;
	int32 FocusedLegID = INDEX_NONE;
	int32 LastRequestedID = INDEX_NONE;
	FVector2D AimInput = FVector2D::ZeroVector;
	FVector LiftNormal = FVector::UpVector;
	FVector Heading = FVector::ForwardVector;
	FTransform SwingPose;
	FVector AimStartSole = FVector::ZeroVector;
    FVector BodyFollowStartSole = FVector::ZeroVector;
	double AimStartSurfaceHeight = 0.0;
	FVector BodyPreparationOffset = FVector::ZeroVector;
	FTransform PreparedBodyPose;
	FVector BodyPreparationTarget = FVector::ZeroVector;
	TArray<FVector> LiftRoute;
	int32 RouteIndex = 1;
	bool bFootAirborne = false;
	bool bStepUpRoute = false;
	float StepUpClearance = 0.0f;
	float RecoveryClearance = 0.0f;
	float TerrainBodyHeight = 0.0f;
	bool bTriedStepUpCorrection = false;

	bool ConfirmRequested = false;
	bool LandingApproach = false;
	FHitResult LandingSurface;
	FTransform LandingPose;
	FVector LandingLocalPoint = FVector::ZeroVector;
	FVector LandingLocalNormal = FVector::UpVector;


 struct FIndependentSwing {
	int32 ActiveLegID = INDEX_NONE;
	int32 FocusedLegID = INDEX_NONE;
	int32 LastRequestedID = INDEX_NONE;
	FVector2D AimInput = FVector2D::ZeroVector;
	FVector LiftNormal = FVector::UpVector;
	FVector Heading = FVector::ForwardVector;
	FTransform SwingPose;
	FVector AimStartSole = FVector::ZeroVector;
    FVector BodyFollowStartSole = FVector::ZeroVector;
	double AimStartSurfaceHeight = 0.0;
	FVector BodyPreparationOffset = FVector::ZeroVector;
	FTransform PreparedBodyPose;
	FVector BodyPreparationTarget = FVector::ZeroVector;
	TArray<FVector> LiftRoute;
	int32 RouteIndex = 1;
	bool bFootAirborne = false;
	bool bStepUpRoute = false;
	float StepUpClearance = 0.0f;
	float RecoveryClearance = 0.0f;
	float TerrainBodyHeight = 0.0f;
	bool bTriedStepUpCorrection = false;

	bool ConfirmRequested = false;
	bool LandingApproach = false;
	FHitResult LandingSurface;
	FTransform LandingPose;
	FVector LandingLocalPoint = FVector::ZeroVector;
	FVector LandingLocalNormal = FVector::UpVector;
 EQuadFootPhase Phase = EQuadFootPhase::Planted;
 bool CandidateValid = false;
 FString LiftDiagnostic;
 bool bControlLandingRequested = false;
 int32 GripLandingSlot = INDEX_NONE;
 };
 FIndependentSwing OtherSwing;
	bool bParking[2] = {};
	bool bAwaitManualAim[2] = {};
	float ParkingTime = 0.f;
 bool bDualAdvancing = false;
 void SwapDualState();
 void AdvanceSingleFoot(float DeltaSeconds, float LiftClearance, float MoveSpeed, float MinKneeBend, float MaxKneeBend);
 void AdvanceDualFeet(float DeltaSeconds, float LiftClearance, float MoveSpeed, float MinKneeBend, float MaxKneeBend);
 bool BuildMode8BodyTarget(const FTransform& Current, FTransform& Target) const;
 mutable bool bMode8BodyCalibrated = false;
 mutable FVector Mode8BodyOffset = FVector::ZeroVector;
 void HandleDualButtonSide(int32 Side, FVector2D Input, bool FrontDown, bool RearDown);
 int32 DualHeldSlot[2] = {INDEX_NONE, INDEX_NONE};
 int32 GripSlots[4] = {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE};
 int32 DualDriveLeg[2] = {INDEX_NONE, INDEX_NONE};
 bool DualSelectorHeld[2] = {false, false};
 bool DualPlantLatch[2] = {false, false};
 void ToggleSideGrip(int32 Side, float MinBend, float MaxBend);

	FVector GetAimVelocity(const FVector& Normal, float MoveSpeed) const;
	void AdvanceGrips(float DeltaSeconds, float MoveSpeed, float MinBend, float MaxBend, int32 Side = INDEX_NONE);
	void BeginGripRecovery(int32 LegID);
	void BeginLowering();
	bool RefreshLandingSurface(const FLeg& Leg);
	void AdvanceSubstep(float DeltaSeconds, float Clearance, float MoveSpeed, float MinKneeBend, float MaxKneeBend);
	bool PlanInitialLift(const FLeg& Leg, float Clearance, float MinBend, float MaxBend);
	bool FindRecoveryLift(const FLeg& Leg, const FTransform& BodyPose, float Clearance, float MinBend, float MaxBend);
	bool FindLiftRoute(const FLeg& Leg, const FTransform& BodyPose, float Clearance, float MinBend, float MaxBend,
		const FVector* StepUpGoal = nullptr);
	bool CanTraverseSole(const FLeg& Leg, const FTransform& BodyPose, const FVector& From, const FVector& To,
		float MinBend, float MaxBend, FString* Reason = nullptr, bool bRecoverReach = false,
		float ReturnReachLimit = -1.0f) const;
	bool CanPrepareBody(const FTransform& From, const FTransform& To, float MinBend, float MaxBend) const;
	bool UpdateLandingCandidate(const FLeg& Leg, float MinBend, float MaxBend);
	void FinishLift(float Clearance);
	bool ProbeSurface(const FVector& PlanarPoint, const FVector& Normal, FHitResult& Hit, bool bTerrain = false) const;
	bool IsReachable(const FLeg& Leg, const FTransform& BodyPose, const FVector& Location, float MinBend,
		float MaxBend, float* Violation = nullptr) const;
	bool CanMoveSole(const FVector& From, const FVector& To, const FVector& Normal,
		const AActor* IgnoredActor = nullptr) const;
	FTransform MakeContactPose(const FLeg& Leg, const FVector& Contact, const FVector& Normal) const;
};
