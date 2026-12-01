#include "Interaction/BBSBLootChest.h"

#include "BBSBCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Hunting/BBSBHunting.h"
#include "Materials/MaterialInterface.h"
#include "Save/BBSBSession.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "BBSBLootChest"

ABBSBLootChest::ABBSBLootChest()
{
 PrimaryActorTick.bCanEverTick = true;
 PrimaryActorTick.bStartWithTickEnabled = false;
 SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ChestOrigin")));

 ChestCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("ChestCollision"));
 ChestCollision->SetupAttachment(GetRootComponent());
 ChestCollision->SetRelativeLocation(FVector(0, 0, 23));
 ChestCollision->InitBoxExtent(FVector(42, 54, 23));
 ChestCollision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
 ChestCollision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
 ChestCollision->SetGenerateOverlapEvents(false);

 Interaction = CreateDefaultSubobject<UBBSBLootChestInteraction>(TEXT("Interaction"));
 Interaction->DisplayName = LOCTEXT("ChestName", "보관 상자");
 Interaction->PromptOverride.ActionText = LOCTEXT("Open", "열기");
 Interaction->UnavailableText = LOCTEXT("Unavailable", "지금은 열 수 없어요.");

 LidHinge = CreateDefaultSubobject<USceneComponent>(TEXT("LidHinge"));
 LidHinge->SetupAttachment(GetRootComponent());
 LidHinge->SetRelativeLocation(FVector(-42, 0, 45));

 static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wood(TEXT("/Game/BBSB/Stage01/Materials/MI_Wood.MI_Wood"));
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Brass(TEXT("/Game/BBSB/Stage01/Materials/MI_Brass.MI_Brass"));
 auto Part = [&](const TCHAR* Name, USceneComponent* Parent, const FVector& Location, const FVector& Size, UMaterialInterface* Material)
 {
  auto* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
  Mesh->SetupAttachment(Parent);
  Mesh->SetStaticMesh(Cube.Object);
  Mesh->SetMaterial(0, Material);
  Mesh->SetRelativeLocation(Location);
  Mesh->SetRelativeScale3D(Size / 100.);
  Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Mesh->SetCanEverAffectNavigation(false);
 };
 Part(TEXT("Base"), GetRootComponent(), FVector(0, 0, 4), FVector(84, 108, 8), Wood.Object);
 Part(TEXT("Front"), GetRootComponent(), FVector(38, 0, 25), FVector(8, 108, 40), Wood.Object);
 Part(TEXT("Back"), GetRootComponent(), FVector(-38, 0, 25), FVector(8, 108, 40), Wood.Object);
 Part(TEXT("Left"), GetRootComponent(), FVector(0, -50, 25), FVector(76, 8, 40), Wood.Object);
 Part(TEXT("Right"), GetRootComponent(), FVector(0, 50, 25), FVector(76, 8, 40), Wood.Object);
 Part(TEXT("Lid"), LidHinge, FVector(42, 0, 4), FVector(88, 112, 8), Wood.Object);
 Part(TEXT("LeftLidBand"), LidHinge, FVector(42, -42, 8), FVector(89, 7, 2), Brass.Object);
 Part(TEXT("RightLidBand"), LidHinge, FVector(42, 42, 8), FVector(89, 7, 2), Brass.Object);
 Part(TEXT("Clasp"), LidHinge, FVector(86, 0, -3), FVector(5, 16, 14), Brass.Object);
}

bool UBBSBLootChestInteraction::CanInteract_Implementation(ACharacter* Character) const
{
 const auto* Chest = Cast<ABBSBLootChest>(GetOwner());
 return Chest && Chest->HasRewardsRemaining() && Super::CanInteract_Implementation(Character);
}

void UBBSBLootChestInteraction::InteractionStarted()
{
 if (auto* Chest = Cast<ABBSBLootChest>(GetOwner())) Chest->ClaimRewards(ActiveContext.Character);
}

int32 ABBSBLootChest::ConfiguredQuantity(UBBSBItemDefinition* Item) const
{
 if (!Item || Item->IsBuiltInCompanion()) return 0;
 int64 Quantity = 0;
 for (const FBBSBChestReward& Reward : Rewards)
  if (Reward.Item == Item) Quantity += FMath::Max(0, Reward.Quantity);
 return int32(FMath::Min<int64>(Quantity, MAX_int32));
}

int32 ABBSBLootChest::RemainingQuantity(UBBSBItemDefinition* Item) const
{
 return FMath::Max(0, ConfiguredQuantity(Item) - ClaimedRewards.FindRef(Item));
}

bool ABBSBLootChest::HasRewardsRemaining() const
{
 return Rewards.ContainsByPredicate([this](const FBBSBChestReward& Reward) { return RemainingQuantity(Reward.Item) > 0; });
}

bool ABBSBLootChest::ClaimRewards(ACharacter* Character)
{
 auto* Player = Cast<ABBSBCharacter>(Character);
 if (!HasAuthority() || bGrantingRewards || !Player || !Player->Hunting || !Interaction->CanStartInteraction(Player)) return false;
 TGuardValue<bool> Granting(bGrantingRewards, true);

 TSet<UBBSBItemDefinition*> Seen;
 TArray<FBBSBChestReward> Granted;
 bool bBagFull = false;
 for (const FBBSBChestReward& Reward : Rewards)
 {
  UBBSBItemDefinition* Item = Reward.Item;
  if (!Item || Seen.Contains(Item)) continue;
  Seen.Add(Item);
  const int32 Requested = RemainingQuantity(Item);
  if (Requested <= 0) continue;
  const int32 Accepted = Player->Hunting->AddItem(Item, Requested);
  bBagFull |= Accepted < Requested && !Item->IsFieldResource();
  if (Accepted <= 0) continue;

  ClaimedRewards.FindOrAdd(Item) += Accepted;
  FBBSBChestReward& Entry = Granted.AddDefaulted_GetRef();
  Entry.Item = Item;
  Entry.Quantity = Accepted;
 }
 if (bBagFull) Player->Hunting->NotifyBagFull();
 if (Granted.IsEmpty()) return false;

 OpenLid(true);
 if (auto* Session = UBBSBSessionSubsystem::Get(this)) Session->RequestAutoSave(LOCTEXT("LootCollected", "상자 보상 획득").ToString());
 for (const FBBSBChestReward& Entry : Granted) OnLootGranted.Broadcast(Player, Entry.Item, Entry.Quantity);
 return true;
}

void ABBSBLootChest::RestoreClaimedRewards(const TMap<TObjectPtr<UBBSBItemDefinition>, int32>& SavedClaims)
{
 for (const auto& Entry : SavedClaims)
  if (Entry.Key && Entry.Value > 0)
  {
   int32& Claimed = ClaimedRewards.FindOrAdd(Entry.Key);
   Claimed = FMath::Max(Claimed, Entry.Value);
  }
 if (!ClaimedRewards.IsEmpty()) OpenLid(false);
}

void ABBSBLootChest::MarkRewardClaimed(UBBSBItemDefinition* Item)
{
 const int32 Quantity = ConfiguredQuantity(Item);
 if (Quantity <= 0 || ClaimedRewards.FindRef(Item) >= Quantity) return;
 ClaimedRewards.Add(Item, Quantity);
 if (!bGrantingRewards) OpenLid(false);
}

void ABBSBLootChest::OpenLid(bool bAnimate)
{
 if (LidProgress >= 1.f) return;
 if (bAnimate)
 {
  SetActorTickEnabled(true);
  return;
 }
 LidProgress = 1.f;
 UpdateLidRotation();
 SetActorTickEnabled(false);
}

void ABBSBLootChest::UpdateLidRotation()
{
 LidHinge->SetRelativeRotation(FRotator(FMath::InterpEaseOut(0.f, 78.f, LidProgress, 3.f), 0, 0));
}

void ABBSBLootChest::Tick(float DeltaSeconds)
{
 Super::Tick(DeltaSeconds);
 LidProgress = FMath::Min(1.f, LidProgress + DeltaSeconds / .32f);
 UpdateLidRotation();
 if (LidProgress >= 1.f) SetActorTickEnabled(false);
}

#undef LOCTEXT_NAMESPACE
