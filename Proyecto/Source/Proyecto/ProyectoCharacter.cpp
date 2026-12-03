// Copyright Epic Games, Inc. All Rights Reserved.

#include "ProyectoCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"

#include "AbilitySystemComponent.h"
#include "Online/OnlinePlayerState.h"
#include "GameplayTagsManager.h"

#include "GameFramework/GameModeBase.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Proyecto.h"
#include "ProyectoPlayerController.h"
#include "Actors/OnMUEWC.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameModeBase.h"
#include "Online/UOnlineAttributeSet.h"

#include "Blueprint/UserWidget.h"

AProyectoCharacter::AProyectoCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	// El servidor debe animar el mesh para que se disparen los Anim Notifies
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
	
	WeaponComponent = CreateDefaultSubobject<UOnMUEWC>(TEXT("WeaponComponent"));
	
	// Get the saved tag
	SprintingTag = UGameplayTagsManager::Get().RequestGameplayTag(FName("State.Movement.Sprinting"));
	StunnedTag = UGameplayTagsManager::Get().RequestGameplayTag(FName("State.Debuff.Stunned"));
	
}

void AProyectoCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AProyectoCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AProyectoCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AProyectoCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AProyectoCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AProyectoCharacter::LookInput);
		
		// Melee
		EnhancedInputComponent->BindAction(MeleeAction, ETriggerEvent::Triggered, this, &AProyectoCharacter::DoMelee);
		
		// Sprinting
		EnhancedInputComponent->BindAction(SprintInputAction, ETriggerEvent::Triggered, this, &AProyectoCharacter::StartSprinting);
		EnhancedInputComponent->BindAction(SprintInputAction, ETriggerEvent::Completed, this, &AProyectoCharacter::StopSprinting);
	}
	else
	{
		UE_LOG(LogProyecto, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AProyectoCharacter::RespawnPlayer()
{
	if (!HasAuthority()) return;

	AController* SavedController = GetController();

	//Attributes
	ResetAttributesForRespawn();

	//Destroy the last Pawn
	DetachFromControllerPendingDestroy();
	Destroy();

	//Ask GameMode to Create a new pawn
	if (SavedController && GetWorld()->GetAuthGameMode())
	{
		GetWorld()->GetAuthGameMode()->RestartPlayer(SavedController);
	}
}

void AProyectoCharacter::ResetAttributesForRespawn()
{
	if (AOnlinePlayerState* OnlinePS = GetPlayerState<AOnlinePlayerState>())
	{
		if (UAbilitySystemComponent* ASC = OnlinePS->GetAbilitySystemComponent())
		{
			//Remove dead tag
			ASC->RemoveLooseGameplayTag(FGameplayTag::RequestGameplayTag(FName("State.Status.Dead")));

			//Restore Health
			const float MaxHP = ASC->GetNumericAttribute(UUOnlineAttributeSet::GetMaxHealthAttribute());
			ASC->SetNumericAttributeBase(UUOnlineAttributeSet::GetHealthAttribute(), MaxHP);
			ASC->SetNumericAttributeBase(UUOnlineAttributeSet::GetArmorAttribute(), 20.0f);
		}
	}
}

void AProyectoCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	
	InitAbilityActorInfo();
}

void AProyectoCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	
	InitAbilityActorInfo();
}

void AProyectoCharacter::InitAbilityActorInfo()
{
	AOnlinePlayerState* OnlinePs = GetPlayerState<AOnlinePlayerState>();
	
	if (OnlinePs)
	{
		UAbilitySystemComponent* ASC = OnlinePs->GetAbilitySystemComponent();
		if (ASC)
		{
			ASC->InitAbilityActorInfo(OnlinePs, this);
			
			// Solo el servidor otorga habilidades; se replican al cliente
			if (HasAuthority())
			{
				for (TSubclassOf<UGameplayAbility> AbilityClass : DefaultAbilities)
				{
					if (AbilityClass && !ASC->FindAbilitySpecFromClass(AbilityClass))
					{
						ASC->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
					}
				}
			}
			
			BindAttributeCallbacks(ASC);
			CreateLocalHUD();
			BroadcastInitialAttributes();
		}
	}
}

void AProyectoCharacter::BindAttributeCallbacks(UAbilitySystemComponent* ASC)
{
	if (!ASC || BoundASC == ASC) return;
	BoundASC = ASC;
	
	// WeakLambda: el ASC vive en el PlayerState y puede sobrevivir a este personaje
	for (const FGameplayAttribute& Attribute : {
		UUOnlineAttributeSet::GetHealthAttribute(), UUOnlineAttributeSet::GetMaxHealthAttribute(),
		UUOnlineAttributeSet::GetArmorAttribute(), UUOnlineAttributeSet::GetStaminaAttribute() })
	{
		ASC->GetGameplayAttributeValueChangeDelegate(Attribute)
			.AddWeakLambda(this, [this](const FOnAttributeChangeData&) { BroadcastInitialAttributes(); });
	}
}

void AProyectoCharacter::BroadcastInitialAttributes()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		OnHealthChanged.Broadcast(
			ASC->GetNumericAttribute(UUOnlineAttributeSet::GetHealthAttribute()),
			ASC->GetNumericAttribute(UUOnlineAttributeSet::GetMaxHealthAttribute()));
		OnArmorChanged.Broadcast(ASC->GetNumericAttribute(UUOnlineAttributeSet::GetArmorAttribute()), 100.0f);
		OnStaminaChanged.Broadcast(ASC->GetNumericAttribute(UUOnlineAttributeSet::GetStaminaAttribute()), 100.0f);
	}
}

void AProyectoCharacter::CreateLocalHUD()
{
	// Requiere controlador local y PlayerState ya replicado
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (HUDWidget || !HUDWidgetClass || !PC || !PC->IsLocalController() || !GetAbilitySystemComponent()) return;
	
	HUDWidget = CreateWidget<UUserWidget>(PC, HUDWidgetClass);
	if (HUDWidget)
	{
		HUDWidget->AddToPlayerScreen();
	}
}

void AProyectoCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	
	CreateLocalHUD();
}

void AProyectoCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HUDWidget)
	{
		HUDWidget->RemoveFromParent();
		HUDWidget = nullptr;
	}
	
	Super::EndPlay(EndPlayReason);
}

void AProyectoCharacter::ToggleStun(bool bIsStunned)
{
	if (AOnlinePlayerState* OnlinePs = GetPlayerState<AOnlinePlayerState>())
	{
		if (UAbilitySystemComponent* ASC = OnlinePs->GetAbilitySystemComponent())
		{
			if (bIsStunned)
			{
				if (!HasStateTag(StunnedTag))
				{
					ASC->AddLooseGameplayTag(StunnedTag);
				}
			}
			else
			{
				if (HasStateTag(StunnedTag))
				{
					ASC->RemoveLooseGameplayTag(StunnedTag);
				}
			}
		}
	}
}

void AProyectoCharacter::HandleDeath()
{
	// Block more deaths
	if (!HasAuthority() || bIsDead) return;
	bIsDead = true;

	if (AOnlinePlayerState* OnlinePS = GetPlayerState<AOnlinePlayerState>())
	{
		if (UAbilitySystemComponent* ASC = OnlinePS->GetAbilitySystemComponent())
		{
			// Cancel the abilities
			ASC->CancelAllAbilities();
			// Add the dead tag
			ASC->AddLooseGameplayTag(FGameplayTag::RequestGameplayTag(FName("State.Status.Dead")));
		}
	}
	//Replicated Effects
	Multicast_OnDeath();

	GetWorldTimerManager().SetTimer(RespawnTimerHandle, this, &AProyectoCharacter::RespawnPlayer, RespawnDelay, false);
}

void AProyectoCharacter::Multicast_OnDeath_Implementation()
{
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
}


FVector AProyectoCharacter::GetAimOrigin() const
{
	return GetPawnViewLocation();
}

FVector AProyectoCharacter::GetAimDirection() const
{
	return GetControlRotation().Vector();
}

UAbilitySystemComponent* AProyectoCharacter::GetAbilitySystemComponent() const
{
	AOnlinePlayerState* PS = GetPlayerState<AOnlinePlayerState>();
	
	if (PS)
	{
		return PS->GetAbilitySystemComponent();
	}
	
	return nullptr;
}

void AProyectoCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AProyectoCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AProyectoCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AProyectoCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AProyectoCharacter::DoJumpStart()
{
	// pass Jump to the character
	Jump();
}

void AProyectoCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AProyectoCharacter::DoFire()
{
	if (AOnlinePlayerState* OnlinePs = GetPlayerState<AOnlinePlayerState>())
	{
		if (UAbilitySystemComponent* ASC = OnlinePs->GetAbilitySystemComponent())
		{
			//Ask if the player is stunned.
			if (ASC->HasMatchingGameplayTag(StunnedTag))
			{
				return;
			}
			FGameplayTag ActionShootTag = FGameplayTag::RequestGameplayTag(FName("Ability.Action.Shoot"));

			//The client ask if to activate ability with the corresponding tag.
			ASC->TryActivateAbilitiesByTag(FGameplayTagContainer(ActionShootTag));
		}
	}
}

void AProyectoCharacter::ServerFire_Implementation()
{
	const float Now = GetWorld()->GetTimeSeconds();
	// Margen para la variacion de latencia entre RPCs
	if (Now - LastFireTime < FireInterval * 0.5f) return;
	LastFireTime = Now;
	
	if (WeaponComponent && !HasStateTag(StunnedTag))
	{
		WeaponComponent->TryStartFire();
	}
}

void AProyectoCharacter::StartSprinting()
{
	if (AOnlinePlayerState* OnlinePs = GetPlayerState<AOnlinePlayerState>())
	{
		if (UAbilitySystemComponent* ASC = OnlinePs->GetAbilitySystemComponent())
		{
			if (ASC->HasMatchingGameplayTag(StunnedTag))
			{
				return;
			}
			
			FGameplayTag ActionSprintTag = FGameplayTag::RequestGameplayTag(FName("Ability.Action.Sprint"));
			
			ASC->TryActivateAbilitiesByTag(FGameplayTagContainer(ActionSprintTag));
		}
	}
}

void AProyectoCharacter::StopSprinting()
{
	AOnlinePlayerState* OnlinePs = GetPlayerState<AOnlinePlayerState>();
	if (OnlinePs)
	{
		UAbilitySystemComponent* ASC = OnlinePs->GetAbilitySystemComponent();
		if (ASC)
		{
			FGameplayTag ActionSprintTag = FGameplayTag::RequestGameplayTag(FName("Ability.Action.Sprint"));
			FGameplayTagContainer SprintTags(ActionSprintTag);
			
			ASC->CancelAbilities(&SprintTags);
		}
	}
}

void AProyectoCharacter::DoMelee()
{
	if (AOnlinePlayerState* OnlinePs = GetPlayerState<AOnlinePlayerState>())
	{
		if (UAbilitySystemComponent* ASC = OnlinePs->GetAbilitySystemComponent())
		{
			if (ASC->HasMatchingGameplayTag(StunnedTag))
			{
				return;
			}
			
			FGameplayTag ActionSprintTag = FGameplayTag::RequestGameplayTag(FName("Ability.Action.Melee"));
			
			ASC->TryActivateAbilitiesByTag(FGameplayTagContainer(ActionSprintTag));
		}
	}
}

bool AProyectoCharacter::HasStateTag(FGameplayTag TagToCheck) const
{
	AOnlinePlayerState* OnlinePs = GetPlayerState<AOnlinePlayerState>();
	
	if (OnlinePs)
	{
		if (UAbilitySystemComponent* ASC = OnlinePs->GetAbilitySystemComponent())
		{
			return ASC->HasMatchingGameplayTag(TagToCheck);
		}
		return false;
	}
	return false;
}
