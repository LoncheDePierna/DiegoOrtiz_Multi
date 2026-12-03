// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Data/IAimSource.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "ProyectoCharacter.generated.h"


class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAttributeChangedSignature, float, NewValue, float, MaxValue);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AProyectoCharacter : public ACharacter, public IAimSource, public IAbilitySystemInterface
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

protected:

	/** HUD que se crea para el jugador local */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|UI")
	TSubclassOf<class UUserWidget> HUDWidgetClass;
	
	/** Tiempo minimo entre disparos */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	float FireInterval = 0.25f;
	
	void BindAttributeCallbacks(class UAbilitySystemComponent* ASC);
	
	void CreateLocalHUD();
	
	UFUNCTION(Server, Reliable)
	void ServerFire();
	
	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;
	
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* FireInput;
	
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* SprintInputAction;
	
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MeleeAction;
	
	
public:
	AProyectoCharacter();

	APlayerState* CurrentPS;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat")
	APawn* CurrentTarget;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
	class UOnMUEWC* WeaponComponent;

	virtual FVector GetAimOrigin() const override;

	virtual FVector GetAimDirection() const override;
	
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<TSubclassOf<class UGameplayAbility>> DefaultAbilities;
	
protected:

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoFire();
	
	UFUNCTION(BlueprintCallable, Category="Input")
	void StartSprinting();
	
	UFUNCTION(BlueprintCallable, Category="Input")
	void StopSprinting();
	
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoMelee();
	
	UFUNCTION(BlueprintCallable, Category="Input")
	bool HasStateTag(FGameplayTag TagToCheck) const;
	
protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	
	bool bIsDead = false;
	bool BIsSprinting = false;
	
	UPROPERTY(EditDefaultsOnly, Category = "Respawn")
	float RespawnDelay = 3.0f;
	
	FTimerHandle RespawnTimerHandle;
	
	void RespawnPlayer();
	
	void ResetAttributesForRespawn();

public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	virtual void OnRep_PlayerState() override;
	
	virtual void NotifyControllerChanged() override;
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	UPROPERTY(BlueprintAssignable, Category = "GAS|UI")
	FOnAttributeChangedSignature OnHealthChanged;
	
	UPROPERTY(BlueprintAssignable, Category = "GAS|UI")
	FOnAttributeChangedSignature OnArmorChanged;
	
	UPROPERTY(BlueprintAssignable, Category = "GAS|UI")
	FOnAttributeChangedSignature OnStaminaChanged;
	
	UFUNCTION(BlueprintCallable, Category = "GAS|UI")
	void BroadcastInitialAttributes();
	
	virtual void PossessedBy(AController* NewController) override;
	
	void InitAbilityActorInfo();
	
	UFUNCTION(BlueprintCallable, Category="State")
	void ToggleStun(bool bIsStunned);
	
	void HandleDeath();
	
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_OnDeath();
	
private:
	UPROPERTY()
	TObjectPtr<class UUserWidget> HUDWidget;
	
	TWeakObjectPtr<class UAbilitySystemComponent> BoundASC;
	
	float LastFireTime = -1000.0f;
	
	float LastFireRequestTime = -1000.0f;
	
	// Tag Cache
	FGameplayTag SprintingTag;
	
	FGameplayTag StunnedTag;
	
};

