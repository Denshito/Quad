#pragma once
#include "Blueprint/UserWidget.h"
#include "QuadDirectionWidget.generated.h"
class UImage;

UCLASS()
class QUAD_API UQuadDirectionWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetDirectionAngle(float Angle);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY(Transient)
    TObjectPtr<UImage> DirectionImage;
};
