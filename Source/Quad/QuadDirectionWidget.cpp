#include "QuadDirectionWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

TSharedRef<SWidget> UQuadDirectionWidget::RebuildWidget()
{

    UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    WidgetTree->RootWidget = Canvas;
    DirectionImage = WidgetTree->ConstructWidget<UImage>();
    if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/MechDirection/T_ControlDirectionHUD.T_ControlDirectionHUD")))
        DirectionImage->SetBrushFromTexture(Texture);
    DirectionImage->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
    UCanvasPanelSlot* ImageSlot = Canvas->AddChildToCanvas(DirectionImage);
    ImageSlot->SetAnchors(FAnchors(1.0f, 1.0f));
    ImageSlot->SetAlignment(FVector2D(1.0f, 1.0f));
    ImageSlot->SetPosition(FVector2D(-48.0f, -48.0f));
    ImageSlot->SetSize(FVector2D(240.0f, 180.0f));
    SetVisibility(ESlateVisibility::HitTestInvisible);
    return Super::RebuildWidget();
}

void UQuadDirectionWidget::SetDirectionAngle(float Angle)
{
    if (DirectionImage) DirectionImage->SetRenderTransformAngle(Angle);
}
