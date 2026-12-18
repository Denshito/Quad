#include "QuadSlotFeedbackWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"
TSharedRef<SWidget> UQuadSlotFeedbackWidget::RebuildWidget()
{
    auto* Canvas=WidgetTree->ConstructWidget<UCanvasPanel>();WidgetTree->RootWidget=Canvas;
    Background=WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(),TEXT("SlotBackground"));Background->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));Background->SetPadding(FMargin(12,6));
    Message=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("SlotMessage"));Message->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",22));
    Message->SetJustification(ETextJustify::Center);Background->SetContent(Message);
    MessageSlot=Canvas->AddChildToCanvas(Background);MessageSlot->SetAutoSize(true);MessageSlot->SetAlignment(FVector2D(.5,.5));
    Refresh();return Super::RebuildWidget();
}
void UQuadSlotFeedbackWidget::Refresh()
{
    if(!Message || !Background) return;
    Message->SetText(FText::FromString(bLocked ? TEXT("LOCKED!") : TEXT("unlocked")));
    Message->SetColorAndOpacity(FSlateColor(bLocked ? FLinearColor::White : FLinearColor::Black));
    Background->SetBrushColor(bLocked ? FLinearColor::Black : FLinearColor::White);
}
void UQuadSlotFeedbackWidget::SetLockedMessage(bool Locked)
{
    bLocked=Locked;Refresh();
}
void UQuadSlotFeedbackWidget::FollowWorldPoint(const FVector& Point)
{
    FVector2D Screen;
    const bool Projected=UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(),Point,Screen,true);
    if(Projected && MessageSlot) MessageSlot->SetPosition(Screen);
    SetVisibility(Projected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
