#include "Hunting/BBSBHunting.h"
#include "Input/BBSBGamepad.h"
#include "Hunting/BBSBFieldLoot.h"
#include "Hunting/BBSBLootPickup.h"
#include "BBSBCharacter.h"
#include "Caravan/BBSBCaravan.h"
#include "Caravan/BBSBBunniarAnimation.h"
#include "Character/BBSBTraversal.h"
#include "Combat/BBSBCombat.h"
#include "Combat/BBSBCombatVisuals.h"
#include "Field/BBSBFieldActions.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

bool UBBSBHuntingComponent::TryBeginCollection(bool bFromAimFollow)
{
 if(!Player || !Player->FieldActions || Player->FieldActions->InteractionEquipment()!=Player->FieldActions->BunniarEquipment)return false;
 FVector Point;
 const int32 Id=TraceCollectionHit(Point);
 if(Id==INDEX_NONE)return false;
 const auto* Buddy=Cast<ABBSBBunniarCompanion>(Player->FieldActions->BunniarEquipment);
 if(!Buddy || !LootVisible(Point,Buddy->Visual->Bounds.Origin))return false;
 const bool FollowingOwnCommand=bFromAimFollow && Buddy && Buddy->bAimFollowing && Player->FieldActions->IsGestureChannelHeld(0) &&
  !Player->FieldActions->bEquipmentInputBlocked && !Player->FieldActions->IsDodging() && !Player->Traversal->IsWireTraversalActive() && !Player->Traversal->IsParkourActive();
 if(Player->Combat->bDead || Player->Combat->IsStageLocked() || (!FollowingOwnCommand && Player->FieldActions->IsEquipmentActionBusy()))return true;
 bCollectionHeld=true;bVacuuming=false;bBuddyLootReturning=false;
 CollectionStartedAt=GetWorld()->GetTimeSeconds();NextVacuumScanAt=CollectionStartedAt;
 VacuumPoint=Point;VacuumNormal=FVector::UpVector;
 Collect(Id);return true;
}
void UBBSBHuntingComponent::StopCollection()
{
 const bool WasActive=bCollectionHeld || bVacuuming,WasQuick=bQuickCollection;
 if((bVacuuming || WasQuick) && Player)
  if(auto* Buddy=Cast<ABBSBBunniarCompanion>(Player->FieldActions->BunniarEquipment);IsValid(Buddy))
  { bBuddyLootReturning=true;BuddyLootReturnFrom=Buddy->GetActorTransform();BuddyLootReturnAt=GetWorld()->GetTimeSeconds(); }
 bCollectionHeld=bVacuuming=bQuickCollection=bQuickInputHeld=bQuickSuctionPending=false;QuickPendingLoot=INDEX_NONE;SetVacuumVisible(false);
 if(WasActive && !WasQuick && Player && Player->FieldActions)Player->FieldActions->CancelLootGesture();
}
int32 UBBSBHuntingComponent::TraceCollectionHit(FVector& Point) const
{
 const auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this);
 const auto* Actions=Player ? Player->FieldActions.Get():nullptr;
 FVector Eye,Direction;
 if(!FieldLoot || !Actions || !Actions->TargetingAimRay(Eye,Direction))return INDEX_NONE;
 FCollisionQueryParams Query(SCENE_QUERY_STAT(BBSBQuickLootAim),true,Player);
 Query.AddIgnoredActor(Actions->BunniarEquipment);
 for(TActorIterator<ABBSBInkProjectile> It(GetWorld());It;++It)Query.AddIgnoredActor(*It);
 float Best=MAX_flt;
 return FieldLoot->FindPickup(Eye,Direction,Eye,Player->GetActorLocation()+FVector(0,0,10),
  Actions->WeaponReach,0.f,0.f,true,Query,Best,Point);
}
bool UBBSBHuntingComponent::CanAimAtLoot(int32 LootId) const
{
 if(LootId==INDEX_NONE || IsBunniarBusyForCollection() || !Player->FieldActions->IsBunniarControlActive())return false;
 FVector Point;
 return TraceCollectionHit(Point)==LootId;
}

bool UBBSBHuntingComponent::IsBunniarBusyForCollection() const
{
 if(!Player || !Player->FieldActions || !Player->Traversal)return true;
 const auto* A=Player->FieldActions.Get();const auto* Buddy=Cast<ABBSBBunniarCompanion>(A->BunniarEquipment);
 return !Buddy || !A->bBunniarAvailable || bCollectionHeld || A->bBunniarZoomHeld || Buddy->bGliding || Buddy->bSurfaceAttached || Buddy->bAirHovering ||
  Player->Traversal->IsWireTraversalActive() || Player->Traversal->IsBunniarTraversalActive() ||
  (A->IsBunniarControlActive() && (A->IsGestureChannelHeld(0) || A->IsGestureChannelHeld(1)));
}
bool UBBSBHuntingComponent::TryBeginQuickCollection(int32 LootId)
{
 if(LootId!=INDEX_NONE)return BeginQuickCollection(LootId);
 if(!Player || Player->Combat->bDead || bQuickSuctionPending || (IsBunniarBusyForCollection() && !Player->Traversal->bGliding))return false;
 // An empty tap is only input intent. It owns no Bunniar animation, return,
 // equipment action or glide state until the actual hold threshold is reached.
 bQuickSuctionPending=bQuickInputHeld=true;QuickInputStartedAt=GetWorld()->GetTimeSeconds();return true;
}
void UBBSBHuntingComponent::TickQuickCollectionIntent()
{
 if(!bQuickSuctionPending)return;
 const auto* PC=Player ? Cast<APlayerController>(Player->GetController()):nullptr;
 if(!PC || !bQuickInputHeld || !BBSBGamepad::IsHeld(PC,EKeys::F,BBSBGamepad::Interact)) { bQuickSuctionPending=bQuickInputHeld=false;return; }
 if(GetWorld()->GetTimeSeconds()-QuickInputStartedAt<VacuumHoldSeconds)return;
 bQuickSuctionPending=false;if(!BeginQuickCollection(INDEX_NONE,true))bQuickInputHeld=false;
}
bool UBBSBHuntingComponent::BeginQuickCollection(int32 LootId,bool FromHold)
{
 if(Player && Player->Traversal && Player->Traversal->bGliding)
  if(!Player->Traversal->PrepareSurfaceAttachment(true))return false;
 const auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this);
 const auto* Loot=FieldLoot ? FieldLoot->Find(LootId):nullptr;
 if(!Player || Player->Combat->bDead || IsBunniarBusyForCollection() || (LootId!=INDEX_NONE && (!Loot || !Loot->IsAvailable())))return false;
 auto* Buddy=Player->FieldActions->BunniarEquipment.Get();
 if(Loot && (FVector::DistSquared(Loot->Location,Player->GetActorLocation())>FMath::Square(Player->FieldActions->WeaponReach) || !LootVisible(Loot->Location,Buddy->GetActorLocation())))return false;
 bCollectionHeld=bQuickCollection=bQuickInputHeld=true;bVacuuming=bBuddyLootReturning=false;
 CollectionStartedAt=GetWorld()->GetTimeSeconds()-(FromHold ? VacuumHoldSeconds:0);NextVacuumScanAt=CollectionStartedAt;
 VacuumPoint=Loot ? Loot->Location:Buddy->GetActorLocation()-FVector::UpVector*55;VacuumNormal=FVector::UpVector;QuickTravelFrom=Buddy->GetActorTransform();
 QuickPendingLoot=LootId;
 if(Loot)Collect(LootId);
 return true;
}
void UBBSBHuntingComponent::QuickCollectDown()
{ if(Player && Player->FieldActions)Player->FieldActions->QuickBunniarDown(); }
void UBBSBHuntingComponent::QuickCollectUp()
{ if(bQuickSuctionPending) { bQuickSuctionPending=bQuickInputHeld=false;return; }if(bQuickCollection)bQuickInputHeld=false;else if(Player && Player->FieldActions)Player->FieldActions->QuickBunniarUp(); }
void UBBSBHuntingComponent::TickQuickCollection(float DT)
{
 auto* Buddy=Cast<ABBSBBunniarCompanion>(Player->FieldActions->BunniarEquipment);
 if(!Buddy || Buddy->bGliding || Buddy->bSurfaceAttached || Buddy->bAirHovering || Player->Traversal->IsWireTraversalActive()) { StopCollection();return; }
 if(QuickPendingLoot!=INDEX_NONE)
 {
  if(const auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this))
   if(const auto* Loot=FieldLoot->Find(QuickPendingLoot);Loot && Loot->IsAvailable())VacuumPoint=Loot->Location;
  if(GetWorld()->GetTimeSeconds()-CollectionStartedAt<QuickTravelSeconds)return;
  QuickPendingLoot=INDEX_NONE;
 }
 if(!bQuickInputHeld || !BBSBGamepad::IsHeld(Cast<APlayerController>(Player->GetController()),EKeys::F,BBSBGamepad::Interact)) { StopCollection();return; }
 UpdateVacuum(DT);
}
int32 UBBSBHuntingComponent::CollectLoot(ABBSBLootPickup* Loot)
{
 return IsValid(Loot) ? Collect(Loot->FieldLootId()):0;
}

int32 UBBSBHuntingComponent::Collect(int32 LootId)
{
 auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this);
 const auto* Loot=FieldLoot ? FieldLoot->Find(LootId):nullptr;
 if(!Loot || !Loot->IsAvailable())return 0;
 auto* Item=Loot->Entry.Item.Get();
 const int32 Quantity=Loot->Entry.Quantity;
 int32 Accepted=0;
 if(Item->IsFieldResource())
 {
  const int64 Amount=int64(Quantity)*FMath::Max(1,Item->ResourceValue);
  const bool bGranted=Item->RewardResource==EBBSBRewardResource::Ecstatic ? CollectEcstatic(Amount,!Loot->bConcertoReward):AddNotes(Amount);
  if(bGranted)Accepted=Quantity;
 }
 else Accepted=Item->EquipmentKind==EBBSBItemEquipmentKind::Weapon ? (AddWeaponEntry(Loot->Entry) ? 1:0):AddItem(Item,Quantity);
 if(Accepted>0)FieldLoot->Consume(LootId,Accepted,this);
 if(Accepted<Quantity && !Item->IsFieldResource())NotifyBagFull();
 return Accepted;
}
void UBBSBHuntingComponent::NotifyBagFull()
{
 const double Now=GetWorld()->GetTimeSeconds();
 if(Now-LastFullNoticeAt<=1.)return;
 LastFullNoticeAt=Now;StatusNotice=TEXT("가방이 가득 찼어요");StatusUntil=Now+2.;
}
bool UBBSBHuntingComponent::ResolveVacuumAim(FVector& Point,FVector& Normal) const
{
 auto* Actions=Player ? Player->FieldActions.Get():nullptr;if(!Actions)return false;
 FVector Eye,Direction;if(!Actions->CursorAimRay(Eye,Direction))return false;
 const double Reach=FMath::Max(50.f,Actions->WeaponReach);const FVector Offset=Eye-Player->GetActorLocation();
 const double B=FVector::DotProduct(Offset,Direction),D=B*B-Offset.SizeSquared()+Reach*Reach;
 const double Distance=FMath::Max(0.,-B+(D>=0 ? FMath::Sqrt(D):0.));
 Point=Eye+Direction*Distance;Normal=-Direction;
 FCollisionQueryParams Query(SCENE_QUERY_STAT(BBSBLootVacuumAim),true,Player);Query.AddIgnoredActor(Actions->BunniarEquipment);
 for(TActorIterator<ABBSBInkProjectile> It(GetWorld());It;++It)Query.AddIgnoredActor(*It);
 FHitResult Hit;
 if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,Point,ECC_Visibility,Query))
 { Point=Hit.ImpactPoint;Normal=Hit.ImpactNormal; }
 return true;
}
bool UBBSBHuntingComponent::LootVisible(const FVector& Location,const FVector& From) const
{
 FCollisionQueryParams Query(SCENE_QUERY_STAT(BBSBLootVacuumCover),true,Player);
 FHitResult Hit;
 return !GetWorld()->LineTraceSingleByObjectType(Hit,From,Location,BBSBCombatVisuals::GeometryTypes(),Query);
}
void UBBSBHuntingComponent::UpdateVacuum(float DT)
{
 const double Now=GetWorld()->GetTimeSeconds();
 if(!bVacuuming && Now-CollectionStartedAt<VacuumHoldSeconds)return;
 bVacuuming=true;
 if(bQuickCollection && Player->Combat->HasTargetLock())
 {
  // Preserve the ordinary funnel-to-mouth relationship. The existing suction
  // volume travels with Bunniar itself instead of becoming a player-centred area.
  if(const auto* Buddy=Player->FieldActions->BunniarEquipment.Get())
  { VacuumNormal=FVector::UpVector;VacuumPoint=Buddy->GetActorLocation()-VacuumNormal*78.f; }
 }
 else ResolveVacuumAim(VacuumPoint,VacuumNormal);
 UpdateVacuumVisual();
 if(Now<NextVacuumScanAt)return;NextVacuumScanAt=Now+FMath::Max(.04f,VacuumScanSeconds);
 const float Radius=FMath::Clamp(VacuumRadius,50.f,600.f),Reach=FMath::Max(50.f,Player->FieldActions->WeaponReach);
 const FVector Origin=VacuumPoint+VacuumNormal*24.f;
 const auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this);
 if(!FieldLoot)return;
 TArray<int32,TInlineAllocator<32>> Candidates;
 for(const auto& Entry:FieldLoot->GetDrops())
 {
  const auto& Loot=Entry.Value;
  if(!Loot.IsAvailable() || FVector::DistSquared(Loot.Location,VacuumPoint)>FMath::Square(Radius) ||
    FVector::DistSquared(Loot.Location,Player->GetActorLocation())>FMath::Square(Reach))continue;
  if(LootVisible(Loot.Location,Origin))Candidates.Add(Entry.Key);
 }
 for(const int32 Id:Candidates)Collect(Id);
}
FVector UBBSBHuntingComponent::CollectionMouth() const
{
 if(Player && Player->GetMesh() && Player->GetMesh()->DoesSocketExist(TEXT("spine_03")))return Player->GetMesh()->GetSocketLocation(TEXT("spine_03"));
 return Player ? Player->GetActorLocation()+FVector::UpVector*30:VacuumPoint;
}
void UBBSBHuntingComponent::SetVacuumVisible(bool Visible)
{ for(auto Ribbon:VacuumRibbons)if(Ribbon)Ribbon->SetVisibility(Visible); }
void UBBSBHuntingComponent::UpdateVacuumVisual()
{
 if(!Player)return;
 if(!VacuumRoot)
 {
  VacuumRoot=NewObject<USceneComponent>(Player,TEXT("LootVacuumOrigin"));Player->AddInstanceComponent(VacuumRoot);
  VacuumRoot->SetupAttachment(Player->GetRootComponent());VacuumRoot->RegisterComponent();
  auto* Material=VacuumMaterial.LoadSynchronous();if(!Material)Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/BBSB/VFX/Traversal/M_TraversalWind.M_TraversalWind"));
  if(Material)VacuumMID=UMaterialInstanceDynamic::Create(Material,this);
  if(VacuumMID) { VacuumMID->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.61f,.91f,.78f));VacuumMID->SetScalarParameterValue(TEXT("Density"),.6f); }
  auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
  for(int32 I=0;I<16;++I)
  {
   auto* Ribbon=NewObject<USplineMeshComponent>(Player,*FString::Printf(TEXT("LootVacuumRibbon_%d"),I));Player->AddInstanceComponent(Ribbon);
   Ribbon->SetupAttachment(VacuumRoot);Ribbon->SetMobility(EComponentMobility::Movable);Ribbon->SetStaticMesh(Plane);
   Ribbon->SetForwardAxis(ESplineMeshAxis::X,false);Ribbon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
   Ribbon->SetCastShadow(false);Ribbon->SetCanEverAffectNavigation(false);Ribbon->SetRenderCustomDepth(false);
   if(VacuumMID)Ribbon->SetMaterial(0,VacuumMID);Ribbon->RegisterComponent();VacuumRibbons.Add(Ribbon);
  }
 }
 VacuumRoot->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(VacuumNormal).ToQuat(),VacuumPoint,FVector::OneVector));
 const float Phase=float(GetWorld()->GetTimeSeconds()*7.),Radius=FMath::Clamp(VacuumRadius*.72f,36.f,432.f);
 for(int32 Strand=0;Strand<2;++Strand)for(int32 Segment=0;Segment<8;++Segment)
 {
  auto Point=[&](float U)
  { const float A=Phase+Strand*PI+U*PI*3,R=FMath::Lerp(Radius,12.f,U);return FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,U*72.f); };
  auto Tangent=[&](float U)
  {
   const float A=Phase+Strand*PI+U*PI*3,R=FMath::Lerp(Radius,12.f,U),DR=12.f-Radius;
   return FVector(DR*FMath::Cos(A)-R*PI*3*FMath::Sin(A),DR*FMath::Sin(A)+R*PI*3*FMath::Cos(A),72.f)/8.f;
  };
  const float A=Segment/8.f,B=(Segment+1)/8.f;auto* Ribbon=VacuumRibbons[Strand*8+Segment].Get();
  Ribbon->SetStartAndEnd(Point(A),Tangent(A),Point(B),Tangent(B),false);
  Ribbon->SetStartScale(FVector2D(FMath::Lerp(.08f,.035f,A),1),false);Ribbon->SetEndScale(FVector2D(FMath::Lerp(.08f,.035f,B),1),true);
  Ribbon->SetVisibility(true);
 }
}
bool UBBSBHuntingComponent::TickBuddyPresentation(float DT)
{
 if(!Player || !Player->FieldActions || Player->Combat->bDead) { bBuddyLootReturning=false;return false; }
 auto* Buddy=Cast<ABBSBBunniarCompanion>(Player->FieldActions->BunniarEquipment);
 if(!IsValid(Buddy))return false;
 if(Player->Traversal->IsWireTraversalActive() || Player->Traversal->IsBunniarTraversalActive()) { bBuddyLootReturning=false;return false; }
 if(!bVacuuming && !bQuickCollection && (!bBuddyLootReturning || Buddy->bSurfaceAttached || Buddy->bAirHovering || Buddy->bGliding))
 { bBuddyLootReturning=false;return false; }
 const FVector Face=Buddy->AnimationSet ? Buddy->AnimationSet->FaceDirection.GetSafeNormal():FVector::RightVector;
 const FQuat Model=FRotationMatrix::MakeFromXZ(Buddy->Visual->GetRelativeTransform().TransformVectorNoScale(Face),Buddy->Visual->GetRelativeTransform().TransformVectorNoScale(FVector::UpVector)).ToQuat();
 const float Scale=Buddy->AnimationSet ? (Buddy->bEquipped ? Buddy->AnimationSet->EquippedScale:Buddy->AnimationSet->CompanionScale):.12f;
 FVector Eye;FRotator View;Cast<APlayerController>(Player->GetController())->GetPlayerViewPoint(Eye,View);
 if(bQuickCollection && !bVacuuming)
 {
  if(QuickTravelSeconds<=0)return false;
  const float T=FMath::Clamp(float((GetWorld()->GetTimeSeconds()-CollectionStartedAt)/QuickTravelSeconds),0.f,1.f),Alpha=1-FMath::Pow(1-T,3.f);
  const FVector Goal=VacuumPoint+FVector::UpVector*55.f;const FQuat Facing=FRotationMatrix::MakeFromXZ((Eye-Goal).GetSafeNormal(),FVector::UpVector).ToQuat()*Model.Inverse();
  Buddy->SetActorScale3D(FMath::Lerp(QuickTravelFrom.GetScale3D(),FVector(Scale),Alpha));
  Buddy->MoveSurfaceTravel(FMath::Lerp(QuickTravelFrom.GetLocation(),Goal,Alpha),FQuat::Slerp(QuickTravelFrom.GetRotation(),Facing,Alpha));return true;
 }
 if(bVacuuming)
 {
  const float Phase=float((GetWorld()->GetTimeSeconds()-CollectionStartedAt)*2*PI/FMath::Max(.5f,BuddyVacuumOrbitSeconds));
  const FVector Goal=(bQuickCollection && Player->Combat->HasTargetLock()) ? Player->GetActorLocation()+FVector(FMath::Cos(Phase)*BuddyVacuumOrbitRadius,FMath::Sin(Phase)*BuddyVacuumOrbitRadius,35.f):VacuumPoint+VacuumNormal*78.f;
  const FQuat Facing=FRotationMatrix::MakeFromXZ((Eye-Goal).GetSafeNormal(),FVector::UpVector).ToQuat();
  const FQuat Spin(FVector::ForwardVector,float(GetWorld()->GetTimeSeconds()*5.));
  Buddy->SetActorScale3D(FVector(Scale));
  Buddy->MoveSurfaceTravel(FMath::VInterpTo(Buddy->GetActorLocation(),Goal,DT,14.f),(Facing*Spin*Model.Inverse()).GetNormalized());
 }
 else
 {
  const float T=FMath::Clamp(float((GetWorld()->GetTimeSeconds()-BuddyLootReturnAt)/FMath::Max(.1f,Buddy->ReturnTravelSeconds)),0.f,1.f),A=T*T*(3-2*T);
  const FRotator Yaw(0,Player->GetControlRotation().Yaw,0);
  const FVector Home=Buddy->bEquipped ? Player->FieldActions->FieldEquipmentRestTransform().GetLocation():Player->GetActorLocation()+Yaw.RotateVector(FVector(-40,-65,25));
  const auto* PC=Cast<APlayerController>(Player->GetController());const FVector Aim=Player->FieldActions->VisualAimPoint();const FQuat Facing=FRotationMatrix::MakeFromXZ((bInventoryOpen || (PC && PC->bShowMouseCursor)) ? Player->GetActorForwardVector():(Aim-Home).GetSafeNormal(),FVector::UpVector).ToQuat()*Model.Inverse();
  Buddy->SetActorLocation(FMath::Lerp(BuddyLootReturnFrom.GetLocation(),Home,A));
  Buddy->SetActorRotation(FQuat::Slerp(BuddyLootReturnFrom.GetRotation(),Facing,A));Buddy->SetActorScale3D(FMath::Lerp(BuddyLootReturnFrom.GetScale3D(),FVector(Scale),A));
  if(T>=1)bBuddyLootReturning=false;
 }
 return true;
}
