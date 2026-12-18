#include "QuadSelectedLegComponent.h"

#include "Components/LineBatchComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Math/RotationMatrix.h"
#include "GameFramework/Actor.h"
#include "QuadFootStepComponent.h"
#include "QuadFootInteractionComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "QuadDirectionWidget.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
	struct FLegSockets
	{
		FName Hip, Knee, Foot;
	};

	const FLegSockets LegSockets[] = {
		{TEXT("Hip0"), TEXT("Knee0"), TEXT("Foot0")},
		{TEXT("Hip1"), TEXT("Knee1"), TEXT("Foot1")},
		{TEXT("Hip2"), TEXT("Knee2"), TEXT("Foot2")},
		{TEXT("Hip3"), TEXT("Knee3"), TEXT("Foot3")},
	};

	void AddSegmentBox(TArray<FBatchedLine>& Edges, const FVector& Start, const FVector& End, const FVector& Up, const FLinearColor& Color, const float Thickness)
	{
		const FVector Axis = End - Start;
		if (Axis.IsNearlyZero())
		{
			return;
		}

		const FMatrix Basis = FRotationMatrix::MakeFromXZ(Axis, Up);
		const FVector Center = (Start + End) * 0.5;
		const FVector HalfLength = Basis.GetUnitAxis(EAxis::X) * (Axis.Size() * 0.5 + 12.0);
		const FVector HalfWidth = Basis.GetUnitAxis(EAxis::Y) * 58.0;
		const FVector HalfHeight = Basis.GetUnitAxis(EAxis::Z) * 48.0;
		FVector Corners[8];
		for (int32 Index = 0; Index < 8; ++Index)
		{
			Corners[Index] = Center + (Index & 1 ? HalfLength : -HalfLength)
				+ (Index & 2 ? HalfWidth : -HalfWidth) + (Index & 4 ? HalfHeight : -HalfHeight);
		}
		for (int32 Index = 0; Index < 8; ++Index)
		{
			for (const int32 Bit : {1, 2, 4})
			{
				if (!(Index & Bit))
				{
					Edges.Emplace(Corners[Index], Corners[Index | Bit], Color, -1.0f, Thickness, SDPG_World);
				}
			}
		}
	}
}

UQuadSelectedLegComponent::UQuadSelectedLegComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UQuadSelectedLegComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	Mesh = Owner->FindComponentByClass<USkeletalMeshComponent>();
	FootStep = Owner->FindComponentByClass<UQuadFootStepComponent>();
	if (!Mesh || !FootStep)
	{
		SetComponentTickEnabled(false);
		return;
	}

	    if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")))
    {
        if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/MechDirection/M_MechDirection.M_MechDirection")))
        {
            DirectionDisc = NewObject<UStaticMeshComponent>(Owner, TEXT("MechDirectionDisc"));
            DirectionDisc->SetStaticMesh(Plane);
            DirectionDiscMaterial = UMaterialInstanceDynamic::Create(Material, this);
            DirectionDisc->SetMaterial(0, DirectionDiscMaterial);
            DirectionDiscMaterial->SetScalarParameterValue(TEXT("DiscOpacity"), 0.0f);
            DirectionDisc->SetVisibility(false);
            DirectionDisc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            DirectionDisc->SetGenerateOverlapEvents(false);
            DirectionDisc->SetCastShadow(false);
            DirectionDisc->SetCanEverAffectNavigation(false);
            DirectionDisc->RegisterComponent();
            if(auto* OverlayMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/UI/MechDirection/M_ControlOverlay.M_ControlOverlay")))
            {
                DirectionOverlay=NewObject<UStaticMeshComponent>(Owner,TEXT("ControlDirectionOverlay"));
                DirectionOverlay->SetStaticMesh(Plane);
                DirectionOverlayMaterial=UMaterialInstanceDynamic::Create(OverlayMaterial,this);
                DirectionOverlay->SetMaterial(0,DirectionOverlayMaterial);
                DirectionOverlayMaterial->SetScalarParameterValue(TEXT("DiscOpacity"),0.f);
                DirectionOverlay->SetVisibility(false);DirectionOverlay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                DirectionOverlay->SetGenerateOverlapEvents(false);DirectionOverlay->SetCastShadow(false);
                DirectionOverlay->SetCanEverAffectNavigation(false);DirectionOverlay->SetTranslucentSortPriority(20);
                DirectionOverlay->RegisterComponent();
            }
        }
    }
    Lines = NewObject<ULineBatchComponent>(Owner, NAME_None, RF_Transient);
	Lines->RegisterComponent();
	Lines->SetComponentTickEnabled(false);
	AddTickPrerequisiteActor(Owner);
	AddTickPrerequisiteComponent(Mesh);
}

void UQuadSelectedLegComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (DirectionHUD) { DirectionHUD->RemoveFromParent(); DirectionHUD = nullptr; }
	if (DirectionDisc) { DirectionDisc->DestroyComponent(); DirectionDisc = nullptr; }
    if(DirectionOverlay){DirectionOverlay->DestroyComponent();DirectionOverlay=nullptr;}
	if (Lines)
	{
		Lines->DestroyComponent();
		Lines = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UQuadSelectedLegComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Lines || !Mesh)
	{
		return;
	}
	UpdateDirectionDisc(DeltaTime);
	Lines->Flush();
    TArray<FBatchedLine> Edges;
    Edges.Reserve(96);
    const UQuadFootInteractionComponent* Interaction = GetOwner()->FindComponentByClass<UQuadFootInteractionComponent>();
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(LegSockets); ++Index)
    {
        FTransform Target; FVector Contact, Normal; float Weight; bool Selected;
        FootStep->GetLegPose(Index, Target, Contact, Normal, Weight, Selected);
        const bool Interacting = Interaction && Interaction->GetGripMode(Index) != EQuadGripMode::None;
        if (!Selected && !Interacting) continue;
        // Dim thin lines suggest a subdued overlay without translucent materials.
        // Do not depend on line-batcher alpha blending, which varies by render path.
        const FLinearColor Color = Interacting
            ? (Selected ? FLinearColor(1.0f, 0.85f, 0.05f) : FLinearColor(0.60f, 0.51f, 0.03f))
            : FLinearColor::Red;
        const float Thickness = Interacting ? (Selected ? 3.0f : 2.25f) : 2.0f;
        const FLegSockets& Sockets = LegSockets[Index];
        if (!Mesh->DoesSocketExist(Sockets.Hip) || !Mesh->DoesSocketExist(Sockets.Knee) || !Mesh->DoesSocketExist(Sockets.Foot)) continue;
        const FVector Knee = Mesh->GetSocketLocation(Sockets.Knee);
        const FVector Up = Mesh->GetUpVector();
        AddSegmentBox(Edges, Mesh->GetSocketLocation(Sockets.Hip), Knee, Up, Color, Thickness);
        AddSegmentBox(Edges, Knee, Mesh->GetSocketLocation(Sockets.Foot), Up, Color, Thickness);
    }
    Lines->DrawLines(Edges);
    Lines->UpdateBounds();
}

void UQuadSelectedLegComponent::UpdateDirectionDisc(float DeltaTime)
{
    if (!DirectionDisc) return;
    FVector Normal = FVector::ZeroVector;
    for (int32 Index=0; Index<4; ++Index)
    {
        FTransform Target; FVector Contact, FootNormal; float Weight; bool Selected;
        FootStep->GetLegPose(Index, Target, Contact, FootNormal, Weight, Selected);
        if (Weight > 0.0f) Normal += FootNormal * Weight;
    }
    Normal = Normal.GetSafeNormal();
    if (Normal.IsNearlyZero()) Normal = LastDiscNormal.IsNearlyZero() ? Mesh->GetUpVector() : LastDiscNormal;
    LastDiscNormal = Normal;
    FVector Forward = FootStep->GetOperationForward(Mesh->GetComponentTransform(), Normal);
    if (Forward.IsNearlyZero()) return;
    APawn* Pawn = Cast<APawn>(GetOwner());
    APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    if (PC && PC->IsLocalController())
    {
        if (!DirectionHUD)
        {
            DirectionHUD = CreateWidget<UQuadDirectionWidget>(PC);
            DirectionHUD->AddToPlayerScreen();
        }
        FVector ViewLocation; FRotator ViewRotation;
        PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
        const FRotationMatrix ViewBasis(ViewRotation);
        const float X = FVector::DotProduct(Forward, ViewBasis.GetUnitAxis(EAxis::Y));
        const float Y = FVector::DotProduct(Forward, ViewBasis.GetUnitAxis(EAxis::Z));
        if (X*X + Y*Y > KINDA_SMALL_NUMBER)
            DirectionHUD->SetDirectionAngle(FMath::RadiansToDegrees(FMath::Atan2(X, Y)));
    }
    if (!bShowDirectionDisc) { if(DirectionOverlay)DirectionOverlay->SetVisibility(false); DirectionDisc->SetVisibility(false); DiscElapsed = -1.0f; bDiscHeadingInitialized = false; return; }
    Forward = Forward.RotateAngleAxis(DirectionDiscAngleOffset, Normal);
        // Trigger only on the same discrete sector change used by leg remapping.
    const int32 Turn = (FootStep->HeadingTurn % 4 + 4) % 4;
    if (!bDiscHeadingInitialized)
    {
        bDiscHeadingInitialized = true;
        LastDiscHeadingTurn = Turn;
        DiscPreviousForward = Forward;
    }
    else if (Turn != LastDiscHeadingTurn)
    {
        DiscStartForward = DiscElapsed >= 0.0f ? -DirectionDisc->GetRightVector() : DiscPreviousForward;
        LastDiscHeadingTurn = Turn;
        DiscElapsed = 0.0f;
    }
    FVector DisplayForward = Forward;
    float Opacity = 0.0f;
    float OverlayOpacity=0.f;
    if (DiscElapsed >= 0.0f)
    {
        constexpr float TurnTime = 0.25f, HoldTime = 2.0f, FadeTime = 0.3f;
        FVector Start = FVector::VectorPlaneProject(DiscStartForward, Normal).GetSafeNormal();
        if (Start.IsNearlyZero()) Start = Forward;
        const float Angle = FMath::RadiansToDegrees(FMath::Atan2(
            FVector::DotProduct(Normal, FVector::CrossProduct(Start, Forward)), FVector::DotProduct(Start, Forward)));
        const float T = FMath::Clamp(DiscElapsed / TurnTime, 0.0f, 1.0f);
        DisplayForward = Start.RotateAngleAxis(Angle * FMath::SmoothStep(0.0f, 1.0f, T), Normal);
        Opacity = 1.0f - FMath::Clamp((DiscElapsed - TurnTime - HoldTime) / FadeTime, 0.0f, 1.0f);
        OverlayOpacity=FMath::Min(FMath::Clamp(DiscElapsed/.15f,0.f,1.f),FMath::Clamp((1.f-DiscElapsed)/.15f,0.f,1.f));
        DiscElapsed += FMath::Max(0.0f, DeltaTime);
        if (DiscElapsed >= TurnTime + HoldTime + FadeTime) DiscElapsed = -1.0f;
    }
    DirectionDisc->SetVisibility(Opacity > 0.0f);
    if (DirectionDiscMaterial) DirectionDiscMaterial->SetScalarParameterValue(TEXT("DiscOpacity"), Opacity);
    DiscPreviousForward = Forward;
    const FQuat Rotation = FRotationMatrix::MakeFromYZ(-DisplayForward, Normal).ToQuat();
    const FVector Center = Mesh->DoesSocketExist(TEXT("Pelvis")) ? Mesh->GetSocketLocation(TEXT("Pelvis")) : Mesh->GetComponentLocation();
    DirectionDisc->SetWorldLocationAndRotation(Center - Normal * DirectionDiscWallOffset, Rotation);
    DirectionDisc->SetWorldScale3D(FVector(DirectionDiscWidth/100.0f, DirectionDiscWidth*0.75f/100.0f, 1.0f));
    if(DirectionOverlay)
    {
        DirectionOverlay->SetVisibility(OverlayOpacity>0.f);
        DirectionOverlayMaterial->SetScalarParameterValue(TEXT("DiscOpacity"),OverlayOpacity);
        FVector OverlayCenter=Center+Normal*DirectionOverlayFrontOffset;
        float Width=DirectionOverlayWidth;
        if(PC)
        {
            FVector CameraLocation;FRotator CameraRotation;PC->GetPlayerViewPoint(CameraLocation,CameraRotation);
            // Same projected center as the disc, but in front of the mech.
            const FVector DiscCenter=DirectionDisc->GetComponentLocation();
            const float Depth=FVector::Dist(CameraLocation,DiscCenter);
            const float Fraction=FMath::Clamp(DirectionOverlayFrontOffset/FMath::Max(1.f,Depth),0.f,.7f);
            OverlayCenter=FMath::Lerp(DiscCenter,CameraLocation,Fraction);
            Width*=1.f-Fraction;
        }
        DirectionOverlay->SetWorldLocationAndRotation(OverlayCenter,Rotation);
        UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,TEXT("/Game/UI/MechDirection/T_ControlOverlay.T_ControlOverlay"));
        const float Aspect=Texture ? float(Texture->GetSizeY())/FMath::Max(1,Texture->GetSizeX()) : 1.f;
        DirectionOverlay->SetWorldScale3D(FVector(Width/100.f,Width*Aspect/100.f,1.f));
    }
}