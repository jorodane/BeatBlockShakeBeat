#pragma once
#include "CoreMinimal.h"

class UWorld;

namespace BBSBPlayerPreferences
{
 enum class EOption : uint8 { MasterVolume, DamageShake, DialogueSpeed, Count };

 int32 Get(EOption Option);
 int32 MaxValue(EOption Option);
 void Set(EOption Option, int32 Value);
 void ApplyAudio(UWorld* World);
 float DamageShakeScale();
 float DialogueRate(float AuthoredRate);
}
