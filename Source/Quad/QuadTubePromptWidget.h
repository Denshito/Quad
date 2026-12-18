#pragma once
#include "Blueprint/UserWidget.h"
#include "QuadTubePromptWidget.generated.h"
class UTexture2D;
UCLASS()
class QUAD_API UQuadTubePromptWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UQuadTubePromptWidget(const FObjectInitializer& Initializer);
    void SetPromptTexture(UTexture2D* Texture,bool WholeImage=false);
    FVector2D GetPromptSize() const;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
private:
    UPROPERTY() TObjectPtr<class UImage> PromptImage;
    UPROPERTY() TObjectPtr<UTexture2D> PromptTexture;
    bool bWholeImage=false;
    void RefreshBrush();
};
