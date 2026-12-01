#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/BBSBInteractable.h"
#include "BBSBLootChest.generated.h"

class ABBSBCharacter;
class UBBSBItemDefinition;
class UBoxComponent;

USTRUCT(BlueprintType)
struct BBSB_API FBBSBChestReward
{
 GENERATED_BODY()

 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot") TObjectPtr<UBBSBItemDefinition> Item;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot", meta=(ClampMin="1")) int32 Quantity = 1;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FBBSBChestLootGranted, ABBSBCharacter*, Character, UBBSBItemDefinition*, Item, int32, Quantity);

UCLASS()
class BBSB_API UBBSBLootChestInteraction : public UBBSBInteractable
{
 GENERATED_BODY()

public:
 virtual bool CanInteract_Implementation(ACharacter* Character) const override;

protected:
 virtual void InteractionStarted() override;
};

/** A placeable chest with authored rewards. Items that do not fit stay inside. */
UCLASS(Blueprintable)
class BBSB_API ABBSBLootChest : public AActor
{
 GENERATED_BODY()

public:
 ABBSBLootChest();
 virtual void Tick(float DeltaSeconds) override;

 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Chest") TObjectPtr<UBoxComponent> ChestCollision;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Chest") TObjectPtr<USceneComponent> LidHinge;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interaction") TObjectPtr<UBBSBLootChestInteraction> Interaction;
 UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Chest|Loot", meta=(TitleProperty="Item")) TArray<FBBSBChestReward> Rewards;
 UPROPERTY(BlueprintAssignable, Category="Chest|Loot") FBBSBChestLootGranted OnLootGranted;

 UFUNCTION(BlueprintPure, Category="Chest|Loot") int32 RemainingQuantity(UBBSBItemDefinition* Item) const;
 UFUNCTION(BlueprintCallable, Category="Chest|Loot") bool ClaimRewards(ACharacter* Character);
 bool HasRewardsRemaining() const;

 const TMap<TObjectPtr<UBBSBItemDefinition>, int32>& GetClaimedRewards() const { return ClaimedRewards; }
 void RestoreClaimedRewards(const TMap<TObjectPtr<UBBSBItemDefinition>, int32>& SavedClaims);
 void MarkRewardClaimed(UBBSBItemDefinition* Item);

private:
 int32 ConfiguredQuantity(UBBSBItemDefinition* Item) const;
 void OpenLid(bool bAnimate);
 void UpdateLidRotation();

 UPROPERTY(Transient) TMap<TObjectPtr<UBBSBItemDefinition>, int32> ClaimedRewards;
 float LidProgress = 0.f;
 bool bGrantingRewards = false;
};
