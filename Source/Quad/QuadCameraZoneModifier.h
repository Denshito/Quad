#pragma once
#include "Camera/CameraModifier.h"
#include "QuadCameraZoneModifier.generated.h"
class AQuadCameraZone;
class APlayerController;
UCLASS()
class QUAD_API UQuadCameraZoneModifier : public UCameraModifier
{
    GENERATED_BODY()
public:
    UQuadCameraZoneModifier();
    virtual bool ModifyCamera(float Dt,FMinimalViewInfo& View) override;
    FVector EvaluateOffset(double Now,AQuadCameraZone* Zone,const FRotator& ViewRotation);
    FVector GetAppliedOffset() const { return AppliedOffset; }
    static void RemoveAppliedOffset(const APlayerController* PC,FMinimalViewInfo& View);
private:
    FVector TargetOffset=FVector::ZeroVector,AppliedOffset=FVector::ZeroVector;
    float TargetPullBack=0.f,EnterSeconds=3.f,HoldSeconds=3.f,ReturnSeconds=3.f;
    double SequenceStart=0.;
    bool bSequenceActive=false;
};
