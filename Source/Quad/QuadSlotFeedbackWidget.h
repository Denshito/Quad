#pragma once
#include "Blueprint/UserWidget.h"
#include "QuadSlotFeedbackWidget.generated.h"
UCLASS()
class QUAD_API UQuadSlotFeedbackWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void SetLockedMessage(bool Locked);
    void FollowWorldPoint(const FVector& Point);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY() TObjectPtr<class UBorder> Background;
    UPROPERTY() TObjectPtr<class UTextBlock> Message;
    UPROPERTY() TObjectPtr<class UCanvasPanelSlot> MessageSlot;
    bool bLocked=true;
    void Refresh();
};
