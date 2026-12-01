#include "Hunting/BBSBHunting.h"
#include "Hunting/BBSBFieldLoot.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"

void UBBSBHuntingComponent::DrawLootNames(AHUD* HUD,UCanvas* Canvas) const
{
 if(!HUD || !Canvas || !Canvas->Canvas)return;
 auto* PC=HUD->GetOwningPlayerController();if(!PC)return;
 const float Scale=FMath::Clamp(Canvas->SizeX/1280.f,.75f,1.4f)*1.1f;
 const auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this);if(!FieldLoot || !PC->PlayerCameraManager)return;
 const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
 TArray<TPair<int32,const FBBSBFieldLoot*>> Visible;
 for(const auto& Entry:FieldLoot->GetDrops())
 {
  const auto& Loot=Entry.Value;
  if(!Loot.IsAvailable() || Loot.Entry.Item->IsFieldResource() ||
     FVector::DistSquared(Eye,Loot.Location)>FMath::Square(LootLabelDistance) || !LootVisible(Loot.Location+FVector::UpVector*30.f,Eye))continue;
  Visible.Emplace(Entry.Key,&Loot);
 }
 Visible.Sort([](const auto& A,const auto& B)
 {
  const auto First=A.Value->Entry.Item->Rarity,Second=B.Value->Entry.Item->Rarity;
  return First==Second ? A.Key<B.Key:uint8(First)>uint8(Second);
 });
 TArray<FBox2D> Placed;
 for(const auto& Pair:Visible)
 {
  const auto* Loot=Pair.Value;
  FVector2D Point;if(!PC->ProjectWorldLocationToScreen(Loot->Location+FVector::UpVector*38.f,Point,true))continue;
  FString Name=FString::Printf(TEXT("[%s] %s"),*Loot->Entry.Item->RarityLabel().ToString(),*Loot->Entry.Item->DisplayName.ToString());
  if(Loot->Entry.Quantity>1)Name+=FString::Printf(TEXT(" ×%d"),Loot->Entry.Quantity);
  float W=0,H=0;HUD->GetTextSize(Name,W,H,GEngine->GetSmallFont(),Scale);W+=12*Scale;H+=6*Scale;
  FBox2D Box;bool Fits=false;
  for(int32 Row=0;Row<7;++Row)
  {
   Box=FBox2D(Point-FVector2D(W*.5f,H*.5f),Point+FVector2D(W*.5f,H*.5f));Fits=true;
   for(const auto& Other:Placed)if(Box.Intersect(Other)) { Fits=false;break; }
   if(Fits)break;Point.Y-=H+3*Scale;
  }
  if(!Fits || Box.Min.X<2 || Box.Max.X>Canvas->SizeX-2 || Box.Min.Y<2 || Box.Max.Y>Canvas->SizeY-2)continue;
  Placed.Add(Box);HUD->DrawRect(FLinearColor(.07f,.055f,.085f,.72f),Box.Min.X,Box.Min.Y,W,H);
  FCanvasTextItem Text(Point-FVector2D(0,(H-6*Scale)*.5f),FText::FromString(Name),GEngine->GetSmallFont(),Loot->Entry.Item->RarityColor());
  Text.Scale=FVector2D(Scale);Text.bCentreX=true;Text.bOutlined=true;Text.OutlineColor=FLinearColor(.04f,.025f,.055f,.95f);
  Canvas->DrawItem(Text);
 }
}
