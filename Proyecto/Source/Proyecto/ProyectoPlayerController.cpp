// Copyright Epic Games, Inc. All Rights Reserved.


#include "ProyectoPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "ProyectoCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "Proyecto.h"
#include "GameFramework/GameModeBase.h"
#include "Widgets/Input/SVirtualJoystick.h"

AProyectoPlayerController::AProyectoPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AProyectoCameraManager::StaticClass();
}

void AProyectoPlayerController::Server_SolicitarRespawn_Implementation()
{
	APawn* MyPawn = GetPawn();
	if (MyPawn)
	{
		MyPawn->Destroy();
	}
	
	AGameModeBase* GM = GetWorld()->GetAuthGameMode();
	
	if (GM)
	{
		GM->RestartPlayer(this);
	}
	
}

void AProyectoPlayerController::BeginPlay()
{
	Super::BeginPlay();

	
	// only spawn touch controls on local player controllers
	if (ShouldUseTouchControls() && IsLocalPlayerController())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogProyecto, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AProyectoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
	
}

bool AProyectoPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
