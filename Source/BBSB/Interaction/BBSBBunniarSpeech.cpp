#include "Interaction/BBSBInteraction.h"

#include "BBSBCharacter.h"
#include "Caravan/BBSBCaravan.h"
#include "Character/BBSBRespawn.h"
#include "Character/BBSBWorldMap.h"
#include "Combat/BBSBCombat.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Field/BBSBFieldActions.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Hunting/BBSBHunting.h"
#include "Save/BBSBSession.h"
#include "UI/BBSBGuides.h"
#include "UI/BBSBPaperTheme.h"

bool UBBSBInteractionComponent::CanShowBunniarSpeech() const
{
 if (!IsValid(Player) || !GetWorld() || GetWorld()->IsPaused() || bDialogueActive || Player->Combat->bDead ||
     Player->Respawn->IsSequenceActive() || Player->Hunting->bInventoryOpen || Player->WorldMap->bMapOpen) return false;
 if (const auto* Session=UBBSBSessionSubsystem::Get(this);Session && (Session->bMenuOpen || Session->bLoading)) return false;
 if (const auto* Guides=UBBSBGuideSubsystem::Get(this);Guides && (Guides->bGuideOpen || Guides->bOpeningActive)) return false;
 const auto* Buddy=Player->FieldActions->BunniarEquipment.Get();
 return IsValid(Buddy) && !Buddy->IsHidden();
}

bool UBBSBInteractionComponent::SpeakAsBunniar(FText Text,float Seconds)
{
 if (Text.IsEmptyOrWhitespace() || !CanShowBunniarSpeech()) return false;
 const double Now=GetWorld()->GetTimeSeconds();
 // Repeated interaction attempts should finish one bubble instead of restarting it every frame.
 if (BunniarSpeech.EqualTo(Text) && Now < SpeechEndsAt+.75) return true;
 BunniarSpeech=MoveTemp(Text);
 SpeechStartedAt=Now;
 SpeechEndsAt=Now+FMath::Clamp(Seconds,.6f,8.f);
 return true;
}

FText UBBSBInteractionComponent::ActiveBunniarSpeech() const
{
 return !BunniarSpeech.IsEmpty() && GetWorld() && GetWorld()->GetTimeSeconds()<SpeechEndsAt &&
  CanShowBunniarSpeech() ? BunniarSpeech : FText();
}

void UBBSBInteractionComponent::DrawBunniarSpeech(AHUD* HUD,UCanvas* Canvas) const
{
 const FText Speech=ActiveBunniarSpeech();
 if (Speech.IsEmpty() || !Canvas || !HUD) return;
 const auto* Buddy=Cast<ABBSBBunniarCompanion>(Player->FieldActions->BunniarEquipment);
 const auto* PC=HUD->GetOwningPlayerController();
 if (!Buddy || !Buddy->Visual || !PC || !GEngine || !GEngine->GetMediumFont()) return;

 const float Scale=FMath::Clamp(Canvas->SizeX/1280.f,.65f,1.4f);
 const FBoxSphereBounds& Bounds=Buddy->Visual->Bounds;
 const FVector Above=Bounds.Origin+FVector::UpVector*(Bounds.BoxExtent.Z+17.);
 FVector2D Anchor;
 if (!PC->ProjectWorldLocationToScreen(Above,Anchor,true) || Anchor.X < 0 || Anchor.X > Canvas->SizeX ||
     Anchor.Y < 0 || Anchor.Y > Canvas->SizeY) return;

 UFont* Font=GEngine->GetMediumFont();
 FTextSizingParameters Measure(Font,.82f*Scale,.82f*Scale);
 Measure.DrawXL=FMath::Min(305.f*Scale,Canvas->SizeX*.68f);
 TArray<FWrappedStringElement> Lines;
 Canvas->WrapString(Measure,0.f,Speech.ToString(),Lines);
 if (Lines.IsEmpty()) return;
 FVector2D Size(22.f*Scale,14.f*Scale);
 for (const auto& Line : Lines)
 {
  Size.X=FMath::Max(Size.X,Line.LineExtent.X+22.f*Scale);
  Size.Y+=Line.LineExtent.Y;
 }
 const double Now=GetWorld()->GetTimeSeconds();
 const float Alpha=FMath::Min(FMath::Clamp(float((Now-SpeechStartedAt)/.14),0.f,1.f),
  FMath::Clamp(float((SpeechEndsAt-Now)/.24),0.f,1.f));
 const float Margin=8.f*Scale;
 const float Left=FMath::Clamp(float(Anchor.X-Size.X*.5),Margin,FMath::Max(Margin,float(Canvas->SizeX-Size.X-Margin)));
 const float Top=FMath::Max(Margin,float(Anchor.Y-Size.Y-12.f*Scale));
 if (Top+Size.Y >= Anchor.Y-2.f*Scale) return;
 const FVector2D Point(Left,Top);
 const float TailX=FMath::Clamp(float(Anchor.X),Left+9.f*Scale,float(Left+Size.X-9.f*Scale));
 const float Bottom=Top+Size.Y;
 const FLinearColor Paper=BBSBPaper::Paper().CopyWithNewOpacity(Alpha);
 const FLinearColor Ink=BBSBPaper::Ink().CopyWithNewOpacity(Alpha);

 BBSBPaper::CanvasPolygon(Canvas,BBSBPaper::Shape(Point+FVector2D(3,4)*Scale,Size,Scale),BBSBPaper::Shadow().CopyWithNewOpacity(Alpha*.6f));
 BBSBPaper::CanvasPolygon(Canvas,{{TailX-7*Scale,Bottom-2*Scale},{TailX+7*Scale,Bottom-2*Scale},{Anchor.X,Anchor.Y}},Ink);
 BBSBPaper::CanvasPolygon(Canvas,BBSBPaper::Shape(Point,Size,Scale),Ink);
 BBSBPaper::CanvasPolygon(Canvas,BBSBPaper::Shape(Point+FVector2D(Scale),Size-FVector2D(2*Scale),Scale),Paper);
 BBSBPaper::CanvasPolygon(Canvas,{{TailX-5*Scale,Bottom-2*Scale},{TailX+5*Scale,Bottom-2*Scale},{Anchor.X,Anchor.Y-2*Scale}},Paper);
 double Y=Top+7.f*Scale;
 for (const auto& Line : Lines)
 {
  FCanvasTextItem Item(FVector2D(Left+11.f*Scale,Y),FText::FromString(Line.Value),Font,Ink);
  Item.Scale=FVector2D(.82f*Scale);
  Canvas->DrawItem(Item);
  Y+=Line.LineExtent.Y;
 }
}
