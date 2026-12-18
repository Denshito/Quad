#include "QuadFlat.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
AQuadFlat::AQuadFlat()
{
    auto* Origin=CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));SetRootComponent(Origin);
    Plate=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("YellowPlatform"));Plate->SetupAttachment(Origin);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Plate->SetStaticMesh(Cube.Object);Plate->SetCollisionProfileName(TEXT("BlockAll"));
    Plate->ComponentTags.Add(TEXT("QuadWalkable"));Plate->CanCharacterStepUpOn=ECB_Yes;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Yellow(TEXT("/Game/Interactables/Flat/M_FlatYellow.M_FlatYellow"));
    if(Yellow.Succeeded()) Plate->SetMaterial(0,Yellow.Object);
    DetectionRegion=CreateDefaultSubobject<UBoxComponent>(TEXT("HiddenDetectionRegion"));DetectionRegion->SetupAttachment(Origin);
    DetectionRegion->SetCollisionEnabled(ECollisionEnabled::NoCollision);DetectionRegion->SetHiddenInGame(true);DetectionRegion->SetVisibility(false);
}
void AQuadFlat::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);Plate->SetRelativeScale3D(PlateSize/100.f);
    DetectionRegion->SetRelativeLocation(RegionOffset);DetectionRegion->SetBoxExtent(RegionExtent.GetAbs());
    DetectionRegion->SetHiddenInGame(true);DetectionRegion->SetVisibility(false);
}
bool AQuadFlat::ContainsMarker(const FVector& Point) const
{
    const FVector P=DetectionRegion->GetComponentTransform().InverseTransformPosition(Point);
    const FVector E=DetectionRegion->GetUnscaledBoxExtent();
    return FMath::Abs(P.X)<=E.X && FMath::Abs(P.Y)<=E.Y && FMath::Abs(P.Z)<=E.Z;
}
