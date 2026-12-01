#pragma once

#include "Components/Widget.h"
#include "InputCoreTypes.h"
#include "BBSBInputGlyph.generated.h"

class AHUD;
class APlayerController;
class SBBSBInputGlyph;
class UHorizontalBox;
class UTexture2D;
class UWidgetTree;

enum class EBBSBGamepadGlyphStyle : uint8 { Auto, Xbox, PlayStation, Nintendo };

UCLASS()
class BBSB_API UBBSBInputGlyph : public UWidget
{
 GENERATED_BODY()
public:
 void SetKeys(const FKey& Keyboard, const FKey& Gamepad);
 void SetPreviewKey(const FKey& Gamepad);
 void NoteInput(const FKey& Key);
 virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
 virtual TSharedRef<SWidget> RebuildWidget() override;

private:
 void SetGamepad(bool bGamepad);
 void HardwareChanged(FPlatformUserId User, FInputDeviceId Device);

 FKey KeyboardKey, GamepadKey;
 bool bShowingGamepad = false;
 bool bPreviewGamepad = false;
 UPROPERTY(Transient) TObjectPtr<UTexture2D> KeycapTexture;
 TSharedPtr<SBBSBInputGlyph> SlateGlyph;
};

namespace BBSBInputGlyph
{
 UBBSBInputGlyph* Add(UWidgetTree* Tree, UHorizontalBox* Row, FName Name, const FKey& Keyboard, const FKey& Gamepad);
 void DrawKey(AHUD* HUD, FVector2D Centre, const FKey& Key, float Size, float TextScale, float Opacity = 1.f);
 void DrawAction(AHUD* HUD, FVector2D Centre, const FKey& Keyboard, const FKey& Gamepad,
                 float Size, float TextScale, float Opacity = 1.f);
 FText KeyLegend(const APlayerController* Player, const FKey& Key);
 EBBSBGamepadGlyphStyle GetGamepadStyle();
 FText GamepadStyleName(EBBSBGamepadGlyphStyle Style);
 void SetGamepadStyle(EBBSBGamepadGlyphStyle Style);
}
