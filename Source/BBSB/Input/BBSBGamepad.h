#pragma once

#include "InputCoreTypes.h"

class APlayerController;

namespace BBSBGamepad
{
 inline const FKey& Primary = EKeys::Gamepad_RightTrigger;
 inline const FKey& Secondary = EKeys::Gamepad_LeftTrigger;
 inline const FKey& Interact = EKeys::Gamepad_FaceButton_Left;
 inline const FKey& Jump = EKeys::Gamepad_FaceButton_Bottom;
 inline const FKey& Dash = EKeys::Gamepad_FaceButton_Right;
 inline const FKey& Inventory = EKeys::Gamepad_FaceButton_Top;
 inline const FKey& SwitchEquipment = EKeys::Gamepad_LeftShoulder;
 inline const FKey& Concerto = EKeys::Gamepad_RightShoulder;
 inline const FKey& Map = EKeys::Gamepad_Special_Left;
 inline const FKey& Menu = EKeys::Gamepad_Special_Right;
 inline const FKey& PrecisionWalk = EKeys::Gamepad_LeftThumbstick;
 inline const FKey& TargetLock = EKeys::Gamepad_RightThumbstick;
 inline const FKey& Tea = EKeys::Gamepad_DPad_Down;

 inline constexpr TCHAR SettingsSection[] = TEXT("BBSB.Input");
 bool IsConfirmOnBottom();
 void SetConfirmOnBottom(bool bOnBottom);
 const FKey& Confirm();
 const FKey& Cancel();

 bool IsActive(const APlayerController* Controller);
 bool UsesMouseAim(const APlayerController* Controller);
 bool IsHeld(const APlayerController* Controller, const FKey& Keyboard, const FKey& Pad);
 FVector2D RightStick(const APlayerController* Controller);
}
