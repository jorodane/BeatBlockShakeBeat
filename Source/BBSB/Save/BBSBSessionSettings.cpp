#include "Save/BBSBSession.h"
#include "BBSBPlayerController.h"
#include "Input/BBSBGamepad.h"
#include "Interaction/BBSBDialogueText.h"
#include "UI/BBSBInputGlyph.h"
#include "UI/BBSBPaperTheme.h"
#include "UI/BBSBPlayerPreferences.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "BBSBSettings"

namespace
{
 using EPreference = BBSBPlayerPreferences::EOption;
 enum class ESetting : uint8 { Quality, Volume, Shake, GlyphStyle, ConfirmLayout, DialogueSpeed };

 struct FSettingsTab
 {
  FText Label;
  TArray<ESetting> Options;
 };

 const FSettingsTab Tabs[] =
 {
  {LOCTEXT("Video", "비디오"), {ESetting::Quality}},
  {LOCTEXT("Audio", "오디오"), {ESetting::Volume}},
  {LOCTEXT("Gameplay", "게임플레이"), {ESetting::Shake}},
  {LOCTEXT("Input", "입력"), {ESetting::GlyphStyle, ESetting::ConfirmLayout}},
  {LOCTEXT("Accessibility", "접근성"), {ESetting::DialogueSpeed}},
 };

 struct FSettingInfo
 {
  FText Name;
  FText Description;
  TArray<FText> Choices;
 };

 const FSettingInfo Settings[] =
 {
  {LOCTEXT("Quality", "그래픽 품질"),
   LOCTEXT("QualityInfo", "그림자, 효과, 배경의 세부 묘사를 한 번에 조절해요."),
   {LOCTEXT("QualityLow", "낮음"), LOCTEXT("QualityMedium", "보통"), LOCTEXT("QualityHigh", "높음"),
    LOCTEXT("QualityEpic", "매우 높음"), LOCTEXT("QualityCinematic", "시네마틱")}},
  {LOCTEXT("Volume", "전체 음량"),
   LOCTEXT("VolumeInfo", "음악과 효과음을 포함해 게임에서 들리는 모든 소리의 크기를 조절해요."), {}},
  {LOCTEXT("DamageShake", "피격 시 카메라 흔들림"),
   LOCTEXT("DamageShakeInfo", "공격에 맞았을 때 카메라가 흔들리는 강도를 조절해요."),
   {LOCTEXT("ShakeOff", "끔"), LOCTEXT("ShakeHalf", "절반"), LOCTEXT("ShakeFull", "기본")}},
  {LOCTEXT("PadStyle", "패드 표기"),
   LOCTEXT("PadStyleInfo", "연결한 패드에 맞춰 버튼 그림을 골라요. 자동은 최근에 사용한 패드를 기준으로 표기해요."), {}},
  {LOCTEXT("ConfirmLayout", "확인 · 취소"),
   LOCTEXT("ConfirmLayoutInfo", "확인과 취소 버튼의 위치를 바꿔요. 스위치 기본 배치는 오른쪽 A로 확인, 아래쪽 B로 취소해요."),
   {LOCTEXT("RightConfirm", "오른쪽 확인"), LOCTEXT("BottomConfirm", "아래쪽 확인")}},
  {LOCTEXT("DialogueSpeed", "대화 글자 표시 속도"),
   LOCTEXT("DialogueSpeedInfo", "대화창에서 글자가 나타나는 속도를 골라요. 즉시를 선택하면 문장 전체가 한 번에 보여요."),
   {LOCTEXT("SpeedSlow", "느리게"), LOCTEXT("SpeedNormal", "보통"), LOCTEXT("SpeedFast", "빠르게"), LOCTEXT("SpeedInstant", "즉시")}},
 };

 constexpr ESlateVisibility VisiblePreview = ESlateVisibility::HitTestInvisible;

 UTextBlock* Label(UWidgetTree* Tree, const FText& Value, int32 Size, bool bBold = false)
 {
  auto* Result = Tree->ConstructWidget<UTextBlock>();
  Result->SetText(Value);
  Result->SetColorAndOpacity(BBSBPaper::Ink());
  Result->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size));
  return Result;
 }

 void StyleButton(UButton* Button, bool bSelected)
 {
  FButtonStyle Style;
  Style.SetNormal(FSlateColorBrush(bSelected ? BBSBPaper::Rose() : BBSBPaper::Cell()));
  Style.SetHovered(FSlateColorBrush(bSelected ? BBSBPaper::Muted() : BBSBPaper::Hover()));
  Style.SetPressed(FSlateColorBrush(bSelected ? BBSBPaper::Ink() : BBSBPaper::Hover()));
  Style.SetNormalPadding(FMargin(0));
  Style.SetPressedPadding(FMargin(0, 1, 0, -1));
  Button->SetStyle(Style);
  if (auto* Caption = Cast<UTextBlock>(Button->GetChildAt(0)))
   Caption->SetColorAndOpacity(bSelected ? BBSBPaper::Paper() : BBSBPaper::Ink());
 }

 UButton* MakeButton(UWidgetTree* Tree, const FText& Text, int32 Size, EHorizontalAlignment Alignment = HAlign_Center)
 {
  auto* Button = Tree->ConstructWidget<UButton>();
  auto* Content = CastChecked<UButtonSlot>(Button->AddChild(Label(Tree, Text, Size, true)));
  Content->SetHorizontalAlignment(Alignment);
  Content->SetVerticalAlignment(VAlign_Center);
  Content->SetPadding(FMargin(10, 0));
  StyleButton(Button, false);
  return Button;
 }

 UBBSBInputGlyph* PreviewKey(UWidgetTree* Tree, const FKey& Key)
 {
  auto* Glyph = Tree->ConstructWidget<UBBSBInputGlyph>();
  if (Key.IsGamepadKey()) Glyph->SetPreviewKey(Key);
  else Glyph->SetKeys(Key, FKey());
  Glyph->SetVisibility(VisiblePreview);
  return Glyph;
 }

 UGridSlot* PlacePreviewCell(UGridPanel* Grid, UWidget* Widget, int32 Row, int32 Column)
 {
  auto* Cell = Grid->AddChildToGrid(Widget, Row, Column);
  Cell->SetHorizontalAlignment(HAlign_Left);
  Cell->SetVerticalAlignment(VAlign_Center);
  Cell->SetPadding(FMargin(0, 2, 12, 2));
  return Cell;
 }

 int32 OptionValue(ESetting Option)
 {
  using BBSBPlayerPreferences::Get;
  switch (Option)
  {
  case ESetting::Quality:
   if (const auto* UserSettings = UGameUserSettings::GetGameUserSettings())
    return UserSettings->GetOverallScalabilityLevel();
   return INDEX_NONE;
  case ESetting::Volume: return Get(EPreference::MasterVolume);
  case ESetting::Shake: return Get(EPreference::DamageShake);
  case ESetting::GlyphStyle: return int32(BBSBInputGlyph::GetGamepadStyle());
  case ESetting::ConfirmLayout: return BBSBGamepad::IsConfirmOnBottom() ? 1 : 0;
  case ESetting::DialogueSpeed: return Get(EPreference::DialogueSpeed);
  }
  return 0;
 }

 int32 LastOptionValue(ESetting Option)
 {
  switch (Option)
  {
  case ESetting::Volume: return BBSBPlayerPreferences::MaxValue(EPreference::MasterVolume);
  case ESetting::GlyphStyle: return int32(EBBSBGamepadGlyphStyle::Nintendo);
  default: return Settings[int32(Option)].Choices.Num() - 1;
  }
 }

 FText RenderOptionValue(ESetting Option)
 {
  const int32 Value = OptionValue(Option);
  if (Option == ESetting::Volume) return FText::AsPercent(double(Value) / LastOptionValue(Option));
  if (Option == ESetting::GlyphStyle) return BBSBInputGlyph::GamepadStyleName(EBBSBGamepadGlyphStyle(Value));
  const auto& Choices = Settings[int32(Option)].Choices;
  return Choices.IsValidIndex(Value) ? Choices[Value] : LOCTEXT("QualityCustom", "사용자 지정");
 }
}

void UBBSBSessionMenu::BuildInputPreview(UVerticalBox* Details)
{
 auto* Mat = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SettingsInputPreview"));
 Mat->SetBrushColor(BBSBPaper::Paper());
 Mat->SetPadding(FMargin(14, 8));
 Details->AddChildToVerticalBox(Mat);
 InputPreview = Mat;

 auto* Bindings = WidgetTree->ConstructWidget<UGridPanel>();
 Mat->SetContent(Bindings);
 Bindings->SetColumnFill(0, .7f);
 Bindings->SetColumnFill(1, .85f);
 Bindings->SetColumnFill(2, 1.f);
 PlacePreviewCell(Bindings, Label(WidgetTree, LOCTEXT("KeyboardMouse", "키보드 · 마우스"), 17, true), 0, 1);
 PlacePreviewCell(Bindings, Label(WidgetTree, LOCTEXT("GamepadLayout", "게임패드"), 17, true), 0, 2);

 auto AddAction = [&](int32 Row, const FText& Text)
 {
  PlacePreviewCell(Bindings, Label(WidgetTree, Text, 17), Row, 0);
 };
 auto PlaceKey = [&](UGridPanel* Grid, const FKey& Key, int32 Row, int32 Column)
 {
  auto* Cell = PlacePreviewCell(Grid, PreviewKey(WidgetTree, Key), Row, Column);
  if (Grid != Bindings) Cell->SetPadding(FMargin(2, 0));
  Cell->SetHorizontalAlignment(Grid == Bindings ? HAlign_Left : HAlign_Center);
 };
 auto PlaceKeyPair = [&](int32 Row, int32 Column, const FKey& First, const FKey& Second)
 {
  auto* Pair = WidgetTree->ConstructWidget<UHorizontalBox>();
  Pair->AddChildToHorizontalBox(PreviewKey(WidgetTree, First))->SetPadding(FMargin(0, 0, 5, 0));
  Pair->AddChildToHorizontalBox(PreviewKey(WidgetTree, Second));
  PlacePreviewCell(Bindings, Pair, Row, Column);
 };

 AddAction(1, LOCTEXT("Move", "이동"));
 auto* MoveKeys = WidgetTree->ConstructWidget<UGridPanel>();
 PlaceKey(MoveKeys, EKeys::W, 0, 1);
 PlaceKey(MoveKeys, EKeys::A, 1, 0);
 PlaceKey(MoveKeys, EKeys::S, 1, 1);
 PlaceKey(MoveKeys, EKeys::D, 1, 2);
 PlacePreviewCell(Bindings, MoveKeys, 1, 1);
 PlaceKey(Bindings, EKeys::Gamepad_LeftX, 1, 2);

 AddAction(2, LOCTEXT("Interact", "상호작용"));
 PlaceKey(Bindings, EKeys::F, 2, 1);
 PlaceKey(Bindings, BBSBGamepad::Interact, 2, 2);

 AddAction(3, LOCTEXT("SwitchEquipment", "버니아 ↔ 무기"));
 PlaceKey(Bindings, EKeys::E, 3, 1);
 PlaceKey(Bindings, BBSBGamepad::SwitchEquipment, 3, 2);

 AddAction(4, LOCTEXT("CycleWeapon", "무기 순환"));
 PlacePreviewCell(Bindings, Label(WidgetTree, LOCTEXT("MouseWheel", "마우스 휠"), 17), 4, 1);
 PlaceKeyPair(4, 2, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right);

 AddAction(5, LOCTEXT("MenuFaceButtons", "메뉴 확인 · 취소"));
 PlaceKeyPair(5, 1, EKeys::Enter, EKeys::Escape);
 auto* Face = WidgetTree->ConstructWidget<UGridPanel>();
 PlaceKey(Face, EKeys::Gamepad_FaceButton_Top, 0, 1);
 PlaceKey(Face, EKeys::Gamepad_FaceButton_Left, 1, 0);
 PlaceKey(Face, EKeys::Gamepad_FaceButton_Right, 1, 2);
 PlaceKey(Face, EKeys::Gamepad_FaceButton_Bottom, 2, 1);
 RightFaceAction = Label(WidgetTree, FText(), 16, true);
 BottomFaceAction = Label(WidgetTree, FText(), 16, true);
 PlacePreviewCell(Face, RightFaceAction, 1, 3)->SetPadding(FMargin(4, 0, 0, 0));
 auto* BottomCaption = PlacePreviewCell(Face, BottomFaceAction, 2, 2);
 BottomCaption->SetColumnSpan(2);
 BottomCaption->SetPadding(FMargin(4, 0, 0, 0));
 PlacePreviewCell(Bindings, Face, 5, 2);
}

void UBBSBSessionMenu::BindSettingsButton(UButton* Button, FSimpleDelegate Select, bool bForOption)
{
 auto* Click = NewObject<UBBSBSettingsChoiceClick>(this);
 Click->Select = MoveTemp(Select);
 Button->OnClicked.AddDynamic(Click, &UBBSBSettingsChoiceClick::Click);
 (bForOption ? OptionClicks : SettingClicks).Add(Click);
}

void UBBSBSessionMenu::BuildSettings()
{
 auto* TabBar = WidgetTree->ConstructWidget<UHorizontalBox>();
 SettingsContent->AddChildToVerticalBox(TabBar)->SetPadding(FMargin(0, 0, 0, 18));
 BBSBInputGlyph::Add(WidgetTree, TabBar, NAME_None, EKeys::Q, EKeys::Gamepad_LeftShoulder);
 for (int32 Index = 0; Index < UE_ARRAY_COUNT(Tabs); ++Index)
 {
  auto* Tab = MakeButton(WidgetTree, Tabs[Index].Label, 19);
  auto* TabFrame = WidgetTree->ConstructWidget<USizeBox>();
  TabFrame->SetHeightOverride(45);
  TabFrame->AddChild(Tab);
  auto* TabSlot = TabBar->AddChildToHorizontalBox(TabFrame);
  TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
  TabSlot->SetPadding(FMargin(4, 0));
  TabButtons.Add(Tab);
  BindSettingsButton(Tab, FSimpleDelegate::CreateWeakLambda(this, [this, Index] { SelectSettingsTab(Index, true); }));
 }
 BBSBInputGlyph::Add(WidgetTree, TabBar, NAME_None, EKeys::E, EKeys::Gamepad_RightShoulder);

 auto* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
 SettingsContent->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

 auto* ListFrame = WidgetTree->ConstructWidget<USizeBox>();
 ListFrame->SetWidthOverride(390);
 Body->AddChildToHorizontalBox(ListFrame)->SetPadding(FMargin(0, 0, 16, 0));
 auto* ListPaper = WidgetTree->ConstructWidget<UBorder>();
 ListPaper->SetBrushColor(FLinearColor(.92f, .88f, .80f));
 ListPaper->SetPadding(FMargin(15, 14));
 ListFrame->AddChild(ListPaper);
 SettingRows = WidgetTree->ConstructWidget<UVerticalBox>();
 ListPaper->SetContent(SettingRows);

 auto* DetailPaper = WidgetTree->ConstructWidget<UBorder>();
 DetailPaper->SetBrushColor(FLinearColor(.985f, .95f, .87f));
 DetailPaper->SetPadding(FMargin(18, 12));
 Body->AddChildToHorizontalBox(DetailPaper)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
 auto* DetailScroll = WidgetTree->ConstructWidget<UScrollBox>();
 DetailScroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
 DetailPaper->SetContent(DetailScroll);
 auto* Details = WidgetTree->ConstructWidget<UVerticalBox>();
 DetailScroll->AddChild(Details);
 DetailTitle = Label(WidgetTree, FText(), 26, true);
 Details->AddChildToVerticalBox(DetailTitle)->SetPadding(FMargin(0, 0, 0, 5));
 DetailDescription = Label(WidgetTree, FText(), 18);
 DetailDescription->SetAutoWrapText(true);
 Details->AddChildToVerticalBox(DetailDescription)->SetPadding(FMargin(0, 0, 0, 12));

 BuildInputPreview(Details);

 AudioPreviewFrame = WidgetTree->ConstructWidget<USizeBox>();
 AudioPreviewFrame->SetWidthOverride(206);
 AudioPreviewFrame->SetHeightOverride(12);
 auto* VolumeSlot = Details->AddChildToVerticalBox(AudioPreviewFrame);
 VolumeSlot->SetHorizontalAlignment(HAlign_Left);
 VolumeSlot->SetPadding(FMargin(3, 13, 0, 4));
 AudioPreview = WidgetTree->ConstructWidget<UProgressBar>();
 AudioPreview->SetFillColorAndOpacity(BBSBPaper::Rose());
 AudioPreviewFrame->AddChild(AudioPreview);

 DialoguePreview = Label(WidgetTree, FText(), 18, true);
 auto* DialogueFrame = WidgetTree->ConstructWidget<USizeBox>();
 DialogueFrame->SetHeightOverride(31);
 DialogueFrame->AddChild(DialoguePreview);
 Details->AddChildToVerticalBox(DialogueFrame)->SetPadding(FMargin(3, 6, 0, 0));

 auto* Footer = WidgetTree->ConstructWidget<UHorizontalBox>();
 SettingsContent->AddChildToVerticalBox(Footer)->SetPadding(FMargin(0, 15, 0, 0));
 auto* Spacer = WidgetTree->ConstructWidget<USizeBox>();
 Footer->AddChildToHorizontalBox(Spacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
 SettingsBackGlyph = BBSBInputGlyph::Add(WidgetTree, Footer, NAME_None, EKeys::Escape, BBSBGamepad::Cancel());
 auto* BackFrame = WidgetTree->ConstructWidget<USizeBox>();
 BackFrame->SetWidthOverride(116);
 BackFrame->SetHeightOverride(41);
 Footer->AddChildToHorizontalBox(BackFrame)->SetPadding(FMargin(7, 0, 0, 0));
 SettingsBackButton = MakeButton(WidgetTree, LOCTEXT("Back", "뒤로"), 18);
 SettingsBackButton->OnClicked.AddDynamic(this, &UBBSBSessionMenu::Back);
 BackFrame->AddChild(SettingsBackButton);

 RefreshSettingRows();
}

void UBBSBSessionMenu::RefreshSettingRows()
{
 for (int32 Index = 0; Index < TabButtons.Num(); ++Index)
  StyleButton(TabButtons[Index], Index == SettingsTabIndex);
 SettingRows->ClearChildren();
 OptionClicks.Reset();
 OptionButtons.Reset();

 const auto& Options = Tabs[SettingsTabIndex].Options;
 for (int32 Index = 0; Index < Options.Num(); ++Index)
 {
  auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
  auto* RowFrame = WidgetTree->ConstructWidget<USizeBox>();
  RowFrame->SetHeightOverride(68);
  RowFrame->AddChild(Row);
  SettingRows->AddChildToVerticalBox(RowFrame)->SetPadding(FMargin(0, 0, 0, 11));

  auto AddArrow = [&](int32 Direction, const FText& Mark)
  {
   auto* ArrowFrame = WidgetTree->ConstructWidget<USizeBox>();
   ArrowFrame->SetWidthOverride(42);
   Row->AddChildToHorizontalBox(ArrowFrame)->SetPadding(Direction < 0 ? FMargin(0, 0, 3, 0) : FMargin(3, 0, 0, 0));
   auto* Arrow = MakeButton(WidgetTree, Mark, 23);
   ArrowFrame->AddChild(Arrow);
   BindSettingsButton(Arrow, FSimpleDelegate::CreateWeakLambda(this, [this, Index, Direction]
   {
    FocusSetting(Index);
    StepSetting(Direction, false);
   }), true);
  };

  AddArrow(-1, LOCTEXT("LeftArrow", "‹"));
  auto* Button = MakeButton(WidgetTree, FText(), 18, HAlign_Left);
  Row->AddChildToHorizontalBox(Button)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
  OptionButtons.Add(Button);
  BindSettingsButton(Button, FSimpleDelegate::CreateWeakLambda(this, [this, Index]
  {
   const bool bAlreadySelected = SettingIndex == Index;
   FocusSetting(Index);
   if (bAlreadySelected) StepSetting(1, true);
  }), true);
  AddArrow(1, LOCTEXT("RightArrow", "›"));
 }
 RefreshSettingValues();
}

void UBBSBSessionMenu::RefreshSettingValues()
{
 const auto& Options = Tabs[SettingsTabIndex].Options;
 for (int32 Index = 0; Index < Options.Num(); ++Index)
 {
  const auto Item = Options[Index];
  auto* Button = OptionButtons[Index].Get();
  auto* Caption = CastChecked<UTextBlock>(Button->GetChildAt(0));
  Caption->SetText(FText::Format(LOCTEXT("OptionRow", "{0}\n{1}"), Settings[int32(Item)].Name, RenderOptionValue(Item)));
  StyleButton(Button, Index == SettingIndex);
 }

 const auto SelectedOption = Options[SettingIndex];
 DetailTitle->SetText(Settings[int32(SelectedOption)].Name);
 DetailDescription->SetText(Settings[int32(SelectedOption)].Description);
 const bool bInputTab = SelectedOption == ESetting::GlyphStyle || SelectedOption == ESetting::ConfirmLayout;
 InputPreview->SetVisibility(bInputTab ? VisiblePreview : ESlateVisibility::Collapsed);
 if (bInputTab)
 {
  const bool bRightConfirms = BBSBGamepad::Confirm() == EKeys::Gamepad_FaceButton_Right;
  const FText Confirm = LOCTEXT("Confirm", "확인");
  const FText Cancel = LOCTEXT("Cancel", "취소");
  RightFaceAction->SetText(bRightConfirms ? Confirm : Cancel);
  RightFaceAction->SetColorAndOpacity(bRightConfirms ? BBSBPaper::Rose() : BBSBPaper::Muted());
  BottomFaceAction->SetText(bRightConfirms ? Cancel : Confirm);
  BottomFaceAction->SetColorAndOpacity(bRightConfirms ? BBSBPaper::Muted() : BBSBPaper::Rose());
 }
 SettingsBackGlyph->SetKeys(EKeys::Escape, BBSBGamepad::Cancel());

 const bool bAudioExample = SelectedOption == ESetting::Volume;
 AudioPreviewFrame->SetVisibility(bAudioExample ? VisiblePreview : ESlateVisibility::Collapsed);
 if (bAudioExample)
  AudioPreview->SetPercent(float(OptionValue(ESetting::Volume)) / LastOptionValue(ESetting::Volume));

 const bool bDialogueExample = SelectedOption == ESetting::DialogueSpeed;
 DialoguePreview->GetParent()->SetVisibility(bDialogueExample ? VisiblePreview : ESlateVisibility::Collapsed);
 if (bDialogueExample)
 {
  if (!DialogueExample) DialogueExample = MakeShared<FBBSBDialogueText>();
  DialogueExample->Restart(LOCTEXT("DialogueSample", "버니아와 함께 다음 역으로 가요.").ToString());
  DialoguePreview->SetText(FText::FromString(DialogueExample->RevealedText(BBSBPlayerPreferences::DialogueRate(38.f))));
 }
}

void UBBSBSessionMenu::SelectSettingsTab(int32 Index, bool bFocusRow)
{
 Index = (Index + UE_ARRAY_COUNT(Tabs)) % UE_ARRAY_COUNT(Tabs);
 if (Index != SettingsTabIndex)
 {
  SettingsTabIndex = Index;
  SettingIndex = 0;
  RefreshSettingRows();
 }
 if (bFocusRow) FocusSetting(SettingIndex);
 else TabButtons[SettingsTabIndex]->SetUserFocus(GetOwningPlayer());
}

void UBBSBSessionMenu::FocusSetting(int32 Index)
{
 Index = FMath::Clamp(Index, 0, OptionButtons.Num() - 1);
 if (SettingIndex != Index)
 {
  SettingIndex = Index;
  RefreshSettingValues();
 }
 OptionButtons[SettingIndex]->SetUserFocus(GetOwningPlayer());
}

void UBBSBSessionMenu::StepSetting(int32 Direction, bool bWrap)
{
 const auto Option = Tabs[SettingsTabIndex].Options[SettingIndex];
 const int32 Current = OptionValue(Option);
 const int32 Last = LastOptionValue(Option);
 int32 Next = FMath::Clamp(Current + Direction, 0, Last);
 if (Current < 0) Next = Direction < 0 ? Last : 0;
 else if (bWrap) Next = (Current + Direction + Last + 1) % (Last + 1);
 if (Current == Next) return;

 using BBSBPlayerPreferences::Set;
 switch (Option)
 {
 case ESetting::Quality:
  if (auto* UserSettings = UGameUserSettings::GetGameUserSettings())
  {
   UserSettings->SetOverallScalabilityLevel(Next);
   UserSettings->ApplyNonResolutionSettings();
   UserSettings->SaveSettings();
  }
  break;
 case ESetting::Volume:
  Set(EPreference::MasterVolume, Next);
  BBSBPlayerPreferences::ApplyAudio(GetWorld());
  break;
 case ESetting::Shake: Set(EPreference::DamageShake, Next); break;
 case ESetting::GlyphStyle: BBSBInputGlyph::SetGamepadStyle(EBBSBGamepadGlyphStyle(Next)); break;
 case ESetting::ConfirmLayout: BBSBGamepad::SetConfirmOnBottom(Next != 0); break;
 case ESetting::DialogueSpeed: Set(EPreference::DialogueSpeed, Next); break;
 }
 RefreshSettingValues();
}

bool UBBSBSessionMenu::HandleSettingsDirection(const FKey& Key, bool bRepeat)
{
 const bool bPrevTab = Key == EKeys::Q || Key == EKeys::Gamepad_LeftShoulder;
 const bool bNextTab = Key == EKeys::E || Key == EKeys::Gamepad_RightShoulder;
 if (bPrevTab || bNextTab)
 {
  if (!bRepeat) SelectSettingsTab(SettingsTabIndex + (bPrevTab ? -1 : 1), true);
  return true;
 }

 const bool bLeft = Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left;
 const bool bRight = Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right;
 const bool bUp = Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up;
 const bool bDown = Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down;
 if (!(bLeft || bRight || bUp || bDown)) return false;
 if (bRepeat) return true;

 auto* PC = GetOwningPlayer();
 const auto IsFocused = [PC](const auto& Button) { return Button->HasUserFocus(PC); };
 if (TabButtons.ContainsByPredicate(IsFocused))
 {
  if (bLeft || bRight) SelectSettingsTab(SettingsTabIndex + (bLeft ? -1 : 1), false);
  else if (bDown) FocusSetting(SettingIndex);
 }
 else if (SettingsBackButton->HasUserFocus(PC))
 {
  if (bUp) FocusSetting(OptionButtons.Num() - 1);
 }
 else
 {
  const int32 FocusedRow = OptionButtons.IndexOfByPredicate(IsFocused);
  if (FocusedRow != INDEX_NONE) FocusSetting(FocusedRow);
  if (bLeft || bRight) StepSetting(bLeft ? -1 : 1, false);
  else if (bUp && SettingIndex == 0) TabButtons[SettingsTabIndex]->SetUserFocus(PC);
  else if (bDown && SettingIndex == OptionButtons.Num() - 1) SettingsBackButton->SetUserFocus(PC);
  else FocusSetting(SettingIndex + (bUp ? -1 : 1));
 }
 return true;
}

void UBBSBSessionMenu::UpdateSettingsGlyphs(const FKey& Key)
{
 if (auto* PC = Cast<ABBSBPlayerController>(GetOwningPlayer())) PC->NoteInputDevice(Key);
 WidgetTree->ForEachWidget([&](UWidget* Widget)
 {
  if (auto* Glyph = Cast<UBBSBInputGlyph>(Widget)) Glyph->NoteInput(Key);
 });
}

void UBBSBSessionMenu::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
 Super::NativeTick(Geometry, DeltaTime);
 if (Page != EPage::Settings || !DialogueExample ||
     Tabs[SettingsTabIndex].Options[SettingIndex] != ESetting::DialogueSpeed) return;
 const float Rate = BBSBPlayerPreferences::DialogueRate(38.f);
 if (DialogueExample->IsComplete(Rate)) return;
 DialogueExample->Tick(DeltaTime);
 DialoguePreview->SetText(FText::FromString(DialogueExample->RevealedText(Rate)));
}

#undef LOCTEXT_NAMESPACE
