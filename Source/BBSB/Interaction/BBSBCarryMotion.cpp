#include "Interaction/BBSBCarryMotion.h"
#include "Input/BBSBGamepad.h"

#include "BBSBCharacter.h"
#include "Camera/CameraComponent.h"
#include "Caravan/BBSBCaravan.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Field/BBSBFieldActions.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Interaction/BBSBDragMotion.h"
#include "Interaction/BBSBInteractable.h"
#include "Interaction/BBSBInteraction.h"
#include "Kismet/GameplayStatics.h"

FBBSBCarryMotion::FBBSBCarryMotion(AActor& InOwner,UStaticMeshComponent* InBody,UBBSBCarryMovementComponent* InMovement,UBBSBGrabbable* InGrabbable,
                                 FBBSBCarryStateRef InState,TFunction<FBBSBCarrySettings()> InReadSettings,
                                 TFunction<FVector(FVector,float)> InAdvanceThrowVelocity,TFunction<void(FVector)> InReleasePhysics)
 :Owner(InOwner),Body(InBody),HeldMovement(InMovement),Grabbable(InGrabbable),State(InState),ReadSettings(MoveTemp(InReadSettings)),
  AdvanceThrowVelocity(MoveTemp(InAdvanceThrowVelocity)),ReleasePhysics(MoveTemp(InReleasePhysics))
{
}

FBBSBCarryMotion* FBBSBCarryMotion::Find(const AActor* Actor)
{
 const auto* Target=Cast<IBBSBCarryTarget>(Actor);
 return Target ? Target->GetCarryMotion():nullptr;
}

bool FBBSBCarryMotion::TraceCarryAim(FVector From,FVector To,FHitResult& Hit) const
{
 return CastChecked<IBBSBCarryTarget>(&Owner)->TraceCarryAim(From,To,Hit);
}

UPrimitiveComponent* FBBSBCarryMotion::CarrySurfaceComponent() const
{
 return CastChecked<IBBSBCarryTarget>(&Owner)->CarrySurfaceComponent();
}

UWorld* FBBSBCarryMotion::GetWorld() const { return Owner.GetWorld(); }
FVector FBBSBCarryMotion::BodyLocation() const { return Body->GetComponentLocation(); }
FQuat FBBSBCarryMotion::BodyRotation() const { return Body->GetComponentQuat(); }
const FTransform& FBBSBCarryMotion::BodyTransform() const { return Body->GetComponentTransform(); }

bool FBBSBCarryMotion::CanBeCarriedBy(const ACharacter* Player) const
{
 return CarryUnavailableReason(Player).IsEmpty();
}

FText FBBSBCarryMotion::CarryUnavailableReason(const ACharacter* Player) const
{
 const auto* Capsule = Player ? Player->GetCapsuleComponent() : nullptr;
 if (!Capsule || State.bBroken || !Body)
  return NSLOCTEXT("BBSBInteraction", "CarryUnavailable", "지금은 옮길 수 없습니다.");

 const FText StandingOnObject = NSLOCTEXT("BBSBInteraction", "CarryStandingOnObject", "물건 위에서 내려와야 합니다.");
 if (const auto* Base = Cast<UPrimitiveComponent>(Player->GetMovementBaseObject()); Base && Base->GetOwner() == &Owner)
  return StandingOnObject;

 // Permit resting side contact while rejecting actual penetration, even when Pawn collision is temporarily ignored.
 if (Body->OverlapComponent(Capsule->GetComponentLocation(), Capsule->GetComponentQuat(), Capsule->GetCollisionShape(-1.f)))
  return NSLOCTEXT("BBSBInteraction", "CarryTooClose", "너무 가깝습니다.");

 const FVector Feet = Capsule->GetComponentLocation() - FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight();
 const FBox Bounds = Body->Bounds.GetBox();
 const float Margin = Capsule->GetScaledCapsuleRadius() * .55f;
 const bool bStandingOnObject = Feet.Z >= Bounds.Max.Z - 4.f && Feet.Z <= Bounds.Max.Z + 8.f &&
  Feet.X > Bounds.Min.X - Margin && Feet.X < Bounds.Max.X + Margin &&
  Feet.Y > Bounds.Min.Y - Margin && Feet.Y < Bounds.Max.Y + Margin;
 return bStandingOnObject ? StandingOnObject : FText::GetEmpty();
}

void FBBSBCarryMotion::PreserveCarryClick(float Distance,FVector ViewOffset)
{
 State.HoldDistance=Distance;CameraLocalHoldOffset=ViewOffset;
}

void FBBSBCarryMotion::Attach(ABBSBBunniarCompanion* Buddy,FVector Point)
{
 if(State.bBroken) return;
 AttachedBuddy=Buddy;CarryLocalGrabPoint=BodyTransform().InverseTransformPosition(Point);CaptureHoldAnchor(false);
}
void FBBSBCarryMotion::Arrive(ABBSBBunniarCompanion* Buddy)
{
 if(State.bBroken || AttachedBuddy.Get()!=Buddy) return;
 auto* Player=Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(&Owner,0));if(!Player) return;
 // Recheck arrival: the player can land on the prop during the visible flight.
 if(!CanBeCarriedBy(Player)) { Buddy->ReleaseSurface();return; }
 // The target may have moved while Bunniar was flying. Freeze the current
 // local contact, without replacing the view/depth captured by the click.
 CarryLocalGrabPoint=BodyTransform().InverseTransformPosition(Buddy->SurfacePoint);
 State.bCarried=true;State.bManipulating=State.bCarryBlocked=false;State.BlockedTravel=0;CarryOwner=Player;PickupStartedAt=GetWorld()->GetTimeSeconds();FollowRoute.Reset();
 Body->SetSimulatePhysics(false);Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);Body->SetCollisionResponseToChannel(ECC_Camera,ECR_Ignore);PreviousPlayerPosition=Player->GetActorLocation();
 HeldMovement->SetUpdatedComponent(Body);
 // The click already captured the distance. Camera movement during Bunniar's flight must not replace it.
 CarryReachLimit=FMath::Max(FVector::Dist(Player->GetActorLocation(),BodyLocation()),FMath::Max(100.f,Player->FieldActions->WeaponReach-45));
 Owner.AddTickPrerequisiteActor(Player);Owner.AddTickPrerequisiteComponent(Player->GetCameraBoom());Buddy->AddTickPrerequisiteActor(&Owner);
 Motion.Reset();State.CarryVelocity=FVector::ZeroVector;SampleMotion();
 Grabbable->BeginGrab();
}
bool FBBSBCarryMotion::GetCarryView(FVector& Location,FRotator& Rotation) const
{
 auto* PC=UGameplayStatics::GetPlayerController(&Owner,0);if(!PC) return false;
 // The boom has already ticked; use its current view rather than the camera manager's previous-frame cache.
 if(auto* Player=Cast<ABBSBCharacter>(PC->GetPawn());Player && PC->GetViewTarget()==Player && Player->GetFollowCamera()->IsActive())
 {
  Location=Player->GetFollowCamera()->GetComponentLocation();Rotation=Player->GetFollowCamera()->GetComponentRotation();
 }
 else PC->GetPlayerViewPoint(Location,Rotation);
 return true;
}
bool FBBSBCarryMotion::GetCarryAim(FVector& Location,FRotator& Rotation,FVector& Direction) const
{
 if(!GetCarryView(Location,Rotation)) return false;
 Direction=Rotation.Vector();
 if(auto* PC=UGameplayStatics::GetPlayerController(&Owner,0);BBSBGamepad::UsesMouseAim(PC))
 {
  FVector MouseOrigin,MouseDirection;
  if(PC->DeprojectMousePositionToWorld(MouseOrigin,MouseDirection)) Direction=MouseDirection.GetSafeNormal();
 }
 return true;
}
void FBBSBCarryMotion::CaptureHoldAnchor(bool bKeepPosition)
{
 FVector Location,Direction;FRotator Rotation;
 if(!GetCarryAim(Location,Rotation,Direction)) return;
 const FVector GrabOffset=BodyTransform().TransformVector(CarryLocalGrabPoint);
 const FVector Anchor=(bKeepPosition ? State.CarryGoal:BodyLocation())+GrabOffset;
 State.HoldDistance=FVector::Dist(Anchor,Location);
 CameraLocalHoldOffset=Rotation.UnrotateVector(Anchor-Location-Direction*State.HoldDistance);
 State.CarryGoal=Anchor-GrabOffset;
 if(!bKeepPosition) OrbitAxis=FVector::UpVector;
}
bool FBBSBCarryMotion::BeginManipulation()
{
 if(!State.bCarried || State.bBroken) return false;
 auto* PC=UGameplayStatics::GetPlayerController(&Owner,0);if(!PC) return false;
 FixedView=PC->GetControlRotation();FVector ViewLocation;FRotator ViewRotation;
 if(!GetCarryView(ViewLocation,ViewRotation)) return false;
 CameraForward=ViewRotation.Vector();CameraRight=FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Y);
 State.bManipulating=true;return true;
}
void FBBSBCarryMotion::EndManipulation(bool bFlick)
{
 if(!State.bManipulating) return;
 if(bFlick)
 {
  Drop();
  if(AttachedBuddy.IsValid()) AttachedBuddy->ReleaseSurface();
 }
 else { CaptureHoldAnchor(true);State.bManipulating=false; }
}
void FBBSBCarryMotion::MoveFromPointer(FVector2D Delta)
{
 const FBBSBCarrySettings Settings=ReadSettings();
 if(State.bCarried && State.bManipulating && !Delta.IsNearlyZero())
 {
  State.CarryGoal+=(CameraRight*Delta.X-CameraForward*Delta.Y)*Settings.DragCentimetersPerPixel;
  if(CarryOwner.IsValid()) State.CarryGoal=CarryOwner->GetActorLocation()+(State.CarryGoal-CarryOwner->GetActorLocation()).GetClampedToMaxSize(CarryReachLimit);
  // Apply movement once in Tick, after the camera updates, so extra pointer samples cannot multiply the speed budget.
 }
}
FVector FBBSBCarryMotion::OrbitStep(FVector Target,FVector Center,float MaximumDistance,float MaximumAngle)
{
 const FVector Current=BodyLocation(),From=Current-Center,To=Target-Center;
 const double FromRadius=From.Size2D(),ToRadius=To.Size2D();
 if(FromRadius<1 || ToRadius<1) return Current+(Target-Current).GetClampedToMaxSize(MaximumDistance);
 const FVector FromDirection(From.X/FromRadius,From.Y/FromRadius,0),ToDirection(To.X/ToRadius,To.Y/ToRadius,0);
 double Angle=FMath::Atan2(FromDirection.X*ToDirection.Y-FromDirection.Y*ToDirection.X,FVector::DotProduct(FromDirection,ToDirection));
 if(FMath::Abs(Angle)<1.e-6) return Current+(Target-Current).GetClampedToMaxSize(MaximumDistance);
 // atan2 always selects the shortest yaw arc. At an exact half-turn either side is equally short.
 if(PI-FMath::Abs(Angle)<1.e-6) Angle=FMath::Sign(OrbitAxis.Z)*PI;
 OrbitAxis=Angle>=0 ? FVector::UpVector:-FVector::UpVector;
 // Interpolate height separately, so a floor-height half-turn cannot choose an arc through the floor or the player's legs.
 const double PathBound=FMath::Sqrt(FMath::Square(Angle*FMath::Max(FromRadius,ToRadius))+FMath::Square(ToRadius-FromRadius)+FMath::Square(To.Z-From.Z));
 const double Alpha=FMath::Min3(1.,MaximumDistance/FMath::Max(PathBound,1.e-6),double(FMath::Max(0.f,MaximumAngle))/FMath::Abs(Angle));
 if(Alpha>=1) return Target;
 const FVector Direction=FQuat(FVector::UpVector,Angle*Alpha).RotateVector(FromDirection);
 return Center+Direction*FMath::Lerp(FromRadius,ToRadius,Alpha)+FVector::UpVector*FMath::Lerp(From.Z,To.Z,Alpha);
}
bool FBBSBCarryMotion::TryFollowRoute(FVector Target,const FHitResult& Hit,float Reach)
{
 const FBBSBCarrySettings Settings=ReadSettings();
 const double Now=GetWorld()->GetTimeSeconds();if(Now<NextFollowRouteAt || Settings.FollowObstacleBypass<=0 || !CarryOwner.IsValid())return false;
 NextFollowRouteAt=Now+.12;
 FVector Eye;FRotator View;GetCarryView(Eye,View);
 const FVector Center=CarryOwner->GetActorLocation();
 auto Clear=[&](FVector From,FVector To)
 { return FVector::DistSquared(To,Center)<=FMath::Square(Reach) && BBSBDragMotion::ClearPath(Body,From,To); };
 if(!BBSBDragMotion::FindFollowRoute(BodyLocation(),Target,Hit.Normal,Hit.GetComponent() ? Hit.GetComponent()->Bounds.Origin:FVector(Hit.ImpactPoint),
   FRotationMatrix(View).GetUnitAxis(EAxis::Y),Settings.FollowObstacleBypass,Clear,FollowRoute))return false;
 FollowRouteGoal=Target;FollowRouteRotation=BodyRotation();return true;
}
float FBBSBCarryMotion::MoveCarrySwept(FVector Desired,FHitResult* BlockingHit)
{
 const FVector Before=BodyLocation(),Delta=Desired-Before;if(Delta.IsNearlyZero(.0001f))return 1.f;
 FHitResult Hit;HeldMovement->SafeMoveUpdatedComponent(Delta,BodyRotation(),true,Hit);
 // Chaos can report a resting contact at a tiny positive distance but time zero.
 // Native initial-overlap recovery misses that case. Only when moving along or
 // away from that contact, resolve a 1.25 mm skin with the native overlap check.
 // Motion into a wall still blocks, and no obstacle is ignored on the retry.
 if(Hit.bBlockingHit && !Hit.bStartPenetrating && Hit.Time<=UE_KINDA_SMALL_NUMBER && Hit.Distance<.01f &&
    FVector::DotProduct(Delta.GetSafeNormal(),Hit.ImpactNormal)>=-UE_KINDA_SMALL_NUMBER)
 {
  FHitResult Contact=Hit;Contact.TraceStart=BodyLocation();Contact.TraceEnd=Desired;
  Contact.bStartPenetrating=true;Contact.PenetrationDepth=.125f;
  if(HeldMovement->ResolvePenetration(Contact.ImpactNormal*.125f,Contact,BodyRotation()))
   HeldMovement->SafeMoveUpdatedComponent(Desired-BodyLocation(),BodyRotation(),true,Hit);
 }
 // Native movement owns penetration recovery.
 // Retain the shared push solver only for a real movable obstacle it found.
 if(Hit.bBlockingHit && Hit.GetComponent() && Hit.GetComponent()->GetMobility()==EComponentMobility::Movable &&
    Hit.GetActor()!=CarryOwner.Get())BBSBDragMotion::Move(Body,Desired,&Hit);
 if(BlockingHit)*BlockingHit=Hit;
 return FMath::Clamp(float(FVector::DotProduct(BodyLocation()-Before,Delta)/Delta.SizeSquared()),0.f,1.f);
}
void FBBSBCarryMotion::MoveHeld(FVector Desired,float DT)
{
 const FBBSBCarrySettings Settings=ReadSettings();
 auto* Player=Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(&Owner,0));if(!Player) return;
 const FVector Center=Player->GetActorLocation();const float Reach=FMath::Max(100.f,CarryReachLimit);
 Desired=Center+(Desired-Center).GetClampedToMaxSize(Reach);
 // The desired cursor/depth point stays intact. Temporary bypass points only
 // guide the physical body after it actually touches an obstacle.
 const FVector Target=Desired;
 const float PickupAlpha=FMath::Clamp(float((GetWorld()->GetTimeSeconds()-PickupStartedAt)/FMath::Max(.05f,Settings.PickupAlignSeconds)),0.f,1.f);
 const float PickupEase=PickupAlpha*PickupAlpha*(3.f-2.f*PickupAlpha);
 const float Speed=FMath::Max(0.f,Settings.FollowSpeed)*PickupEase;
 float RemainingAngle=FMath::DegreesToRadians(FMath::Max(30.f,Settings.MaximumOrbitSpeed))*FMath::Max(0.f,DT);
 if(FollowRoute.Num() && (FVector::DistSquared(Target,FollowRouteGoal)>FMath::Square(70.f) || FMath::Abs(BodyRotation()|FollowRouteRotation)<.996f))FollowRoute.Reset();
 if(FollowRoute.Num() && BBSBDragMotion::ClearPath(Body,BodyLocation(),Target))FollowRoute.Reset();
 if(FollowRoute.Num())
 {
  const int32 Last=FollowRoute.Num()-1;
  if(Last>=0 && !Target.Equals(FollowRouteGoal,1.f))
  {
   const FVector From=Last>0 ? FollowRoute[Last-1]:BodyLocation();
   if(BBSBDragMotion::ClearPath(Body,From,Target)) { FollowRoute[Last]=FollowRouteGoal=Target; }else FollowRoute.Reset();
  }
  if(FollowRoute.Num())
  {
   float Budget=FMath::Min(Speed,800.f)*FMath::Max(0.f,DT);
   while(FollowRoute.Num() && Budget>.001f)
   {
    if(FVector::DistSquared(FollowRoute[0],Center)>FMath::Square(Reach)) { FollowRoute.Reset();break; }
    const FVector Before=BodyLocation(),Next=OrbitStep(FollowRoute[0],Center,Budget,RemainingAngle);FHitResult Hit;
    if(Next.Equals(Before,.0001f))break;
    const float Allowed=MoveCarrySwept(Next,&Hit);Budget-=FVector::Distance(Before,BodyLocation());
    const FVector A=(Before-Center).GetSafeNormal2D(),B=(BodyLocation()-Center).GetSafeNormal2D();
    if(!A.IsNearlyZero() && !B.IsNearlyZero())RemainingAngle=FMath::Max(0.f,RemainingAngle-float(FMath::Abs(FMath::Atan2(A.X*B.Y-A.Y*B.X,FVector::DotProduct(A,B)))));
    if(BodyLocation().Equals(FollowRoute[0],.5f))FollowRoute.RemoveAt(0);
    if(Allowed<.999f || BodyLocation().Equals(Before,.001f)) { FollowRoute.Reset();break; }
   }
   SampleMotion();UpdateCarryObstruction(!BodyLocation().Equals(Target,1.f),Player);return;
  }
 }
 bool bBlocked=false;FHitResult LastBlocking;
 float Remaining=Speed*FMath::Max(0.f,DT);
 for(int32 Segment=0;Segment<64 && Remaining>.001f && !BodyLocation().Equals(Target,.001f);++Segment)
 {
  // Sweep small chords of the shortest orbit arc, including on long frames, rather than cutting through its centre.
  const float Budget=FMath::Min(Remaining,FMath::Max(1.f,float(FVector::Dist2D(BodyLocation(),Center))*FMath::DegreesToRadians(5.f)));
  const FVector Before=BodyLocation();
  const FVector Next=OrbitStep(Target,Center,Budget,RemainingAngle);
  if(Next.Equals(Before,.0001f))break;
  const FVector Delta=Next-Before;FHitResult Hit;
  const float Allowed=MoveCarrySwept(Next,&Hit);
  if(Allowed<.9999f)
  {
   bBlocked=true;LastBlocking=Hit;
   State.CarryBlockingSurface=Hit.GetComponent();State.CarryBlockingNormal=Hit.Normal;State.CarryPenetrationDepth=Hit.PenetrationDepth;
   if(Hit.bStartPenetrating && Hit.PenetrationDepth>0 && Hit.PenetrationDepth<40.f)
    MoveCarrySwept(BodyLocation()+Hit.Normal*FMath::Min(Budget,Hit.PenetrationDepth+.5f));
   const FVector Slide=FVector::VectorPlaneProject(Delta*(1.f-Allowed),Hit.Normal);
   if(Delta.SizeSquared2D()>.01f && !Slide.IsNearlyZero(.001f))
   {
    const FVector OldNormal=Hit.Normal;const float SlideAllowed=MoveCarrySwept(BodyLocation()+Slide,&Hit);
    if(SlideAllowed<1.f && Hit.IsValidBlockingHit())
    {
     FVector CornerSlide=Slide*(1.f-SlideAllowed);HeldMovement->TwoWallAdjust(CornerSlide,Hit,OldNormal);
     if(FVector::DotProduct(CornerSlide,Delta)>0.f)MoveCarrySwept(BodyLocation()+CornerSlide);
    }
   }
  }
  Remaining-=Budget;
  const FVector A=(Before-Center).GetSafeNormal2D(),B=(BodyLocation()-Center).GetSafeNormal2D();
  if(!A.IsNearlyZero() && !B.IsNearlyZero())RemainingAngle=FMath::Max(0.f,RemainingAngle-float(FMath::Abs(FMath::Atan2(A.X*B.Y-A.Y*B.X,FVector::DotProduct(A,B)))));
  if(BodyLocation().Equals(Before,.0001f))
  {
   // An orbit chord can face into a recess while a direct escape is clear.
   // Keep the short direct escape for recesses, with the same angular budget
   // as the orbit. Repeating the blocked orbit chord cannot escape a corner.
   const FVector From=BodyLocation(),DirectGoal=From+(Target-From).GetClampedToMaxSize(Budget);
   float Low=0.f,High=1.f;const FVector FromDirection=(From-Center).GetSafeNormal2D();
   for(int32 Pass=0;Pass<12;++Pass)
   {
    const float Alpha=(Low+High)*.5f;const FVector ToDirection=(FMath::Lerp(From,DirectGoal,Alpha)-Center).GetSafeNormal2D();
    const float Angle=FromDirection.IsNearlyZero() || ToDirection.IsNearlyZero() ? 0.f:float(FMath::Abs(FMath::Atan2(FromDirection.X*ToDirection.Y-FromDirection.Y*ToDirection.X,FVector::DotProduct(FromDirection,ToDirection))));
    if(Angle<=RemainingAngle)Low=Alpha;else High=Alpha;
   }
   const FVector Direct=FMath::Lerp(From,DirectGoal,Low);
   MoveCarrySwept(Direct,&LastBlocking);
   const FVector C=(BodyLocation()-Center).GetSafeNormal2D();
   if(!B.IsNearlyZero() && !C.IsNearlyZero())RemainingAngle=FMath::Max(0.f,RemainingAngle-float(FMath::Abs(FMath::Atan2(B.X*C.Y-B.Y*C.X,FVector::DotProduct(B,C)))));
   if(BodyLocation().Equals(Before,.0001f))break;
  }
 }
 // Sliding can shorten the hold distance, but must still respect the player's interaction reach.
 if(FVector::DistSquared(BodyLocation(),Center)>FMath::Square(Reach+.1f))
 {
  const FVector Limited=Center+(BodyLocation()-Center).GetClampedToMaxSize(Reach);FHitResult ReachHit;
  MoveCarrySwept(BodyLocation()+(Limited-BodyLocation()).GetClampedToMaxSize(Remaining),&ReachHit);
 }
 if(bBlocked && FVector::DistSquared(BodyLocation(),Target)>FMath::Square(8.f))TryFollowRoute(Target,LastBlocking,Reach);
 SampleMotion();UpdateCarryObstruction(bBlocked,Player);
}
void FBBSBCarryMotion::UpdateCarryObstruction(bool bBlocked,ABBSBCharacter* Player)
{
 const FBBSBCarrySettings Settings=ReadSettings();
 if(!State.bCarried) return;
 if(bBlocked)
 {
  if(!State.bCarryBlocked) { BlockedPlayerAnchor=Player->GetActorLocation();BlockedObjectAnchor=BodyLocation(); }
  const FVector PlayerStep=Player->GetActorLocation()-PreviousPlayerPosition;
  if(!PlayerStep.IsNearlyZero())
  {
   FComponentQueryParams Query;Query.AddIgnoredActor(&Owner);Query.AddIgnoredActor(Player);Query.AddIgnoredActor(AttachedBuddy.Get());
   TArray<FHitResult> Hits;GetWorld()->ComponentSweepMulti(Hits,Body,BodyLocation(),BodyLocation()+PlayerStep,BodyRotation(),Query);
   bool bTranslationBlocked=false;
   for(const FHitResult& Hit:Hits) if(Hit.bBlockingHit && FVector::DotProduct(PlayerStep,Hit.Normal)<-UE_KINDA_SMALL_NUMBER) { bTranslationBlocked=true;break; }
   // Aim alignment may still be catching up. Only a surface that prevents following the player's step spends the leash.
   if(!bTranslationBlocked) { BlockedPlayerAnchor=Player->GetActorLocation();BlockedObjectAnchor=BodyLocation(); }
  }
  const FVector PlayerTravel=Player->GetActorLocation()-BlockedPlayerAnchor;
  const FVector ObjectTravel=BodyLocation()-BlockedObjectAnchor;
  // Count unfollowed player displacement. Camera-only motion and following a floor/wall do not consume the leash.
  State.BlockedTravel=FMath::Min(PlayerTravel.Size(),(PlayerTravel-ObjectTravel).Size());
 }
 else State.BlockedTravel=0;
 State.bCarryBlocked=bBlocked;
 if(!bBlocked) { State.CarryBlockingSurface.Reset();State.CarryBlockingNormal=FVector::ZeroVector;State.CarryPenetrationDepth=0; }
 const float Maximum=Player->FieldActions->WeaponReach;
 const bool bTooFar=FVector::Dist(Player->GetActorLocation(),BodyLocation())>FMath::Max(CarryReachLimit,Maximum+float(Body->Bounds.SphereRadius));
 if(bTooFar || (State.bCarryBlocked && State.BlockedTravel>=Maximum*Settings.BlockedReleaseFraction))
 {
  if(AttachedBuddy.IsValid()) AttachedBuddy->ReleaseSurface();else Drop();
 }
}
void FBBSBCarryMotion::ReleaseCarryBindings()
{
 FollowRoute.Reset();NextFollowRouteAt=0;
 if(CarryOwner.IsValid())
 {
  if (auto* Actions = CarryOwner->FieldActions.Get()) Actions->CancelCarryThrow(&Owner);
  Owner.RemoveTickPrerequisiteActor(CarryOwner.Get());Owner.RemoveTickPrerequisiteComponent(CarryOwner->GetCameraBoom());
 }
 if(AttachedBuddy.IsValid()) AttachedBuddy->RemoveTickPrerequisiteActor(&Owner);
 CarryOwner.Reset();
 Grabbable->EndGrab();
}
void FBBSBCarryMotion::RotateFromWheel(float Steps)
{
 const FBBSBCarrySettings Settings=ReadSettings();
 if(!State.bCarried || State.bBroken || FMath::IsNearlyZero(Steps)) return;
 FVector ViewLocation;FRotator ViewRotation;if(!GetCarryView(ViewLocation,ViewRotation)) return;
 const FVector Axis=State.bManipulating ? CameraRight:FRotationMatrix(ViewRotation).GetUnitAxis(EAxis::Y);
 const float Degrees=Steps*Settings.WheelRotationDegrees;
 const int32 Count=FMath::Max(1,FMath::CeilToInt(FMath::Abs(Degrees)/5.f));
 const FQuat Increment(Axis.GetSafeNormal(),FMath::DegreesToRadians(Degrees/Count));
 FComponentQueryParams Query;Query.AddIgnoredActor(&Owner);Query.AddIgnoredActor(AttachedBuddy.Get());
 for(int32 I=0;I<Count;++I)
 {
  const FQuat Rotation=(Increment*BodyRotation()).GetNormalized();TArray<FOverlapResult> Overlaps;
  // Rotation sweeps do not test the full angular path, so validate small angular steps explicitly.
  if(GetWorld()->ComponentOverlapMultiByChannel(Overlaps,Body,BodyLocation(),Rotation,Body->GetCollisionObjectType(),Query)) break;
  Body->SetWorldRotation(Rotation);
 }
}
void FBBSBCarryMotion::SampleMotion()
{
 const FBBSBCarrySettings Settings=ReadSettings();
 const double Now=GetWorld()->GetTimeSeconds();
 if(Motion.Num() && FMath::IsNearlyEqual(Motion.Last().Time,Now,1.e-7)) Motion.Last().Position=BodyLocation();
 else Motion.Add({Now,BodyLocation()});
 while(Motion.Num()>2 && Motion[1].Time<Now-FMath::Max(.02f,Settings.VelocitySampleSeconds)) Motion.RemoveAt(0);
 if(Motion.Num()>1) State.CarryVelocity=(Motion.Last().Position-Motion[0].Position)/FMath::Max(.001,Now-Motion[0].Time);
}
FVector FBBSBCarryMotion::ReleaseVelocity()
{
 SampleMotion();
 return State.CarryVelocity.GetClampedToMaxSize(FMath::Max(0.f,ReadSettings().MaximumThrowSpeed));
}
const ACharacter* FBBSBCarryMotion::CarryingCharacter() const { return CarryOwner.Get(); }

bool FBBSBCarryMotion::GetForwardThrowVelocity(FVector& Velocity) const
{
 const FBBSBCarrySettings Settings=ReadSettings();
 if (!State.bCarried || State.bBroken) return false;
 FVector Eye, Direction;
 FRotator View;
 if (!GetCarryAim(Eye, View, Direction)) return false;
 Velocity = Direction.GetSafeNormal() * FMath::Clamp(Settings.ForwardThrowSpeed, 0.f, FMath::Max(0.f, Settings.MaximumThrowSpeed));
 return true;
}


FBBSBCarryThrowPreview FBBSBCarryMotion::BuildForwardThrowPreview() const
{
 FBBSBCarryThrowPreview Preview;
 FVector Velocity;
 if (!Body || !GetForwardThrowVelocity(Velocity) || Velocity.IsNearlyZero()) return Preview;

 constexpr int32 Segments = FBBSBCarryThrowPreview::SegmentCount;
 constexpr float StepSeconds = 1.50f / Segments;
 FComponentQueryParams Query(SCENE_QUERY_STAT(BBSBCarryThrowPreview), &Owner);
 Query.AddIgnoredActor(CarryOwner.Get());
 Query.AddIgnoredActor(AttachedBuddy.Get());
 const FQuat Rotation = Body->GetComponentQuat();
 FVector Start = Body->GetComponentLocation();
 const FVector CentreOffset = Body->Bounds.Origin - Start;
 Preview.Points.Reserve(Segments + 1);
 Preview.Points.Add(Start + CentreOffset);
 TArray<FHitResult> Hits;
 for (int32 Index = 0; Index < Segments; ++Index)
 {
  const FVector NextVelocity = AdvanceThrowVelocity(Velocity, StepSeconds);
  const FVector Step = (Velocity + NextVelocity) * (.5f * StepSeconds);
  const FVector End = Start + Step;
  float HitTime = 1.f;
  Hits.Reset();
  GetWorld()->ComponentSweepMulti(Hits, Body, Start, End, Rotation, Query);
  for (const FHitResult& Hit : Hits)
  {
   if (Hit.bBlockingHit && FVector::DotProduct(Step, Hit.Normal) < -UE_KINDA_SMALL_NUMBER)
   {
    Preview.bEndsAtHit = true;
    HitTime = FMath::Min(HitTime, Hit.Time);
   }
  }
  Preview.Points.Add(Start + Step * HitTime + CentreOffset);
  Preview.EndProgress = (Index + HitTime) / Segments;
  if (Preview.bEndsAtHit) break;
  Start = End;
  Velocity = NextVelocity;
 }
 return Preview;
}


bool FBBSBCarryMotion::ThrowForward()
{
 FVector Velocity;
 if (!GetForwardThrowVelocity(Velocity)) return false;
 const auto Buddy = AttachedBuddy;
 ReleaseWithVelocity(Velocity);
 if (Buddy.IsValid()) Buddy->ReleaseSurface();
 return true;
}
void FBBSBCarryMotion::Drop()
{
 if(State.bCarried)ReleaseWithVelocity(ReleaseVelocity());
}
void FBBSBCarryMotion::ReleaseWithVelocity(FVector Velocity)
{
 const FBBSBCarrySettings Settings=ReadSettings();
 if(!State.bCarried)return;
 Velocity=Velocity.GetClampedToMaxSize(FMath::Max(0.f,Settings.MaximumThrowSpeed));
 State.bCarried=State.bManipulating=State.bCarryBlocked=false;ReleaseCarryBindings();
 State.LastThrowVelocity=Velocity;
 ReleasePhysics(Velocity);
}
void FBBSBCarryMotion::Release(ABBSBBunniarCompanion* Buddy)
{
 if(AttachedBuddy.Get()!=Buddy) return;
 // Range/obstruction cancellation while the button is still held is a drop,
 // not a tangential throw. An explicit right throw already released the body.
 const auto* Player=Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(&Owner,0));
 if(State.bCarried && Player && Player->FieldActions->IsGestureChannelHeld(0))ReleaseWithVelocity(FVector::ZeroVector);else Drop();
 AttachedBuddy.Reset();
}

void FBBSBCarryMotion::TickHeld(float DT)
{
 if(!State.bCarried)return;
 auto* Player=Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(&Owner,0));
 if(!AttachedBuddy.IsValid() || !AttachedBuddy->bSurfaceAttached || !Player) { Drop();return; }
 if(State.bManipulating)
 {
  if(auto* PC=Cast<APlayerController>(Player->GetController())) { PC->SetControlRotation(FixedView);PC->RotationInput=FRotator::ZeroRotator; }
  State.CarryGoal+=Player->GetActorLocation()-PreviousPlayerPosition;
 }
 else
 {
  FVector Location,Direction;FRotator Rotation;
  if(GetCarryAim(Location,Rotation,Direction)) State.CarryGoal=Location+Direction*State.HoldDistance+Rotation.RotateVector(CameraLocalHoldOffset)-BodyTransform().TransformVector(CarryLocalGrabPoint);
 }
 MoveHeld(State.CarryGoal,DT);
 PreviousPlayerPosition=Player->GetActorLocation();SampleMotion();
}

void FBBSBCarryMotion::ClearMotion()
{
 Motion.Reset();
 State.CarryVelocity=FVector::ZeroVector;
}

void FBBSBCarryMotion::EndPlay()
{
 if(AttachedBuddy.IsValid())AttachedBuddy->ReleaseSurface();
 ReleaseCarryBindings();
}
