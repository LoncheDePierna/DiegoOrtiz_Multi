#include "BattleSimulator/BattleGameMode.h"
#include "BattleSimulator/BattleHUDWidget.h"
#include "BattleSimulator/BattleManager.h"
#include "BattleSimulator/BattleUnit.h"
#include "BattleSimulator/BattleHealthComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "InputCoreTypes.h"
#include "Misc/App.h"

// Pawn observador: solo es la camara fija que mira la arena.
ABattleObserverPawn::ABattleObserverPawn()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* R = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(R);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(R);
	bUseControllerRotationYaw = false;
}

// Coloca la camara apuntando al centro de la arena.
void ABattleObserverPawn::BeginPlay()
{
	Super::BeginPlay();
	FVector Center = FVector::ZeroVector;
	if (const ABattleManager* M = ABattleManager::Get(GetWorld())) Center = M->GetArenaCenter();
	Center += CenterOffset;
	const FRotator Rot(PitchDeg, 0.f, 0.f);
	SetActorLocationAndRotation(Center - Rot.Vector() * Distance, Rot);
	Camera->SetFieldOfView(FOV);
}

ABattlePlayerController::ABattlePlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;
}

// Activa el mouse y crea el HUD.
void ABattlePlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
	HUD = CreateWidget<UBattleHUDWidget>(this, UBattleHUDWidget::StaticClass());
	if (HUD) HUD->AddToViewport(10);
}

// Controles: F1 depuracion, Escape pausa, clic selecciona unidad.
void ABattlePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (!InputComponent) return;
	InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &ABattlePlayerController::ToggleDebug);
	FInputKeyBinding& Esc = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ABattlePlayerController::TogglePauseMenu);
	Esc.bExecuteWhenPaused = true;
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ABattlePlayerController::OnLeftClick);
}

// Muestra u oculta la depuracion; se refresca con un timer cada 0.25 s.
void ABattlePlayerController::ToggleDebug()
{
	bDebug = !bDebug;
	// El motor (build Development) tambien enlaza F1 a la vista de wireframe: se restaura la vista normal tras la pulsacion.
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]() { ConsoleCommand(TEXT("viewmode lit"), false); }));
	if (HUD) HUD->SetDebugVisible(bDebug);
	GetWorldTimerManager().ClearTimer(DebugTimer);
	if (bDebug) GetWorldTimerManager().SetTimer(DebugTimer, this, &ABattlePlayerController::RefreshDebug, 0.25f, true, 0.f);
	else Selected.Reset();
}

// Pausa o reanuda el juego.
void ABattlePlayerController::TogglePauseMenu()
{
	bPauseMenu = !bPauseMenu;
	SetPause(bPauseMenu);
	if (HUD) HUD->SetPauseVisible(bPauseMenu);
}

// Con depuracion activa, selecciona la unidad bajo el cursor.
void ABattlePlayerController::OnLeftClick()
{
	if (!bDebug || bPauseMenu) return;
	FHitResult Hit;
	if (GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Pawn), false, Hit))
	{
		Selected = Cast<ABattleUnit>(Hit.GetActor());
	}
}

// Dibuja el estado sobre cada unidad y el detalle (Markov, municion) de la seleccionada.
void ABattlePlayerController::RefreshDebug()
{
	UWorld* W = GetWorld();
	if (!W || !bDebug) return;
	SmoothedFps = FMath::Lerp(SmoothedFps, 1.f / FMath::Max(KINDA_SMALL_NUMBER, (float)FApp::GetDeltaTime()), 0.5f);
	ABattleManager* M = ABattleManager::Get(W);
	if (M)
	{
		for (const TWeakObjectPtr<ABattleUnit>& P : M->GetUnits())
		{
			const ABattleUnit* U = P.Get();
			if (!U || !U->IsAlive()) continue;
			const FColor C = U->Team == EBattleTeam::Blue ? FColor(120, 170, 255) : FColor(255, 130, 120);
			DrawDebugString(W, U->GetActorLocation() + FVector(0, 0, 190),
				FString::Printf(TEXT("%s %s\n%.0f%%"), BattleNames::TacticName(U->CurrentTactic), *U->ActionLabel, U->GetHealthNormalized() * 100.f),
				nullptr, C, 0.3f, false, 1.f);
		}
	}
	FString Text = FString::Printf(TEXT("FPS: %.0f   Unidades: %d\n"), SmoothedFps, M ? M->GetTotalAlive() : 0);
	if (const ABattleUnit* U = Selected.Get())
	{
		if (U->IsAlive())
		{
			const AActor* T = U->DebugTarget.Get();
			Text += FString::Printf(TEXT("-- %s %s --\nSalud: %.0f/%.0f (%.0f%%)\nObjetivo: %s\nAccion: %s (ultimo tactico: %s)\n"),
				BattleNames::TeamName(U->Team), BattleNames::ArchetypeName(U->Archetype),
				U->Health->GetCurrentHealth(), U->Health->GetMaxHealth(), U->GetHealthNormalized() * 100.f,
				T ? *T->GetName() : TEXT("-"), *U->ActionLabel, BattleNames::TacticName(U->CurrentTactic));
			Text += FString::Printf(TEXT("Ultima muestra: %s\n"), U->LastRoll >= 0.f ? *FString::Printf(TEXT("%.3f"), U->LastRoll) : TEXT("-"));
			Text += FString::Printf(TEXT("Fila Markov: %.2f %.2f %.2f\nProb. efectivas: %.2f %.2f %.2f\n%s\n"),
				U->LastRow[0], U->LastRow[1], U->LastRow[2], U->LastEffective[0], U->LastEffective[1], U->LastEffective[2], *U->LastMarkovNote);
			if (U->Archetype == EBattleArchetype::Ranged) Text += FString::Printf(TEXT("Municion: %d/%d\n"), U->Ammo, U->Stats.Magazine);
			if (U->Archetype == EBattleArchetype::Healer) Text += FString::Printf(TEXT("Aliado a curar: %s\n"), U->DebugHealTarget.IsValid() ? *U->DebugHealTarget->GetName() : TEXT("-"));
		}
	}
	else Text += TEXT("Clic en una unidad para inspeccionarla");
	if (HUD) HUD->SetDebugText(Text);
}

// Asigna la camara y el controlador del simulador.
ABattleGameMode::ABattleGameMode()
{
	DefaultPawnClass = ABattleObserverPawn::StaticClass();
	PlayerControllerClass = ABattlePlayerController::StaticClass();
	HUDClass = nullptr;
}
