#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QuadDeckComponent.generated.h"

class UBoxComponent;
class AOttoCharacter;

UCLASS()
class QUAD_API UQuadDeckComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UQuadDeckComponent();
    void Install(USkeletalMeshComponent* InBody);
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick) override;
    bool Request(bool Open);
    bool IsOpen() const { return Alpha >= 1.f; }
    bool IsMoving() const { return Goal != Alpha; }
    bool IsStationary() const;
    bool IsOccupiedBy(const AOttoCharacter* Otto) const;
    bool FindExit(AOttoCharacter* Otto, FVector& Point) const;
    FVector PilotRecallPoint() const;
    bool FindPilotExit(AOttoCharacter* Otto, FVector& Point) const;
    bool GetPilotMarkerPoint(const AOttoCharacter* Otto,FVector& Point,class UPrimitiveComponent** Backdrop=nullptr) const;
    bool IsPilotInMarker(const AOttoCharacter* Otto) const;
    void SetPilotPreview(bool Visible) { bPilotPreview=Visible; }
    bool IsPilotMarkerVisible() const { return bPilotMarkerVisible; }
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Quad|Pilot")
    float PilotRightOffset=290.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Quad|Pilot",meta=(ClampMin="0"))
    float PilotWallOutset=12.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Quad|Pilot",meta=(ClampMin="0"))
    float MarkerBehindPilot=5.f;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Quad|Pilot")
    FVector PilotMarkerHalfSize=FVector(80,80,100);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Quad|Pilot",meta=(ClampMin="0.1"))
    float PilotMarkerVisualScale=.8f;
    bool Blocked(const FTransform& From, const FTransform& To, FHitResult& Hit) const;
    void Park();
    void CarrySupport(const FVector& Delta);
    void Resume();
    bool IsParked() const { return bParked; }
    FTransform IdlePose() const;
    static void Notify(const FString& Message);
private:
    friend class FQuadDeckTest;
    friend class FOttoPilotSwitchTest;
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Plate;
    UPROPERTY() TObjectPtr<UBoxComponent> Floor;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Hardware;
    UPROPERTY() TObjectPtr<USkeletalMesh> Shell;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Parts;
    UPROPERTY() TSubclassOf<AOttoCharacter> OttoClass;
    FTransform Rest, Last;
    float StillTime = 0;
    float Alpha = 0, Goal = 0;
    bool bParked = false, bCheckedPilot = false, bReturning = false;
    double IdleStart = 0;
    FTransform Pose(const FTransform& Base, float Progress) const;
    bool Trace(const FTransform& A, const FTransform& B, FHitResult& Hit) const;
    void Place();
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> PilotMarkerMesh;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> PilotMarkerMaterial;
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> PilotMarkerTexture;
    UPROPERTY(Transient) TObjectPtr<class UTexture2D> PilotRecallTexture;
    double PilotMarkerStart=0.;
    bool bPilotPreview=false,bPilotMarkerVisible=false;
    void UpdatePilotMarker(const AOttoCharacter* Otto);
};
