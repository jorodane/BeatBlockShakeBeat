#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BBSBCarryMotion.generated.h"

class ABBSBBunniarCompanion;
class ABBSBCharacter;
class ACharacter;
class UBBSBCarryMovementComponent;
class UBBSBGrabbable;
class UStaticMeshComponent;

USTRUCT(BlueprintType)
struct BBSB_API FBBSBCarrySettings
{
 GENERATED_BODY()

 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin=".05")) float DragCentimetersPerPixel=1.2f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin="1",Units="cm/s")) float FollowSpeed=4000.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin="30",Units="deg/s")) float MaximumOrbitSpeed=360.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin="0",ClampMax="400",Units="cm")) float FollowObstacleBypass=80.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin=".05",Units="s")) float PickupAlignSeconds=.24f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin="0",Units="cm/s")) float MaximumThrowSpeed=1600.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin="0",Units="cm/s")) float ForwardThrowSpeed=1200.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin="1",ClampMax="90")) float WheelRotationDegrees=15.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin=".02",ClampMax=".25")) float VelocitySampleSeconds=.10f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carry", meta=(ClampMin=".1",ClampMax="1")) float BlockedReleaseFraction=.5f;
};

struct FBBSBCarryStateRef
{
 bool& bBroken;
 bool& bCarried;
 bool& bManipulating;
 bool& bCarryBlocked;
 TWeakObjectPtr<UPrimitiveComponent>& CarryBlockingSurface;
 FVector& CarryBlockingNormal;
 float& CarryPenetrationDepth;
 float& BlockedTravel;
 float& HoldDistance;
 FVector& CarryVelocity;
 FVector& CarryGoal;
 FVector& LastThrowVelocity;
};

struct FBBSBCarryState
{
 bool bBroken = false;
 bool bCarried = false;
 bool bManipulating = false;
 bool bCarryBlocked = false;
 TWeakObjectPtr<UPrimitiveComponent> CarryBlockingSurface = {};
 FVector CarryBlockingNormal = FVector::ZeroVector;
 float CarryPenetrationDepth = 0;
 float BlockedTravel = 0;
 float HoldDistance = 0;
 FVector CarryVelocity = FVector::ZeroVector;
 FVector CarryGoal = FVector::ZeroVector;
 FVector LastThrowVelocity = FVector::ZeroVector;

 FBBSBCarryStateRef Bind()
 {
  return {bBroken,bCarried,bManipulating,bCarryBlocked,CarryBlockingSurface,CarryBlockingNormal,CarryPenetrationDepth,BlockedTravel,HoldDistance,CarryVelocity,CarryGoal,LastThrowVelocity};
 }
};

/** Samples the object centre and its progress through the full forecast. */
struct FBBSBCarryThrowPreview
{
 static constexpr int32 SegmentCount=36;
 TArray<FVector> Points;
 float EndProgress=0.f;
 bool bEndsAtHit=false;

 float ProgressAt(int32 Index) const
 {
  return Index==Points.Num()-1 ? EndProgress:float(Index)/SegmentCount;
 }
};

class FBBSBCarryMotion;

UINTERFACE(meta=(CannotImplementInterfaceInBlueprint))
class BBSB_API UBBSBCarryTarget : public UInterface
{
 GENERATED_BODY()
};

class BBSB_API IBBSBCarryTarget
{
 GENERATED_BODY()

public:
 virtual FBBSBCarryMotion* GetCarryMotion() const=0;
 virtual bool TraceCarryAim(FVector From,FVector To,FHitResult& Hit) const=0;
 virtual UPrimitiveComponent* CarrySurfaceComponent() const=0;
};

/** Applies the same held movement and throw controls to an actor's own physical body. */
class BBSB_API FBBSBCarryMotion
{
public:
 FBBSBCarryMotion(AActor& Owner,UStaticMeshComponent* Body,UBBSBCarryMovementComponent* Movement,UBBSBGrabbable* Grabbable,
                  FBBSBCarryStateRef State,TFunction<FBBSBCarrySettings()> ReadSettings,
                  TFunction<FVector(FVector,float)> AdvanceThrowVelocity,TFunction<void(FVector)> ReleasePhysics);

 static FBBSBCarryMotion* Find(const AActor* Actor);
 AActor* GetActor() const { return &Owner; }
 UStaticMeshComponent* PhysicsBody() const { return Body; }
 UPrimitiveComponent* CarrySurfaceComponent() const;
 bool IsCarried() const { return State.bCarried; }
 bool IsBroken() const { return State.bBroken; }
 bool IsManipulating() const { return State.bManipulating; }
 bool HasCarryAttachment() const { return AttachedBuddy.IsValid(); }
 const ACharacter* CarryingCharacter() const;
 bool TraceCarryAim(FVector From,FVector To,FHitResult& Hit) const;
 bool CanBeCarriedBy(const ACharacter* Player) const;
 FText CarryUnavailableReason(const ACharacter* Player) const;
 void PreserveCarryClick(float Distance,FVector ViewOffset);
 void Attach(ABBSBBunniarCompanion* Buddy,FVector Point);
 void Arrive(ABBSBBunniarCompanion* Buddy);
 void Release(ABBSBBunniarCompanion* Buddy);
 void TickHeld(float DeltaSeconds);
 void EndPlay();
 void ClearMotion();
 bool BeginManipulation();
 void EndManipulation(bool bFlick);
 void MoveFromPointer(FVector2D Delta);
 void RotateFromWheel(float Steps);
 bool ThrowForward();
 FBBSBCarryThrowPreview BuildForwardThrowPreview() const;

private:
 UWorld* GetWorld() const;
 FVector BodyLocation() const;
 FQuat BodyRotation() const;
 const FTransform& BodyTransform() const;
 bool GetCarryView(FVector& Location,FRotator& Rotation) const;
 bool GetCarryAim(FVector& Location,FRotator& Rotation,FVector& Direction) const;
 bool GetForwardThrowVelocity(FVector& Velocity) const;
 void CaptureHoldAnchor(bool bKeepPosition);
 void ReleaseWithVelocity(FVector Velocity);
 void MoveHeld(FVector Desired,float DeltaSeconds);
 float MoveCarrySwept(FVector Desired,FHitResult* BlockingHit=nullptr);
 FVector OrbitStep(FVector Target,FVector Center,float MaximumDistance,float MaximumAngle=PI);
 bool TryFollowRoute(FVector Target,const FHitResult& Hit,float Reach);
 void UpdateCarryObstruction(bool bBlocked,ABBSBCharacter* Player);
 void ReleaseCarryBindings();
 void SampleMotion();
 FVector ReleaseVelocity();
 void Drop();

 AActor& Owner;
 UStaticMeshComponent* Body;
 UBBSBCarryMovementComponent* HeldMovement;
 UBBSBGrabbable* Grabbable;
 FBBSBCarryStateRef State;
 TFunction<FBBSBCarrySettings()> ReadSettings;
 TFunction<FVector(FVector,float)> AdvanceThrowVelocity;
 TFunction<void(FVector)> ReleasePhysics;
 TWeakObjectPtr<ABBSBBunniarCompanion> AttachedBuddy;
 TWeakObjectPtr<ABBSBCharacter> CarryOwner;
 FVector CameraForward,CameraRight,PreviousPlayerPosition;
 FVector BlockedPlayerAnchor,BlockedObjectAnchor;
 FVector CameraLocalHoldOffset=FVector::ZeroVector;
 FVector CarryLocalGrabPoint=FVector::ZeroVector;
 FVector OrbitAxis=FVector::UpVector;
 TArray<FVector> FollowRoute;
 FVector FollowRouteGoal;
 FQuat FollowRouteRotation=FQuat::Identity;
 double NextFollowRouteAt=0,PickupStartedAt=-100;
 float CarryReachLimit=0;
 FRotator FixedView;
 struct FMotionSample { double Time;FVector Position; };
 TArray<FMotionSample> Motion;
};
