#pragma once
#include "QuadFootExamples.h"
#include "QuadTube3.generated.h"
class AOttoCharacter;
class USphereComponent;
UCLASS(Blueprintable)
class QUAD_API AQuadTube3 : public AQuadFootMechanism
{
    GENERATED_BODY()
public:
    AQuadTube3();
    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float Dt) override;
    virtual bool LockAtSlot() override;
    virtual FQuadGrip TryBeginGrip_Implementation(const FQuadFootContact& Contact,int32 GripID) override;
    virtual FVector GetGripMotionAxis_Implementation(const FQuadFootContact& Contact,int32 GripID,FVector GrabPoint) override;
    virtual EQuadGripMode DriveGrip_Implementation(const FQuadFootContact& Contact,int32 GripID,FVector Velocity,float Dt) override;
    virtual void EndGrip_Implementation(const FQuadFootContact& Contact,int32 GripID,EQuadGripEndReason Reason) override;
    bool ContainsPilot(const AOttoCharacter* Pilot,int32 End) const;
    FVector MouthPoint(int32 End) const;
    bool IsSlotArmed() const { return bSlotArmed; }
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Tube3") TObjectPtr<UStaticMeshComponent> CenterBand;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Tube3") TObjectPtr<UStaticMeshComponent> PilotSurface;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Tube3") TObjectPtr<USphereComponent> LeftMouthRegion;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Tube3") TObjectPtr<USphereComponent> RightMouthRegion;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Tube3|Unlock",meta=(DisplayName="Locked Wiggle Input Limit")) float SlideSpeed=160.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Tube3") float LockedWiggleLimit=6.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Tube3") float UnlockExcursion=3.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Tube3") float MouthStandOff=100.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Tube3") float MouthHeight=-28.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Tube3") float EntryDistance=180.f;
    UPROPERTY(EditDefaultsOnly,BlueprintReadOnly,Category="Tube3") bool bShowEntryPrompt=true;
private:
    UPROPERTY(Transient) TObjectPtr<class UPhysicalMaterial> SlideMaterial;
    TWeakObjectPtr<AActor> Driver;
    int32 DriverLeg=INDEX_NONE,DriverGrip=0,FirstExcursion=0;
    FVector PlaneNormal=FVector::ForwardVector;
    FTransform LockedPose;
    float Wiggle=0.f;
    double ExcursionTime=0.;
    bool bSlotArmed=true;
    void ConfigureSlide();
    void UpdateMouths();
    void MoveLockedBody(const FVector& Location);
    bool TouchesAnySlot() const;
};
