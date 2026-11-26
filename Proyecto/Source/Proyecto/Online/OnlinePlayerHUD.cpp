#include "Online/OnlinePlayerHUD.h"
#include "ProyectoCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace
{
	const FLinearColor HealthColor(0.07f, 0.65f, 0.2f);
}

TSharedRef<SWidget> UOnlinePlayerHUD::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}

	return Super::RebuildWidget();
}

void UOnlinePlayerHUD::BuildDefaultLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	// Compacto, centrado abajo y sin panel para no tapar la vista
	UVerticalBox* Bars = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* BarsSlot = Root->AddChildToCanvas(Bars);
	BarsSlot->SetAnchors(FAnchors(0.5f, 1.0f));
	BarsSlot->SetAlignment(FVector2D(0.5f, 1.0f));
	BarsSlot->SetPosition(FVector2D(0.0f, -32.0f));
	BarsSlot->SetAutoSize(true);

	// De arriba a abajo: stamina, armadura y vida
	StaminaRow = AddBar(Bars, TEXT("ProgressBar_Stamina"), FLinearColor(0.9f, 0.9f, 0.9f), 240.0f, 4.0f, ProgressBar_Stamina);
	StaminaRow->SetVisibility(ESlateVisibility::Collapsed);

	ArmorRow = AddBar(Bars, TEXT("ProgressBar_Armor"), FLinearColor(0.10f, 0.52f, 1.0f), 360.0f, 7.0f, ProgressBar_Armor);
	ArmorRow->SetVisibility(ESlateVisibility::Collapsed);

	UWidget* HealthBar = AddBar(Bars, TEXT("ProgressBar_Health"), HealthColor, 360.0f, 20.0f, ProgressBar_Health);

	// El numero de vida va encima de la barra
	UOverlay* HealthOverlay = WidgetTree->ConstructWidget<UOverlay>();
	Bars->ReplaceChildAt(Bars->GetChildIndex(HealthBar), HealthOverlay);
	HealthOverlay->AddChildToOverlay(HealthBar);

	Text_Health = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Text_Health"));
	FSlateFontInfo Font = Text_Health->GetFont();
	Font.Size = 13;
	Font.TypefaceFontName = FName("Bold");
	Font.OutlineSettings.OutlineSize = 1;
	Font.OutlineSettings.OutlineColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.8f);
	Text_Health->SetFont(Font);
	UOverlaySlot* TextSlot = HealthOverlay->AddChildToOverlay(Text_Health);
	TextSlot->SetHorizontalAlignment(HAlign_Center);
	TextSlot->SetVerticalAlignment(VAlign_Center);
}

UWidget* UOnlinePlayerHUD::AddBar(UVerticalBox* Bars, const TCHAR* Name, const FLinearColor& Color,
	float Width, float Height, TObjectPtr<UProgressBar>& OutBar)
{
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(Width);
	Size->SetHeightOverride(Height);
	UVerticalBoxSlot* SizeSlot = Bars->AddChildToVerticalBox(Size);
	SizeSlot->SetHorizontalAlignment(HAlign_Center);
	SizeSlot->SetPadding(FMargin(0.0f, 2.0f));

	OutBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
	FProgressBarStyle Style = OutBar->GetWidgetStyle();
	Style.BackgroundImage = FSlateRoundedBoxBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.45f), 2.0f);
	Style.FillImage = FSlateRoundedBoxBrush(FLinearColor::White, 2.0f);
	OutBar->SetWidgetStyle(Style);
	OutBar->SetBorderPadding(FVector2D::ZeroVector);
	OutBar->SetFillColorAndOpacity(Color);
	OutBar->SetPercent(1.0f);
	Size->AddChild(OutBar);

	return Size;
}

void UOnlinePlayerHUD::NativeConstruct()
{
	Super::NativeConstruct();

	if (AProyectoCharacter* Character = Cast<AProyectoCharacter>(GetOwningPlayerPawn()))
	{
		Character->OnHealthChanged.AddUniqueDynamic(this, &UOnlinePlayerHUD::HandleHealthChanged);
		Character->OnArmorChanged.AddUniqueDynamic(this, &UOnlinePlayerHUD::HandleArmorChanged);
		Character->OnStaminaChanged.AddUniqueDynamic(this, &UOnlinePlayerHUD::HandleStaminaChanged);
		Character->BroadcastInitialAttributes();
	}
}

void UOnlinePlayerHUD::NativeDestruct()
{
	if (AProyectoCharacter* Character = Cast<AProyectoCharacter>(GetOwningPlayerPawn()))
	{
		Character->OnHealthChanged.RemoveAll(this);
		Character->OnArmorChanged.RemoveAll(this);
		Character->OnStaminaChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UOnlinePlayerHUD::HandleHealthChanged(float NewValue, float MaxValue)
{
	const float Percent = MaxValue > 0.0f ? NewValue / MaxValue : 0.0f;
	if (ProgressBar_Health)
	{
		ProgressBar_Health->SetPercent(Percent);
		// Verde, ambar o rojo segun la vida que queda
		ProgressBar_Health->SetFillColorAndOpacity(Percent > 0.6f ? HealthColor
			: Percent > 0.3f ? FLinearColor(0.95f, 0.35f, 0.02f) : FLinearColor(0.85f, 0.03f, 0.04f));
	}
	if (Text_Health)
	{
		Text_Health->SetText(FText::FromString(FString::Printf(TEXT("%.0f"), NewValue)));
	}
}

void UOnlinePlayerHUD::HandleArmorChanged(float NewValue, float MaxValue)
{
	// Sin armadura no se muestra nada
	const ESlateVisibility NewVisibility = NewValue > 0.0f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (ArmorRow)
	{
		ArmorRow->SetVisibility(NewVisibility);
	}
	if (ProgressBar_Armor)
	{
		ProgressBar_Armor->SetVisibility(NewVisibility);
		ProgressBar_Armor->SetPercent(MaxValue > 0.0f ? NewValue / MaxValue : 0.0f);
	}
	if (Text_Armor)
	{
		Text_Armor->SetVisibility(NewVisibility);
		Text_Armor->SetText(FText::FromString(FString::Printf(TEXT("%.0f"), NewValue)));
	}
}

void UOnlinePlayerHUD::HandleStaminaChanged(float NewValue, float MaxValue)
{
	if (StaminaRow)
	{
		StaminaRow->SetVisibility(NewValue < MaxValue ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (ProgressBar_Stamina)
	{
		ProgressBar_Stamina->SetPercent(MaxValue > 0.0f ? NewValue / MaxValue : 0.0f);
	}
	if (Text_Stamina)
	{
		Text_Stamina->SetText(FText::FromString(FString::Printf(TEXT("%.0f"), NewValue)));
	}
}
