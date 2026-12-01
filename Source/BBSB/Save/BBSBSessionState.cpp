#include "Save/BBSBSession.h"
#include "World/BBSBPlacement.h"
#include "UI/BBSBGuides.h"
#include "BBSBCharacter.h"
#include "Hunting/BBSBHunting.h"
#include "Hunting/BBSBFieldLoot.h"
#include "Character/BBSBTraversal.h"
#include "Character/BBSBRespawn.h"
#include "Field/BBSBFieldActions.h"
#include "Combat/BBSBCombat.h"
#include "Combat/BBSBSequentialEncounter.h"
#include "Interaction/BBSBInteraction.h"
#include "Interaction/BBSBClimbable.h"
#include "Interaction/BBSBLootChest.h"
#include "Caravan/BBSBCaravan.h"
#include "Stage01/BBSBStage01.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

namespace
{
 FString ActorKey(const AActor* A) { return A ? A->GetPathName(A->GetWorld()):FString(); }
 AActor* ResolveActor(UWorld* W,const FString& Key)
 {
  if(Key.IsEmpty())return nullptr;for(TActorIterator<AActor> It(W);It;++It)if(ActorKey(*It)==Key)return *It;return nullptr;
 }
 FVector Rounded(FVector V,float Grid=1.f) { return FVector(FMath::GridSnap(V.X,Grid),FMath::GridSnap(V.Y,Grid),FMath::GridSnap(V.Z,Grid)); }
 FTransform Rounded(FTransform T)
 {
  T.SetLocation(Rounded(T.GetLocation()));FRotator R=T.Rotator();R.Pitch=FMath::GridSnap(R.Pitch,.1);R.Yaw=FMath::GridSnap(R.Yaw,.1);R.Roll=FMath::GridSnap(R.Roll,.1);T.SetRotation(R.Quaternion());return T;
 }
}
UBBSBSessionSave* UBBSBSessionSubsystem::Capture() const
{
 auto* P=Player.Get();if(!P || !P->Hunting->bHuntingInitialized || P->Combat->bDead || P->Respawn->IsSequenceActive())return nullptr;
 auto* S=NewObject<UBBSBSessionSave>();auto* T=P->Traversal.Get();auto* Move=P->GetCharacterMovement();
 S->MapPackage=FPackageName::GetLongPackagePath(GetWorld()->GetOutermost()->GetName())+TEXT("/")+UGameplayStatics::GetCurrentLevelName(GetWorld(),true);
 S->PlayerTransform=Rounded(P->GetActorTransform());S->ViewRotation=P->GetControlRotation().GetDenormalized();
 S->ViewRotation.Pitch=FMath::GridSnap(S->ViewRotation.Pitch,.1);S->ViewRotation.Yaw=FMath::GridSnap(S->ViewRotation.Yaw,.1);S->ViewRotation.Roll=0;
 S->Velocity=Rounded(Move->Velocity);S->Health=FMath::GridSnap(P->Combat->Health,.1f);S->bAirJumpUsed=T->bAirJumpUsed;
 S->WireCharges=T->WireCharges;S->WireRecharge=FMath::GridSnap(T->WireRechargeProgress,.001f);S->bWireRechargeArmed=T->bWireRechargeArmed;
 if(const auto* B=Cast<ABBSBBunniarCompanion>(P->FieldActions->BunniarEquipment))S->bBunniarOpeningRest=B->bOpeningRest;
 UGameplayStatics::SaveGameToMemory(P->Hunting->CaptureProfile(),S->Inventory);
 for(TActorIterator<ABBSBStage01Director> It(GetWorld());It;++It)
 {
  auto* D=*It;auto* Story=NewObject<UBBSBStage01Save>();Story->Phase=D->Phase;Story->Solved=D->Solved;Story->Quieted=D->Quieted;Story->Tea=D->Tea;Story->bRewardGranted=D->bRewardGranted;
  UGameplayStatics::SaveGameToMemory(Story,S->Story);S->StoryTool=D->ToolInstance;S->bTutorialLoadoutEnforced=D->bEnforceTutorialLoadout;break;
 }
 S->Movement=Move->IsMovingOnGround() ? EBBSBSavedMovement::Ground:EBBSBSavedMovement::Falling;
 if(T->bGliding)S->Movement=EBBSBSavedMovement::Glide;
 if(T->IsOnLadder())
 {
  S->Movement=EBBSBSavedMovement::Ladder;S->SurfaceActor=ActorKey(T->LadderSource);S->LadderBottom=T->LadderBottom;S->LadderTop=T->LadderTop;S->LadderExit=T->LadderExit;S->SurfaceNormal=T->LadderOut;S->LadderRungSpacing=T->LadderRungSpacing;
 }
 else if(T->ParkourMode==EBBSBParkourMode::WallSlide || T->ParkourMode==EBBSBParkourMode::LedgeHang)
 {
  S->Movement=T->ParkourMode==EBBSBParkourMode::WallSlide ? EBBSBSavedMovement::WallSlide:EBBSBSavedMovement::LedgeHang;
  if(auto* Part=T->ParkourSurface.Get()) { S->SurfaceActor=ActorKey(Part->GetOwner());S->SurfaceComponent=Part->GetName(); }
  S->SurfacePoint=T->LedgePoint;S->SurfaceNormal=T->LedgeNormal;
  if(auto* Part=T->ParkourSurface.Get())S->LedgeStand=Part->GetComponentTransform().TransformPosition(T->LedgeLocalStand);
  S->LedgeTopNormal=T->LedgeTopNormal;
 }
 for(TActorIterator<AActor> It(GetWorld());It;++It)
 {
  auto* A=*It;FBBSBSessionActor R;R.Path=ActorKey(A);R.Transform=Rounded(A->GetActorTransform());
  if(auto* D=Cast<ABBSBStage01Device>(A)) { R.Kind=1;R.Value=FMath::GridSnap(D->Painted,.001f);R.bFlag=D->bSolved; }
  else if(auto* E=Cast<ABBSBInkEnemy>(A))
  {
   if(E->SequentialEncounter)continue;
   R.Kind=2;R.Value=FMath::GridSnap(E->Health,.1f);R.bFlag=E->bDefeated;
   if(const auto* Singer=Cast<ABBSBStage01Singer>(E);Singer && Singer->UsesCarryBody())
   {
    auto* Body=Singer->CarryBody.Get();
    R.bHasCarryPose=true;R.CarryPose=Rounded(Body->GetComponentTransform());R.bSimulating=Body->IsSimulatingPhysics() || Singer->GetCarryMotion()->IsCarried();
    if(Body->IsSimulatingPhysics()) { R.Velocity=Rounded(Body->GetPhysicsLinearVelocity());R.AngularVelocity=Rounded(Body->GetPhysicsAngularVelocityInDegrees()); }
   }
  }
  else if(auto* C=Cast<ABBSBCarryObject>(A))
  {
   R.Kind=3;R.Value=FMath::GridSnap(C->Health,.1f);R.bFlag=C->bBroken;R.bSimulating=C->Body->IsSimulatingPhysics() || C->bCarried;
   if(!C->bCarried) { R.Velocity=Rounded(C->Body->GetPhysicsLinearVelocity());R.AngularVelocity=Rounded(C->Body->GetPhysicsAngularVelocityInDegrees()); }
  }
  else if(const auto* Chest=Cast<ABBSBLootChest>(A))
  {
   if(Chest->GetClaimedRewards().IsEmpty())continue;
   R.Kind=4;R.ChestClaims=Chest->GetClaimedRewards();
  }

  else continue;
  S->Actors.Add(R);
 }
 if(const auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this))
  for(const auto& Entry:FieldLoot->GetDrops())
   if(Entry.Value.IsAvailable())
   {
    const auto& Drop=Entry.Value;
    FBBSBSessionLoot Loot;Loot.Entry=Drop.Entry;Loot.Location=Rounded(Drop.Location);Loot.bConcertoReward=Drop.bConcertoReward;S->Loot.Add(Loot);
   }
 for(TActorIterator<ABBSBSequentialEncounter> It(GetWorld());It;++It)S->Encounters.Add(It->CaptureState());
 S->Encounters.Sort([](const auto& A,const auto& B){return A.Path<B.Path;});
 if(const auto* G=UBBSBGuideSubsystem::Get(this)) { S->SeenGuides=G->SeenGuides;S->bLearnedMove=G->bLearnedMove;S->bLearnedLook=G->bLearnedLook; }
 S->Actors.Sort([](const auto& A,const auto& B){return A.Path<B.Path;});
 S->Loot.Sort([](const auto& A,const auto& B){const FString X=A.Entry.Item ? A.Entry.Item->GetPathName():FString(),Y=B.Entry.Item ? B.Entry.Item->GetPathName():FString();return X==Y ? A.Location.X<B.Location.X:X<Y;});
 return S;
}
bool UBBSBSessionSubsystem::Restore(UBBSBSessionSave* S)
{
 auto* P=Player.Get();if(!P || !S || !S->IsValidRecord())return false;
 const FString Map=FPackageName::GetLongPackagePath(GetWorld()->GetOutermost()->GetName())+TEXT("/")+UGameplayStatics::GetCurrentLevelName(GetWorld(),true);
 if(S->MapPackage!=Map)return false;
 TGuardValue<bool> ApplyingGuard(bApplying,true);
 auto* Profile=Cast<UBBSBHuntingSave>(UGameplayStatics::LoadGameFromMemory(S->Inventory));
 auto* Story=S->Story.IsEmpty() ? nullptr:Cast<UBBSBStage01Save>(UGameplayStatics::LoadGameFromMemory(S->Story));
 if(!Profile || (!S->Story.IsEmpty() && (!Story || Story->Version!=1)))return false;
 auto* T=P->Traversal.Get();auto* Move=P->GetCharacterMovement();P->Interaction->EndDialogue();T->CancelWireRecall();T->DropParkour();T->EndGlide();P->FieldActions->ResetActionState();
 if(auto* B=Cast<ABBSBBunniarCompanion>(P->FieldActions->BunniarEquipment))B->ReleaseSurface();
 if(!P->Hunting->ApplyProfile(Profile))return false;
 if(auto* G=UBBSBGuideSubsystem::Get(this)) { G->CloseGuide();G->SeenGuides=S->SeenGuides;G->bLearnedMove=S->bLearnedMove;G->bLearnedLook=S->bLearnedLook; }
 if(Story)for(TActorIterator<ABBSBStage01Director> It(GetWorld());It;++It)
 {
  auto* D=*It;D->Phase=Story->Phase;D->Solved=Story->Solved;D->Quieted=Story->Quieted;D->Tea=Story->Tea;D->bRewardGranted=Story->bRewardGranted;D->bEnforceTutorialLoadout=S->bTutorialLoadoutEnforced;
  D->ApplyProgress();D->RestoreToolSelection(S->StoryTool);
 }
 for(const auto& R:S->Actors)
 {
  auto* A=ResolveActor(GetWorld(),R.Path);if(!A || R.Transform.ContainsNaN() || !FMath::IsFinite(R.Value))continue;
  if(auto* D=Cast<ABBSBStage01Device>(A);D && R.Kind==1)D->RestoreSessionState(R.Value,R.bFlag);
  else if(auto* E=Cast<ABBSBInkEnemy>(A);E && R.Kind==2)
  {
   E->SetActorTransform(R.Transform,false,nullptr,ETeleportType::TeleportPhysics);
   E->Health=FMath::Clamp(R.Value,0.f,E->MaximumHealth);E->bDefeated=R.bFlag;E->bHuntingRewardsGranted=R.bFlag;
   if(auto* Singer=Cast<ABBSBStage01Singer>(E);Singer && Singer->UsesCarryBody())
   {
    Singer->UpdateDefeatCollision();
    if(R.bHasCarryPose && !R.CarryPose.ContainsNaN() && !R.Velocity.ContainsNaN() && !R.AngularVelocity.ContainsNaN())
     Singer->RestoreCarryPose(R.CarryPose,R.Velocity,R.AngularVelocity,R.bSimulating);
    else Singer->SyncBodyToPlacement();
   }
   else { E->SetActorEnableCollision(!R.bFlag);E->SetActorHiddenInGame(R.bFlag); }
  }
  else if(auto* C=Cast<ABBSBCarryObject>(A);C && R.Kind==3)
  {
   C->Body->SetSimulatePhysics(false);C->SetActorTransform(R.Transform,false,nullptr,ETeleportType::TeleportPhysics);C->Health=FMath::Clamp(R.Value,0.f,C->MaximumHealth);C->bBroken=R.bFlag;C->SetActorHiddenInGame(R.bFlag);C->SetActorEnableCollision(!R.bFlag);
   C->Body->SetSimulatePhysics(R.bSimulating && !R.bFlag);if(C->Body->IsSimulatingPhysics()) { C->Body->SetPhysicsLinearVelocity(R.Velocity);C->Body->SetPhysicsAngularVelocityInDegrees(R.AngularVelocity); }
  }
  else if(auto* Chest=Cast<ABBSBLootChest>(A);Chest && R.Kind==4)Chest->RestoreClaimedRewards(R.ChestClaims);
 }
 // An older record tracked the attached carrier separately from the singer.
 for(TActorIterator<ABBSBStage01Singer> It(GetWorld());It;++It)
 {
  auto* Singer=*It;
  if(!Singer->UsesCarryBody() || Singer->LegacyCarrierSaveKey.IsEmpty())continue;
  const FString Key=ActorKey(Singer);
  const auto* NewPose=S->Actors.FindByPredicate([&](const auto& R) { return R.Kind==2 && R.Path==Key && R.bHasCarryPose; });
  if(NewPose)continue;
  const auto* Legacy=S->Actors.FindByPredicate([&](const auto& R) { return R.Kind==3 && R.Path==Singer->LegacyCarrierSaveKey; });
  if(Legacy && !Legacy->Transform.ContainsNaN() && !Legacy->Velocity.ContainsNaN() && !Legacy->AngularVelocity.ContainsNaN())
   Singer->RestoreCarryPose(Legacy->Transform,Legacy->Velocity,Legacy->AngularVelocity,Legacy->bSimulating);
 }
 if(auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this))
 {
  FieldLoot->Clear();
  for(const auto& R:S->Loot)
   if(R.Entry.Item && R.Entry.Quantity>0 && !R.Location.ContainsNaN())FieldLoot->AddPickup(R.Entry,R.Location,nullptr,R.bConcertoReward);
 }
 Move->StopMovementImmediately();Move->ClearAccumulatedForces();P->Combat->Health=FMath::Clamp(S->Health,1.f,P->Combat->MaximumHealth);
 FVector Position=S->PlayerTransform.GetLocation();FRotator Rotation=S->PlayerTransform.Rotator();
 if(!GetWorld()->FindTeleportSpot(P,Position,Rotation)) { Position=P->Respawn->RespawnTransform().GetLocation();Rotation=P->GetActorRotation(); }
 P->SetActorLocationAndRotation(Position,Rotation,false,nullptr,ETeleportType::TeleportPhysics);
 if(auto* PC=Cast<APlayerController>(P->GetController()))PC->SetControlRotation(S->ViewRotation);
 P->Hunting->TickEquipmentLoadout();
 if(auto* Buddy=Cast<ABBSBBunniarCompanion>(P->FieldActions->BunniarEquipment))Buddy->SnapToPlayerAfterLoad(*P);
 Move->SetMovementMode(MOVE_Falling);Move->Velocity=S->Velocity;T->ParkourIgnoreUntil=0;bool Restored=true;
 if(S->Movement==EBBSBSavedMovement::Ground)Move->SetMovementMode(MOVE_Walking);
 else if(S->Movement==EBBSBSavedMovement::Glide)Restored=T->BeginGlide(false);
 else if(S->Movement==EBBSBSavedMovement::Ladder)
 {
  auto* Source=ResolveActor(GetWorld(),S->SurfaceActor);T->LadderRungSpacing=FMath::Clamp(S->LadderRungSpacing,20.f,50.f);
  FVector Bottom=S->LadderBottom,Top=S->LadderTop,Exit=S->LadderExit,Normal=S->SurfaceNormal;
  if (const auto* Climbable = IsValid(Source) ? Source->FindComponentByClass<UBBSBClimbable>() : nullptr)
  {
   const FVector OldAxis=S->LadderTop-S->LadderBottom;
   const float Along=OldAxis.IsNearlyZero() ? 0.f:FMath::Clamp(float(FVector::DotProduct(P->GetActorLocation()-S->LadderBottom,OldAxis)/OldAxis.SizeSquared()),0.f,1.f);
   const auto Frame = Climbable->WorldFrame();
   Bottom = Frame.Bottom; Top = Frame.Top; Exit = Frame.Exit; Normal = Frame.Outward;
   if(!Bottom.Equals(S->LadderBottom,1.f) || !Top.Equals(S->LadderTop,1.f))P->SetActorLocation(FMath::Lerp(Bottom,Top,Along),false,nullptr,ETeleportType::TeleportPhysics);
  }
  Restored=T->BeginLadder(Source,Bottom,Top,Exit,Normal);
  if(Restored) { T->bLadderMounting=T->bLadderExiting=T->bLadderStepping=T->bLadderHopping=false;T->LadderStepFrom=T->LadderStepTo=T->LadderDistance;T->ParkourHandAlpha=1;T->ParkourPoseAlpha=1;T->ParkourIgnoreUntil=0; }
 }
 else if(S->Movement==EBBSBSavedMovement::WallSlide || S->Movement==EBBSBSavedMovement::LedgeHang)
 {
  UPrimitiveComponent* Part=nullptr;if(auto* A=ResolveActor(GetWorld(),S->SurfaceActor)) { TArray<UPrimitiveComponent*> Parts;A->GetComponents(Parts);for(auto* C:Parts)if(C->GetName()==S->SurfaceComponent)Part=C; }
  if(S->Movement==EBBSBSavedMovement::WallSlide)Restored=T->BeginWallSlide(S->SurfacePoint,S->SurfaceNormal,Part);
  else if(Part)
  {
   UBBSBTraversalComponent::FLedgeCandidate L;L.Surface=Part;L.Point=S->SurfacePoint;L.Normal=S->SurfaceNormal;L.Hang=Position;L.Stand=S->LedgeStand;L.TopNormal=S->LedgeTopNormal;T->BeginLedgeHang(L);
  }
  else Restored=false;
 }
 T->bAirJumpUsed=S->bAirJumpUsed;T->WireCharges=S->WireCharges;T->WireRechargeProgress=FMath::Clamp(S->WireRecharge,0.f,1.f);T->bWireRechargeArmed=S->bWireRechargeArmed;
 if(!T->IsOnLadder() && !T->IsParkourActive())Move->Velocity=S->Velocity;
 for(TActorIterator<ABBSBSequentialEncounter> It(GetWorld());It;++It)
 { const auto* R=S->Encounters.FindByPredicate([&](const auto& E){return E.Path==ActorKey(*It);});if(R)It->RestoreState(*R);else It->ResetEncounter(); }
 if(!Restored) { T->CancelParkour();Move->SetMovementMode(MOVE_Falling);Move->Velocity=S->Velocity;StatusText=TEXT("자세를 유지할 수 없어 안전하게 공중 상태로 돌아왔어요."); }
 return true;
}
