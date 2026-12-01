#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Puzzle/BBSBPuzzleField.h"
#include "Interaction/BBSBInteraction.h"
#include "Combat/BBSBCombat.h"
#include "World/BBSBPlacement.h"
#include "BBSBStage01.generated.h"
class ABBSBCharacter;class ABBSBStage01Director;class ABBSBStage01Singer;class ABBSBStage01CarrySinger;class ABBSBRespawnPoint;
class UBBSBItemDefinition;class UAudioComponent;class USoundWaveProcedural;class USpotLightComponent;class ACameraActor;
class UBBSBClimbable;
class UBBSBConditionReceiver;
class UBBSBDraggable;
class ABBSBLootChest;
class USphereComponent;
UENUM(BlueprintType)
enum class EBBSBStage01Phase : uint8 { Opening, Outside, FindTools, ReturnToMerchant, ShopBattle, Cargo, Rooftops, Trio, Restock, FindLight, ReturnForReady, ApproachCaptain, Captain, Complete };
UENUM(BlueprintType)
enum class EBBSBStage01Node : uint8 { CabinDoor, LowerLadder, ClimbLadder, ToolCache, UtilityDoor, CargoButton, CargoLever, CargoLift, Trapdoor, TrioExit, CaptainNote, LightLever, BuyTea, BuyParts, TuneReward, ReadyGate, Departure };
UENUM(BlueprintType)
enum class EBBSBStage01Voice : uint8 { Ambient, Guard, Utility, Roof, Trio, Captain };
UCLASS()
class BBSB_API UBBSBStage01Save : public USaveGame
{
 GENERATED_BODY()
public:
 UPROPERTY(SaveGame) int32 Version=1;
 UPROPERTY(SaveGame) EBBSBStage01Phase Phase=EBBSBStage01Phase::Opening;
 UPROPERTY(SaveGame) TSet<FName> Solved;
 UPROPERTY(SaveGame) TSet<FName> Quieted;
 UPROPERTY(SaveGame) bool bRewardGranted=false;
 UPROPERTY(SaveGame) int32 Tea=0;
};
/** Editable authored action node. Target meshes retain their closed edit-time transforms. */
UCLASS(Blueprintable)
class BBSB_API ABBSBStage01Device : public AActor,public IBBSBBunniarSurface
{
 GENERATED_BODY()
public:
 ABBSBStage01Device();
#if WITH_EDITOR
 virtual void PostDuplicate(EDuplicateMode::Type Mode) override;
 virtual void PostEditImport() override;
#endif
 virtual void BeginPlay() override;
 virtual void Tick(float DT) override;
 virtual void OnConstruction(const FTransform& Transform) override;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interaction") TObjectPtr<UBBSBDraggable> Interaction;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interaction") TObjectPtr<UBBSBClimbable> Climbable;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Condition") TObjectPtr<UBBSBConditionReceiver> Conditions;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Body;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<class UInstancedStaticMeshComponent> LadderGeometry;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<class UInstancedStaticMeshComponent> LadderExtension;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> DoorLeft;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> DoorRight;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TArray<TObjectPtr<UStaticMeshComponent>> DeviceDetails;
 UFUNCTION(BlueprintCallable,CallInEditor,Category="Stage01|Physical presentation") void RebuildPhysicalPresentation();
 void RestoreSessionState(float Value,bool Solved);
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Stage01|Physical presentation") float Painted=0;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UTextRenderComponent> Label;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TObjectPtr<ABBSBStage01Director> Director;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") EBBSBStage01Node Kind=EBBSBStage01Node::CabinDoor;
 /** Keeps the original quest node ID when the tool reward is moved into a loot chest. */
 UPROPERTY(EditInstanceOnly,BlueprintReadOnly,Category="Stage01") TObjectPtr<ABBSBLootChest> LootChest;
 bool UsesLootChest() const { return Kind==EBBSBStage01Node::ToolCache && LootChest!=nullptr; }
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") FName NodeId;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") FText Title;
 /** Legacy level references are retained until Convert To Local Placement is used. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement|Legacy") TArray<TObjectPtr<AActor>> Targets;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement") bool bLocalPlacement=false;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement") bool bAutomaticNodeId=false;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement|Geometry") TArray<FBBSBDeviceSurface> SurfaceParts;
 UPROPERTY(Transient,VisibleAnywhere,BlueprintReadOnly,Category="Placement|Geometry") TArray<TObjectPtr<UStaticMeshComponent>> PlacementSurfaces;
 UFUNCTION(BlueprintCallable,CallInEditor,Category="Placement") void ConvertToLocalPlacement();
 UFUNCTION(BlueprintPure,Category="Placement") FVector DestinationPoint() const;
 UFUNCTION(BlueprintPure,Category="Placement") FVector MotionOffset() const;
 UFUNCTION(BlueprintPure,Category="Placement") TArray<USceneComponent*> SurfaceFrames() const;
 /** Fixed structure containing the sliding-door pockets. This exception applies
  * only to the door leaves, never to characters or props pushed by the door. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01|Collision") TArray<TObjectPtr<AActor>> DoorTrackHousing;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") FVector OpenOffset=FVector(0,400,0);
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement",meta=(MakeEditWidget)) FVector Destination;
 /** Capsule-centre endpoints. Zero uses the authored device/destination fallback. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ladder",meta=(MakeEditWidget)) FVector LadderBottom;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ladder",meta=(MakeEditWidget)) FVector LadderTop;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ladder") FVector LadderOutward;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ladder",meta=(ClampMin="20",ClampMax="50",Units="cm")) float RungSpacing=35.f;
 UFUNCTION(BlueprintCallable) bool MountLadder();
 UFUNCTION(BlueprintPure) FVector LadderBottomPoint() const;
 UFUNCTION(BlueprintPure) FVector LadderTopPoint() const;
 UFUNCTION(BlueprintPure) FVector LadderNormal() const;
 UFUNCTION(BlueprintCallable,CallInEditor,Category="Ladder") void RebuildLadderGeometry();
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float RequiredDrag=110;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float MotionSeconds=.6f;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) float Progress=0;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) bool bSolved=false;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) bool bHeld=false;
 UFUNCTION(BlueprintCallable) bool Use();
 UFUNCTION(BlueprintCallable) void SetSolved(bool Value);
 UFUNCTION(BlueprintPure,Category="Stage01|Hints") bool DragHint(ABBSBBunniarCompanion* Buddy,FVector2D& ScreenAxis,bool& BothDirections) const;
 virtual FText BunniarInteractionText_Implementation() const override;
 virtual bool BunniarQuickUse_Implementation(ABBSBBunniarCompanion* Buddy) override;
 virtual void BunniarAttached_Implementation(ABBSBBunniarCompanion* Buddy,FVector Point,FVector Normal) override;
 virtual void BunniarDragged_Implementation(ABBSBBunniarCompanion* Buddy,FVector2D Delta,FVector2D Total) override;
 virtual void BunniarGesture_Implementation(ABBSBBunniarCompanion* Buddy,EBBSBFieldGesture G,FVector2D Direction,float Seconds) override;
 virtual void BunniarReleased_Implementation(ABBSBBunniarCompanion* Buddy) override;
private:
 UPROPERTY() TObjectPtr<USphereComponent> HatchEntrance;
 TArray<FTransform> Closed;double HeldAt=0;
 FTransform DoorFrame;
 FVector DoorAxis=FVector::RightVector,DragMotion=FVector::ZeroVector;
 float DoorTravel=200,CapturedProgress=0;
 bool bSurfacesRegistered=false;
 UFUNCTION() void OnChestLootGranted(ABBSBCharacter* Character, UBBSBItemDefinition* Item, int32 Quantity);
 bool IsDirectDrag() const;
 bool IsHatchOpen() const;
 void UpdatePhysicalPresentation(bool bSweepMotion=false,float PreviousPainted=0);
 void RegisterPhysicalSurfaces();
 void BuildPlacementSurfaces();
 void CaptureSurfaceHomes();
 void SyncClimbableFrame();
 void UpdateClimbAvailability();
 FTransform SurfaceHome(int32 Index) const;
 float LadderRetractDistance() const;
 float ProjectedDragProgress(ABBSBBunniarCompanion* Buddy,FVector2D Delta,FVector2D Total) const;
};
UCLASS(Blueprintable)
class BBSB_API ABBSBStage01NPC : public ABBSBInteractionNPC
{
 GENERATED_BODY()
public:
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TObjectPtr<ABBSBStage01Director> Director;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") int32 CarNumber=6;
 virtual void BeginPlay() override;
 virtual bool BunniarQuickUse_Implementation(ABBSBBunniarCompanion* Buddy) override;
 virtual void BunniarAttached_Implementation(ABBSBBunniarCompanion* Buddy,FVector P,FVector N) override;
};
/** Ordinary song has no chase. Its individual shots keep their launch trajectories. */
UCLASS(Blueprintable)
class BBSB_API ABBSBStage01Singer : public ABBSBInkEnemy,public IBBSBBunniarSurface,public IBBSBCarryTarget
{
 GENERATED_BODY()
public:
 ABBSBStage01Singer();
 virtual void OnConstruction(const FTransform& Transform) override;
#if WITH_EDITOR
 virtual void PostDuplicate(EDuplicateMode::Type Mode) override;
 virtual void PostEditImport() override;
#endif
 virtual void BeginPlay() override;
 virtual void Tick(float DT) override;
 virtual float TakeDamage(float Amount,const FDamageEvent& Event,AController* Controller,AActor* Causer) override;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<USkeletalMeshComponent> SingerMesh;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TObjectPtr<ABBSBStage01Director> Director;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Carry") TObjectPtr<UStaticMeshComponent> CarryBody;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Carry") TObjectPtr<USphereComponent> GrabSurface;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Carry") TObjectPtr<UBBSBGrabbable> GrabInteraction;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Carry") bool bCarryEnabled=false;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Carry") FBBSBCarrySettings CarrySettings;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Carry",meta=(ClampMin=".1",Units="kg")) float CarryMassKg=1.5f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Carry|Glide",meta=(ClampMin=".1")) float ThrowGlideDrag=1.7f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Carry|Glide",meta=(ClampMin="10",Units="cm/s")) float ThrowGlideFallSpeed=110.f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Carry|Glide",meta=(ClampMin="10",Units="cm/s^2")) float ThrowGlideVerticalAcceleration=420.f;
 UPROPERTY(Transient,VisibleAnywhere,BlueprintReadOnly,Category="Carry|Glide") bool bThrowGliding=false;

 // Serialized names retained to migrate old maps, blueprints and carry poses.
 UPROPERTY() TObjectPtr<ABBSBStage01CarrySinger> Carrier;
 UPROPERTY() bool bSpawnCarrierIfMissing=false;
 UPROPERTY() TSubclassOf<ABBSBStage01CarrySinger> CarrierClass;
 UPROPERTY() FTransform CarrierOffset=FTransform(FVector(0,0,-25));
 UPROPERTY(VisibleInstanceOnly,Category="Placement") FString LegacyCarrierSaveKey;

 bool UsesCarryBody() const;
 virtual FBBSBCarryMotion* GetCarryMotion() const override;
 virtual UPrimitiveComponent* CarrySurfaceComponent() const override;
 virtual bool TraceCarryAim(FVector From,FVector To,FHitResult& Hit) const override;
 virtual FText BunniarInteractionText_Implementation() const override;
 virtual void BunniarAttached_Implementation(ABBSBBunniarCompanion* Buddy,FVector Point,FVector Normal) override;
 virtual void BunniarArrived_Implementation(ABBSBBunniarCompanion* Buddy) override;
 virtual void BunniarReleased_Implementation(ABBSBBunniarCompanion* Buddy) override;
 UFUNCTION(BlueprintCallable,Category="Placement") void ImportLegacyCarrierSettings();
 void RestoreCarryPose(const FTransform& Pose,const FVector& Velocity,const FVector& AngularVelocity,bool bSimulating);
 void SyncBodyToPlacement();
 void UpdateDefeatCollision();
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") EBBSBStage01Voice Voice=EBBSBStage01Voice::Ambient;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") FName SingerId;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") bool bParticipatesInStory=true;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") int32 VoiceIndex=0;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float SongBPM=88;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float QuietSecondsAfterCarry=7;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float SongDamage=4;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float SongSpeed=450;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float HearingRadius=1700;
 /** Maximum distance from the singing pivot to the supporting surface. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01|Song",meta=(ClampMin="10",ClampMax="400",Units="cm")) float SongSupportDistance=120.f;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) bool bSilenced=false;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) double QuietUntil=-100;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) int32 SongShots=0;
 UFUNCTION(BlueprintCallable) void SilenceFor(float Seconds);
 UFUNCTION(BlueprintCallable) void Rearm();
 virtual void EndPlay(EEndPlayReason::Type Reason) override;
 void FireAt(FVector Point,float Speed,float Damage,int32 Count=1,float Spread=0);
 bool IsSongEnabled() const;
 void UpdateSongPresentation();
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Stage01|Song") bool bSongAttached=false;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Stage01|Song") FVector SongSurfacePoint=FVector::ZeroVector;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Stage01|Song") FVector SongSurfaceNormal=FVector::UpVector;
private:
 UPROPERTY() TObjectPtr<UBBSBCarryMovementComponent> CarryMovement;
 FBBSBCarryState CarryState;
 TUniquePtr<FBBSBCarryMotion> CarryMotion;
 FTransform CarryBodyLocal;
 FTransform HeldMeshLocalFrame;
 FTransform CarryHome;
 FVector CapsuleOffset=FVector::ZeroVector;
 FQuat CapsuleRotationOffset=FQuat::Identity;
 void ConfigureCarryBody();
 void TickCarryBody(float DeltaSeconds);
 void SyncCapsuleToCarryBody();
 void BeginCarryGlide();
 void EndCarryGlide(bool bLanded);
 bool HasCarryGlideSupport() const;
 void TickCarryGlide(float DeltaSeconds);
 FVector AdvanceCarryThrow(FVector Velocity,float DeltaSeconds) const;
 ABBSBCharacter* SongPlayer() const;
 TWeakObjectPtr<UPrimitiveComponent> SongSurface;
 FVector SongLocalPoint,SongLocalNormal;
 double NextSurfaceProbe=0,LastSongPoseAt=-1;
 FVector PreviousSongOrigin=FVector::ZeroVector,PreviousSupportPoint=FVector::ZeroVector;
 TWeakObjectPtr<UPrimitiveComponent> PreviousSongSurface;
public:
private:
 int64 LastBeat=MIN_int64;bool bReportedQuiet=false;
 FTransform MeshRest;
};
/** Uses the same pickup, camera-plane dragging, wheel rotation and throwing as other carry objects. */
UCLASS(Blueprintable)
class BBSB_API ABBSBStage01CarrySinger : public ABBSBCarryObject
{
 GENERATED_BODY()
public:
 ABBSBStage01CarrySinger();
 virtual void OnConstruction(const FTransform& Transform) override;
 virtual UPrimitiveComponent* CarrySurfaceComponent() const override;
 virtual bool TraceCarryAim(FVector From,FVector To,FHitResult& Hit) const override;
 virtual void BeginPlay() override;
 virtual void Tick(float DT) override;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TObjectPtr<ABBSBStage01Singer> Singer;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<USkeletalMeshComponent> BunniarMesh;
 /** Round interaction surface follows the visible body, independently of its physics carrier. */
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<USphereComponent> GrabSurface;
 FTransform HeldMeshTransform() const { return HeldMeshLocalFrame*GetActorTransform(); }
 virtual FText BunniarInteractionText_Implementation() const override;
 virtual void BunniarAttached_Implementation(ABBSBBunniarCompanion* Buddy,FVector P,FVector N) override;
 virtual void BunniarArrived_Implementation(ABBSBBunniarCompanion* Buddy) override;
 virtual void BunniarReleased_Implementation(ABBSBBunniarCompanion* Buddy) override;
 UPROPERTY(Transient,VisibleAnywhere,BlueprintReadOnly,Category="Thrown glide") bool bThrowGliding=false;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Thrown glide",meta=(ClampMin="0.1")) float ThrowGlideDrag=1.7f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Thrown glide",meta=(ClampMin="10",Units="cm/s")) float ThrowGlideFallSpeed=110.f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Thrown glide",meta=(ClampMin="10",Units="cm/s^2")) float ThrowGlideVerticalAcceleration=420.f;
private:
 FTransform HeldMeshLocalFrame;
 FVector SongHome;
 void BeginThrowGlide();
 void EndThrowGlide(bool Landed);
 bool HasGlideSupport() const;
 void TickThrowGlide(float DT);
 FVector AdvanceThrowVelocity(FVector Velocity, float DeltaSeconds) const override;
};
UCLASS(Blueprintable)
class BBSB_API ABBSBStage01Director : public AActor
{
 GENERATED_BODY()
 friend class UBBSBSessionSubsystem;
public:
 ABBSBStage01Director();
 virtual void BeginPlay() override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 virtual void Tick(float DT) override;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") bool bPersistProgress=true;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") FString SaveSlotName=TEXT("BBSB_Stage01Story_v1");
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") bool bEnforceTutorialLoadout=true;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float TrioBPM=88;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float CaptainBPM=96;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float GrabWindow=.18f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float GrabDamage=6;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") float RevealSeconds=2.2f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01|Recovery") bool bRecoverFromCliffFall=true;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01|Recovery") float RecoveryFloorZ=5600;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TSoftObjectPtr<UBBSBItemDefinition> RepairTool;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TSoftObjectPtr<UBBSBItemDefinition> TrioReward;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TSoftObjectPtr<UBBSBItemDefinition> HarmonyOrb;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TObjectPtr<ABBSBRespawnPoint> CabinCheckpoint;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TObjectPtr<ABBSBRespawnPoint> UtilityCheckpoint;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TObjectPtr<ABBSBRespawnPoint> ArtCheckpoint;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") TObjectPtr<AActor> CaptainLight;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement",meta=(MakeEditWidget)) FVector TrioCenter;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Stage01") FRotator TrioFrame;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement",meta=(MakeEditWidget)) FVector CaptainCenter;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement",meta=(MakeEditWidget)) FVector RoofEntry;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement",meta=(MakeEditWidget)) FVector TrioEntry;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement",meta=(MakeEditWidget)) FVector CargoLanding;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement",meta=(MakeEditWidget)) FTransform BookstandPose;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Placement") bool bLocalPlacement=false;
 UPROPERTY(EditInstanceOnly,BlueprintReadWrite,Category="Placement|Anchors") TObjectPtr<AActor> OpeningAnchor;
 UPROPERTY(EditInstanceOnly,BlueprintReadWrite,Category="Placement|Anchors") TObjectPtr<AActor> RoofAnchor;
 UPROPERTY(EditInstanceOnly,BlueprintReadWrite,Category="Placement|Anchors") TObjectPtr<AActor> TrioAnchor;
 UPROPERTY(EditInstanceOnly,BlueprintReadWrite,Category="Placement|Anchors") TObjectPtr<AActor> CaptainAnchor;
 UFUNCTION(BlueprintPure,Category="Placement") FVector WorldRoofEntry() const { return RoofAnchor ? RoofAnchor->GetActorLocation():PlacementPoint(RoofEntry); }
 UFUNCTION(BlueprintPure,Category="Placement") FVector WorldTrioEntry() const { return PlacementPoint(TrioEntry); }
 UFUNCTION(BlueprintPure,Category="Placement") FVector WorldTrioCenter() const { return TrioAnchor ? TrioAnchor->GetActorLocation():PlacementPoint(TrioCenter); }
 UFUNCTION(BlueprintPure,Category="Placement") FVector WorldCaptainCenter() const { return CaptainAnchor ? CaptainAnchor->GetActorLocation():PlacementPoint(CaptainCenter); }
 UFUNCTION(BlueprintPure,Category="Placement") FRotator WorldTrioFrame() const { return bLocalPlacement ? (GetActorQuat()*TrioFrame.Quaternion()).Rotator():TrioFrame; }
 UFUNCTION(BlueprintPure,Category="Placement") FTransform WorldBookstandPose() const { return OpeningAnchor ? OpeningAnchor->GetActorTransform():bLocalPlacement ? BookstandPose*GetActorTransform():BookstandPose; }
 UFUNCTION(BlueprintCallable,CallInEditor,Category="Placement") void ConvertToLocalPlacement();
 void RegisterDevice(ABBSBStage01Device* Device);
 void RegisterSinger(ABBSBStage01Singer* Singer);
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) EBBSBStage01Phase Phase=EBBSBStage01Phase::Opening;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TSet<FName> Solved;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TSet<FName> Quieted;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TArray<TObjectPtr<ABBSBStage01Device>> Devices;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TArray<TObjectPtr<ABBSBStage01Singer>> Singers;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) bool bRewardGranted=false;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) int32 Tea=0;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) int32 GrabNoteIndex=0;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) int32 GrabSuccesses=0;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) bool bGrabActive=false;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) bool bGrabWarning=false;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) bool bLaneWarning=false;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) int32 WarningLane=0;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) FVector GrabPoint;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) float GrabWarningRadius=230;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) FString Caption;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) FGuid ToolInstance;
 UFUNCTION(BlueprintCallable) bool UseDevice(ABBSBStage01Device* Device);
 void ReceiveToolChestLoot(ABBSBStage01Device* Device, ABBSBCharacter* Character, UBBSBItemDefinition* Item);
 UFUNCTION(BlueprintCallable) void TalkTo(ABBSBStage01NPC* NPC);
 UFUNCTION(BlueprintCallable) void UseTea();
 void UsePadTea();
 UFUNCTION(BlueprintCallable) void ResetDraft();
 UFUNCTION(BlueprintCallable) bool BeginGrab(ABBSBStage01Singer* Source);
 UFUNCTION(BlueprintCallable) void EndGrab();
 UFUNCTION(BlueprintPure) FString Objective() const;
 UFUNCTION(BlueprintPure) FVector ObjectivePoint() const;
 UFUNCTION(BlueprintPure) uint8 GrabMask(int32 Index) const;
 UFUNCTION(BlueprintPure) float GrabNoteSeconds(int32 Index) const;
 UFUNCTION(BlueprintPure) ABBSBCharacter* PlayerCharacter() const { return Player; }
 /** Completed world objectives are independent of whether their quest has been introduced. */
 UFUNCTION(BlueprintPure) bool HasCompletedObjective(EBBSBStage01Node Kind) const;
 UFUNCTION(BlueprintPure) bool HasTool() const { return HasCompletedObjective(EBBSBStage01Node::ToolCache); }
 void ReportQuiet(ABBSBStage01Singer* Singer);
 void Say(const FString& Text,float Seconds=5);
 bool MoveAlongLadder(FVector Destination,float Seconds=1.2f,float Clearance=60,FVector Access=FVector::ZeroVector);
 UFUNCTION() void RefillAtCheckpoint(ABBSBCharacter* Character);
private:
 UPROPERTY(Transient) TObjectPtr<ABBSBCharacter> Player;
 UPROPERTY(Transient) TObjectPtr<UInputComponent> Controls;
 UPROPERTY(Transient) TObjectPtr<UAudioComponent> CaptainAudio;
 UPROPERTY(Transient) TObjectPtr<USoundWaveProcedural> CaptainMelody;
 UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> WarningRing;
 UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LaneWarningMesh;
 TWeakObjectPtr<ABBSBStage01Singer> GrabSource;
 double StartedAt=0,CaptionUntil=0,NextGrabAt=0,GrabWarningAt=0,GrabEpoch=0,LastMelodyAt=-100;
 int64 SongBeat=MIN_int64;bool bBound=false,bSavedHUD=false,bMoveIgnored=false,bPlayerWasDead=false,bLadderMoving=false,bToolEquipPending=false;
 int32 GrabCount=6;FVector GrabLocation,LadderFrom,LadderTo,LadderAccess;double LadderStarted=0;float LadderDuration=1,LadderClearance=60;double NextLaneAt=0,LaneImpactAt=0;
 TArray<bool> GrabResolved;
 UPROPERTY(Transient) TObjectPtr<ACameraActor> RevealCamera;
 TWeakObjectPtr<AActor> RevealPrevious;double RevealUntil=0,LastRewardTry=-100;
 void BeginReveal();void TickReveal();void FinishReveal();void TryGrantReward();
 FVector PlacementPoint(FVector P) const { return bLocalPlacement ? GetActorTransform().TransformPosition(P):P; }
 void BindPlayer();
 EBBSBStage01Phase ResolveObjectivePhase(EBBSBStage01Phase Requested) const;
 void CompleteObjective(ABBSBStage01Device* Device);
 void Advance(EBBSBStage01Phase NewPhase);
 void SaveProgress();
 void ApplyProgress();
 void TickCombat(float DT);
 void TickGrab(float DT);
 void TickMusic();
 void UpdateTutorialGate();
 void RestoreToolSelection(FGuid SavedTool);
 bool GiveRepairTool();
 void FinishToolRecovery(ABBSBStage01Device* Device);
 bool AllQuiet(EBBSBStage01Voice Voice) const;
 void ClearEncounterShots();
 ABBSBStage01Device* FindNode(EBBSBStage01Node Kind) const;
};
UCLASS()
class BBSB_API ABBSBStage01HUD : public ABBSBPuzzleFieldHUD
{
 GENERATED_BODY()
public:
 virtual void DrawHUD() override;
};
