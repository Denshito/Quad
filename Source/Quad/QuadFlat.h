#pragma once
#include "GameFramework/Actor.h"
#include "QuadFlat.generated.h"
class UStaticMeshComponent;
class UBoxComponent;
UCLASS(Blueprintable)
class QUAD_API AQuadFlat : public AActor
{
    GENERATED_BODY()
public:
    AQuadFlat();
    virtual void OnConstruction(const FTransform& Transform) override;
    bool ContainsMarker(const FVector& Point) const;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flat")
    TObjectPtr<UStaticMeshComponent> Plate;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Flat")
    TObjectPtr<UBoxComponent> DetectionRegion;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flat|Layout")
    FVector PlateSize=FVector(40,400,20);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flat|Detection",meta=(MakeEditWidget="true"))
    FVector RegionOffset=FVector(0,0,150);
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flat|Detection")
    FVector RegionExtent=FVector(140,260,180);
};
