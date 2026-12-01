#include "Input/BBSBGamepad.h"
#include "Misc/ConfigCacheIni.h"
#include "BBSBPlayerController.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputDeviceSubsystem.h"

namespace
{
 constexpr TCHAR ConfirmSetting[] = TEXT("ConfirmWithBottomButton");

 bool& ConfirmOnBottomPreference()
 {
  static bool bOnBottom = []
  {
   bool bConfigured = false;
   if (GConfig) GConfig->GetBool(BBSBGamepad::SettingsSection, ConfirmSetting, bConfigured, GGameUserSettingsIni);
   return bConfigured;
  }();
  return bOnBottom;
 }
}

bool BBSBGamepad::IsConfirmOnBottom()
{
 return ConfirmOnBottomPreference();
}

void BBSBGamepad::SetConfirmOnBottom(bool bOnBottom)
{
 if (ConfirmOnBottomPreference() == bOnBottom) return;
 ConfirmOnBottomPreference() = bOnBottom;
 if (GConfig)
 {
  if (bOnBottom) GConfig->SetBool(SettingsSection, ConfirmSetting, true, GGameUserSettingsIni);
  else GConfig->RemoveKey(SettingsSection, ConfirmSetting, GGameUserSettingsIni);
  GConfig->Flush(false, GGameUserSettingsIni);
 }
}

const FKey& BBSBGamepad::Confirm()
{
 return IsConfirmOnBottom() ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;
}

const FKey& BBSBGamepad::Cancel()
{
 return IsConfirmOnBottom() ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
}

bool BBSBGamepad::IsActive(const APlayerController* Controller)
{
 if (const auto* BBSB = Cast<ABBSBPlayerController>(Controller); BBSB && BBSB->HasInputDevice())
  return BBSB->IsUsingGamepad();
 const auto* Devices = UInputDeviceSubsystem::Get();
 const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
 return Devices && Player &&
  Devices->GetMostRecentlyUsedHardwareDevice(Player->GetPlatformUserId()).PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad;
}

bool BBSBGamepad::UsesMouseAim(const APlayerController* Controller)
{
 return Controller && Controller->bShowMouseCursor && !IsActive(Controller);
}

bool BBSBGamepad::IsHeld(const APlayerController* Controller, const FKey& Keyboard, const FKey& Pad)
{
 return Controller && (Controller->IsInputKeyDown(Keyboard) || Controller->IsInputKeyDown(Pad));
}

FVector2D BBSBGamepad::RightStick(const APlayerController* Controller)
{
 if (!Controller) return FVector2D::ZeroVector;
 return FVector2D(Controller->GetInputAnalogKeyState(EKeys::Gamepad_RightX),
                  Controller->GetInputAnalogKeyState(EKeys::Gamepad_RightY)).GetClampedToMaxSize(1.0);
}
