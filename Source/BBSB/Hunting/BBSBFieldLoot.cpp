#include "Hunting/BBSBFieldLoot.h"

#include "Camera/PlayerCameraManager.h"
#include "Combat/BBSBCombatVisuals.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Hunting/BBSBHunting.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
 constexpr float PickupRadius=23.f;
 const FTransform HiddenInstance(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector);

 int32 RarityIndex(const UBBSBItemDefinition& Item) { return FMath::Clamp(int32(Item.Rarity),0,4); }

 template<typename T>
 T* LoadVisual(const TCHAR* Path) { return LoadObject<T>(nullptr,Path); }
}

UBBSBFieldLootSubsystem* UBBSBFieldLootSubsystem::Get(const UObject* Context)
{
 UWorld* World=Context ? Context->GetWorld():nullptr;
 return World && World->IsGameWorld() ? World->GetSubsystem<UBBSBFieldLootSubsystem>():nullptr;
}

void UBBSBFieldLootSubsystem::OnWorldBeginPlay(UWorld& World)
{
 Super::OnWorldBeginPlay(World);
 if(World.IsGameWorld())PrepareRenderer();
}

TStatId UBBSBFieldLootSubsystem::GetStatId() const
{
 RETURN_QUICK_DECLARE_CYCLE_STAT(UBBSBFieldLootSubsystem,STATGROUP_Tickables);
}

void UBBSBFieldLootSubsystem::Deinitialize()
{
 Drops.Reset();ItemBatches.Reset();PendingBatches.Reset();Batches.Reset();
 if(IsValid(RenderHost) && !GetWorld()->bIsTearingDown)RenderHost->Destroy();
 RenderHost=nullptr;
 Super::Deinitialize();
}

void UBBSBFieldLootSubsystem::PrepareRenderer()
{
 if(IsValid(RenderHost))return;
 FActorSpawnParameters Params;
 Params.Name=MakeUniqueObjectName(GetWorld()->PersistentLevel,AActor::StaticClass(),TEXT("BBSBFieldLootRenderer"));
 Params.ObjectFlags|=RF_Transient;
 RenderHost=GetWorld()->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Params);
 if(!RenderHost)return;
 RenderHost->SetActorEnableCollision(false);
 auto* Root=NewObject<USceneComponent>(RenderHost,TEXT("LootInstances"),RF_Transient);
 RenderHost->SetRootComponent(Root);
 Root->SetMobility(EComponentMobility::Movable);
 Root->RegisterComponent();

 SphereMesh=LoadVisual<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
 PlaneMesh=LoadVisual<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane"));
 auto* SpriteMaterial=LoadVisual<UMaterialInterface>(TEXT("/Game/BBSB/Hunting/Rewards/MI_ResourceSprite.MI_ResourceSprite"));
 auto Sprite=[this,SpriteMaterial](const TCHAR* Texture)
 {
  auto* MID=SpriteMaterial ? UMaterialInstanceDynamic::Create(SpriteMaterial,RenderHost):nullptr;
  if(MID)
  {
   MID->SetTextureParameterValue(TEXT("Icon"),LoadVisual<UTexture2D>(Texture));
   MID->SetScalarParameterValue(TEXT("GlowStrength"),2.2f);
   MID->SetScalarParameterValue(TEXT("Opacity"),1.f);
  }
  return AddBatch(PlaneMesh,MID,64);
 };
 NoteBatch=Sprite(TEXT("/Game/BBSB/Hunting/Rewards/T_Resource_Note.T_Resource_Note"));
 EcstaticBatch=Sprite(TEXT("/Game/BBSB/Hunting/Rewards/T_Resource_Ecstatic.T_Resource_Ecstatic"));

 auto* Beam=LoadVisual<UMaterialInterface>(TEXT("/Game/BBSB/Hunting/Materials/MI_LootBeam.MI_LootBeam"));
 const FLinearColor Colors[]={FLinearColor(.76f,.78f,.80f),FLinearColor(.55f,.90f,.63f),
  FLinearColor(.43f,.72f,1.f),FLinearColor(.76f,.47f,1.f),FLinearColor(1.f,.74f,.34f)};
 for(int32 Grade=0;Grade<UE_ARRAY_COUNT(ItemFallback);++Grade)
 {
  ItemFallback[Grade]=AddBatch(SphereMesh,nullptr,8);
  if(Batches.IsValidIndex(ItemFallback[Grade]))BBSBCombatVisuals::Tint(Batches[ItemFallback[Grade]].Mesh,Colors[Grade]);
  auto* MID=Beam ? UMaterialInstanceDynamic::Create(Beam,RenderHost):nullptr;
  if(MID)
  {
   MID->SetVectorParameterValue(TEXT("Tint"),Colors[Grade]);
   MID->SetScalarParameterValue(TEXT("Opacity"),.52f);
   BeamBatch[Grade]=AddBatch(PlaneMesh,MID,8);
  }
 }
}

int32 UBBSBFieldLootSubsystem::AddBatch(UStaticMesh* StaticMesh,UMaterialInterface* Material,int32 Reserve)
{
 if(!RenderHost || !StaticMesh)return INDEX_NONE;
 auto* Mesh=NewObject<UInstancedStaticMeshComponent>(RenderHost,NAME_None,RF_Transient);
 Mesh->SetupAttachment(RenderHost->GetRootComponent());
 Mesh->SetMobility(EComponentMobility::Movable);
 Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Mesh->SetCanEverAffectNavigation(false);
 Mesh->SetCastShadow(false);
 Mesh->SetReceivesDecals(false);
 Mesh->SetStaticMesh(StaticMesh);
 if(Material)Mesh->SetMaterial(0,Material);
 Mesh->RegisterComponent();

 const int32 Index=Batches.AddDefaulted();
 auto& Batch=Batches[Index];Batch.Mesh=Mesh;
 Mesh->PreAllocateInstancesMemory(Reserve);
 Batch.Transforms.Init(HiddenInstance,Reserve);
 Mesh->AddInstances(Batch.Transforms,false,false,false);
 for(int32 Slot=Reserve-1;Slot>=0;--Slot)Batch.FreeSlots.Add(Slot);
 return Index;
}

void UBBSBFieldLootSubsystem::PrepareItem(UBBSBItemDefinition* Item)
{
 if(!IsValid(Item) || Item->IsFieldResource() || ItemBatches.Contains(Item))return;
 if(!RenderHost)return;
 const int32 Batch=AddBatch(Item->WorldMesh ? Item->WorldMesh.Get():SphereMesh.Get(),nullptr,6);
 if(!Batches.IsValidIndex(Batch))return;
 BBSBCombatVisuals::Tint(Batches[Batch].Mesh,Item->Color);
 ItemBatches.Add(Item,Batch);
}

void UBBSBFieldLootSubsystem::PrepareTable(const UBBSBLootTable* Table)
{
 if(!Table)return;
 PrepareRenderer();
 for(const auto& Drop:Table->Drops)PrepareItem(Drop.Item);
}

int32 UBBSBFieldLootSubsystem::AddSlot(int32 BatchIndex)
{
 if(!Batches.IsValidIndex(BatchIndex))return INDEX_NONE;
 auto& Batch=Batches[BatchIndex];
 if(!Batch.FreeSlots.IsEmpty())return Batch.FreeSlots.Pop(EAllowShrinking::No);
 const int32 Slot=Batch.Mesh->AddInstance(HiddenInstance);
 if(Slot!=INDEX_NONE)Batch.Transforms.Add(HiddenInstance);
 return Slot;
}

void UBBSBFieldLootSubsystem::ReleaseSlot(int32 Batch,int32 Slot)
{
 if(!Batches.IsValidIndex(Batch) || !Batches[Batch].Transforms.IsValidIndex(Slot))return;
 SetSlot(Batch,Slot,HiddenInstance);
 Batches[Batch].FreeSlots.Add(Slot);
}

void UBBSBFieldLootSubsystem::SetSlot(int32 BatchIndex,int32 Slot,const FTransform& Pose)
{
 if(!Batches.IsValidIndex(BatchIndex) || !Batches[BatchIndex].Transforms.IsValidIndex(Slot))return;
 auto& Batch=Batches[BatchIndex];
 if(Batch.Transforms[Slot].Equals(Pose))return;
 Batch.Transforms[Slot]=Pose;
 Batch.bChanged=true;
}

FBBSBInventoryEntry UBBSBFieldLootSubsystem::MakePayload(UBBSBItemDefinition* Item,int32 Quantity)
{
 FBBSBInventoryEntry Entry;Entry.Item=Item;Entry.Quantity=Quantity;
 if(Item && Item->EquipmentKind==EBBSBItemEquipmentKind::Weapon)
 {
  Entry.Quantity=1;Entry.InstanceId=FGuid::NewGuid();
  const int32 Level=FMath::Max(1,Item->MinimumDropLevel),Sockets=FMath::Max(0,Item->MinimumDropSockets);
  Entry.WeaponLevel=FMath::RandRange(Level,FMath::Max(Level,Item->MaximumDropLevel));
  Entry.SocketCount=FMath::RandRange(Sockets,FMath::Max(Sockets,Item->MaximumDropSockets));
  Entry.NormalizeWeapon();
 }
 return Entry;
}

int32 UBBSBFieldLootSubsystem::AddPickup(const FBBSBInventoryEntry& Entry,FVector Position,AActor* Source,bool bConcertoReward,
                                        float CollectionSeconds,float HoverHeight,float SpriteSize)
{
 if(!Entry.Item || Entry.Quantity<=0 || Position.ContainsNaN() || NextId==MAX_int32)return INDEX_NONE;
 const int32 Id=NextId++;
 auto& Drop=Drops.Add(Id);
 Drop.Entry=Entry;Drop.Location=Position;Drop.Source=Source;Drop.bConcertoReward=bConcertoReward;
 Drop.CollectionSeconds=CollectionSeconds;Drop.HoverHeight=HoverHeight;Drop.SpriteSize=SpriteSize;
 if(!Entry.Item->IsFieldResource() && !ItemBatches.Contains(Entry.Item))PendingBatches.Add(Entry.Item);
 return Id;
}

void UBBSBFieldLootSubsystem::Scatter(int32 Id,FVector Rest,float Seconds,float ArcHeight)
{
 auto* Drop=Drops.Find(Id);
 if(!Drop || !Drop->IsAvailable())return;
 if(Drop->Entry.Item->IsFieldResource())Rest.Z+=Drop->HoverHeight-16.f;
 Drop->StartLocation=Drop->Location;Drop->RestLocation=Rest;
 Drop->StartedAt=GetWorld()->GetTimeSeconds();Drop->bDropping=true;Drop->bDeflected=false;
 Drop->FlightSeconds=FMath::Clamp(Seconds*FMath::FRandRange(.87f,1.13f),.2f,2.f);
 Drop->Gravity=8.f*FMath::Max(20.f,ArcHeight)*FMath::FRandRange(.88f,1.12f)/FMath::Square(Drop->FlightSeconds);
 Drop->Velocity=(Rest-Drop->Location)/Drop->FlightSeconds+FVector::UpVector*(Drop->Gravity*Drop->FlightSeconds*.5f);
}

void UBBSBFieldLootSubsystem::FinishDrop(FBBSBFieldLoot& Drop,FVector Location)
{
 Drop.Location=Location;Drop.RestLocation=Location;Drop.Velocity=FVector::ZeroVector;Drop.bDropping=false;
}

void UBBSBFieldLootSubsystem::TickDrop(FBBSBFieldLoot& Drop,float DeltaSeconds,double Now)
{
 FCollisionQueryParams Query(SCENE_QUERY_STAT(BBSBLootScatter),false,Drop.Source.Get());
 float Left=FMath::Clamp(DeltaSeconds,0.f,.12f);
 while(Drop.bDropping && Left>UE_KINDA_SMALL_NUMBER)
 {
  const float Step=FMath::Min(Left,1.f/90.f);Left-=Step;
  const FVector End=Drop.Location+Drop.Velocity*Step-FVector::UpVector*(Drop.Gravity*Step*Step*.5f);
  Drop.Velocity.Z-=Drop.Gravity*Step;
  FHitResult Hit;
  if(!GetWorld()->SweepSingleByObjectType(Hit,Drop.Location,End,FQuat::Identity,BBSBCombatVisuals::GeometryTypes(),
       FCollisionShape::MakeSphere(6.f),Query)) { Drop.Location=End;continue; }
  const float Height=Drop.Entry.Item->IsFieldResource() ? Drop.HoverHeight-14.f:0.f;
  if(Hit.ImpactNormal.Z>.45f && Drop.Velocity.Z<0)
   FinishDrop(Drop,Hit.ImpactPoint+Hit.ImpactNormal*14.f+FVector::UpVector*Height);
  else
  {
   Drop.Location=Hit.Location+Hit.ImpactNormal*(Hit.bStartPenetrating ? 9.f:1.f);
   Drop.bDeflected=true;Drop.Velocity=FMath::GetReflectionVector(Drop.Velocity,Hit.ImpactNormal)*.32f;
  }
 }
 const double Age=Now-Drop.StartedAt;
 if(Drop.bDropping && !Drop.bDeflected && Age>=Drop.FlightSeconds)FinishDrop(Drop,Drop.RestLocation);
 else if(Drop.bDropping && Age>3.)
 {
  FHitResult Floor;FVector Goal=Drop.RestLocation;
  if(GetWorld()->LineTraceSingleByObjectType(Floor,Drop.Location+FVector::UpVector*40,Drop.Location-FVector::UpVector*2000,
        BBSBCombatVisuals::GeometryTypes(),Query))
   Goal=Floor.ImpactPoint+Floor.ImpactNormal*14.f+FVector::UpVector*(Drop.Entry.Item->IsFieldResource() ? Drop.HoverHeight-14.f:0.f);
  FinishDrop(Drop,Goal);
 }
}

void UBBSBFieldLootSubsystem::Consume(int32 Id,int32 Quantity,UBBSBHuntingComponent* Collector)
{
 auto* Drop=Drops.Find(Id);
 if(!Drop || !Drop->IsAvailable() || Quantity<=0 || !Collector)return;
 const int32 Taken=FMath::Min(Quantity,Drop->Entry.Quantity);
 Drop->Entry.Quantity-=Taken;
 if(Drop->Entry.Quantity>0)
 {
  const auto Entry=Drop->Entry;
  const int32 Flight=AddPickup(Entry,Drop->Location,Drop->Source.Get(),Drop->bConcertoReward,Drop->CollectionSeconds,Drop->HoverHeight,Drop->SpriteSize);
  Drop=Drops.Find(Flight);
  if(!Drop)return;
 }
 // Keep the collected size for the animation. A collecting record is never available or saved.
 Drop->Entry.Quantity=Taken;
 Drop->bCollecting=true;Drop->bDropping=false;Drop->Collector=Collector;
 Drop->StartLocation=Drop->Location;Drop->StartedAt=GetWorld()->GetTimeSeconds();
 Drop->FlightSeconds=Drop->Entry.Item->IsFieldResource() ? .22f:FMath::Clamp(Drop->CollectionSeconds,.15f,1.f);
 if(Drop->BeamSlot!=INDEX_NONE)
 {
  ReleaseSlot(Drop->BeamBatch,Drop->BeamSlot);Drop->BeamSlot=INDEX_NONE;
 }
}

bool UBBSBFieldLootSubsystem::TickCollection(FBBSBFieldLoot& Drop,double Now)
{
 const auto* Collector=Drop.Collector.Get();
 if(!Collector)return false;
 const float T=FMath::Clamp(float((Now-Drop.StartedAt)/Drop.FlightSeconds),0.f,1.f);
 if(T>=1.f)return false;
 const FVector Mouth=Collector->CollectionMouth();
 if(Drop.Entry.Item->IsFieldResource())Drop.Location=FMath::Lerp(Drop.StartLocation,Mouth,T*T*(3.f-2.f*T));
 else
 {
  const FVector Axis=(Mouth-Drop.StartLocation).GetSafeNormal();
  FVector Right,Up;Axis.FindBestAxisVectors(Right,Up);
  const float Angle=T*3.f*PI,Radius=FMath::Sin(PI*T)*(1.f-T)*24.f;
  Drop.Location=FMath::Lerp(Drop.StartLocation,Mouth,T*T)+(Right*FMath::Cos(Angle)+Up*FMath::Sin(Angle))*Radius+FVector::UpVector*FMath::Sin(PI*T)*25.f;
 }
 return true;
}

void UBBSBFieldLootSubsystem::UpdateVisual(int32 Id,FBBSBFieldLoot& Drop,double Now,const FVector& CameraLocation,const FQuat& CameraRotation)
{
 auto* Item=Drop.Entry.Item.Get();
 const bool bResource=Item->IsFieldResource();
 const int32 Grade=RarityIndex(*Item);
 const auto* Prepared=ItemBatches.Find(Item);
 const int32 Preferred=bResource ? (Item->RewardResource==EBBSBRewardResource::Note ? NoteBatch:EcstaticBatch):(Prepared ? *Prepared:ItemFallback[Grade]);
 if(Drop.MeshBatch!=Preferred)
 {
  ReleaseSlot(Drop.MeshBatch,Drop.MeshSlot);
  Drop.MeshBatch=Preferred;Drop.MeshSlot=AddSlot(Preferred);
 }
 const FVector GlowLocation=Drop.Location+FVector::UpVector*(Drop.bCollecting ? 0.f:FMath::Sin(Now*2.8+Id)*3.f);
 const float Size=Drop.SpriteSize/100.f*(Drop.Entry.Quantity>1 ? 1.4f:1.f);
 const float Fade=Drop.bCollecting ? FMath::Max(.01f,1.f-float((Now-Drop.StartedAt)/Drop.FlightSeconds)*.98f):1.f;
 const FVector Scale=bResource ? FVector(Size,Size,1):Item->IconGlyph==TEXT("Core") ? FVector(.23f):Item->IconGlyph==TEXT("Shard") ? FVector(.14f,.14f,.3f):FVector(.2f);
 const FQuat Rotation=bResource ? FRotationMatrix::MakeFromXY(CameraRotation.GetRightVector(),-CameraRotation.GetUpVector()).ToQuat():
  FRotator(Drop.bCollecting ? float(Now*220.):0.f,float(FMath::Fmod(Now*(Drop.bCollecting ? 600.:48.),360.)),0).Quaternion();
 SetSlot(Drop.MeshBatch,Drop.MeshSlot,FTransform(Rotation,GlowLocation,Scale*Fade));

 if(!bResource && !Drop.bDropping && !Drop.bCollecting && Batches.IsValidIndex(BeamBatch[Grade]))
 {
  if(Drop.BeamSlot==INDEX_NONE)
  {
   Drop.BeamBatch=BeamBatch[Grade];Drop.BeamSlot=AddSlot(Drop.BeamBatch);
  }
  const FVector Facing=(CameraLocation-Drop.Location).GetSafeNormal2D();
  const FQuat BeamFacing=FRotationMatrix::MakeFromYZ(FVector::UpVector,Facing.IsNearlyZero() ? FVector::ForwardVector:Facing).ToQuat();
  const float Height=140.f+Grade*42.f,Width=10.f+Grade*2.5f;
  SetSlot(Drop.BeamBatch,Drop.BeamSlot,FTransform(BeamFacing,Drop.Location+FVector::UpVector*(Height*.5f-10.f),FVector(Width/100.f,Height/100.f,1.f)));
 }
}

void UBBSBFieldLootSubsystem::Tick(float DeltaSeconds)
{
 Super::Tick(DeltaSeconds);
 if(!RenderHost && !Drops.IsEmpty())PrepareRenderer();
 if(RenderHost && !PendingBatches.IsEmpty())
 {
  auto It=PendingBatches.CreateIterator();
  PrepareItem((*It).Get());It.RemoveCurrent();
 }
 const auto* Camera=UGameplayStatics::GetPlayerCameraManager(this,0);
 const FVector Eye=Camera ? Camera->GetCameraLocation():FVector::ZeroVector;
 const FQuat View=Camera ? Camera->GetCameraRotation().Quaternion():FQuat::Identity;
 const double Now=GetWorld()->GetTimeSeconds();
 for(auto It=Drops.CreateIterator();It;++It)
 {
  auto& Drop=It.Value();
  if(!IsValid(Drop.Entry.Item) || (Drop.bCollecting && !TickCollection(Drop,Now)))
  {
   ReleaseVisual(Drop);It.RemoveCurrent();continue;
  }
  if(Drop.bDropping)TickDrop(Drop,DeltaSeconds,Now);
  UpdateVisual(It.Key(),Drop,Now,Eye,View);
 }
 for(auto& Batch:Batches)if(Batch.bChanged)
 {
  Batch.Mesh->BatchUpdateInstancesTransforms(0,Batch.Transforms,false,true,true);
  Batch.bChanged=false;
 }
}

void UBBSBFieldLootSubsystem::ReleaseVisual(FBBSBFieldLoot& Drop)
{
 ReleaseSlot(Drop.MeshBatch,Drop.MeshSlot);
 ReleaseSlot(Drop.BeamBatch,Drop.BeamSlot);
}

void UBBSBFieldLootSubsystem::Remove(int32 Id)
{
 if(auto* Drop=Drops.Find(Id))
 {
  ReleaseVisual(*Drop);
  Drops.Remove(Id);
 }
}

void UBBSBFieldLootSubsystem::Clear()
{
 for(auto& Entry:Drops)ReleaseVisual(Entry.Value);
 Drops.Reset();
}

int32 UBBSBFieldLootSubsystem::AvailableDropCount() const
{
 int32 Count=0;
 for(const auto& Entry:Drops)if(Entry.Value.IsAvailable())++Count;
 return Count;
}

int32 UBBSBFieldLootSubsystem::FindPickup(FVector Eye,FVector Direction,FVector TraceOrigin,FVector ReachOrigin,float Range,float MaxAngle,
                                         float MaxPerpendicular,bool bCamera,const FCollisionQueryParams& Query,float& BestScore,FVector& HitPoint) const
{
 int32 Target=INDEX_NONE;
 for(const auto& Entry:Drops)
 {
  const auto& Drop=Entry.Value;
  if(!Drop.IsAvailable() || Drop.Entry.Item->IsFieldResource() ||
     FVector::DistSquared(ReachOrigin,Drop.Location)>FMath::Square(Range))continue;
  const FVector Delta=Drop.Location-Eye;
  const float Along=FVector::DotProduct(Delta,Direction);
  if(Along<=0.f || (bCamera && FVector::DotProduct(Drop.Location-TraceOrigin,Direction)<-PickupRadius))continue;
  const float Perpendicular=(Delta-Direction*Along).Size();
  if(Perpendicular>MaxPerpendicular+PickupRadius)continue;
  const float Angle=FMath::RadiansToDegrees(FMath::Atan2(FMath::Max(0.f,Perpendicular-PickupRadius),Along));
  if(Angle>MaxAngle)continue;
  const float Score=bCamera ? Angle*100.f+Along*.015f:Along+Perpendicular*.7f;
  if(Score>=BestScore)continue;
  const FVector TargetPoint=Drop.Location+(TraceOrigin-Drop.Location).GetSafeNormal()*PickupRadius;
  FHitResult Cover;
  if(GetWorld()->LineTraceSingleByChannel(Cover,TraceOrigin,TargetPoint,ECC_Visibility,Query) ||
     (bCamera && GetWorld()->LineTraceSingleByChannel(Cover,ReachOrigin,Drop.Location,ECC_Visibility,Query)))continue;
  BestScore=Score;Target=Entry.Key;HitPoint=TargetPoint;
 }
 return Target;
}
