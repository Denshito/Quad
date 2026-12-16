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
    bool Blocked(const FTransform& From, const FTransform& To, FHitResult& Hit) const;
    void Park();
    void Resume();
    bool IsParked() const { return bParked; }
    FTransform IdlePose() const;
    static void Notify(const FString& Message);
private:
    friend class FQuadDeckTest;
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
};
