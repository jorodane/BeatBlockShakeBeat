#include "UI/BBSBGuides.h"
#include "BBSBPlayerController.h"
#include "Input/BBSBGamepad.h"
#include "Interaction/BBSBDraggable.h"
#include "Interaction/BBSBInteractable.h"
#include "UI/BBSBPaperTheme.h"
#include "UI/BBSBInputGlyph.h"
#include "Save/BBSBSession.h"
#include "BBSBCharacter.h"
#include "Field/BBSBFieldActions.h"
#include "Hunting/BBSBHunting.h"
#include "Character/BBSBWorldMap.h"
#include "Character/BBSBRespawn.h"
#include "Caravan/BBSBBunniarSurface.h"
#include "Stage01/BBSBStage01.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Brushes/SlateColorBrush.h"
#include "InputCoreTypes.h"
#include "Caravan/BBSBCaravan.h"
#include "Components/PrimitiveComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "GameFramework/HUD.h"

namespace
{
 const FName BunniarGuideId(TEXT("BunniarAttach"));
 const FName LegacyMoveGuideId(TEXT("BunniarMove"));

 FName CanonicalGuideId(FName Id)
 {
  return Id == LegacyMoveGuideId ? BunniarGuideId : Id;
 }
}

UBBSBGuideSubsystem::UBBSBGuideSubsystem()
{
 GuideDefinitions.Add(TSoftObjectPtr<UBBSBGuideDefinition>(FSoftObjectPath(
  TEXT("/Game/BBSB/Stage01/Guides/DA_Guide_BunniarAttach.DA_Guide_BunniarAttach"))));
}
UBBSBGuideSubsystem* UBBSBGuideSubsystem::Get(const UObject* Context)
{
 const auto* W=Context ? Context->GetWorld():nullptr;return W && W->GetGameInstance() ? W->GetGameInstance()->GetSubsystem<UBBSBGuideSubsystem>():nullptr;
}
UWorld* UBBSBGuideSubsystem::GetTickableGameObjectWorld() const { return GetGameInstance() ? GetGameInstance()->GetWorld():nullptr; }
void UBBSBGuideSubsystem::Deinitialize() { CloseGuide();if(Notebook)Notebook->RemoveFromParent();Notebook=nullptr;Super::Deinitialize(); }
UBBSBGuideDefinition* UBBSBGuideSubsystem::Definition(FName Id) const
{
 Id = CanonicalGuideId(Id);
 for (const auto& Soft : GuideDefinitions)
  if (auto* Guide = Soft.LoadSynchronous(); Guide && Guide->GuideId == Id) return Guide;
 return nullptr;
}

bool UBBSBGuideSubsystem::HasSeenGuide(FName Id) const
{
 return SeenGuides.Contains(Id) || (Id == BunniarGuideId && SeenGuides.Contains(LegacyMoveGuideId));
}

TArray<FName> UBBSBGuideSubsystem::KnownGuides() const
{
 TArray<FName> Result;
 for (const FName Id : SeenGuides)
  if (Definition(Id)) Result.AddUnique(CanonicalGuideId(Id));
 Result.Sort(FNameLexicalLess());
 return Result;
}
void UBBSBGuideSubsystem::Tick(float DT)
{
 UWorld* W=GetWorld();if(!W || !W->IsGameWorld() || W->bIsTearingDown)return;
 if(bGuideOpen && GuideWorld.Get()!=W) { CloseGuide();return; }
 const auto* S=UBBSBSessionSubsystem::Get(W);
 auto* P=Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(W,0));
 bHintsVisible=S && S->bGameStarted && !S->bLoading && !S->bMenuOpen && !bOpeningActive && !bGuideOpen && !W->IsPaused() && P && !P->Combat->bDead && !P->Interaction->bDialogueActive && !P->Hunting->bInventoryOpen && !P->WorldMap->bMapOpen && !P->Respawn->IsSequenceActive();
 if(!bHintsVisible) { DoorAimSeconds=0;return; }
 TickHints(P,DT);
 if (HasSeenGuide(BunniarGuideId)) { DoorAimSeconds = 0; return; }

 const auto IsCabinDoor = [](AActor* Target)
 {
  const auto* Door = Cast<ABBSBStage01Device>(BBSBBunniarSurface::Resolve(Target));
  return Door && Door->Kind == EBBSBStage01Node::CabinDoor;
 };
 const auto* Buddy = Cast<ABBSBBunniarCompanion>(P->FieldActions->BunniarEquipment);
 if (Buddy && Buddy->bSurfaceAttached && Buddy->SurfaceArrivalAlpha >= 1.f && Buddy->SurfaceComponent &&
     IsCabinDoor(Buddy->SurfaceComponent->GetOwner()))
 {
  // A quick click can reach the door before the hover timer finishes.
  DoorAimSeconds = 0;
  UnlockAndShow(BunniarGuideId);
  return;
 }
 FHitResult Hit;
 if (P->FieldActions->IsGestureCaptured() || !P->FieldActions->TraceEquipmentAim(Hit) || !IsCabinDoor(Hit.GetActor()))
 {
  DoorAimSeconds = 0;
  return;
 }
 DoorAimSeconds += DT;
 if (DoorAimSeconds >= .25f)
 {
  DoorAimSeconds = 0;
  UnlockAndShow(BunniarGuideId);
 }
}
bool UBBSBGuideSubsystem::CanLearnControls() const
{
 const auto* S=UBBSBSessionSubsystem::Get(this);const UWorld* W=GetWorld();
 return W && W->IsGameWorld() && !W->IsPaused() && S && S->bGameStarted && !S->bMenuOpen && !S->bLoading && !bOpeningActive && !bGuideOpen;
}
void UBBSBGuideSubsystem::NotifyMoveInput()
{
 if(!bLearnedMove && CanLearnControls()) { bLearnedMove=true;if(auto* S=UBBSBSessionSubsystem::Get(this))S->RequestAutoSave(TEXT("이동 조작 익힘")); }
}
void UBBSBGuideSubsystem::NotifyLookInput()
{
 if(!bLearnedLook && CanLearnControls()) { bLearnedLook=true;if(auto* S=UBBSBSessionSubsystem::Get(this))S->RequestAutoSave(TEXT("시점 조작 익힘")); }
}
void UBBSBGuideSubsystem::NotifySurfaceMotion(FVector2D Delta)
{ if(Delta.SizeSquared()>=.5f && CanLearnControls())LastSurfaceMotionAt=GetWorld()->GetTimeSeconds(); }
void UBBSBGuideSubsystem::TickHints(ABBSBCharacter* P,float DT)
{
 GameplayHintSeconds+=DT;const float A=1.f-FMath::Exp(-12.f*DT);
 MoveHintAlpha=FMath::Lerp(MoveHintAlpha,!bLearnedMove && GameplayHintSeconds>.8f ? 1.f:0.f,A);
 LookHintAlpha=FMath::Lerp(LookHintAlpha,!bLearnedLook && GameplayHintSeconds>.8f ? 1.f:0.f,A);
 auto* B=Cast<ABBSBBunniarCompanion>(P->FieldActions->BunniarEquipment);
 auto* C=B && B->bSurfaceAttached && B->SurfaceArrivalAlpha>=1.f ? B->SurfaceComponent.Get():nullptr;
 if(HintSurface.Get()!=C) { HintSurface=C;DragHintAlpha=0;LastSurfaceMotionAt=-100; }
 bool Supported=false;bCarryHint=false;
 if(C)
 {
  HintPoint=B->SurfacePoint;
  if(const auto* D=Cast<ABBSBStage01Device>(BBSBBunniarSurface::Resolve(C->GetOwner())))
  {
   Supported=D->DragHint(B,DragHintAxis,bDragBothWays);
   const TCHAR* Caption=TEXT("[화살표 방향으로 드래그하여 이동]");
   switch(D->Kind)
   {
    case EBBSBStage01Node::CabinDoor:Caption=D->Progress>=.95f ? TEXT("[좌우로 드래그하여 닫기]"):TEXT("[좌우로 드래그하여 열기]");break;
    case EBBSBStage01Node::LowerLadder:Caption=TEXT("[아래로 드래그하여 사다리 내리기]");break;
    case EBBSBStage01Node::CargoLever:Caption=TEXT("[아래로 드래그하여 고정 풀기]");break;
    case EBBSBStage01Node::LightLever:Caption=TEXT("[아래로 드래그하여 조명 켜기]");break;
    case EBBSBStage01Node::Trapdoor:Caption=TEXT("[드래그하여 덮개 열기]");break;
    case EBBSBStage01Node::ReadyGate:Caption=TEXT("[화살표 방향으로 드래그하여 열기]");break;
    default:break;
   }
   DragHintText=FText::FromString(Caption);
  }
  else if (const auto* Drag = Cast<UBBSBDraggable>(UBBSBInteractable::Find(BBSBBunniarSurface::Resolve(C->GetOwner()))))
  {
   Supported = Drag->GetDragHint(DragHintAxis, DragHintText);
   bDragBothWays = true;
  }
  else if(const auto* Object=FBBSBCarryMotion::Find(C->GetOwner());Object && Object->IsCarried())
  { Supported=true;bCarryHint=true;bDragBothWays=false;DragHintAxis=FVector2D(1,0);DragHintText=FText::FromString(TEXT("[앞으로 던지기]")); }
 }
 const bool Idle=GetWorld()->GetTimeSeconds()-LastSurfaceMotionAt>=HintIdleSeconds;
 DragHintAlpha=FMath::Lerp(DragHintAlpha,Supported && Idle ? 1.f:0.f,A);
}
bool UBBSBGuideSubsystem::Open(FName Id,bool Notes)
{
 auto* S=UBBSBSessionSubsystem::Get(this);auto* PC=UGameplayStatics::GetPlayerController(this,0);
 if(!S || !S->bGameStarted || S->bLoading || bOpeningActive || !PC || bGuideOpen)return false;
 if(!Notes && !Definition(Id))return false;
 if (!Notebook) Notebook = CreateWidget<UBBSBGuideNotebook>(PC, UBBSBGuideNotebook::StaticClass());
 if (!Notebook) return false;
 if(const auto* P=Cast<ABBSBCharacter>(PC->GetPawn()))
 { bPausedPrimary=P->FieldActions->IsGestureChannelHeld(0);bPausedShortcut=P->FieldActions->bBunniarShortcutActive; }
 GuideHeldKeys.Reset();
 for (const FKey& Key : {EKeys::LeftMouseButton,BBSBGamepad::Primary,EKeys::F,BBSBGamepad::Interact})
  if (PC->IsInputKeyDown(Key)) GuideHeldKeys.Add(Key);
 bHintsVisible=false;
 SelectedGuide=CanonicalGuideId(Id);SelectedPage=0;Controller=PC;GuideWorld=GetWorld();bFromMenu=S->bMenuOpen;
 if(!bFromMenu)
 {
  bPreviousCursor=PC->bShowMouseCursor;PC->SetIgnoreMoveInput(true);PC->SetIgnoreLookInput(true);bOwnMoveIgnore=bOwnLookIgnore=true;
  bOwnPause=!GetWorld()->IsPaused() && UGameplayStatics::SetGamePaused(this,true);
 }
 else if(S->Menu)S->Menu->SetVisibility(ESlateVisibility::Collapsed);
 Notebook->Guides = this;
 Notebook->SetNotesMode(Notes);
 if (!Notebook->IsInViewport()) Notebook->AddToViewport(2100);
 Notebook->SetVisibility(ESlateVisibility::Visible);
 Notebook->OpenPaper(EBBSBPaperEntrance::Center);
 bGuideOpen = true;
 PC->bShowMouseCursor=true;FInputModeUIOnly Input;Input.SetWidgetToFocus(Notebook->TakeWidget());Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Input);Notebook->Refresh();return true;
}
bool UBBSBGuideSubsystem::UnlockAndShow(FName Id)
{
 Id=CanonicalGuideId(Id);
 if(HasSeenGuide(Id) || !Definition(Id))return false;
 if(!Open(Id,false))return false;SeenGuides.Add(Id);
 if(auto* S=UBBSBSessionSubsystem::Get(this))S->RequestAutoSave(TEXT("가이드 기록"));return true;
}
void UBBSBGuideSubsystem::OpenNotes() { const auto Known=KnownGuides();Open(Known.IsEmpty() ? NAME_None:Known[0],true); }
void UBBSBGuideSubsystem::SelectGuide(FName Id)
{
 Id = CanonicalGuideId(Id);
 if (!bGuideOpen || !Notebook || !Notebook->IsNotesMode() || Id == SelectedGuide || !HasSeenGuide(Id) || !Definition(Id)) return;
 SelectedGuide = Id;
 SelectedPage = 0;
 Notebook->Refresh();
 if (auto* PC = Controller.Get()) Notebook->SetUserFocus(PC);
}

int32 UBBSBGuideSubsystem::PageCount() const
{
 const auto* Guide = Definition(SelectedGuide);
 return Guide ? FMath::Max(1, Guide->Pages.Num()) : 0;
}

void UBBSBGuideSubsystem::SelectPage(int32 PageIndex)
{
 if (!bGuideOpen || !Notebook || PageIndex == SelectedPage || PageIndex < 0 || PageIndex >= PageCount()) return;
 SelectedPage = PageIndex;
 Notebook->RefreshPage();
}
void UBBSBGuideSubsystem::CloseGuide()
{
 if(!bGuideOpen)return;if(Notebook)Notebook->ClosePaper();
 auto* PC=Controller.Get();auto* S=UBBSBSessionSubsystem::Get(this);
 if(PC)
 {
  if(bOwnMoveIgnore)PC->SetIgnoreMoveInput(false);if(bOwnLookIgnore)PC->SetIgnoreLookInput(false);
  if(bFromMenu && S && S->bMenuOpen && S->Menu)
  { S->Menu->SetVisibility(ESlateVisibility::Visible);FInputModeUIOnly Input;Input.SetWidgetToFocus(S->Menu->TakeWidget());PC->SetInputMode(Input);S->Menu->Refresh(); }
  else
  {
   PC->bShowMouseCursor=bPreviousCursor;FInputModeGameOnly Input;PC->SetInputMode(Input);
   // UI-only input consumes releases while paused. Reconcile only this guide's
   // held interaction, preserving a button that the player is still holding.
   if(auto* P=Cast<ABBSBCharacter>(PC->GetPawn()))
   {
    const bool MouseUp=FSlateApplication::IsInitialized() && !FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton);
    if (MouseUp) GuideHeldKeys.Remove(EKeys::LeftMouseButton);
    P->FieldActions->ReconcileGuideRelease(
     bPausedPrimary && !GuideHeldKeys.Contains(EKeys::LeftMouseButton) && !GuideHeldKeys.Contains(BBSBGamepad::Primary),
     bPausedShortcut && !GuideHeldKeys.Contains(EKeys::F) && !GuideHeldKeys.Contains(BBSBGamepad::Interact));
   }
  }
 }
 if(bOwnPause && GuideWorld.IsValid() && !GuideWorld->bIsTearingDown)UGameplayStatics::SetGamePaused(GuideWorld.Get(),false);
 bGuideOpen=bFromMenu=bOwnPause=bOwnMoveIgnore=bOwnLookIgnore=false;Controller.Reset();GuideWorld.Reset();
}
void UBBSBGuideSubsystem::ResetForNewGame()
{
 CloseGuide();SeenGuides.Reset();SelectedGuide=NAME_None;SelectedPage=0;DoorAimSeconds=GameplayHintSeconds=0;
 bLearnedMove=bLearnedLook=false;MoveHintAlpha=LookHintAlpha=DragHintAlpha=0;HintSurface.Reset();LastSurfaceMotionAt=-100;
}
void UBBSBGuideSubsystem::GuideInputReleased(FKey Key)
{ GuideHeldKeys.Remove(Key); }

namespace
{
 UTextBlock* GuideLabel(UWidgetTree* Tree, const FText& Text, int32 Size, FLinearColor Color, FName Name = NAME_None)
 {
  auto* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
  Label->SetText(Text);
  Label->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Size));
  Label->SetColorAndOpacity(Color);
  Label->SetAutoWrapText(true);
  return Label;
 }

 FButtonStyle GuideButtonStyle(bool bPrimary)
 {
  FButtonStyle Style;
  Style.SetNormal(FSlateColorBrush(bPrimary ? BBSBPaper::Ink() : BBSBPaper::Cell()));
  Style.SetHovered(FSlateColorBrush(bPrimary ? BBSBPaper::Rose() : BBSBPaper::Hover()));
  Style.SetPressed(FSlateColorBrush(FLinearColor(.73f, .58f, .60f)));
  return Style;
 }

 UButton* GuideButton(UWidgetTree* Tree, UWidget* Content, bool bPrimary, FName Name)
 {
  auto* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
  Button->SetStyle(GuideButtonStyle(bPrimary));
  auto* Slot = CastChecked<UButtonSlot>(Button->AddChild(Content));
  Slot->SetPadding(FMargin(16, 11));
  Slot->SetHorizontalAlignment(HAlign_Fill);
  return Button;
 }

 UButton* AddGuidePageButton(UWidgetTree* Tree, UHorizontalBox* Container, UHorizontalBox* Keys,
                            UTextBlock* Caption, bool bPrimary, FName Name)
 {
  constexpr float KeyOverlap = 15.f;
  auto* Frame = Tree->ConstructWidget<USizeBox>();
  Frame->SetWidthOverride(154);
  Frame->SetHeightOverride(64);
  Container->AddChildToHorizontalBox(Frame);
  auto* Layers = Tree->ConstructWidget<UOverlay>();
  Frame->AddChild(Layers);

  Caption->SetAutoWrapText(false);
  Caption->SetJustification(ETextJustify::Center);
  auto* Button = GuideButton(Tree, Caption, bPrimary, Name);
  auto* ContentSlot = CastChecked<UButtonSlot>(Button->GetContentSlot());
  ContentSlot->SetPadding(FMargin(8, 12, 8, 3));
  ContentSlot->SetVerticalAlignment(VAlign_Center);
  auto* ButtonSlot = Layers->AddChildToOverlay(Button);
  ButtonSlot->SetPadding(FMargin(0, KeyOverlap, 0, 0));
  ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
  ButtonSlot->SetVerticalAlignment(VAlign_Fill);

  Keys->SetVisibility(ESlateVisibility::HitTestInvisible);
  auto* KeySlot = Layers->AddChildToOverlay(Keys);
  KeySlot->SetHorizontalAlignment(HAlign_Center);
  KeySlot->SetVerticalAlignment(VAlign_Top);
  return Button;
 }
}

TSharedRef<SWidget> UBBSBGuideNotebook::RebuildWidget()
{
 if (!WidgetTree->RootWidget)
 {
  SetIsFocusable(true);
  auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
  WidgetTree->RootWidget = Root;

  auto* Shade = WidgetTree->ConstructWidget<UBorder>();
  Shade->SetBrushColor(FLinearColor(.035f, .026f, .035f, .72f));
  auto* Full = Root->AddChildToCanvas(Shade);
  Full->SetAnchors(FAnchors(0, 0, 1, 1));
  Full->SetOffsets(FMargin(0));

  auto* Fit = WidgetTree->ConstructWidget<UScaleBox>();
  Fit->SetStretch(EStretch::ScaleToFit);
  Fit->SetStretchDirection(EStretchDirection::DownOnly);
  auto* FitSlot = Root->AddChildToCanvas(Fit);
  FitSlot->SetAnchors(FAnchors(0, 0, 1, 1));
  FitSlot->SetOffsets(FMargin(32, 24, 32, 26));

  PanelSize = WidgetTree->ConstructWidget<USizeBox>();
  Fit->AddChild(PanelSize);
  PaperAnimationTarget = PanelSize;

  auto* Layers = WidgetTree->ConstructWidget<UOverlay>();
  PanelSize->AddChild(Layers);
  auto* Shadow = WidgetTree->ConstructWidget<UBorder>();
  Shadow->SetBrushColor(BBSBPaper::Shadow());
  auto* ShadowSlot = Layers->AddChildToOverlay(Shadow);
  ShadowSlot->SetPadding(FMargin(10, 12, -10, -12));
  ShadowSlot->SetHorizontalAlignment(HAlign_Fill);
  ShadowSlot->SetVerticalAlignment(VAlign_Fill);

  auto* Ink = WidgetTree->ConstructWidget<UBorder>();
  Ink->SetBrushColor(BBSBPaper::Ink());
  Ink->SetPadding(FMargin(2));
  auto* InkSlot = Layers->AddChildToOverlay(Ink);
  InkSlot->SetHorizontalAlignment(HAlign_Fill);
  InkSlot->SetVerticalAlignment(VAlign_Fill);
  auto* Paper = WidgetTree->ConstructWidget<UBorder>();
  Paper->SetBrushColor(BBSBPaper::Paper());
  Paper->SetPadding(FMargin(26, 22, 26, 20));
  Ink->AddChild(Paper);

  auto* Content = WidgetTree->ConstructWidget<UVerticalBox>();
  Paper->AddChild(Content);
  JournalHeader = GuideLabel(WidgetTree, NSLOCTEXT("BBSBGuide", "JournalTitle", "여행 가이드"), 29,
                             BBSBPaper::Ink(), TEXT("GuideJournalHeader"));
  Content->AddChildToVerticalBox(JournalHeader)->SetPadding(FMargin(0, 0, 0, 12));

  auto* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
  Content->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
  JournalNavigation = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("GuideJournalNavigation"));
  JournalNavigation->SetWidthOverride(224);
  Body->AddChildToHorizontalBox(JournalNavigation)->SetPadding(FMargin(0, 0, 22, 0));
  auto* ListScroll = WidgetTree->ConstructWidget<UScrollBox>();
  JournalNavigation->AddChild(ListScroll);
  List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("GuideList"));
  ListScroll->AddChild(List);

  auto* Detail = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("GuideDetail"));
  Body->AddChildToHorizontalBox(Detail)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

  auto* Spread = WidgetTree->ConstructWidget<UHorizontalBox>();
  Detail->AddChildToVerticalBox(Spread)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

  ArtFrame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("GuideArtFrame"));
  auto* ArtSlot = Spread->AddChildToHorizontalBox(ArtFrame);
  FSlateChildSize ArtWidth(ESlateSizeRule::Fill);
  ArtWidth.Value = 1.15f;
  ArtSlot->SetSize(ArtWidth);
  ArtSlot->SetPadding(FMargin(0, 0, 26, 0));
  auto* ArtMat = WidgetTree->ConstructWidget<UBorder>();
  ArtMat->SetBrushColor(BBSBPaper::Cell());
  ArtMat->SetPadding(FMargin(10));
  ArtFrame->AddChild(ArtMat);
  auto* ArtFit = WidgetTree->ConstructWidget<UScaleBox>();
  ArtFit->SetStretch(EStretch::ScaleToFit);
  ArtMat->AddChild(ArtFit);
  Artwork = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("GuideArtwork"));
  Artwork->SetVisibility(ESlateVisibility::HitTestInvisible);
  ArtFit->AddChild(Artwork);

  DetailScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("GuideDetailScroll"));
  Spread->AddChildToHorizontalBox(DetailScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
  auto* Copy = WidgetTree->ConstructWidget<UVerticalBox>();
  DetailScroll->AddChild(Copy);
  Title = GuideLabel(WidgetTree, FText(), 30, BBSBPaper::Ink(), TEXT("GuideTitle"));
  Title->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 30));
  Copy->AddChildToVerticalBox(Title)->SetPadding(FMargin(0, 0, 8, 8));
  PageTitle = GuideLabel(WidgetTree, FText(), 22, BBSBPaper::Rose(), TEXT("GuidePageTitle"));
  Copy->AddChildToVerticalBox(PageTitle)->SetPadding(FMargin(0, 0, 8, 16));
  Description = GuideLabel(WidgetTree, FText(), 21, BBSBPaper::Ink(), TEXT("GuideDescription"));
  Description->SetLineHeightPercentage(1.16f);
  Copy->AddChildToVerticalBox(Description)->SetPadding(FMargin(0, 0, 8, 20));
  Steps = WidgetTree->ConstructWidget<UVerticalBox>();
  Copy->AddChildToVerticalBox(Steps);

  auto* Footer = WidgetTree->ConstructWidget<UHorizontalBox>();
  Detail->AddChildToVerticalBox(Footer)->SetPadding(FMargin(0, 13, 0, 0));
  PageControls = WidgetTree->ConstructWidget<UHorizontalBox>();
  Footer->AddChildToHorizontalBox(PageControls)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

  auto* PreviousRow = WidgetTree->ConstructWidget<UHorizontalBox>();
  PreviousKey = BBSBInputGlyph::Add(WidgetTree, PreviousRow, TEXT("GuidePreviousKey"), EKeys::A, EKeys::Gamepad_DPad_Left);
  auto* PreviousLabel = GuideLabel(WidgetTree, NSLOCTEXT("BBSBGuide", "PreviousPageAction", "이전"), 18, BBSBPaper::Ink());
  PreviousButton = AddGuidePageButton(WidgetTree, PageControls, PreviousRow, PreviousLabel, false, TEXT("GuidePreviousButton"));
  PreviousButton->OnClicked.AddDynamic(this, &UBBSBGuideNotebook::PreviousPage);
  PageNumber = GuideLabel(WidgetTree, FText(), 16, BBSBPaper::Muted(), TEXT("GuidePageNumber"));
  auto* PageSlot = PageControls->AddChildToHorizontalBox(PageNumber);
  PageSlot->SetPadding(FMargin(16, 15, 16, 0));
  PageSlot->SetVerticalAlignment(VAlign_Center);
  auto* NextRow = WidgetTree->ConstructWidget<UHorizontalBox>();
  NextDirectionKey = BBSBInputGlyph::Add(WidgetTree, NextRow, TEXT("GuideNextDirectionKey"), EKeys::D, EKeys::Gamepad_DPad_Right);
  AdvanceKey = BBSBInputGlyph::Add(WidgetTree, NextRow, TEXT("GuideAdvanceKey"), EKeys::SpaceBar, BBSBGamepad::Confirm());
  NextLabel = GuideLabel(WidgetTree, FText(), 18, BBSBPaper::Paper());
  NextButton = AddGuidePageButton(WidgetTree, PageControls, NextRow, NextLabel, true, TEXT("GuideNextButton"));
  NextButton->OnClicked.AddDynamic(this, &UBBSBGuideNotebook::NextPage);

  auto* CloseRow = WidgetTree->ConstructWidget<UHorizontalBox>();
  CloseKey = BBSBInputGlyph::Add(WidgetTree, CloseRow, TEXT("GuideCloseKey"), EKeys::Escape, BBSBGamepad::Cancel());
  auto* CloseLabel = GuideLabel(WidgetTree, NSLOCTEXT("BBSBGuide", "CloseGuide", "닫기"), 18, BBSBPaper::Ink());
  auto* Close = AddGuidePageButton(WidgetTree, Footer, CloseRow, CloseLabel, false, TEXT("GuideCloseButton"));
  Close->OnClicked.AddDynamic(this, &UBBSBGuideNotebook::Dismiss);
 }
 return Super::RebuildWidget();
}

void UBBSBGuideNotebook::Refresh()
{
 if (!List || !Guides) return;
 PanelSize->SetWidthOverride(bNotesMode ? 1566.f : 1320.f);
 PanelSize->SetHeightOverride(bNotesMode ? 752.f : 704.f);
 JournalHeader->SetVisibility(bNotesMode ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
 JournalNavigation->SetVisibility(bNotesMode ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
 const TArray<FName> Known = bNotesMode ? Guides->KnownGuides() : TArray<FName>();
 bool bRebuildList = Known.Num() != Clicks.Num();
 for (int32 Index = 0; !bRebuildList && Index < Known.Num(); ++Index)
  bRebuildList = Clicks[Index]->Id != Known[Index];

 if (bRebuildList)
 {
  List->ClearChildren();
  Clicks.Reset();
  for (FName Id : Known)
  {
   const auto* Guide = Guides->Definition(Id);
   if (!Guide) continue;
   auto* Caption = GuideLabel(WidgetTree, Guide->Title, 18, BBSBPaper::Ink());
   auto* Button = GuideButton(WidgetTree, Caption, false, NAME_None);
   List->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 0, 0, 8));
   auto* Click = NewObject<UBBSBGuideClick>(this);
   Click->Owner = Guides;
   Click->Id = Id;
   Button->OnClicked.AddDynamic(Click, &UBBSBGuideClick::Click);
   Clicks.Add(Click);
  }
 }

 UButton* SelectedButton = nullptr;
 for (int32 Index = 0; Index < Clicks.Num(); ++Index)
 {
  auto* Button = CastChecked<UButton>(List->GetChildAt(Index));
  const bool bSelected = Clicks[Index]->Id == Guides->SelectedGuide;
  Button->SetStyle(GuideButtonStyle(bSelected));
  CastChecked<UTextBlock>(Button->GetChildAt(0))->SetColorAndOpacity(bSelected ? BBSBPaper::Paper() : BBSBPaper::Ink());
  if (bSelected) SelectedButton = Button;
 }

 if (SelectedButton)
  if (auto* Scroll = Cast<UScrollBox>(List->GetParent()))
   Scroll->ScrollWidgetIntoView(SelectedButton, false, EDescendantScrollDestination::IntoView, 7.f);

 RefreshPage();
}

void UBBSBGuideNotebook::RefreshPage()
{
 if (!PageControls || !Guides) return;
 AdvanceKey->SetKeys(EKeys::SpaceBar, BBSBGamepad::Confirm());
 CloseKey->SetKeys(EKeys::Escape, BBSBGamepad::Cancel());
 const auto* Guide = Guides->Definition(Guides->SelectedGuide);
 const int32 Index = Guides->SelectedPage;
 const auto* Page = Guide && Guide->Pages.IsValidIndex(Index) ? &Guide->Pages[Index] : nullptr;
 const int32 Count = Guides->PageCount();
 const bool bLast = Index + 1 >= Count;
 auto* Image = Page ? Page->Illustration.Get() : Guide ? Guide->Illustration.Get() : nullptr;

 Title->SetText(Guide ? Guide->Title : NSLOCTEXT("BBSBGuide", "EmptyGuide", "아직 본 가이드가 없어요"));
 PageTitle->SetText(Page ? Page->Title : FText());
 PageTitle->SetVisibility(Page && !Page->Title.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
 Description->SetText(Page ? Page->Description : Guide ? Guide->Description :
  NSLOCTEXT("BBSBGuide", "EmptyGuideDescription", "여행 중에 본 사용법을 여기에 기록해요."));
 ArtFrame->SetVisibility(Image ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
 Artwork->SetBrushFromTexture(Image, true);
 PageControls->SetVisibility(Count > 1 ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
 PreviousButton->SetIsEnabled(Index > 0);
 PreviousKey->SetIsEnabled(Index > 0);
 const bool bCanAdvance = !bLast || !bNotesMode;
 NextButton->SetIsEnabled(bCanAdvance);
 NextDirectionKey->SetIsEnabled(bCanAdvance);
 AdvanceKey->SetIsEnabled(bCanAdvance);
 const bool bFinish = bLast && !bNotesMode;
 NextLabel->SetText(bFinish ? NSLOCTEXT("BBSBGuide", "FinishPagesAction", "완료") : NSLOCTEXT("BBSBGuide", "NextPageAction", "다음"));
 NextDirectionKey->SetVisibility(bFinish ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
 PageNumber->SetText(FText::Format(NSLOCTEXT("BBSBGuide", "PageNumber", "{0} / {1}"), Index + 1, Count));
 Steps->ClearChildren();
 if (Guide)
 {
  for (const auto& Step : (Page ? Page->Steps : Guide->Steps))
  {
   auto* Words = WidgetTree->ConstructWidget<UVerticalBox>();
   Steps->AddChildToVerticalBox(Words)->SetPadding(FMargin(0, 0, 8, 14));
   auto* Heading = GuideLabel(WidgetTree, Step.Name, 19, BBSBPaper::Ink());
   Heading->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 19));
   auto* HeadingRow = WidgetTree->ConstructWidget<UHorizontalBox>();
   Words->AddChildToVerticalBox(HeadingRow)->SetPadding(FMargin(0, 0, 0, 3));
   if (Step.KeyboardKey.IsValid() || Step.GamepadKey.IsValid())
    BBSBInputGlyph::Add(WidgetTree, HeadingRow, NAME_None, Step.KeyboardKey, Step.GamepadKey);
   auto* HeadingSlot = HeadingRow->AddChildToHorizontalBox(Heading);
   HeadingSlot->SetVerticalAlignment(VAlign_Center);
   HeadingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
   auto* Instruction = GuideLabel(WidgetTree, Step.Description, 18, BBSBPaper::Muted());
   Instruction->SetLineHeightPercentage(1.14f);
   Words->AddChildToVerticalBox(Instruction);
  }
 }
 DetailScroll->ScrollToStart();
}

void UBBSBGuideClick::Click()
{
 if (Owner) Owner->SelectGuide(Id);
}

void UBBSBGuideNotebook::PreviousPage()
{
 if (Guides) Guides->SelectPage(Guides->SelectedPage - 1);
}

void UBBSBGuideNotebook::NextPage()
{
 if (!Guides || !Guides->bGuideOpen) return;
 if (Guides->SelectedPage + 1 < Guides->PageCount()) Guides->SelectPage(Guides->SelectedPage + 1);
 else if (!bNotesMode) Dismiss();
}

void UBBSBGuideNotebook::Dismiss()
{
 if (Guides) Guides->CloseGuide();
}

FReply UBBSBGuideNotebook::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
 const FKey Key = Event.GetKey();
 if (!Event.IsRepeat()) UpdateGlyphDevice(Key);
 const bool bPrevious = Key == EKeys::A || Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left;
 if (bPrevious || Key == EKeys::D || Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right)
 {
  if (Guides && !Event.IsRepeat()) Guides->SelectPage(Guides->SelectedPage + (bPrevious ? -1 : 1));
  return FReply::Handled();
 }
 const bool bUp = Key == EKeys::W || Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up;
 const bool bDown = Key == EKeys::S || Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down;
 if (bNotesMode && (bUp || bDown))
 {
  if (Guides && !Event.IsRepeat())
  {
   const auto Known = Guides->KnownGuides();
   if (!Known.IsEmpty())
   {
    const int32 Current = Known.IndexOfByKey(Guides->SelectedGuide);
    const int32 Next = FMath::Clamp(Current + (bUp ? -1 : 1), 0, Known.Num() - 1);
    Guides->SelectGuide(Known[Next]);
   }
  }
  return FReply::Handled();
 }
 if (Key == EKeys::SpaceBar || Key == BBSBGamepad::Confirm())
 {
  if (!Event.IsRepeat()) NextPage();
  return FReply::Handled();
 }
 if (Key == EKeys::Escape || Key == EKeys::Enter || Key == BBSBGamepad::Cancel())
 {
  if (!Event.IsRepeat()) Dismiss();
  return FReply::Handled();
 }
 return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UBBSBGuideNotebook::UpdateGlyphDevice(FKey Key)
{
 if (auto* PC = Cast<ABBSBPlayerController>(GetOwningPlayer())) PC->NoteInputDevice(Key);
 if (WidgetTree)
  WidgetTree->ForEachWidget([&](UWidget* Widget)
  {
   if (auto* Glyph = Cast<UBBSBInputGlyph>(Widget)) Glyph->NoteInput(Key);
  });
}

FReply UBBSBGuideNotebook::NativeOnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
 if (Guides) Guides->GuideInputReleased(Event.GetKey());
 return Super::NativeOnKeyUp(Geometry, Event);
}

FReply UBBSBGuideNotebook::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
 if (Guides) Guides->GuideInputReleased(Event.GetEffectingButton());
 UpdateGlyphDevice(Event.GetEffectingButton());
 return Super::NativeOnMouseButtonUp(Geometry, Event);
}

void UBBSBGuideSubsystem::DrawHints(AHUD* HUD, UCanvas* Canvas) const
{
 if (!bHintsVisible || !HUD || !Canvas) return;
 const float Scale = FMath::Clamp(Canvas->SizeX / 1280.f, .65f, 1.4f);
 const float Width = Canvas->SizeX, Height = Canvas->SizeY;
 const auto* Catalog = UBBSBInteractTypes::DefaultCatalog();
 auto Icon = [&](FName Name, FVector2D Centre, float Size, float Alpha, float Angle = 0.f)
 {
  auto* Texture = Catalog ? Catalog->HintIcons.FindRef(Name).Get() : nullptr;
  if (!Texture) return;
  const float Aspect = float(Texture->GetSizeX()) / FMath::Max(1, Texture->GetSizeY());
  const FVector2D Pixels(FMath::Min(1.f, Aspect) * Size * Scale, FMath::Min(1.f, 1.f / Aspect) * Size * Scale);
  const FVector2D TopLeft = Centre - Pixels * .5f;
  HUD->DrawTexture(Texture, TopLeft.X, TopLeft.Y, Pixels.X, Pixels.Y, 0, 0, 1, 1,
                   FLinearColor::White.CopyWithNewOpacity(Alpha), BLEND_Translucent, 1.f, false, Angle, FVector2D(.5));
 };
 auto Text = [&](const FString& Value, FVector2D Position, float Alpha, float Size)
 {
  FCanvasTextItem Item(Position, FText::FromString(Value), GEngine->GetMediumFont(), BBSBPaper::Paper().CopyWithNewOpacity(Alpha));
  Item.Scale = FVector2D(Scale * Size);
  Item.bOutlined = true;
  Item.OutlineColor = BBSBPaper::Ink().CopyWithNewOpacity(Alpha);
  Canvas->DrawItem(Item);
 };

 const float Time = GetWorld()->GetTimeSeconds();
 const bool bPad = BBSBGamepad::IsActive(HUD->GetOwningPlayerController());
 if (MoveHintAlpha > .01f)
 {
  const FVector2D Position(Width * .5f - 242 * Scale, Height - 245 * Scale);
  const FVector2D Keys[] = {FVector2D(59, 17), FVector2D(31, 45), FVector2D(59, 45), FVector2D(87, 45)};
  const FKey Names[] = {EKeys::W, EKeys::A, EKeys::S, EKeys::D};
  if (bPad)
   BBSBInputGlyph::DrawKey(HUD, Position + FVector2D(75,32)*Scale, EKeys::Gamepad_LeftX, 32*Scale, .8f*Scale, MoveHintAlpha);
  else
   for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
    BBSBInputGlyph::DrawKey(HUD, Position + Keys[Index] * Scale, Names[Index], 25 * Scale, .7f * Scale, MoveHintAlpha);
  Text(TEXT("이동하기"), Position + FVector2D(113, 26) * Scale, MoveHintAlpha, .85f);
 }
 if (LookHintAlpha > .01f)
 {
  const FVector2D Position(Width * .5f + 10 * Scale, Height - 245 * Scale);
  const FVector2D KeyAt=Position+FVector2D(43+FMath::Sin(Time*3)*8,36)*Scale;
  if (bPad) BBSBInputGlyph::DrawKey(HUD,KeyAt,EKeys::Gamepad_RightX,32*Scale,.8f*Scale,LookHintAlpha);
  else Icon(TEXT("MouseLook"),KeyAt,42,LookHintAlpha);
  Text(bPad ? TEXT("오른쪽 스틱으로 둘러보기") : TEXT("마우스로 둘러보기"),
       Position + FVector2D(88, 27) * Scale, LookHintAlpha, .77f);
 }
 if (DragHintAlpha > .01f && HintSurface.IsValid())
 {
  FVector2D Anchor;
  const auto* PC = HUD->GetOwningPlayerController();
  if (!PC || !PC->ProjectWorldLocationToScreen(HintPoint, Anchor, true)) return;
  Anchor.X = FMath::Clamp(Anchor.X, 156 * Scale, Width - 156 * Scale);
  Anchor.Y = FMath::Clamp(Anchor.Y + 88 * Scale, 85 * Scale, Height - 150 * Scale);
  const FVector2D Centre = Anchor - FVector2D(0, 17) * Scale;
  const FVector2D Axis = DragHintAxis.GetSafeNormal();
  if (!bCarryHint)
  {
   const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Axis.Y, Axis.X));
   Icon(TEXT("Arrow"), Centre + Axis * (48 * Scale), 37, DragHintAlpha, Angle);
   if (bDragBothWays) Icon(TEXT("Arrow"), Centre - Axis * (48 * Scale), 37, DragHintAlpha, Angle + 180.f);
  }
  const FVector2D MouseNudge = bCarryHint ? FVector2D::ZeroVector : Axis * (FMath::Sin(Time * 3.4f) * 9 * Scale);
  if (bPad)
   BBSBInputGlyph::DrawKey(HUD,Centre+MouseNudge,bCarryHint ? BBSBGamepad::Secondary : EKeys::Gamepad_RightX,29*Scale,.8f*Scale,DragHintAlpha);
  else Icon(bCarryHint ? TEXT("MouseRight") : TEXT("MouseLeft"), Centre + MouseNudge, 43, DragHintAlpha);
  const FString Caption = DragHintText.ToString();
  float TextWidth, TextHeight;
  HUD->GetTextSize(Caption, TextWidth, TextHeight, GEngine->GetMediumFont(), Scale * .9f);
  Text(Caption, Anchor + FVector2D(-TextWidth * .5f, 10 * Scale), DragHintAlpha, .9f);
 }
}

