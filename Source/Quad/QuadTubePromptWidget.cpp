#include "QuadTubePromptWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

UQuadTubePromptWidget::UQuadTubePromptWidget(const FObjectInitializer& Initializer):Super(Initializer)
{
    static ConstructorHelpers::FObjectFinder<UTexture2D> Texture(TEXT("/Game/UI/Tube/T_Bui.T_Bui"));
    PromptTexture=Texture.Object;
}

TSharedRef<SWidget> UQuadTubePromptWidget::RebuildWidget()
{
    auto* Canvas=WidgetTree->ConstructWidget<UCanvasPanel>();WidgetTree->RootWidget=Canvas;
    PromptImage=WidgetTree->ConstructWidget<UImage>();RefreshBrush();
    auto* ImageSlot=Canvas->AddChildToCanvas(PromptImage);
    ImageSlot->SetAnchors(FAnchors(.5f,.5f));ImageSlot->SetAlignment(FVector2D(.5f,.5f));
    ImageSlot->SetPosition(FVector2D(100.f,80.f));ImageSlot->SetSize(GetPromptSize());
    return Super::RebuildWidget();
}

void UQuadTubePromptWidget::SetPromptTexture(UTexture2D* Texture,bool WholeImage)
{
    PromptTexture=Texture;bWholeImage=WholeImage;RefreshBrush();
}
void UQuadTubePromptWidget::RefreshBrush()
{
    if(!PromptImage) return;
    FSlateBrush Brush;Brush.SetResourceObject(PromptTexture);Brush.DrawAs=ESlateBrushDrawType::Image;
    if(!bWholeImage) Brush.SetUVRegion(FBox2D(FVector2D(.386f,.294f),FVector2D(.610f,.614f)));
    PromptImage->SetBrush(Brush);
    if(auto* ImageSlot=Cast<UCanvasPanelSlot>(PromptImage->Slot)) ImageSlot->SetSize(GetPromptSize());
}

FVector2D UQuadTubePromptWidget::GetPromptSize() const
{
    if(!bWholeImage || !PromptTexture) return FVector2D(76,82);
    const FVector2D Source(PromptTexture->GetSizeX(),PromptTexture->GetSizeY());
    const double Scale=FMath::Min(76./FMath::Max(1.,Source.X),96./FMath::Max(1.,Source.Y));
    return Source*Scale;
}
