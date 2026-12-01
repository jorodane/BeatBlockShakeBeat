#pragma once

#include "CoreMinimal.h"
#include "Hunting/BBSBItem.h"
#include "Subsystems/WorldSubsystem.h"
#include "BBSBFieldLoot.generated.h"

class UBBSBHuntingComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
class UBBSBLootTable;
struct FCollisionQueryParams;

USTRUCT()
struct FBBSBFieldLoot
{
 GENERATED_BODY()

 UPROPERTY() FBBSBInventoryEntry Entry;
 FVector Location=FVector::ZeroVector;
 bool bConcertoReward=false;
 bool IsAvailable() const { return Entry.Item && Entry.Quantity>0 && !bCollecting; }

 FVector RestLocation=FVector::ZeroVector;
 FVector StartLocation=FVector::ZeroVector;
 FVector Velocity=FVector::ZeroVector;
 double StartedAt=0.;
 float FlightSeconds=0.f;
 float Gravity=0.f;
 float CollectionSeconds=.42f;
 float HoverHeight=90.f;
 float SpriteSize=48.f;
 bool bDropping=false;
 bool bDeflected=false;
 bool bCollecting=false;
 TWeakObjectPtr<AActor> Source;
 TWeakObjectPtr<UBBSBHuntingComponent> Collector;
 int32 MeshBatch=INDEX_NONE, MeshSlot=INDEX_NONE;
 int32 BeamBatch=INDEX_NONE, BeamSlot=INDEX_NONE;
};

USTRUCT()
struct FBBSBLootRenderBatch
{
 GENERATED_BODY()
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Mesh;
 TArray<FTransform> Transforms;
 TArray<int32> FreeSlots;
 bool bChanged=false;
};

/** The gameplay and presentation data for loose loot in one world. */
UCLASS()
class BBSB_API UBBSBFieldLootSubsystem : public UTickableWorldSubsystem
{
 GENERATED_BODY()

public:
 virtual void OnWorldBeginPlay(UWorld& World) override;
 virtual void Tick(float DeltaSeconds) override;
 virtual TStatId GetStatId() const override;
 virtual void Deinitialize() override;

 static UBBSBFieldLootSubsystem* Get(const UObject* Context);
 static FBBSBInventoryEntry MakePayload(UBBSBItemDefinition* Item,int32 Quantity);
 int32 AddPickup(const FBBSBInventoryEntry& Entry,FVector Position,AActor* Source=nullptr,bool bConcertoReward=false,
                 float CollectionSeconds=.42f,float HoverHeight=90.f,float SpriteSize=48.f);
 void Scatter(int32 Id,FVector Rest,float Seconds,float ArcHeight);
 void Consume(int32 Id,int32 Quantity,UBBSBHuntingComponent* Collector);
 void Clear();
 void Remove(int32 Id);
 void PrepareTable(const UBBSBLootTable* Table);
 const FBBSBFieldLoot* Find(int32 Id) const { return Drops.Find(Id); }
 const TMap<int32,FBBSBFieldLoot>& GetDrops() const { return Drops; }
 UFUNCTION(BlueprintPure,Category="Loot") int32 AvailableDropCount() const;
 UFUNCTION(BlueprintPure,Category="Loot") int32 RenderBatchCount() const { return Batches.Num(); }

 /** Ray or assisted cone selection with the same cover and reach checks used for props. */
 int32 FindPickup(FVector Eye,FVector Direction,FVector TraceOrigin,FVector ReachOrigin,float Range,float MaxAngle,
                  float MaxPerpendicular,bool bCamera,const FCollisionQueryParams& Query,float& BestScore,FVector& HitPoint) const;

private:
 void PrepareRenderer();
 int32 AddBatch(UStaticMesh* Mesh,UMaterialInterface* Material,int32 Reserve);
 void PrepareItem(UBBSBItemDefinition* Item);
 int32 AddSlot(int32 Batch);
 void ReleaseSlot(int32 Batch,int32 Slot);
 void SetSlot(int32 Batch,int32 Slot,const FTransform& Pose);
 void UpdateVisual(int32 Id,FBBSBFieldLoot& Drop,double Now,const FVector& CameraLocation,const FQuat& CameraRotation);
 void TickDrop(FBBSBFieldLoot& Drop,float DeltaSeconds,double Now);
 void FinishDrop(FBBSBFieldLoot& Drop,FVector Location);
 bool TickCollection(FBBSBFieldLoot& Drop,double Now);
 void ReleaseVisual(FBBSBFieldLoot& Drop);

 UPROPERTY(Transient) TObjectPtr<AActor> RenderHost;
 UPROPERTY(Transient) TObjectPtr<UStaticMesh> SphereMesh;
 UPROPERTY(Transient) TObjectPtr<UStaticMesh> PlaneMesh;
 UPROPERTY(Transient) TMap<int32,FBBSBFieldLoot> Drops;
 UPROPERTY(Transient) TArray<FBBSBLootRenderBatch> Batches;
 UPROPERTY(Transient) TMap<TObjectPtr<UBBSBItemDefinition>,int32> ItemBatches;
 UPROPERTY(Transient) TSet<TObjectPtr<UBBSBItemDefinition>> PendingBatches;
 int32 NoteBatch=INDEX_NONE,EcstaticBatch=INDEX_NONE;
 int32 ItemFallback[5]={INDEX_NONE,INDEX_NONE,INDEX_NONE,INDEX_NONE,INDEX_NONE};
 int32 BeamBatch[5]={INDEX_NONE,INDEX_NONE,INDEX_NONE,INDEX_NONE,INDEX_NONE};
 int32 NextId=1;
};
