// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Logging/LogMacros.h"
#include "BBSBCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UBBSBFieldActionComponent;
class UBBSBCombatComponent;
class UBBSBAimGazeComponent;
class UBBSBTraversalComponent;
class UBBSBInteractionComponent;
class UBBSBViewOcclusionComponent;
class UBBSBHuntingComponent;
class UBBSBEquipmentGrowthComponent;
class UBBSBRespawnComponent;
class UBBSBWorldMapComponent;
class UBBSBRepairToolComponent;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/** Solid contact with carry props, with bounded additional character impulses. */
UCLASS()
class BBSB_API UBBSBCharacterMovementComponent : public UCharacterMovementComponent
{
 GENERATED_BODY()
public:
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Physics Interaction|Carry",meta=(ClampMin="0")) float MaximumCarryPushAcceleration=250.f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Physics Interaction|Carry",meta=(ClampMin="0")) float MaximumCarryPushForce=1500.f;
 virtual void ApplyImpactPhysicsForces(const FHitResult& Impact,const FVector& ImpactAcceleration,const FVector& ImpactVelocity) override;
 virtual void ApplyDownwardForce(float DeltaSeconds) override;
 virtual bool IsWalkable(const FHitResult& Hit) const override;
protected:
 virtual void CapsuleTouched(UPrimitiveComponent* OverlappedComp,AActor* Other,UPrimitiveComponent* OtherComp,int32 OtherBodyIndex,bool bFromSweep,const FHitResult& SweepResult) override;
private:
 uint64 CarryPushFrame=MAX_uint64;
 TSet<TWeakObjectPtr<UPrimitiveComponent>> PushedCarryBodies;
 void PushCarryBody(UPrimitiveComponent* Body,const FVector& Direction,const FVector& DesiredVelocity,const FVector& Point);
};

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class ABBSBCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;
 double LastDashPressAt=-100;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	ABBSBCharacter(const FObjectInitializer& ObjectInitializer=FObjectInitializer::Get());

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="BBSB")
	TObjectPtr<UBBSBFieldActionComponent> FieldActions;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="BBSB") TObjectPtr<UBBSBCombatComponent> Combat;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="BBSB") TObjectPtr<UBBSBAimGazeComponent> AimGaze;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="BBSB") TObjectPtr<UBBSBTraversalComponent> Traversal;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="BBSB") TObjectPtr<UBBSBInteractionComponent> Interaction;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="BBSB") TObjectPtr<UBBSBViewOcclusionComponent> ViewOcclusion;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="BBSB") TObjectPtr<UBBSBHuntingComponent> Hunting;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="BBSB") TObjectPtr<UBBSBEquipmentGrowthComponent> EquipmentGrowth;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="BBSB") TObjectPtr<UBBSBRespawnComponent> Respawn;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="BBSB") TObjectPtr<UBBSBWorldMapComponent> WorldMap;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="BBSB") TObjectPtr<UBBSBRepairToolComponent> RepairTool;

	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual FRotator GetViewRotation() const override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

	UFUNCTION(Exec) void FieldPress(int32 Channel = 0);
	UFUNCTION(Exec) void FieldRelease(int32 Channel = 0);
	UFUNCTION(Exec) void FieldMotion(float X, float Y);
	UFUNCTION(Exec) void FieldDodge();
	UFUNCTION(Exec) void FieldReset();
	UFUNCTION(Exec) void FieldStatus();
	UFUNCTION(Exec) void FieldExercise(int32 GestureIndex);
	UFUNCTION(Exec) void FieldView(float Yaw, float Pitch);
	UFUNCTION(Exec) void CombatStatus();
	UFUNCTION(Exec) void CombatParry(int32 Direction, bool bPressed=true);
	UFUNCTION(Exec) void CombatPractice();
	UFUNCTION(Exec) void CombatTarget(int32 Step=1);
	UFUNCTION(Exec) void CombatVerify();
	UFUNCTION(Exec) void CombatFormationVerify();
	UFUNCTION(Exec) void WeaponSelect(int32 Index=1);
	UFUNCTION(Exec) void WeaponVerify();
	/** Development hook for repeatable MCP playtests of the lab controls. */
	UFUNCTION(Exec) void CombatLabKey(FString KeyName, bool bPressed=true, float AxisAmount=0.f);

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();
 UFUNCTION(BlueprintCallable,Category="Input") void DoDash();
 /** A second dash press can request a wire even after the first dash has ended. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Input|Wire",meta=(ClampMin="0.2",ClampMax="0.8",Units="s")) float SkyWireDoubleTapSeconds=.45f;
 virtual void Landed(const FHitResult& Hit) override;

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};

