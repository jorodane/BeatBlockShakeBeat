// Copyright Epic Games, Inc. All Rights Reserved.


#include "BBSBPlayerController.h"
#include "UI/BBSBPlayerPreferences.h"
#include "InputKeyEventArgs.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "BBSB.h"
#include "Widgets/Input/SVirtualJoystick.h"

void ABBSBPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalPlayerController()) BBSBPlayerPreferences::ApplyAudio(GetWorld());

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogBBSB, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void ABBSBPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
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

bool ABBSBPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

bool ABBSBPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
 // Neutral axis events and releases from another device do not change the hints.
 const bool MeaningfulAxis = Params.Event == IE_Axis && FMath::Abs(Params.AmountDepressed) >
  (Params.Key.IsGamepadKey() ? .24f : 1.f);
 if (Params.Event == IE_Pressed || Params.Event == IE_DoubleClick || MeaningfulAxis)
  NoteInputDevice(Params.Key);
 return Super::InputKey(Params);
}

void ABBSBPlayerController::NoteInputDevice(const FKey& Key)
{
 if (!Key.IsValid()) return;
 bInputDeviceKnown = true;
 bUsingGamepad = Key.IsGamepadKey();
}
