#include "Hunting/BBSBLootPickup.h"

#include "Hunting/BBSBFieldLoot.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ABBSBLootPickup::ABBSBLootPickup()
{
 PickupQuery=CreateDefaultSubobject<USphereComponent>(TEXT("PickupQuery"));SetRootComponent(PickupQuery);
 PickupQuery->InitSphereRadius(23.f);PickupQuery->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
 PickupQuery->SetCollisionObjectType(ECC_PhysicsBody);PickupQuery->SetCollisionResponseToAllChannels(ECR_Ignore);
 PickupQuery->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);PickupQuery->SetGenerateOverlapEvents(false);
 PickupQuery->SetCanEverAffectNavigation(false);
 Visual=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemVisual"));Visual->SetupAttachment(PickupQuery);
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
 Visual->SetStaticMesh(Mesh.Object);Visual->SetRelativeScale3D(FVector(.22f));Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Visual->SetCanEverAffectNavigation(false);Visual->SetCastShadow(false);
 RarityBeam=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RarityBeam"));RarityBeam->SetupAttachment(PickupQuery);
 RarityBeam->SetStaticMesh(Plane.Object);RarityBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);RarityBeam->SetCastShadow(false);
 RarityBeam->SetCanEverAffectNavigation(false);RarityBeam->SetReceivesDecals(false);RarityBeam->SetVisibility(false);
 BeamMaterial=TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/BBSB/Hunting/Materials/MI_LootBeam.MI_LootBeam")));
 TrailMaterial=TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/BBSB/VFX/Weapons/M_SwordBladeTrail.M_SwordBladeTrail")));
 ResourceGlowMaterial=TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/BBSB/Hunting/Rewards/MI_ResourceSprite.MI_ResourceSprite")));
 EcstaticImage=TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/BBSB/Hunting/Rewards/T_Resource_Ecstatic.T_Resource_Ecstatic")));
 NoteImage=TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/BBSB/Hunting/Rewards/T_Resource_Note.T_Resource_Note")));
 Tags.Add(TEXT("BBSBLoot"));
}
void ABBSBLootPickup::BeginPlay()
{
 Super::BeginPlay();
 if(auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this);FieldLoot && Item && !bCollectionVisualOnly)
 {
  if(WeaponPayload.Item!=Item || Item->EquipmentKind!=EBBSBItemEquipmentKind::Weapon || !WeaponPayload.InstanceId.IsValid())
   WeaponPayload=UBBSBFieldLootSubsystem::MakePayload(Item,Quantity);
  LootId=FieldLoot->AddPickup(WeaponPayload,GetActorLocation(),GetOwner(),bConcertoReward,CollectionFlightSeconds,ResourceHoverHeight,ResourceSpriteSize);
 }
 // The actor provides a drag-to-place Blueprint in the editor. Runtime collection uses its data entry.
 SetActorHiddenInGame(true);
 SetActorEnableCollision(false);
}

void ABBSBLootPickup::EndPlay(const EEndPlayReason::Type Reason)
{
 if(auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this))FieldLoot->Remove(LootId);
 Super::EndPlay(Reason);
}

bool ABBSBLootPickup::IsAvailable() const
{
 if(const auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this))
  if(const auto* Drop=FieldLoot->Find(LootId))return Drop->IsAvailable();
 return !HasActorBegunPlay() && !bClaimed && Item && Quantity>0;
}

void ABBSBLootPickup::BeginDrop(FVector RestPoint)
{
 if(auto* FieldLoot=UBBSBFieldLootSubsystem::Get(this))FieldLoot->Scatter(LootId,RestPoint,DropSeconds,DropArcHeight);
}
