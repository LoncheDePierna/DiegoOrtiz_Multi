#include "BattleSimulator/BattleHUDWidget.h"
#include "BattleSimulator/BattleGameMode.h"
#include "BattleSimulator/BattleManager.h"
#include "BattleSimulator/BattleTypes.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	// Crea un texto con tamano, color y sombra.
	UTextBlock* MakeText(UWidgetTree* Tree, const FString& S, int32 Size, const FLinearColor& Col)
	{
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(S));
		FSlateFontInfo F = T->GetFont();
		F.Size = Size;
		T->SetFont(F);
		T->SetColorAndOpacity(FSlateColor(Col));
		T->SetShadowOffset(FVector2D(1.5f, 1.5f));
		T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.75f));
		return T;
	}

	// Brush a partir de una textura. Con Margin > 0 se estira como 9-slice.
	FSlateBrush MakeBrush(UTexture2D* Tex, const FMargin& Margin = FMargin(0.f), const FLinearColor& Tint = FLinearColor::White)
	{
		FSlateBrush Br;
		Br.SetResourceObject(Tex);
		Br.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
		Br.DrawAs = Margin.Left > 0.f ? ESlateBrushDrawType::Box : ESlateBrushDrawType::Image;
		Br.Margin = Margin;
		Br.TintColor = FSlateColor(Tint);
		return Br;
	}
}

// Carga un PNG de la interfaz desde disco.
UTexture2D* UBattleHUDWidget::LoadUITexture(const TCHAR* File)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("BattleSimulator/UI/Cut") / File;
	UTexture2D* Tex = FPaths::FileExists(Path) ? FImageUtils::ImportFileAsTexture2D(Path) : nullptr;
	if (Tex) UITextures.Add(Tex);
	else UE_LOG(LogTemp, Warning, TEXT("BattleHUD: no se pudo cargar %s"), *Path);
	return Tex;
}

// Construye la interfaz por codigo si aun no existe.
bool UBattleHUDWidget::Initialize()
{
	const bool bOk = Super::Initialize();
	if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this, TEXT("BattleWidgetTree"), RF_Transient);
	if (!WidgetTree->RootWidget) BuildUI();
	return bOk;
}

// Se desuscribe del BattleManager al destruirse.
void UBattleHUDWidget::NativeDestruct()
{
	if (ABattleManager* M = ABattleManager::Get(GetWorld()))
	{
		M->OnCountsChanged.RemoveAll(this);
		M->OnMessage.RemoveAll(this);
	}
	Super::NativeDestruct();
}

// Arma todo el HUD: contador, paneles de spawn, mensajes, depuracion y pausa.
void UBattleHUDWidget::BuildUI()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	auto Place = [&](UWidget* W, FVector2D Anchor, FVector2D Align, FVector2D Pos) {
		UCanvasPanelSlot* S = Root->AddChildToCanvas(W);
		S->SetAnchors(FAnchors(Anchor.X, Anchor.Y, Anchor.X, Anchor.Y));
		S->SetAlignment(Align);
		S->SetPosition(Pos);
		S->SetAutoSize(true);
	};

	UTexture2D* TitleTex = LoadUITexture(TEXT("Title.png"));
	UTexture2D* TallTex = LoadUITexture(TEXT("PanelTall.png"));
	UTexture2D* WideTex = LoadUITexture(TEXT("PanelWide.png"));
	UTexture2D* BlueTex = LoadUITexture(TEXT("BtnBlue.png"));
	UTexture2D* RedTex = LoadUITexture(TEXT("BtnRed.png"));
	UTexture2D* GrayTex = LoadUITexture(TEXT("BtnGray.png"));
	UTexture2D* Icons[3] = { LoadUITexture(TEXT("IconMelee.png")), LoadUITexture(TEXT("IconRanged.png")), LoadUITexture(TEXT("IconHealer.png")) };

	auto MakeImage = [&](UTexture2D* Tex, float W, float H) {
		UImage* Img = WidgetTree->ConstructWidget<UImage>();
		FSlateBrush Br = MakeBrush(Tex);
		Br.ImageSize = FVector2D(W, H);
		Img->SetBrush(Br);
		return Img;
	};

	auto SetPanel = [](UBorder* Bd, UTexture2D* Tex, const FMargin& Slice) {
		if (Tex) Bd->SetBrush(MakeBrush(Tex, Slice));
		else Bd->SetBrushColor(FLinearColor(0.03f, 0.03f, 0.05f, 0.75f));
	};

	// Titulo + contador (arriba centro)
	UVerticalBox* Top = WidgetTree->ConstructWidget<UVerticalBox>();
	if (TitleTex)
	{
		UVerticalBoxSlot* S = Top->AddChildToVerticalBox(MakeImage(TitleTex, 290.f, 290.f * TitleTex->GetSizeY() / TitleTex->GetSizeX()));
		S->SetHorizontalAlignment(HAlign_Center);
	}
	else
	{
		UTextBlock* Title = MakeText(WidgetTree, TEXT("TOSTITO BATTLE SIMULATOR"), 14, FLinearColor(0.8f, 0.8f, 0.85f));
		Title->SetJustification(ETextJustify::Center);
		Top->AddChildToVerticalBox(Title);
	}
	CountText = MakeText(WidgetTree, TEXT("Azul: 0 | Rojo: 0"), 20, FLinearColor::White);
	CountText->SetJustification(ETextJustify::Center);
	UBorder* CountB = WidgetTree->ConstructWidget<UBorder>();
	SetPanel(CountB, WideTex, FMargin(0.18f, 0.36f));
	CountB->SetPadding(FMargin(26, 10));
	CountB->SetContent(CountText);
	Top->AddChildToVerticalBox(CountB)->SetHorizontalAlignment(HAlign_Center);
	Place(Top, FVector2D(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0, 6));

	// Crea un boton y lo conecta a la funcion indicada.
	auto MakeBtn = [&](const FString& Label, const FLinearColor& Col, FName Fn, float W, float H, UTexture2D* Tex, UTexture2D* Icon) {
		UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		if (Tex)
		{
			FButtonStyle Style = B->GetStyle();
			Style.SetNormal(MakeBrush(Tex));
			Style.SetHovered(MakeBrush(Tex, FMargin(0.f), FLinearColor(1.18f, 1.18f, 1.18f)));
			Style.SetPressed(MakeBrush(Tex, FMargin(0.f), FLinearColor(0.75f, 0.75f, 0.75f)));
			Style.SetNormalPadding(FMargin(6, 4, 6, 6));
			Style.SetPressedPadding(FMargin(6, 7, 6, 3));
			B->SetStyle(Style);
		}
		else
		{
			B->SetBackgroundColor(Col);
		}
		UTextBlock* T = MakeText(WidgetTree, Label, 16, FLinearColor::White);
		T->SetJustification(ETextJustify::Center);
		FSlateFontInfo Font = T->GetFont();
		Font.OutlineSettings.OutlineSize = 2;
		Font.OutlineSettings.OutlineColor = FLinearColor(0.02f, 0.01f, 0.03f, 1.f);
		T->SetFont(Font);
		if (Icon)
		{
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
			UHorizontalBoxSlot* IS = Row->AddChildToHorizontalBox(MakeImage(Icon, 38.f, 38.f * Icon->GetSizeY() / Icon->GetSizeX()));
			IS->SetVerticalAlignment(VAlign_Center);
			IS->SetPadding(FMargin(0, 0, 6, 0));
			Row->AddChildToHorizontalBox(T)->SetVerticalAlignment(VAlign_Center);
			B->AddChild(Row);
		}
		else
		{
			B->AddChild(T);
		}
		FScriptDelegate D;
		D.BindUFunction(this, Fn);
		B->OnClicked.Add(D);
		USizeBox* SB = WidgetTree->ConstructWidget<USizeBox>();
		SB->SetWidthOverride(W);
		SB->SetHeightOverride(H);
		SB->AddChild(B);
		return SB;
	};

	// Panel lateral de un equipo con sus 3 botones de spawn.
	auto SidePanel = [&](const FString& Name, const FLinearColor& Col, bool bLeft) {
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
		UTextBlock* H = MakeText(WidgetTree, Name, 22, Col);
		H->SetJustification(ETextJustify::Center);
		V->AddChildToVerticalBox(H);
		const TCHAR* Labels[3] = { TEXT("Melee"), TEXT("Distancia"), TEXT("Healer") };
		const TCHAR* Fns[2][3] = { { TEXT("OnBlueMelee"), TEXT("OnBlueRanged"), TEXT("OnBlueHealer") }, { TEXT("OnRedMelee"), TEXT("OnRedRanged"), TEXT("OnRedHealer") } };
		for (int32 i = 0; i < 3; ++i)
		{
			UVerticalBoxSlot* S = V->AddChildToVerticalBox(MakeBtn(Labels[i], Col * 0.55f + FLinearColor(0.04f, 0.04f, 0.04f, 0.f), Fns[bLeft ? 0 : 1][i], 184.f, 60.f, bLeft ? BlueTex : RedTex, Icons[i]));
			S->SetPadding(FMargin(0, 8, 0, 0));
		}
		UBorder* Bd = WidgetTree->ConstructWidget<UBorder>();
		SetPanel(Bd, TallTex, FMargin(0.24f, 0.14f));
		Bd->SetPadding(FMargin(16, 14, 16, 18));
		Bd->SetContent(V);
		return Bd;
	};
	Place(SidePanel(TEXT("AZUL"), FLinearColor(0.2f, 0.45f, 1.f), true), FVector2D(0, 0.5f), FVector2D(0, 0.5f), FVector2D(16, 0));
	Place(SidePanel(TEXT("ROJO"), FLinearColor(1.f, 0.25f, 0.2f), false), FVector2D(1, 0.5f), FVector2D(1, 0.5f), FVector2D(-16, 0));

	// Mensaje + limpiar (abajo centro)
	MessageText = MakeText(WidgetTree, TEXT(""), 20, FLinearColor(1.f, 0.85f, 0.3f));
	MessageText->SetJustification(ETextJustify::Center);
	MessageText->SetVisibility(ESlateVisibility::Collapsed);
	Place(MessageText, FVector2D(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0, -80));
	Place(MakeBtn(TEXT("Limpiar arena"), FLinearColor(0.25f, 0.25f, 0.28f), TEXT("OnClear"), 200.f, 54.f, GrayTex, nullptr), FVector2D(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0, -20));

	// Depuracion F1 (arriba izquierda)
	DebugTextBlock = MakeText(WidgetTree, TEXT(""), 12, FLinearColor(0.85f, 1.f, 0.85f));
	DebugPanel = WidgetTree->ConstructWidget<UBorder>();
	DebugPanel->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	DebugPanel->SetPadding(FMargin(10));
	DebugPanel->SetContent(DebugTextBlock);
	DebugPanel->SetVisibility(ESlateVisibility::Collapsed);
	Place(DebugPanel, FVector2D(0, 0), FVector2D(0, 0), FVector2D(16, 10));

	// Pausa (Escape)
	UVerticalBox* PV = WidgetTree->ConstructWidget<UVerticalBox>();
	PV->AddChildToVerticalBox(MakeText(WidgetTree, TEXT("PAUSA"), 22, FLinearColor::White));
	PV->AddChildToVerticalBox(MakeBtn(TEXT("Continuar"), FLinearColor(0.2f, 0.2f, 0.25f), TEXT("OnResume"), 180.f, 52.f, GrayTex, nullptr))->SetPadding(FMargin(0, 8, 0, 0));
	PV->AddChildToVerticalBox(MakeBtn(TEXT("Salir"), FLinearColor(0.35f, 0.12f, 0.12f), TEXT("OnQuit"), 180.f, 52.f, RedTex, nullptr))->SetPadding(FMargin(0, 8, 0, 0));
	PausePanel = WidgetTree->ConstructWidget<UBorder>();
	SetPanel(PausePanel, TallTex, FMargin(0.24f, 0.14f));
	PausePanel->SetPadding(FMargin(24));
	PausePanel->SetContent(PV);
	PausePanel->SetVisibility(ESlateVisibility::Collapsed);
	Place(PausePanel, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0, 0));

	if (ABattleManager* M = ABattleManager::Get(GetWorld()))
	{
		M->OnCountsChanged.AddUObject(this, &UBattleHUDWidget::UpdateCounts);
		M->OnMessage.AddUObject(this, &UBattleHUDWidget::ShowMessage);
		UpdateCounts(M->GetCount(EBattleTeam::Blue), M->GetCount(EBattleTeam::Red));
	}
}

void UBattleHUDWidget::UpdateCounts(int32 Blue, int32 Red)
{
	if (CountText) CountText->SetText(FText::FromString(FString::Printf(TEXT("Azul: %d | Rojo: %d"), Blue, Red)));
}

// Muestra un aviso temporal de 1.5 s.
void UBattleHUDWidget::ShowMessage(const FString& Msg)
{
	if (!MessageText) return;
	MessageText->SetText(FText::FromString(Msg));
	MessageText->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UWorld* W = GetWorld()) W->GetTimerManager().SetTimer(MessageTimer, this, &UBattleHUDWidget::HideMessage, 1.5f, false);
}

void UBattleHUDWidget::HideMessage() { if (MessageText) MessageText->SetVisibility(ESlateVisibility::Collapsed); }
void UBattleHUDWidget::SetDebugVisible(bool bOn) { if (DebugPanel) DebugPanel->SetVisibility(bOn ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); }
void UBattleHUDWidget::SetDebugText(const FString& Text) { if (DebugTextBlock) DebugTextBlock->SetText(FText::FromString(Text)); }
void UBattleHUDWidget::SetPauseVisible(bool bOn) { if (PausePanel) PausePanel->SetVisibility(bOn ? ESlateVisibility::Visible : ESlateVisibility::Collapsed); }

// Botones: piden al BattleManager crear una unidad.
void UBattleHUDWidget::Spawn(uint8 Team, uint8 Archetype)
{
	if (ABattleManager* M = ABattleManager::Get(GetWorld())) M->SpawnUnit((EBattleTeam)Team, (EBattleArchetype)Archetype);
}

void UBattleHUDWidget::OnBlueMelee() { Spawn((uint8)EBattleTeam::Blue, (uint8)EBattleArchetype::Melee); }
void UBattleHUDWidget::OnBlueRanged() { Spawn((uint8)EBattleTeam::Blue, (uint8)EBattleArchetype::Ranged); }
void UBattleHUDWidget::OnBlueHealer() { Spawn((uint8)EBattleTeam::Blue, (uint8)EBattleArchetype::Healer); }
void UBattleHUDWidget::OnRedMelee() { Spawn((uint8)EBattleTeam::Red, (uint8)EBattleArchetype::Melee); }
void UBattleHUDWidget::OnRedRanged() { Spawn((uint8)EBattleTeam::Red, (uint8)EBattleArchetype::Ranged); }
void UBattleHUDWidget::OnRedHealer() { Spawn((uint8)EBattleTeam::Red, (uint8)EBattleArchetype::Healer); }
void UBattleHUDWidget::OnClear() { if (ABattleManager* M = ABattleManager::Get(GetWorld())) M->ClearArena(); }

void UBattleHUDWidget::OnResume()
{
	if (ABattlePlayerController* PC = Cast<ABattlePlayerController>(GetOwningPlayer())) PC->TogglePauseMenu();
}

void UBattleHUDWidget::OnQuit() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); }
