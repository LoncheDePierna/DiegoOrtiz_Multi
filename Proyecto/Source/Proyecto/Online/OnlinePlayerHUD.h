#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "OnlinePlayerHUD.generated.h"

class UProgressBar;
class UTextBlock;
class UWidget;
class UVerticalBox;

/**
 * Base de WBP_PlayerHUD. Se actualiza solo con los delegados del personaje (sin Tick).
 * Si el WBP no tiene widgets en el Designer, se construye un layout por defecto.
 */
UCLASS()
class PROYECTO_API UOnlinePlayerHUD : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ProgressBar_Health;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ProgressBar_Stamina;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ProgressBar_Armor;

	/** Fila de armadura del layout por defecto; se colapsa sin armadura */
	UPROPERTY()
	TObjectPtr<UWidget> ArmorRow;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Health;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Armor;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Stamina;

	void BuildDefaultLayout();

	/** Agrega una barra centrada y devuelve su contenedor */
	UWidget* AddBar(UVerticalBox* Bars, const TCHAR* Name, const FLinearColor& Color,
		float Width, float Height, TObjectPtr<UProgressBar>& OutBar);

	/** Contenedor de la stamina; se colapsa cuando esta llena */
	UPROPERTY()
	TObjectPtr<UWidget> StaminaRow;

	UFUNCTION()
	void HandleHealthChanged(float NewValue, float MaxValue);

	UFUNCTION()
	void HandleArmorChanged(float NewValue, float MaxValue);

	UFUNCTION()
	void HandleStaminaChanged(float NewValue, float MaxValue);
};
