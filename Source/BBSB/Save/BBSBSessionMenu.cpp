#include "Brushes/SlateColorBrush.h"
#include "Input/BBSBGamepad.h"
#include "Components/OverlaySlot.h"
#include "Components/Overlay.h"
#include "UI/BBSBPaperTheme.h"
#include "Save/BBSBSession.h"
#include "UI/BBSBGuides.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"
#include "InputCoreTypes.h"

namespace
{
 UTextBlock* Text(UWidgetTree* Tree,const FString& Label,int32 Size,FLinearColor Color)
 {
  auto* T=Tree->ConstructWidget<UTextBlock>();T->SetText(FText::FromString(Label));T->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),Size));T->SetColorAndOpacity(Color);T->SetAutoWrapText(true);return T;
 }

 FButtonStyle MenuButtonStyle()
 {
  FButtonStyle Style;
  Style.SetNormal(FSlateColorBrush(BBSBPaper::Cell()));
  Style.SetHovered(FSlateColorBrush(BBSBPaper::Hover()));
  Style.SetPressed(FSlateColorBrush(FLinearColor(.77f,.64f,.62f,1.f)));
  Style.SetDisabled(FSlateColorBrush(FLinearColor(.88f,.85f,.79f,1.f)));
  Style.SetNormalPadding(FMargin(0));
  Style.SetPressedPadding(FMargin(0,1,0,-1));
  return Style;
 }
}

TSharedRef<SWidget> UBBSBSessionMenu::RebuildWidget()
{
 if(!WidgetTree->RootWidget)
 {
  SetIsFocusable(true);auto* Root=WidgetTree->ConstructWidget<UCanvasPanel>();WidgetTree->RootWidget=Root;
  auto* Shade=WidgetTree->ConstructWidget<UBorder>();Shade->SetBrushColor(FLinearColor(.035f,.028f,.038f,.62f));
  auto* Background=Root->AddChildToCanvas(Shade);Background->SetAnchors(FAnchors(0,0,1,1));Background->SetOffsets(FMargin(0));
  auto* Fit=WidgetTree->ConstructWidget<UScaleBox>();
  Fit->SetStretch(EStretch::ScaleToFit);
  Fit->SetStretchDirection(EStretchDirection::DownOnly);
  auto* FitSlot=Root->AddChildToCanvas(Fit);
  FitSlot->SetAnchors(FAnchors(0,0,1,1));
  FitSlot->SetOffsets(FMargin(28,24));
  PanelSize=WidgetTree->ConstructWidget<USizeBox>();
  PanelSize->SetWidthOverride(590);
  Fit->AddChild(PanelSize);
  PaperAnimationTarget=PanelSize;
  auto* Layers=WidgetTree->ConstructWidget<UOverlay>();PanelSize->AddChild(Layers);
  auto* Shadow=WidgetTree->ConstructWidget<UBorder>();Shadow->SetBrushColor(BBSBPaper::Shadow());auto* ShadowSlot=Layers->AddChildToOverlay(Shadow);ShadowSlot->SetPadding(FMargin(9,11,-9,-11));ShadowSlot->SetHorizontalAlignment(HAlign_Fill);ShadowSlot->SetVerticalAlignment(VAlign_Fill);
  auto* Outline=WidgetTree->ConstructWidget<UBorder>();Outline->SetBrushColor(BBSBPaper::Ink());Outline->SetPadding(FMargin(2));auto* OutlineSlot=Layers->AddChildToOverlay(Outline);OutlineSlot->SetHorizontalAlignment(HAlign_Fill);OutlineSlot->SetVerticalAlignment(VAlign_Fill);
  auto* Border=WidgetTree->ConstructWidget<UBorder>();Border->SetBrushColor(BBSBPaper::Paper());Border->SetPadding(FMargin(28,22));Outline->AddChild(Border);
  auto* Content=WidgetTree->ConstructWidget<UVerticalBox>();Border->AddChild(Content);
  Heading=Text(WidgetTree,TEXT("Beat! Block, Shake~ Beat!"),29,BBSBPaper::Ink());
  Content->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0,0,0,16));
  RowsSize=WidgetTree->ConstructWidget<USizeBox>();RowsSize->SetMaxDesiredHeight(445);Content->AddChildToVerticalBox(RowsSize);
  auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();RowsSize->AddChild(Scroll);Rows=WidgetTree->ConstructWidget<UVerticalBox>();Scroll->AddChild(Rows);
  Message=Text(WidgetTree,TEXT(""),16,BBSBPaper::Muted());Content->AddChildToVerticalBox(Message)->SetPadding(FMargin(0,14,0,0));
  SettingsContent=WidgetTree->ConstructWidget<UVerticalBox>();
  SettingsContent->SetVisibility(ESlateVisibility::Collapsed);
  Content->AddChildToVerticalBox(SettingsContent)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
 }
 return Super::RebuildWidget();
}
UButton* UBBSBSessionMenu::AddButton(const FString& Label,bool Enabled)
{
 const bool bSavedSlots=Page==EPage::LoadList;
 auto* Button=WidgetTree->ConstructWidget<UButton>();
 Button->SetIsEnabled(Enabled);
 Button->SetBackgroundColor(FLinearColor::White);
 Button->SetStyle(MenuButtonStyle());
 auto* Caption=Text(WidgetTree,Label,bSavedSlots ? 17:22,BBSBPaper::Ink());
 Caption->SetJustification(ETextJustify::Left);
 CastChecked<UButtonSlot>(Button->AddChild(Caption))->SetPadding(FMargin(17,bSavedSlots ? 10:14));
 Rows->AddChildToVerticalBox(Button)->SetPadding(FMargin(0,4));
 return Button;
}

void UBBSBSessionMenu::Refresh()
{
 RefreshPage(EPage::Main);
}

void UBBSBSessionMenu::RefreshPage(EPage ReturningFrom)
{
 if (!Rows || !Session) return;
 Rows->ClearChildren();
 Clicks.Reset();
 const bool bSettings=Page==EPage::Settings;
 Heading->SetText(bSettings ? NSLOCTEXT("BBSBSettings","Title","환경 설정") : FText::FromString(TEXT("Beat! Block, Shake~ Beat!")));
 PanelSize->SetWidthOverride(bSettings ? 1136.f : 590.f);
 SettingsContent->SetVisibility(bSettings ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
 RowsSize->SetVisibility(bSettings ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
 Message->SetVisibility(bSettings ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
 if (bSettings)
 {
  PanelSize->SetHeightOverride(686.f);
  if (!SettingRows) BuildSettings();
  else RefreshSettingValues();
  FocusSetting(SettingIndex);
  return;
 }

 PanelSize->ClearHeightOverride();
 const bool bLoadList=Page==EPage::LoadList;
 RowsSize->SetHeightOverride(bLoadList || Session->bGameStarted ? 445.f : 314.f);
 UButton* Focus=nullptr;
 if (bLoadList)
 {
  int32 Order=0;
  for (const auto& Entry:Session->Slots)
  {
   const FString Label=FString::Printf(TEXT("%02d  %s%s%s"),++Order,*Entry.Title,Entry.Details.IsEmpty() ? TEXT(""):TEXT("\n"),*Entry.Details);
   auto* B=AddButton(Label,Entry.bValid);
   auto* Click=NewObject<UBBSBSessionSlotClick>(this);
   Click->Session=Session;
   Click->Index=Entry.Index;
   B->OnClicked.AddDynamic(Click,&UBBSBSessionSlotClick::Click);
   Clicks.Add(Click);
   if (!Focus && Entry.bValid) Focus=B;
  }
  auto* B=AddButton(TEXT("뒤로"));
  B->OnClicked.AddDynamic(this,&UBBSBSessionMenu::Back);
  if (!Focus) Focus=B;
 }
 else
 {
  auto* B=AddButton(TEXT("이어서"),Session->CanContinue());
  B->OnClicked.AddDynamic(this,&UBBSBSessionMenu::Continue);
  if (Session->CanContinue()) Focus=B;
  B=AddButton(TEXT("처음부터"));
  B->OnClicked.AddDynamic(this,&UBBSBSessionMenu::NewGame);
  if (!Focus) Focus=B;
  B=AddButton(TEXT("불러오기"));
  B->OnClicked.AddDynamic(this,&UBBSBSessionMenu::LoadList);
  if (ReturningFrom==EPage::LoadList) Focus=B;
  if (Session->bGameStarted)
  {
   B=AddButton(TEXT("여행 가이드"));B->OnClicked.AddDynamic(this,&UBBSBSessionMenu::GuideNotes);
   B=AddButton(TEXT("지금 저장"));B->OnClicked.AddDynamic(this,&UBBSBSessionMenu::Save);
  }
  B=AddButton(TEXT("환경 설정"));
  B->OnClicked.AddDynamic(this,&UBBSBSessionMenu::OpenSettings);
  if (ReturningFrom==EPage::Settings) Focus=B;
 }

 const FString Hint=bLoadList ? TEXT("최근 10개의 기록 · 새 기록이 쌓이면 가장 오래된 기록부터 바뀌어요.") : TEXT("");
 Message->SetText(FText::FromString(Session->StatusText.IsEmpty() ? Hint : Session->StatusText));
 if (Focus) Focus->SetKeyboardFocus();
}

void UBBSBSessionMenu::Continue() { if(Session)Session->ContinueGame(); }
void UBBSBSessionMenu::NewGame() { if(Session)Session->StartNewGame(); }
void UBBSBSessionMenu::LoadList() { Page=EPage::LoadList;if(Session)Session->RefreshSlots();Refresh(); }
void UBBSBSessionMenu::OpenSettings() { Page=EPage::Settings;Refresh(); }
void UBBSBSessionMenu::Back() { const EPage Previous=Page;Page=EPage::Main;RefreshPage(Previous); }
void UBBSBSessionMenu::GuideNotes() { if(auto* G=UBBSBGuideSubsystem::Get(Session))G->OpenNotes(); }
void UBBSBSessionMenu::Save() { if(Session) { Session->SaveNow(TEXT("직접 저장"),true);Refresh(); } }
void UBBSBSessionSlotClick::Click() { if(Session)Session->LoadSlot(Index); }

FReply UBBSBSessionMenu::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
 const FKey Key=Event.GetKey();
 if (Page==EPage::Settings)
 {
  if (!Event.IsRepeat()) UpdateSettingsGlyphs(Key);
  if (HandleSettingsDirection(Key,Event.IsRepeat())) return FReply::Handled();
 }
 // Intercept both face buttons before Slate's default accept key reaches a child button.
 if (Key==BBSBGamepad::Confirm())
 {
  if (!Event.IsRepeat() && WidgetTree)
  {
   auto* PC=GetOwningPlayer();
   UButton* Focused=nullptr;
   WidgetTree->ForEachWidget([&](UWidget* Widget)
   {
    if (auto* Button=Cast<UButton>(Widget); Button && Button->HasUserFocus(PC)) Focused=Button;
   });
   if (Focused && Focused->GetIsEnabled()) Focused->OnClicked.Broadcast();
  }
  return FReply::Handled();
 }
 if (Key==EKeys::Escape || Key==BBSBGamepad::Cancel() || Key==BBSBGamepad::Menu)
 {
  if (!Event.IsRepeat())
  {
   if (Page!=EPage::Main) Back();
   else if (Session && Session->bGameStarted) Session->CloseMenu();
  }
  return FReply::Handled();
 }
 return Super::NativeOnPreviewKeyDown(Geometry,Event);
}

FReply UBBSBSessionMenu::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event)
{
 if (Page==EPage::Settings) UpdateSettingsGlyphs(Event.GetEffectingButton());
 return Super::NativeOnPreviewMouseButtonDown(Geometry,Event);
}
