#include "UI/BBSBPlayerPreferences.h"
#include "AudioDevice.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

namespace BBSBPlayerPreferences
{
 namespace
 {
  constexpr TCHAR Section[] = TEXT("BBSB.Preferences");
  struct FPreference
  {
   const TCHAR* Key;
   int32 DefaultValue;
   int32 MaxValue;
  };

  constexpr FPreference Preferences[] =
  {
   {TEXT("MasterVolume"), 10, 10},
   {TEXT("DamageCameraShake"), 2, 2},
   {TEXT("DialogueRevealSpeed"), 1, 3},
  };
  static_assert(UE_ARRAY_COUNT(Preferences) == int32(EOption::Count));

  int32& ValueFor(EOption Option)
  {
   static TArray<int32> Values = []
   {
    TArray<int32> Result;
    Result.Reserve(UE_ARRAY_COUNT(Preferences));
    for (const auto& Preference : Preferences)
    {
     int32 Value = Preference.DefaultValue;
     if (GConfig) GConfig->GetInt(Section, Preference.Key, Value, GGameUserSettingsIni);
     Result.Add(FMath::Clamp(Value, 0, Preference.MaxValue));
    }
    return Result;
   }();
   return Values[int32(Option)];
  }
 }

 int32 Get(EOption Option)
 {
  return ValueFor(Option);
 }

 int32 MaxValue(EOption Option)
 {
  return Preferences[int32(Option)].MaxValue;
 }

 void Set(EOption Option, int32 Value)
 {
  int32& Current = ValueFor(Option);
  Value = FMath::Clamp(Value, 0, MaxValue(Option));
  if (Current == Value) return;
  Current = Value;
  if (GConfig)
  {
   GConfig->SetInt(Section, Preferences[int32(Option)].Key, Current, GGameUserSettingsIni);
   GConfig->Flush(false, GGameUserSettingsIni);
  }
 }

 void ApplyAudio(UWorld* World)
 {
  if (!World) return;
  FAudioDeviceHandle Device = World->GetAudioDevice();
  if (Device.IsValid())
   Device->SetTransientPrimaryVolume(float(Get(EOption::MasterVolume)) / MaxValue(EOption::MasterVolume));
 }

 float DamageShakeScale()
 {
  return .5f * Get(EOption::DamageShake);
 }

 float DialogueRate(float AuthoredRate)
 {
  const float Multipliers[] = {.65f, 1.f, 1.6f};
  const int32 Speed = Get(EOption::DialogueSpeed);
  return Speed == UE_ARRAY_COUNT(Multipliers) ? MAX_flt : AuthoredRate * Multipliers[Speed];
 }
}
