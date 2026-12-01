#include "Field/BBSBFieldActions.h"
#include "Input/BBSBGamepad.h"
#include "Caravan/BBSBCaravan.h"
#include "BBSBCharacter.h"
#include "Character/BBSBTraversal.h"
#include "CanvasItem.h"
#include "Framework/Application/SlateApplication.h"
#include "RenderUtils.h"
#include "Interaction/BBSBInteraction.h"
#include "Combat/BBSBCombat.h"
#include "Camera/CameraComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/BBSBOutlinedPaths.h"

FVector UBBSBFieldActionComponent::MovementDashDirection() const
{
 const auto* PC=Character ? Cast<APlayerController>(Character->GetController()):nullptr;
 if(!PC) return FVector::ForwardVector;
 FVector2D Input=GetWorld()->GetTimeSeconds()-LastMoveAt<.08 ? LastMove:FVector2D::ZeroVector;
 const float Right=float(PC->IsInputKeyDown(EKeys::D))-float(PC->IsInputKeyDown(EKeys::A));
 const float Forward=float(PC->IsInputKeyDown(EKeys::W))-float(PC->IsInputKeyDown(EKeys::S)||PC->IsInputKeyDown(EKeys::X));
 if(Right!=0 || Forward!=0) Input=FVector2D(Right,Forward);
 FRotator View=PC->GetControlRotation();
 if(IsSurfaceAimLocked()) { FVector Eye;PC->GetPlayerViewPoint(Eye,View); }
 return Input.IsNearlyZero() ? Character->GetActorForwardVector().GetSafeNormal2D():FRotator(0,View.Yaw,0).RotateVector(FVector(Input.Y,Input.X,0)).GetSafeNormal();
}

bool UBBSBFieldActionComponent::IsSurfaceAimLocked() const
{
 const auto* Buddy=Cast<ABBSBBunniarCompanion>(InteractionEquipment());
 return Buddy && Buddy->IsSurfaceFocusActive();
}

bool UBBSBFieldActionComponent::IsBunniarPointerHighlighted() const
{ return HoverBuddy.IsValid(); }

void UBBSBFieldActionComponent::UpdateAimPresentation()
{
 AimPresentation=EBBSBAimPresentation::Hidden;AimPresentationActor=nullptr;
 if(SurfaceAimDecal) SurfaceAimDecal->SetVisibility(false);
 const auto* PC=Character ? Cast<APlayerController>(Character->GetController()):nullptr;
 const auto* Interaction=Character ? Character->FindComponentByClass<UBBSBInteractionComponent>():nullptr;
 const auto* Combat=Character ? Character->FindComponentByClass<UBBSBCombatComponent>():nullptr;
 const auto* BuddyAnchor=Cast<ABBSBBunniarCompanion>(InteractionEquipment());
 const bool BuddyFocus=PC && PC->IsLocalController() && !bEquipmentWheelOpen && BuddyAnchor && IsBunniarPointerHighlighted() && !(Interaction && Interaction->bDialogueActive) && !(Combat && (Combat->bDead || Combat->HasTargetLock()));
 if(Camera && (BuddyFocus || BuddyOutlineMID))
 {
  if(!BuddyOutlineMID) if(auto* Material=BuddyOutlineMaterial.LoadSynchronous()) BuddyOutlineMID=UMaterialInstanceDynamic::Create(Material,this);
  if(BuddyOutlineMID) Camera->AddOrUpdateBlendable(BuddyOutlineMID,BuddyFocus ? 1.f:0.f);
 }
 if(!PC || !PC->IsLocalController() || (Combat && Combat->HasTargetLock()) || bEquipmentWheelOpen || IsSurfaceAimLocked() || BuddyFocus || (Interaction && Interaction->bDialogueActive) || (Combat && Combat->bDead)) return;
 AimPresentation=BuddyAnchor ? EBBSBAimPresentation::Diamond:EBBSBAimPresentation::Air;AimPresentationColor=AirAimColor;
 FHitResult Hit;
 if(!TraceEquipmentAim(Hit)) { FVector Point;ResolveEquipmentAim(Point,Hit);AimPresentationPoint=Point;return; }
 AimPresentationPoint=Hit.ImpactPoint;AimPresentationActor=Hit.GetActor();
 if(IsEquipmentTarget(Hit.GetActor()))
 {
  AimPresentation=BuddyAnchor ? EBBSBAimPresentation::Diamond:EBBSBAimPresentation::Interactive;
  AimPresentationColor=Cast<ABBSBInteractionNPC>(Hit.GetActor()) ? NPCAimColor:FBBSBCarryMotion::Find(Hit.GetActor()) ? CarryAimColor:Cast<ABBSBInkEnemy>(Hit.GetActor()) ? AttackAimColor:FieldEquipment ? DeviceAimColor:AttackAimColor;
  return;
 }
 AimPresentation=BuddyAnchor ? EBBSBAimPresentation::Diamond:EBBSBAimPresentation::Surface;AimPresentationColor=SurfaceAimColor;
 const auto* Buddy=Cast<ABBSBBunniarCompanion>(InteractionEquipment());
 if(!Buddy || Buddy->bSurfaceAttached || Buddy->bAirHovering || Buddy->bGliding) return;
 if(!SurfaceAimDecal)
 {
  auto* Material=SurfaceAimMaterial.LoadSynchronous();
  if(!Material) return;
  SurfaceAimDecal=NewObject<UDecalComponent>(Character,TEXT("BunniarAimDecal"));Character->AddInstanceComponent(SurfaceAimDecal);
  SurfaceAimDecal->SetDecalMaterial(UMaterialInstanceDynamic::Create(Material,SurfaceAimDecal));
  SurfaceAimDecal->SetFadeScreenSize(.0001f);SurfaceAimDecal->SortOrder=5;SurfaceAimDecal->RegisterComponent();
 }
 if(auto* MID=Cast<UMaterialInstanceDynamic>(SurfaceAimDecal->GetDecalMaterial())) MID->SetVectorParameterValue(TEXT("Tint"),SurfaceDecalColor);
 // The material's ring occupies 81% of its projection box; use centimetres for the visible radius.
 const float Radius=FMath::Max(2.f,SurfaceAimRadius)/.81f;
 SurfaceAimDecal->DecalSize=FVector(4.f,Radius,Radius);
 SurfaceAimDecal->SetWorldLocationAndRotation(Hit.ImpactPoint+Hit.ImpactNormal*.3f,Hit.ImpactNormal.Rotation());
 SurfaceAimDecal->SetVisibility(true);
}

FBBSBCarryMotion* UBBSBFieldActionComponent::HeldBunniarCarry() const
{
 const auto* Buddy = Cast<ABBSBBunniarCompanion>(InteractionEquipment());
 if (!Buddy || !Buddy->bSurfaceAttached || !IsValid(Buddy->SurfaceComponent)) return nullptr;
 auto* Object = FBBSBCarryMotion::Find(Buddy->SurfaceComponent->GetOwner());
 return Object && Object->IsCarried() && !Object->IsBroken() && Object->CarryingCharacter() == Character ? Object : nullptr;
}

FBBSBCarryMotion* UBBSBFieldActionComponent::PreparedCarryThrow() const
{
 auto* Object = FBBSBCarryMotion::Find(CarryThrowTarget.Get());
 const auto* Player = Cast<ABBSBCharacter>(Character);
 if (!Object || !Player || !IsGestureChannelHeld(0) || bEquipmentInputBlocked || bEquipmentWheelOpen ||
     bDeathEquipmentFrozen || bStoryPresentationHidden || bDodging || !GetWorld() || GetWorld()->IsPaused() ||
     (FSlateApplication::IsInitialized() && !FSlateApplication::Get().IsActive())) return nullptr;
 if ((Player->Combat && (!Player->Combat->CanAttack() || Player->Combat->IsStageLocked())) ||
     (Player->Traversal && (Player->Traversal->IsWireTraversalActive() || Player->Traversal->IsParkourActive())) ||
     (Player->Interaction && Player->Interaction->bDialogueActive)) return nullptr;
 return HeldBunniarCarry() == Object ? Object : nullptr;
}

void UBBSBFieldActionComponent::CancelCarryThrow(const AActor* Object)
{
 if (CarryThrowTarget.Get() == Object) CarryThrowTarget.Reset();
}

bool UBBSBFieldActionComponent::IsCarryThrowPreviewActive() const
{
 return PreparedCarryThrow() != nullptr;
}

namespace
{
struct FCarryThrowScreenPoint
{
 FVector2D Position;
 float Progress;
};

void AddThrowPreviewTriangle(TArray<FCanvasUVTri>& Triangles, FVector2D A, FVector2D B, FVector2D C,
                             FLinearColor ColorA, FLinearColor ColorB, FLinearColor ColorC)
{
 FCanvasUVTri& Triangle = Triangles.AddDefaulted_GetRef();
 Triangle.V0_Pos = A; Triangle.V1_Pos = B; Triangle.V2_Pos = C;
 Triangle.V0_UV = Triangle.V1_UV = Triangle.V2_UV = FVector2D::ZeroVector;
 Triangle.V0_Color = ColorA; Triangle.V1_Color = ColorB; Triangle.V2_Color = ColorC;
}

void AddThrowPreviewQuad(TArray<FCanvasUVTri>& Triangles, FVector2D StartLeft, FVector2D StartRight,
                         FVector2D EndLeft, FVector2D EndRight, FLinearColor StartColor, FLinearColor EndColor)
{
 AddThrowPreviewTriangle(Triangles, StartLeft, StartRight, EndLeft, StartColor, StartColor, EndColor);
 AddThrowPreviewTriangle(Triangles, EndLeft, StartRight, EndRight, EndColor, StartColor, EndColor);
}

void AddThrowPreviewRibbon(TArray<FCanvasUVTri>& Triangles, TConstArrayView<FCarryThrowScreenPoint> Screen, float Scale)
{
 struct FEdge
 {
  FVector2D Left, InnerLeft, InnerRight, Right;
  FLinearColor Fill;
 };
 auto EdgeAt = [&](int32 Index)
 {
  const FCarryThrowScreenPoint& Point = Screen[Index];
  const FVector2D Direction = (Screen[FMath::Min(Index + 1, Screen.Num() - 1)].Position -
                               Screen[FMath::Max(0, Index - 1)].Position).GetSafeNormal();
  const FVector2D Side(-Direction.Y, Direction.X);
  const float HalfWidth = FMath::Lerp(6.4f, .70f, Point.Progress) * Scale;
  const float InnerHalfWidth = FMath::Max(0.f, HalfWidth - Scale);
  const float Opacity = .98f * (1.f - FMath::SmoothStep(.12f, 1.f, Point.Progress));
  return FEdge{Point.Position - Side * HalfWidth, Point.Position - Side * InnerHalfWidth,
               Point.Position + Side * InnerHalfWidth, Point.Position + Side * HalfWidth,
               FLinearColor::White.CopyWithNewOpacity(Opacity)};
 };

 const FLinearColor White = FLinearColor::White;
 const FEdge First = EdgeAt(0);
 FEdge Previous = First;
 for (int32 Index = 1; Index < Screen.Num(); ++Index)
 {
  const FEdge Next = EdgeAt(Index);
  AddThrowPreviewQuad(Triangles, Previous.InnerLeft, Previous.InnerRight, Next.InnerLeft, Next.InnerRight, Previous.Fill, Next.Fill);
  AddThrowPreviewQuad(Triangles, Previous.Left, Previous.InnerLeft, Next.Left, Next.InnerLeft, White, White);
  AddThrowPreviewQuad(Triangles, Previous.InnerRight, Previous.Right, Next.InnerRight, Next.Right, White, White);
  Previous = Next;
 }

 // Close the outline at both ends without extending the forecast beyond its last position.
 const FVector2D FirstSegment = Screen[1].Position - Screen[0].Position;
 const FVector2D LastSegment = Screen.Last().Position - Screen[Screen.Num() - 2].Position;
 const double CapWidth = 1.25 * Scale;
 const FVector2D FirstCap = FirstSegment.GetSafeNormal() * FMath::Min(FirstSegment.Size(), CapWidth);
 const FVector2D LastCap = LastSegment.GetSafeNormal() * FMath::Min(LastSegment.Size(), CapWidth);
 AddThrowPreviewQuad(Triangles, First.Left, First.Right, First.Left + FirstCap, First.Right + FirstCap, White, White);
 AddThrowPreviewQuad(Triangles, Previous.Left - LastCap, Previous.Right - LastCap, Previous.Left, Previous.Right, White, White);
}

struct FImpactRimBand
{
 float RadiusFraction;
 float Opacity;
};

// Approximate the Fresnel profile of a white translucent sphere in the HUD.
constexpr FImpactRimBand ImpactRimBands[] = {{.70f, .17f}, {.90f, .30f}, {.97f, .69f}, {1.f, .97f}, {1.06f, 0.f}};
constexpr int32 ImpactSides = 24;
constexpr int32 ImpactTriangleCount = ImpactSides * (2 * UE_ARRAY_COUNT(ImpactRimBands) - 1);

void AddThrowPreviewImpact(TArray<FCanvasUVTri>& Triangles, FVector2D Centre, float Radius)
{
 const FLinearColor CentreColor = FLinearColor::White.CopyWithNewOpacity(.15f);
 FVector2D PreviousDirection(1.f, 0.f);
 for (int32 Side = 1; Side <= ImpactSides; ++Side)
 {
  const float Angle = 2.f * PI * Side / ImpactSides;
  float Sine, Cosine;
  FMath::SinCos(&Sine, &Cosine, Angle);
  const FVector2D Direction(Cosine, Sine);
  float InnerRadius = Radius * ImpactRimBands[0].RadiusFraction;
  FLinearColor InnerColor = FLinearColor::White.CopyWithNewOpacity(ImpactRimBands[0].Opacity);
  AddThrowPreviewTriangle(Triangles, Centre, Centre + PreviousDirection * InnerRadius, Centre + Direction * InnerRadius,
                          CentreColor, InnerColor, InnerColor);
  for (int32 Band = 1; Band < UE_ARRAY_COUNT(ImpactRimBands); ++Band)
  {
   const float OuterRadius = Radius * ImpactRimBands[Band].RadiusFraction;
   const FLinearColor OuterColor = FLinearColor::White.CopyWithNewOpacity(ImpactRimBands[Band].Opacity);
   AddThrowPreviewQuad(Triangles, Centre + PreviousDirection * InnerRadius, Centre + Direction * InnerRadius,
                        Centre + PreviousDirection * OuterRadius, Centre + Direction * OuterRadius, InnerColor, OuterColor);
   InnerRadius = OuterRadius;
   InnerColor = OuterColor;
  }
  PreviousDirection = Direction;
 }
}
}

void UBBSBFieldActionComponent::DrawCarryThrowPreview(AHUD* HUD, UCanvas* Canvas) const
{
 const auto* Object = PreparedCarryThrow();
 const auto* PC = HUD ? HUD->GetOwningPlayerController() : nullptr;
 if (!Object || !PC || !Canvas || !Canvas->Canvas) return;

 const FBBSBCarryThrowPreview Preview = Object->BuildForwardThrowPreview();
 if (Preview.Points.IsEmpty()) return;

 TArray<FCarryThrowScreenPoint, TInlineAllocator<FBBSBCarryThrowPreview::SegmentCount + 1>> Screen;
 for (int32 Index = 0; Index < Preview.Points.Num(); ++Index)
 {
  FVector2D Point;
  if (!PC->ProjectWorldLocationToScreen(Preview.Points[Index], Point, true)) break;
  // Keep the profile tied to the original flight even when a sweep cuts the path short.
  const FCarryThrowScreenPoint Sample{Point, Preview.ProgressAt(Index)};
  if (Screen.IsEmpty() || FVector2D::DistSquared(Screen.Last().Position, Point) > .16)
   Screen.Add(Sample);
  else if (Index == Preview.Points.Num() - 1)
   Screen.Last() = Sample;
 }

 const float Scale = FMath::Clamp(Canvas->SizeX / 1280.f, .7f, 1.5f);
 TArray<FCanvasUVTri> Triangles;
 Triangles.Reserve(FMath::Max(0, Screen.Num() - 1) * 6 + 4 + (Preview.bEndsAtHit ? ImpactTriangleCount : 0));
 if (Screen.Num() >= 2) AddThrowPreviewRibbon(Triangles, Screen, Scale);

 FVector2D Centre;
 const FVector EndPoint = Preview.Points.Last();
 if (Preview.bEndsAtHit && PC->ProjectWorldLocationToScreen(EndPoint, Centre, true))
 {
  FVector ViewLocation;
  FRotator ViewRotation;
  PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
  FVector2D Rim;
  float Radius = 9.f * Scale;
  const FVector RadiusOffset = ViewRotation.RotateVector(FVector::RightVector) * 22.f;
  if (PC->ProjectWorldLocationToScreen(EndPoint + RadiusOffset, Rim, true))
   Radius = FMath::Clamp(float(FVector2D::Distance(Centre, Rim)), 7.f * Scale, 17.f * Scale);
  AddThrowPreviewImpact(Triangles, Centre, Radius);
 }

 if (Triangles.IsEmpty()) return;
 FCanvasTriangleItem PreviewMesh(Triangles, GWhiteTexture);
 PreviewMesh.BlendMode = SE_BLEND_Translucent;
 // Higher sort keys draw first, behind the interaction hints and the rest of the HUD.
 FCanvas& DrawCanvas = *Canvas->Canvas;
 DrawCanvas.PushDepthSortKey(DrawCanvas.TopDepthSortKey() + 1);
 Canvas->DrawItem(PreviewMesh);
 DrawCanvas.PopDepthSortKey();
}


void UBBSBFieldActionComponent::DrawContextAim(AHUD* HUD,UCanvas* Canvas) const
{
 if(!HUD || !Canvas || AimPresentation==EBBSBAimPresentation::Hidden || IsSurfaceAimLocked()) return;
 if(const auto* Combat=Character ? Character->FindComponentByClass<UBBSBCombatComponent>():nullptr;Combat && Combat->HasTargetLock()) return;
 const auto* PC=Character ? Cast<APlayerController>(Character->GetController()):nullptr;
 if(!PC) return;
 float X=Canvas->SizeX*.5f,Y=Canvas->SizeY*.5f;
 if(BBSBGamepad::UsesMouseAim(PC)) PC->GetMousePosition(X,Y);
 const float S=FMath::Clamp(Canvas->SizeX/1280.f,.7f,1.4f);
 const FLinearColor Shade(.055f,.04f,.075f,.98f);
 TArray<BBSBOutlinedPaths::FPath> Paths;
 auto Path=[&](TArray<FVector2D> Points,bool Closed=false)
 { BBSBOutlinedPaths::FPath P;P.Points=MoveTemp(Points);P.Color=AimPresentationColor;P.Width=2.5f*S;P.Border=2.f*S;P.bClosed=Closed;Paths.Add(MoveTemp(P)); };
 auto Line=[&](FVector2D A,FVector2D B) { Path({A,B}); };
 const FVector2D Center(X,Y);
 if(AimPresentation==EBBSBAimPresentation::Diamond)
 { const float R=8.f*S;Path({Center+FVector2D(0,-R),Center+FVector2D(R,0),Center+FVector2D(0,R),Center+FVector2D(-R,0)},true); }
 else if(AimPresentation==EBBSBAimPresentation::Interactive)
 {
  TArray<FVector2D> Ring;for(int32 I=0;I<48;++I) { const float A=2*PI*I/48.f;Ring.Add(Center+FVector2D(FMath::Cos(A),FMath::Sin(A))*8.f*S); }Path(MoveTemp(Ring),true);
 }
 else
 {
  const float Gap=(AimPresentation==EBBSBAimPresentation::Air ? 7.f:2.f)*S;
  const float End=Gap+5.f*S;
  Line(Center+FVector2D(-End,0),Center+FVector2D(-Gap,0));Line(Center+FVector2D(Gap,0),Center+FVector2D(End,0));
  Line(Center+FVector2D(0,-End),Center+FVector2D(0,-Gap));Line(Center+FVector2D(0,Gap),Center+FVector2D(0,End));
 }
 BBSBOutlinedPaths::Draw(Canvas,Paths,Shade);
}
