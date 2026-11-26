#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleHUDWidget.generated.h"

class UTextBlock;
class UBorder;
class UTexture2D;

/** HUD en C++: seis botones (azul izq / rojo der), contadores, limpiar, depuracion y menu de pausa. */
UCLASS()
class PROYECTO_API UBattleHUDWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetDebugVisible(bool bOn);
	void SetDebugText(const FString& Text);
	void SetPauseVisible(bool bOn);

protected:
	virtual bool Initialize() override;
	virtual void NativeDestruct() override;

private:
	void BuildUI();
	UTexture2D* LoadUITexture(const TCHAR* File);
	void UpdateCounts(int32 Blue, int32 Red);
	void ShowMessage(const FString& Msg);
	void HideMessage();
	void Spawn(uint8 Team, uint8 Archetype);

	UFUNCTION() void OnBlueMelee();
	UFUNCTION() void OnBlueRanged();
	UFUNCTION() void OnBlueHealer();
	UFUNCTION() void OnRedMelee();
	UFUNCTION() void OnRedRanged();
	UFUNCTION() void OnRedHealer();
	UFUNCTION() void OnClear();
	UFUNCTION() void OnResume();
	UFUNCTION() void OnQuit();

	UPROPERTY() TObjectPtr<UTextBlock> CountText;
	UPROPERTY() TObjectPtr<UTextBlock> MessageText;
	UPROPERTY() TObjectPtr<UTextBlock> DebugTextBlock;
	UPROPERTY() TObjectPtr<UBorder> DebugPanel;
	UPROPERTY() TObjectPtr<UBorder> PausePanel;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> UITextures;
	FTimerHandle MessageTimer;
};
