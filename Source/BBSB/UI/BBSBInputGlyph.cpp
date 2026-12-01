#include "UI/BBSBInputGlyph.h"
#include "Input/BBSBGamepad.h"
#include "UI/BBSBPaperTheme.h"
#include "Interaction/BBSBInteractable.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Misc/ConfigCacheIni.h"
#include "GameFramework/HUD.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "Widgets/SLeafWidget.h"

namespace
{
 constexpr float KeyHeight = 28.f;
 const FName RegularKeyArt(TEXT("Keycap"));
 const FName KeyboardArrowArt(TEXT("KeyArrow"));
 const FName PadDirectionArt(TEXT("PadDPad"));
 const FName PadFaceArt(TEXT("PadFace"));
 const FName PadMenuArt(TEXT("PadMenu"));
 const FName PadViewArt(TEXT("PadView"));
 const FName PadTouchpadArt(TEXT("PadTouchpad"));
 const FName MouseLeftArt(TEXT("MouseLeft"));
 const FName MouseRightArt(TEXT("MouseRight"));
 const FName MouseLookArt(TEXT("MouseLook"));

 using EPadStyle = EBBSBGamepadGlyphStyle;
 constexpr const TCHAR* PadStyleSetting = TEXT("GamepadGlyphStyle");
 constexpr const TCHAR* PadStyleNames[] = {TEXT("Auto"), TEXT("Xbox"), TEXT("PlayStation"), TEXT("Nintendo")};
 FSimpleMulticastDelegate PadStyleChanged;

 EPadStyle& PadStylePreference()
 {
  static EPadStyle Preference = []
  {
   FString Saved;
   if (GConfig) GConfig->GetString(BBSBGamepad::SettingsSection, PadStyleSetting, Saved, GGameUserSettingsIni);
   for (int32 Index = 1; Index < UE_ARRAY_COUNT(PadStyleNames); ++Index)
    if (Saved == PadStyleNames[Index]) return static_cast<EPadStyle>(Index);
   return EPadStyle::Auto;
  }();
  return Preference;
 }

 EPadStyle ResolvePadStyle(const APlayerController* Player)
 {
  if (const auto Preference = PadStylePreference(); Preference != EPadStyle::Auto) return Preference;
  const auto* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
  const auto* Devices = UInputDeviceSubsystem::Get();
  if (!LocalPlayer || !Devices) return EPadStyle::Xbox;
  const auto Hardware = Devices->GetMostRecentlyUsedHardwareDevice(LocalPlayer->GetPlatformUserId());
  const FString Device = Hardware.InputClassName.ToString() + TEXT(" ") + Hardware.HardwareDeviceIdentifier.ToString();
  if (Device.Contains(TEXT("PlayStation")) || Device.Contains(TEXT("DualShock")) ||
      Device.Contains(TEXT("DualSense")) || Device.Contains(TEXT("PS4")) || Device.Contains(TEXT("PS5")) ||
      Device.Contains(TEXT("Sony"))) return EPadStyle::PlayStation;
  if (Device.Contains(TEXT("Nintendo")) || Device.Contains(TEXT("JoyCon")) ||
      Device.Contains(TEXT("Joy-Con")) || Device.Contains(TEXT("Switch"))) return EPadStyle::Nintendo;
  return EPadStyle::Xbox;
 }

 int32 FaceIndex(const FKey& Key)
 {
  const FKey Faces[] = {EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right,
                        EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top};
  for (int32 Index = 0; Index < UE_ARRAY_COUNT(Faces); ++Index)
   if (Key == Faces[Index]) return Index;
  return INDEX_NONE;
 }

 // The PlayStation marks are drawn on the existing art and share the same geometry in Slate and on the HUD.
 using FGlyphStrokes = TArray<TArray<FVector2f>>;
 const FGlyphStrokes* PadStrokes(const FKey& Key, EPadStyle Style)
 {
  if (Style == EPadStyle::PlayStation)
  {
   static const FGlyphStrokes Cross = {{{-5,-5},{5,5}},{{5,-5},{-5,5}}};
   static const FGlyphStrokes Circle = {{{0,-6},{3,-5.2f},{5.2f,-3},{6,0},{5.2f,3},{3,5.2f},
                                         {0,6},{-3,5.2f},{-5.2f,3},{-6,0},{-5.2f,-3},{-3,-5.2f},{0,-6}}};
   static const FGlyphStrokes Square = {{{-5.4f,-5.4f},{5.4f,-5.4f},{5.4f,5.4f},{-5.4f,5.4f},{-5.4f,-5.4f}}};
   static const FGlyphStrokes Triangle = {{{0,-6},{6,5.4f},{-6,5.4f},{0,-6}}};
   static const FGlyphStrokes Touchpad = {{{-8,-4},{8,-4},{8,4},{-8,4},{-8,-4}},{{-4,1},{4,1}}};
   const FGlyphStrokes* Faces[] = {&Cross, &Circle, &Square, &Triangle};
   if (const int32 Index = FaceIndex(Key); Index != INDEX_NONE) return Faces[Index];
   if (Key == BBSBGamepad::Map) return &Touchpad;
  }
  if (Style != EPadStyle::Nintendo)
  {
   static const FGlyphStrokes Menu = {{{-6,-4},{6,-4}},{{-6,0},{6,0}},{{-6,4},{6,4}}};
   static const FGlyphStrokes View = {{{-6,1},{-6,-5},{1,-5},{1,-2}},{{-1,-2},{6,-2},{6,4},{-1,4},{-1,-2}}};
   if (Key == BBSBGamepad::Menu) return &Menu;
   if (Key == BBSBGamepad::Map) return &View;
  }
  return nullptr;
 }


 FName ArtworkFor(const FKey& Key, EPadStyle Style = EPadStyle::Auto)
 {
  if (Key == BBSBGamepad::Map && Style == EPadStyle::PlayStation) return PadTouchpadArt;
  static const TMap<FKey, FName> Artwork =
  {
   {EKeys::Enter, TEXT("KeyEnter")},
   {EKeys::BackSpace, TEXT("KeyBackspace")}, {EKeys::Tab, TEXT("KeyTab")},
   {EKeys::LeftShift, TEXT("KeyShift")}, {EKeys::RightShift, TEXT("KeyShift")},
   {EKeys::LeftControl, TEXT("KeyModifier")}, {EKeys::RightControl, TEXT("KeyModifier")},
   {EKeys::LeftAlt, TEXT("KeyModifier")}, {EKeys::RightAlt, TEXT("KeyModifier")},
   {EKeys::LeftCommand, TEXT("KeyModifier")}, {EKeys::RightCommand, TEXT("KeyModifier")}, {EKeys::CapsLock, TEXT("KeyModifier")},
   {EKeys::Left, KeyboardArrowArt}, {EKeys::Right, KeyboardArrowArt}, {EKeys::Up, KeyboardArrowArt}, {EKeys::Down, KeyboardArrowArt},
   {EKeys::PageUp, TEXT("KeyNavigation")}, {EKeys::PageDown, TEXT("KeyNavigation")},
   {EKeys::Home, TEXT("KeyNavigation")}, {EKeys::End, TEXT("KeyNavigation")},
   {EKeys::LeftMouseButton, MouseLeftArt}, {EKeys::RightMouseButton, MouseRightArt},
   {EKeys::MouseX, MouseLookArt}, {EKeys::Mouse2D, MouseLookArt},
   {EKeys::Insert, TEXT("KeyNavigation")}, {EKeys::Delete, TEXT("KeyNavigation")},
   {EKeys::Gamepad_DPad_Left, PadDirectionArt}, {EKeys::Gamepad_DPad_Right, PadDirectionArt},
   {EKeys::Gamepad_DPad_Up, PadDirectionArt}, {EKeys::Gamepad_DPad_Down, PadDirectionArt},
   {EKeys::Gamepad_FaceButton_Bottom, PadFaceArt}, {EKeys::Gamepad_FaceButton_Right, PadFaceArt},
   {EKeys::Gamepad_FaceButton_Top, PadFaceArt}, {EKeys::Gamepad_FaceButton_Left, PadFaceArt},
   {EKeys::Gamepad_Special_Right, PadMenuArt}, {EKeys::Gamepad_Special_Left, PadViewArt},
   {EKeys::Gamepad_LeftShoulder, TEXT("PadShoulder")}, {EKeys::Gamepad_RightShoulder, TEXT("PadShoulder")},
   {EKeys::Gamepad_LeftTrigger, TEXT("PadTrigger")}, {EKeys::Gamepad_RightTrigger, TEXT("PadTrigger")},
   {EKeys::Gamepad_LeftTriggerAxis, TEXT("PadTrigger")}, {EKeys::Gamepad_RightTriggerAxis, TEXT("PadTrigger")},
   {EKeys::Gamepad_LeftThumbstick, TEXT("PadStick")}, {EKeys::Gamepad_RightThumbstick, TEXT("PadStick")},
   {EKeys::Gamepad_LeftX, TEXT("PadStick")}, {EKeys::Gamepad_LeftY, TEXT("PadStick")},
   {EKeys::Gamepad_RightX, TEXT("PadStick")}, {EKeys::Gamepad_RightY, TEXT("PadStick")},
   {EKeys::Gamepad_Special_Left_Touched, TEXT("PadTouchpad")},
   {EKeys::Gamepad_Special_Left_X, TEXT("PadTouchpad")}, {EKeys::Gamepad_Special_Left_Y, TEXT("PadTouchpad")}
  };
  if (const auto* Art = Artwork.Find(Key)) return *Art;
  return RegularKeyArt;
 }

 UTexture2D* GlyphTexture(FName Art)
 {
  if (const auto* Catalog = UBBSBInteractTypes::DefaultCatalog())
  {
   if (auto* Texture = Catalog->HintIcons.FindRef(Art).Get()) return Texture;
   return Catalog->HintIcons.FindRef(RegularKeyArt).Get();
  }
  return nullptr;
 }

 FVector2D FitArtwork(const UTexture2D* Texture, float Height, float Width)
 {
  if (Texture && Texture->GetSizeX() > 0 && Texture->GetSizeY() > 0)
  {
   const FVector2D Size(Texture->GetSizeX(), Texture->GetSizeY());
   return Size * FMath::Min(Height / Size.Y, Width / Size.X);
  }
  return FVector2D(Height);
 }

 double WideKeyWidth(const FKey& Key)
 {
  if (Key == EKeys::SpaceBar) return 102.;
  if (Key == EKeys::Escape) return 52.;
  return 0.;
 }

 // Extend only the centre of the shared keycap. Its corners, face height and bevel
 // then match the adjacent letter keys, at every prompt scale.
 constexpr float KeycapSliceU[] = {0.f, .33f, .67f, 1.f};
 struct FWideKeySections
 {
  double X[4];

  FWideKeySections(double Width, double RegularWidth)
   : X{0., RegularWidth * KeycapSliceU[1], Width - RegularWidth * (1. - KeycapSliceU[2]), Width} {}
 };

 bool IsMouseArt(FName Art)
 {
  return Art == MouseLeftArt || Art == MouseRightArt || Art == MouseLookArt;
 }

 FText KeyLabel(const FKey& Key, EPadStyle Style)
 {
  if (IsMouseArt(ArtworkFor(Key)) || !Key.IsValid()) return FText::GetEmpty();
  if (Key == BBSBGamepad::Menu)
  {
   if (Style == EPadStyle::Nintendo) return FText::FromString(TEXT("+"));
   return FText::FromString(Style == EPadStyle::PlayStation ? TEXT("Options") : TEXT("Menu"));
  }
  if (Key == BBSBGamepad::Map)
  {
   if (Style == EPadStyle::Nintendo) return FText::FromString(TEXT("−"));
   return FText::FromString(Style == EPadStyle::PlayStation ? TEXT("터치패드") : TEXT("View"));
  }
  if (const int32 Index = FaceIndex(Key); Index != INDEX_NONE)
  {
   const TCHAR* const Xbox[] = {TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y")};
   const TCHAR* const PlayStation[] = {TEXT("×"), TEXT("○"), TEXT("□"), TEXT("△")};
   const TCHAR* const Nintendo[] = {TEXT("B"), TEXT("A"), TEXT("Y"), TEXT("X")};
   return FText::FromString((Style == EPadStyle::PlayStation ? PlayStation :
                             Style == EPadStyle::Nintendo ? Nintendo : Xbox)[Index]);
  }
  if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder)
  {
   const bool Left = Key == EKeys::Gamepad_LeftShoulder;
   return FText::FromString(Style == EPadStyle::PlayStation ? (Left ? TEXT("L1") : TEXT("R1")) :
                            Style == EPadStyle::Nintendo ? (Left ? TEXT("L") : TEXT("R")) :
                            (Left ? TEXT("LB") : TEXT("RB")));
  }
  const bool LeftTrigger = Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Gamepad_LeftTriggerAxis;
  if (LeftTrigger || Key == EKeys::Gamepad_RightTrigger || Key == EKeys::Gamepad_RightTriggerAxis)
   return FText::FromString(Style == EPadStyle::PlayStation ? (LeftTrigger ? TEXT("L2") : TEXT("R2")) :
                            Style == EPadStyle::Nintendo ? (LeftTrigger ? TEXT("ZL") : TEXT("ZR")) :
                            (LeftTrigger ? TEXT("LT") : TEXT("RT")));
  if (Key == EKeys::Gamepad_LeftThumbstick || Key == EKeys::Gamepad_RightThumbstick)
  {
   const bool Left = Key == EKeys::Gamepad_LeftThumbstick;
   return FText::FromString(Style == EPadStyle::PlayStation ? (Left ? TEXT("L3") : TEXT("R3")) :
                            (Left ? TEXT("LS") : TEXT("RS")));
  }
  static const TMap<FKey, FText> Labels =
  {
   {EKeys::SpaceBar, NSLOCTEXT("BBSBInputGlyph", "Space", "Space")},
   {EKeys::Escape, NSLOCTEXT("BBSBInputGlyph", "Escape", "Esc")},
   {EKeys::Enter, FText::FromString(TEXT("↵"))},
   {EKeys::BackSpace, FText::FromString(TEXT("⌫"))},
   {EKeys::LeftShift, FText::FromString(TEXT("Shift"))}, {EKeys::RightShift, FText::FromString(TEXT("Shift"))},
   {EKeys::LeftControl, FText::FromString(TEXT("Ctrl"))}, {EKeys::RightControl, FText::FromString(TEXT("Ctrl"))},
   {EKeys::LeftAlt, FText::FromString(TEXT("Alt"))}, {EKeys::RightAlt, FText::FromString(TEXT("Alt"))},
   {EKeys::LeftCommand, FText::FromString(TEXT("Cmd"))}, {EKeys::RightCommand, FText::FromString(TEXT("Cmd"))},
   {EKeys::CapsLock, FText::FromString(TEXT("Caps"))}, {EKeys::Insert, FText::FromString(TEXT("Ins"))},
   {EKeys::Delete, FText::FromString(TEXT("Del"))},
   {EKeys::PageUp, FText::FromString(TEXT("PgUp"))}, {EKeys::PageDown, FText::FromString(TEXT("PgDn"))},
   {EKeys::Gamepad_LeftX, FText::FromString(TEXT("LS"))}, {EKeys::Gamepad_LeftY, FText::FromString(TEXT("LS"))},
   {EKeys::Gamepad_RightX, FText::FromString(TEXT("RS"))}, {EKeys::Gamepad_RightY, FText::FromString(TEXT("RS"))},
   {EKeys::Gamepad_Special_Left_Touched, FText::FromString(TEXT("Touch"))},
   {EKeys::Gamepad_Special_Left_X, FText::FromString(TEXT("Touch"))}, {EKeys::Gamepad_Special_Left_Y, FText::FromString(TEXT("Touch"))}
  };
  if (const auto* Label = Labels.Find(Key)) return *Label;
  return Key.GetDisplayName(false);
 }

 FVector2D KeyDirection(const FKey& Key)
 {
  if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left) return FVector2D(-1, 0);
  if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right) return FVector2D(1, 0);
  if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up) return FVector2D(0, -1);
  return FVector2D(0, 1);
 }
}

class SBBSBInputGlyph : public SLeafWidget
{
public:
 SLATE_BEGIN_ARGS(SBBSBInputGlyph) {}
 SLATE_END_ARGS()

 void Construct(const FArguments&)
 {
  Brush.DrawAs = ESlateBrushDrawType::Image;
 }

 void SetKey(const FKey& InKey, UTexture2D* Texture, FName InArt, EPadStyle InStyle)
 {
  if (Key == InKey && PadStyle == InStyle && Brush.GetResourceObject() == Texture) return;
  Key = InKey;
  Art = InArt;
  PadStyle = InStyle;
  Strokes = Key.IsGamepadKey() ? PadStrokes(Key, PadStyle) : nullptr;
  Brush.SetResourceObject(Texture);
  // Each cap keeps the aspect of its own illustration when drawn at prompt size.
  ArtworkSize = FitArtwork(Texture, KeyHeight, 72.f);
  RegularWidth = ArtworkSize.X;
  if (const double Width = WideKeyWidth(Key); Width > 0.)
  {
   ArtworkSize.X = Width;
   for (int32 Section = 0; Section < UE_ARRAY_COUNT(CapSections); ++Section)
   {
    auto& Slice = CapSections[Section];
    Slice.DrawAs = ESlateBrushDrawType::Image;
    Slice.SetResourceObject(Texture);
    Slice.SetUVRegion(FBox2f(FVector2f(KeycapSliceU[Section], 0.f), FVector2f(KeycapSliceU[Section + 1], 1.f)));
   }
  }
  Brush.SetImageSize(ArtworkSize);
  const bool bSymbol = Art == KeyboardArrowArt || Art == PadDirectionArt || Strokes;
  Label = bSymbol ? FText::GetEmpty() : KeyLabel(Key, PadStyle);
  LabelSize = FVector2D::ZeroVector;
  Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15);
  if (!Label.IsEmpty())
  {
   const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
   LabelCentre = FVector2D(.50, Key == EKeys::Enter ? .27 : .43);
   LabelSize = FVector2D(Measure->Measure(Label, Font));
   const double AvailableWidth = ArtworkSize.X - 6.;
   if (WideKeyWidth(Key) <= 0. && LabelSize.X > AvailableWidth)
   {
    Font.Size = FMath::Max(9, FMath::FloorToInt(15. * AvailableWidth / FMath::Max(1., LabelSize.X)));
    LabelSize = FVector2D(Measure->Measure(Label, Font));
    while (Font.Size > 9 && LabelSize.X > AvailableWidth)
    {
     --Font.Size;
     LabelSize = FVector2D(Measure->Measure(Label, Font));
    }
   }
  }
  Invalidate(EInvalidateWidgetReason::Layout);
 }

 virtual FVector2D ComputeDesiredSize(float) const override
 {
  return Key.IsValid() ? FVector2D(ArtworkSize.X, KeyHeight) : FVector2D::ZeroVector;
 }

 virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Draw,
                        int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
 {
  if (!Key.IsValid()) return Layer;
  const FVector2D Mid = G.GetLocalSize() * .5;
  const FVector2D Origin = Mid - ArtworkSize * .5;
  const bool bEnabled = ShouldBeEnabled(bParentEnabled);
  const ESlateDrawEffect Effect = bEnabled ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
  const FLinearColor Tint = Style.GetColorAndOpacityTint();
  const FLinearColor Ink = BBSBPaper::Ink().CopyWithNewOpacity(bEnabled ? Tint.A : Tint.A * .55f);

  if (Brush.GetResourceObject())
  {
   if (WideKeyWidth(Key) > 0.)
   {
    const FWideKeySections Sections(ArtworkSize.X, RegularWidth);
    for (int32 Section = 0; Section < UE_ARRAY_COUNT(CapSections); ++Section)
    {
     const FVector2D At = Origin + FVector2D(Sections.X[Section], 0.);
     const FVector2D Extent(Sections.X[Section + 1] - Sections.X[Section], ArtworkSize.Y);
     FSlateDrawElement::MakeBox(Draw, Layer, G.ToPaintGeometry(Extent, FSlateLayoutTransform(FVector2f(At))),
                               &CapSections[Section], Effect, Tint);
    }
   }
   else
    FSlateDrawElement::MakeBox(Draw, Layer, G.ToPaintGeometry(ArtworkSize, FSlateLayoutTransform(FVector2f(Origin))), &Brush, Effect, Tint);
  }
  else
   BBSBPaper::SlatePolygon(G, Draw, Layer, BBSBPaper::Shape(Origin, ArtworkSize, .45f), BBSBPaper::Paper() * Tint);

  if (!Label.IsEmpty())
  {
   FSlateDrawElement::MakeText(Draw, Layer + 1,
    G.ToPaintGeometry(LabelSize, FSlateLayoutTransform(FVector2f(Origin + ArtworkSize * LabelCentre - LabelSize * .5))),
    Label.ToString(), Font, ESlateDrawEffect::None, Ink);
  }
  else if (Art == KeyboardArrowArt || Art == PadDirectionArt)
  {
   const FVector2D Direction = KeyDirection(Key);
   const FVector2D Tangent(Direction.Y, -Direction.X);
   const FVector2D Centre = Mid - FVector2D(0, 1);
   BBSBPaper::SlatePolygon(G, Draw, Layer + 1,
    {Centre + Direction * 7, Centre + Direction * .5 + Tangent * 4, Centre + Direction * .5 - Tangent * 4}, Ink);
   BBSBPaper::SlatePolygon(G, Draw, Layer + 1,
    {Centre - Direction * 6 - Tangent * 1.6, Centre + Direction - Tangent * 1.6,
     Centre + Direction + Tangent * 1.6, Centre - Direction * 6 + Tangent * 1.6}, Ink);
  }
  else if (Strokes)
  {
   for (const auto& Stroke : *Strokes)
   {
    TArray<FVector2f> Points;
    for (const auto& Point : Stroke) Points.Add(FVector2f(Mid - FVector2D(0, 1)) + Point);
    FSlateDrawElement::MakeLines(Draw, Layer + 1, G.ToPaintGeometry(), MoveTemp(Points),
                                 ESlateDrawEffect::None, Ink, true, 1.6f);
   }
  }
  return Layer + 1;
 }

private:
 FKey Key;
 FName Art;
 EPadStyle PadStyle = EPadStyle::Auto;
 const FGlyphStrokes* Strokes = nullptr;
 FText Label;
 FVector2D ArtworkSize = FVector2D::ZeroVector;
 FVector2D LabelSize = FVector2D::ZeroVector;
 FVector2D LabelCentre = FVector2D(.5);
 FSlateBrush Brush;
 FSlateBrush CapSections[3];
 double RegularWidth = 0.;
 FSlateFontInfo Font;
};

void UBBSBInputGlyph::SetKeys(const FKey& Keyboard, const FKey& Gamepad)
{
 KeyboardKey = Keyboard;
 GamepadKey = Gamepad;
 bPreviewGamepad = false;
 SetGamepad(bShowingGamepad);
}

void UBBSBInputGlyph::SetPreviewKey(const FKey& Gamepad)
{
 GamepadKey = Gamepad;
 bPreviewGamepad = true;
 SetGamepad(true);
}

void UBBSBInputGlyph::NoteInput(const FKey& Key)
{
 if (Key.IsValid()) SetGamepad(Key.IsGamepadKey());
}

void UBBSBInputGlyph::SetGamepad(bool bGamepad)
{
 bShowingGamepad = bGamepad || bPreviewGamepad;
 if (!SlateGlyph) return;
 const FKey& DisplayedKey = bShowingGamepad && GamepadKey.IsValid() ? GamepadKey : KeyboardKey;
 const EPadStyle Style = bShowingGamepad ? ResolvePadStyle(GetOwningPlayer()) : EPadStyle::Auto;
 const FName Art = ArtworkFor(DisplayedKey, Style);
 KeycapTexture = GlyphTexture(Art);
 SlateGlyph->SetKey(DisplayedKey, KeycapTexture.Get(), Art, Style);
}

void UBBSBInputGlyph::HardwareChanged(FPlatformUserId User, FInputDeviceId Device)
{
 const auto* LocalPlayer = GetOwningLocalPlayer();
 const auto* Devices = UInputDeviceSubsystem::Get();
 if (Devices && LocalPlayer && LocalPlayer->GetPlatformUserId() == User)
 {
  const auto Type = Devices->GetInputDeviceHardwareIdentifier(Device).PrimaryDeviceType;
  if (Type != EHardwareDevicePrimaryType::Unspecified) SetGamepad(Type == EHardwareDevicePrimaryType::Gamepad);
 }
}

TSharedRef<SWidget> UBBSBInputGlyph::RebuildWidget()
{
 SAssignNew(SlateGlyph, SBBSBInputGlyph);
 PadStyleChanged.RemoveAll(this);
 PadStyleChanged.AddWeakLambda(this,[this] { SetGamepad(bShowingGamepad); });
 bShowingGamepad = BBSBGamepad::IsActive(GetOwningPlayer());
 if (auto* Devices = UInputDeviceSubsystem::Get())
 {
  Devices->OnInputHardwareDeviceChangedNative.RemoveAll(this);
  if (GetOwningLocalPlayer())
   Devices->OnInputHardwareDeviceChangedNative.AddUObject(this, &UBBSBInputGlyph::HardwareChanged);
 }
 SetGamepad(bShowingGamepad);
 return SlateGlyph.ToSharedRef();
}

void UBBSBInputGlyph::ReleaseSlateResources(bool bReleaseChildren)
{
 PadStyleChanged.RemoveAll(this);
 if (auto* Devices = UInputDeviceSubsystem::Get()) Devices->OnInputHardwareDeviceChangedNative.RemoveAll(this);
 Super::ReleaseSlateResources(bReleaseChildren);
 SlateGlyph.Reset();
}

UBBSBInputGlyph* BBSBInputGlyph::Add(UWidgetTree* Tree, UHorizontalBox* Row, FName Name, const FKey& Keyboard, const FKey& Gamepad)
{
 auto* Glyph = Tree->ConstructWidget<UBBSBInputGlyph>(UBBSBInputGlyph::StaticClass(), Name);
 Glyph->SetKeys(Keyboard, Gamepad);
 Glyph->SetVisibility(ESlateVisibility::HitTestInvisible);
 auto* Slot = Row->AddChildToHorizontalBox(Glyph);
 Slot->SetVerticalAlignment(VAlign_Center);
 Slot->SetPadding(FMargin(3, 0));
 return Glyph;
}

void BBSBInputGlyph::DrawKey(AHUD* HUD, FVector2D Centre, const FKey& Key, float Size, float TextScale, float Opacity)
{
 if (!HUD || !Key.IsValid()) return;
 const EPadStyle Style = Key.IsGamepadKey() ? ResolvePadStyle(HUD->GetOwningPlayerController()) : EPadStyle::Auto;
 const FName Art = ArtworkFor(Key, Style);
 auto* Texture = GlyphTexture(Art);
 const FVector2D RegularSize = FitArtwork(Texture, Size, Art == RegularKeyArt ? Size : Size * 3.2f);
 const double WideWidth = WideKeyWidth(Key) * Size / KeyHeight;
 const FVector2D Pixels(WideWidth > 0. ? WideWidth : RegularSize.X, RegularSize.Y);
 if (Texture)
 {
  const FVector2D At = Centre - Pixels * .5;
  const FLinearColor Tint = FLinearColor::White.CopyWithNewOpacity(Opacity);
  if (WideWidth > 0.)
  {
   const FWideKeySections Sections(Pixels.X, RegularSize.X);
   for (int32 Section = 0; Section < 3; ++Section)
    HUD->DrawTexture(Texture, At.X + Sections.X[Section], At.Y, Sections.X[Section + 1] - Sections.X[Section],
                     Pixels.Y, KeycapSliceU[Section], 0, KeycapSliceU[Section + 1] - KeycapSliceU[Section], 1,
                     Tint, BLEND_Translucent);
  }
  else
   HUD->DrawTexture(Texture, At.X, At.Y, Pixels.X, Pixels.Y, 0, 0, 1, 1, Tint, BLEND_Translucent);
 }
 const FLinearColor Ink = (Texture ? BBSBPaper::Ink() : BBSBPaper::Paper()).CopyWithNewOpacity(Opacity);
 if (const auto* Strokes = Key.IsGamepadKey() ? PadStrokes(Key, Style) : nullptr)
 {
  const float Scale = Size / KeyHeight;
  Centre.Y -= Scale;
  for (const auto& Stroke : *Strokes)
   for (int32 Index = 1; Index < Stroke.Num(); ++Index)
   {
    const FVector2D A = Centre + FVector2D(Stroke[Index - 1]) * Scale;
    const FVector2D B = Centre + FVector2D(Stroke[Index]) * Scale;
    HUD->DrawLine(A.X, A.Y, B.X, B.Y, Ink, FMath::Max(1.f, 1.6f * Scale));
   }
  return;
 }
 if (Art == PadDirectionArt || Art == KeyboardArrowArt)
 {
  const FVector2D Direction = KeyDirection(Key);
  const FVector2D Tangent(Direction.Y, -Direction.X);
  const float Scale = Size / KeyHeight;
  const FVector2D Tip = Centre + Direction * (7 * Scale);
  const auto Draw = [&](FVector2D From)
  {
   HUD->DrawLine(From.X, From.Y, Tip.X, Tip.Y, Ink, FMath::Max(1.f, 1.8f * Scale));
  };
  Draw(Centre - Direction * (6 * Scale));
  Draw(Centre + Tangent * (4 * Scale));
  Draw(Centre - Tangent * (4 * Scale));
  return;
 }
 const FText Legend = KeyLabel(Key, Style);
 if (Legend.IsEmpty()) return;
 auto* Font = GEngine->GetMediumFont();
 const FString Label = Legend.ToString();
 float W, H;
 HUD->GetTextSize(Label, W, H, Font, TextScale);
 if (WideWidth > 0.)
  Centre.Y -= Pixels.Y * .07;
 else if (const double AvailableWidth = FMath::Max(1., Pixels.X - 4.); W > AvailableWidth)
 {
  TextScale *= float(AvailableWidth / W);
  HUD->GetTextSize(Label, W, H, Font, TextScale);
 }
 HUD->DrawText(Label, Ink, Centre.X - W * .5f, Centre.Y - H * .5f, Font, TextScale);
}

void BBSBInputGlyph::DrawAction(AHUD* HUD, FVector2D Centre, const FKey& Keyboard, const FKey& Gamepad,
                               float Size, float TextScale, float Opacity)
{
 if (!HUD) return;
 DrawKey(HUD, Centre, BBSBGamepad::IsActive(HUD->GetOwningPlayerController()) ? Gamepad : Keyboard, Size, TextScale, Opacity);
}

FText BBSBInputGlyph::KeyLegend(const APlayerController* Player, const FKey& Key)
{
 return KeyLabel(Key, Key.IsGamepadKey() ? ResolvePadStyle(Player) : EPadStyle::Auto);
}

EBBSBGamepadGlyphStyle BBSBInputGlyph::GetGamepadStyle()
{
 return PadStylePreference();
}

FText BBSBInputGlyph::GamepadStyleName(EBBSBGamepadGlyphStyle Style)
{
 switch (Style)
 {
 case EPadStyle::Auto: return NSLOCTEXT("BBSBInputGlyph", "StyleAuto", "자동");
 case EPadStyle::Nintendo: return FText::FromString(TEXT("Switch"));
 default: return FText::FromString(PadStyleNames[static_cast<int32>(Style)]);
 }
}

void BBSBInputGlyph::SetGamepadStyle(EBBSBGamepadGlyphStyle Style)
{
 auto& Preference = PadStylePreference();
 if (Preference == Style) return;
 Preference = Style;
 if (GConfig)
 {
  if (Style == EPadStyle::Auto) GConfig->RemoveKey(BBSBGamepad::SettingsSection, PadStyleSetting, GGameUserSettingsIni);
  else GConfig->SetString(BBSBGamepad::SettingsSection, PadStyleSetting, PadStyleNames[static_cast<int32>(Style)], GGameUserSettingsIni);
  GConfig->Flush(false, GGameUserSettingsIni);
 }
 PadStyleChanged.Broadcast();
}
