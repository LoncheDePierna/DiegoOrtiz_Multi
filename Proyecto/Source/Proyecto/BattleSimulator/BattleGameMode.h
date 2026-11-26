#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "BattleGameMode.generated.h"

class UCameraComponent;
class UBattleHUDWidget;
class ABattleUnit;

/** Observador: camara aerea fija; no es un personaje jugable. */
UCLASS()
class PROYECTO_API ABattleObserverPawn : public APawn
{
	GENERATED_BODY()
public:
	ABattleObserverPawn();
	UPROPERTY(EditAnywhere, Category = "Camera") float Distance = 3500.f;
	UPROPERTY(EditAnywhere, Category = "Camera") float PitchDeg = -64.f;
	UPROPERTY(EditAnywhere, Category = "Camera") float FOV = 72.f;
	UPROPERTY(EditAnywhere, Category = "Camera") FVector CenterOffset = FVector(150.f, 0.f, 0.f);
protected:
	virtual void BeginPlay() override;
private:
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
};

UCLASS()
class PROYECTO_API ABattlePlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ABattlePlayerController();
	bool IsDebugOn() const { return bDebug; }
	void ToggleDebug();
	void TogglePauseMenu();
protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
private:
	void OnLeftClick();
	void RefreshDebug();
	UPROPERTY() TObjectPtr<UBattleHUDWidget> HUD;
	TWeakObjectPtr<ABattleUnit> Selected;
	FTimerHandle DebugTimer;
	bool bDebug = false;
	bool bPauseMenu = false;
	float SmoothedFps = 60.f;
};

UCLASS()
class PROYECTO_API ABattleGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ABattleGameMode();
};
