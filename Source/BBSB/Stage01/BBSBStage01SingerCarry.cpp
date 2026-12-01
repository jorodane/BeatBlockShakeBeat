#include "Stage01/BBSBStage01.h"

#include "BBSBCharacter.h"
#include "Caravan/BBSBCaravan.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Interaction/BBSBInteractable.h"
#include "Kismet/GameplayStatics.h"

bool ABBSBStage01Singer::UsesCarryBody() const
{
 return Voice!=EBBSBStage01Voice::Captain && (bCarryEnabled || bSpawnCarrierIfMissing || IsValid(Carrier));
}

FBBSBCarryMotion* ABBSBStage01Singer::GetCarryMotion() const
{
 return UsesCarryBody() ? CarryMotion.Get():nullptr;
}

void ABBSBStage01Singer::ImportLegacyCarrierSettings()
{
 const auto* Instance=Carrier.Get();
 const bool bHasInstance=IsValid(Instance);
 if(!bHasInstance && !bSpawnCarrierIfMissing)return;
 if(Voice==EBBSBStage01Voice::Captain)
 {
  bSpawnCarrierIfMissing=false;
  CarrierClass=nullptr;
  return;
 }

 const auto* Legacy=bHasInstance ? Instance : CarrierClass ? CarrierClass->GetDefaultObject<ABBSBStage01CarrySinger>() :
  GetDefault<ABBSBStage01CarrySinger>();
#if WITH_EDITOR
 if(!GetWorld() || !GetWorld()->IsGameWorld())
 {
  Modify();
  CarryBody->Modify();
  SingerMesh->Modify();
  GrabSurface->Modify();
 }
#endif
 bCarryEnabled=true;
 CarrySettings=Legacy->CarrySettingsSnapshot();
 CarryMassKg=Legacy->MassKg;
 ThrowGlideDrag=Legacy->ThrowGlideDrag;
 ThrowGlideFallSpeed=Legacy->ThrowGlideFallSpeed;
 ThrowGlideVerticalAcceleration=Legacy->ThrowGlideVerticalAcceleration;
 const FTransform BodyLocal=bHasInstance ? Legacy->Body->GetComponentTransform().GetRelativeTransform(GetActorTransform()) :
  FTransform(FQuat::Identity,FVector::ZeroVector,Legacy->Size/100.f)*CarrierOffset;
 const FTransform VisualLocal=bHasInstance ? Legacy->BunniarMesh->GetComponentTransform().GetRelativeTransform(GetActorTransform()) :
  Legacy->BunniarMesh->GetRelativeTransform()*BodyLocal;
 if(bHasInstance)LegacyCarrierSaveKey=Legacy->GetPathName(GetWorld());

 CarryBody->SetStaticMesh(Legacy->Body->GetStaticMesh());
 CarryBody->SetRelativeTransform(BodyLocal);
 SingerMesh->SetSkeletalMeshAsset(Legacy->BunniarMesh->GetSkeletalMeshAsset());
 SingerMesh->SetRelativeTransform(VisualLocal);
 SingerMesh->SetVisibility(true);
 for(int32 Index=0;Index<Legacy->BunniarMesh->GetNumMaterials();++Index)
  SingerMesh->SetMaterial(Index,Legacy->BunniarMesh->GetMaterial(Index));
 GrabSurface->SetRelativeTransform(Legacy->GrabSurface->GetRelativeTransform());
 GrabSurface->SetSphereRadius(Legacy->GrabSurface->GetUnscaledSphereRadius());
 Carrier=nullptr;
 bSpawnCarrierIfMissing=false;
 CarrierClass=nullptr;
 GrabInteraction->bPrimaryInteraction=true;
}

void ABBSBStage01Singer::ConfigureCarryBody()
{
 CarryBodyLocal=CarryBody->GetRelativeTransform();
 CarryHome=CarryBody->GetComponentTransform();
 CapsuleOffset=GetActorLocation()-CarryHome.GetLocation();
 CapsuleRotationOffset=CarryHome.GetRotation().Inverse()*GetActorQuat();
 CarryBody->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
 CarryBody->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
 CarryBody->SetMassOverrideInKg(NAME_None,CarryMassKg,true);
 CarryBody->SetSimulatePhysics(true);
 GrabSurface->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
 GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
}

void ABBSBStage01Singer::UpdateDefeatCollision()
{
 if(UsesCarryBody())
 {
  SetActorEnableCollision(true);
  GetCapsuleComponent()->SetCollisionEnabled(bDefeated ? ECollisionEnabled::NoCollision:ECollisionEnabled::QueryAndPhysics);
 }
 else SetActorEnableCollision(!bDefeated);
}

void ABBSBStage01Singer::SyncCapsuleToCarryBody()
{
 SetActorLocationAndRotation(CarryBody->GetComponentLocation()+CapsuleOffset,
  CarryBody->GetComponentQuat()*CapsuleRotationOffset,false,nullptr,ETeleportType::TeleportPhysics);
}

void ABBSBStage01Singer::SyncBodyToPlacement()
{
 if(!UsesCarryBody())return;
 const FTransform Pose=CarryBodyLocal*GetActorTransform();
 RestoreCarryPose(Pose,FVector::ZeroVector,FVector::ZeroVector,true);
}

void ABBSBStage01Singer::RestoreCarryPose(const FTransform& Pose,const FVector& Velocity,const FVector& AngularVelocity,bool bSimulating)
{
 if(!UsesCarryBody())return;
 CarryMotion->EndPlay();
 CarryMotion->ClearMotion();
 bThrowGliding=false;
 CarryBody->SetSimulatePhysics(false);
 CarryBody->SetWorldTransform(Pose,false,nullptr,ETeleportType::TeleportPhysics);
 CarryBody->SetEnableGravity(true);
 CarryBody->SetSimulatePhysics(bSimulating);
 if(bSimulating)
 {
  CarryBody->SetPhysicsLinearVelocity(Velocity);
  CarryBody->SetPhysicsAngularVelocityInDegrees(AngularVelocity);
 }
 SyncCapsuleToCarryBody();
}

UPrimitiveComponent* ABBSBStage01Singer::CarrySurfaceComponent() const { return GrabSurface; }

bool ABBSBStage01Singer::TraceCarryAim(FVector From,FVector To,FHitResult& Hit) const
{
 if(!UsesCarryBody())return false;
 FCollisionQueryParams Query(SCENE_QUERY_STAT(BunniarRoundAim),false);
 if(!GrabSurface->LineTraceComponent(Hit,From,To,Query))return false;
 Hit.bBlockingHit=true;
 Hit.Distance=FVector::Distance(From,Hit.ImpactPoint);
 return true;
}

FText ABBSBStage01Singer::BunniarInteractionText_Implementation() const
{
 return UsesCarryBody() ? NSLOCTEXT("BBSBInteraction","SongBunniarCarry","버니아 집어서 옮기기"):FText();
}

void ABBSBStage01Singer::BunniarAttached_Implementation(ABBSBBunniarCompanion* Buddy,FVector Point,FVector Normal)
{
 if(!UsesCarryBody())return;
 HeldMeshLocalFrame=SingerMesh->GetComponentTransform().GetRelativeTransform(CarryBody->GetComponentTransform());
 CarryMotion->Attach(Buddy,Point);
 SilenceFor(100000);
}

void ABBSBStage01Singer::BunniarArrived_Implementation(ABBSBBunniarCompanion* Buddy)
{
 if(!UsesCarryBody())return;
 CarryMotion->Arrive(Buddy);
}

void ABBSBStage01Singer::BunniarReleased_Implementation(ABBSBBunniarCompanion* Buddy)
{
 if(!UsesCarryBody() || !CarryMotion->HasCarryAttachment())return;
 CarryMotion->Release(Buddy);
 if(!CarryState.bCarried && CarryBody->IsSimulatingPhysics())BeginCarryGlide();
 SilenceFor(QuietSecondsAfterCarry);
}

void ABBSBStage01Singer::BeginCarryGlide()
{
 bThrowGliding=true;
 bSongAttached=false;
 CarryBody->SetEnableGravity(false);
 CarryBody->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
}

void ABBSBStage01Singer::EndCarryGlide(bool bLanded)
{
 bThrowGliding=false;
 CarryBody->SetEnableGravity(true);
 if(bLanded)CarryHome=CarryBody->GetComponentTransform();
}

bool ABBSBStage01Singer::HasCarryGlideSupport() const
{
 FCollisionQueryParams Query(SCENE_QUERY_STAT(BunniarGlideLanding),false,this);
 Query.AddIgnoredActor(UGameplayStatics::GetPlayerCharacter(this,0));
 const FVector From=CarryBody->Bounds.Origin, To=From-FVector::UpVector*(CarryBody->Bounds.BoxExtent.Z+4.f);
 for(int32 Attempt=0;Attempt<8;++Attempt)
 {
  FHitResult Hit;
  if(!GetWorld()->LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,Query))return false;
  const auto* Part=Hit.GetComponent();
  if(!Part)return false;
  if(Part->GetCollisionEnabled()==ECollisionEnabled::QueryAndPhysics && Part->GetCollisionResponseToChannel(CarryBody->GetCollisionObjectType())==ECR_Block)
   return Hit.ImpactNormal.Z>.45f;
  Query.AddIgnoredComponent(Part);
 }
 return false;
}

FVector ABBSBStage01Singer::AdvanceCarryThrow(FVector Velocity,float DeltaSeconds) const
{
 const float Drag=FMath::Exp(-FMath::Max(.1f,ThrowGlideDrag)*FMath::Max(0.f,DeltaSeconds));
 Velocity.X*=Drag;Velocity.Y*=Drag;
 if(Velocity.Z>0.f)Velocity.Z*=Drag;
 Velocity.Z=FMath::FInterpConstantTo(Velocity.Z,-FMath::Max(10.f,ThrowGlideFallSpeed),DeltaSeconds,FMath::Max(10.f,ThrowGlideVerticalAcceleration));
 return Velocity;
}

void ABBSBStage01Singer::TickCarryGlide(float DeltaSeconds)
{
 if(CarryState.bCarried || !CarryBody->IsSimulatingPhysics())
 {
  if(bThrowGliding)EndCarryGlide(false);
  return;
 }
 const FVector Velocity=CarryBody->GetPhysicsLinearVelocity();
 if(!bThrowGliding && (FMath::Abs(Velocity.Z)>50.f || Velocity.SizeSquared2D()>FMath::Square(150.f)) && !HasCarryGlideSupport())
  BeginCarryGlide();
 if(!bThrowGliding)return;
 if(Velocity.Z<=0.f && HasCarryGlideSupport()) { EndCarryGlide(true);return; }
 CarryBody->SetPhysicsLinearVelocity(AdvanceCarryThrow(Velocity,DeltaSeconds));
}

void ABBSBStage01Singer::TickCarryBody(float DeltaSeconds)
{
 TickCarryGlide(DeltaSeconds);
 CarryMotion->TickHeld(DeltaSeconds);
 const FVector Location=CarryBody->GetComponentLocation();
 if(!CarryState.bCarried && !bThrowGliding &&
    (Location.Z<CarryHome.GetLocation().Z-600.f || FVector::DistSquared2D(Location,CarryHome.GetLocation())>FMath::Square(3000.f)))
  RestoreCarryPose(CarryHome,FVector::ZeroVector,FVector::ZeroVector,true);
 else SyncCapsuleToCarryBody();
}
