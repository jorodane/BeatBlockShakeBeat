// Copyright Epic Games, Inc. All Rights Reserved.

#include "BBSBCharacter.h"
#include "Input/BBSBGamepad.h"
#include "UI/BBSBGuides.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Character/BBSBCameraRotation.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "BBSB.h"
#include "Field/BBSBFieldActions.h"
#include "Field/BBSBRepairTool.h"
#include "Character/BBSBAimGaze.h"
#include "Character/BBSBTraversal.h"
#include "Character/BBSBViewOcclusion.h"
#include "Character/BBSBRespawn.h"
#include "Character/BBSBWorldMap.h"
#include "Interaction/BBSBInteraction.h"
#include "Caravan/BBSBCaravan.h"
#include "Combat/BBSBCombat.h"
#include "Hunting/BBSBHunting.h"
#include "Hunting/BBSBEquipmentGrowth.h"
#include "Combat/BBSBCombatVerification.h"
#include "Combat/BBSBFormationVerification.h"
#include "Field/BBSBWeaponVerification.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "EngineUtils.h"
#include "Engine/World.h"

bool UBBSBCharacterMovementComponent::IsWalkable(const FHitResult& Hit) const
{
 const auto* Held=FBBSBCarryMotion::Find(Hit.GetActor());
 // The carrier cannot acquire their own carried object as a movement base.
 if(Held && Held->IsCarried() && Held->CarryingCharacter()==CharacterOwner)return false;
 return Super::IsWalkable(Hit);
}

void UBBSBCharacterMovementComponent::PushCarryBody(UPrimitiveComponent* Body,const FVector& Direction,const FVector& DesiredVelocity,const FVector& Point)
{
 if(!bEnablePhysicsInteraction || !Body || !Body->IsSimulatingPhysics() || !GetWorld())return;
 const FVector Push=Direction.GetSafeNormal();
 const float Closing=FMath::Max(0.f,float(FVector::DotProduct(DesiredVelocity-Body->GetPhysicsLinearVelocityAtPoint(Point),Push)));
 if(Push.IsNearlyZero() || Closing<=0)return;
 if(CarryPushFrame!=GFrameCounter) { CarryPushFrame=GFrameCounter;PushedCarryBodies.Reset(); }
 const TWeakObjectPtr<UPrimitiveComponent> Key(Body);if(PushedCarryBodies.Contains(Key))return;
 const float Weight=FMath::Max(.01f,Body->GetMass()),DT=FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,.05f);
 const float PushAcceleration=FMath::Max(0.f,FMath::Min(MaximumCarryPushAcceleration,MaximumCarryPushForce/Weight));
 const float DeltaSpeed=FMath::Min(Closing,PushAcceleration*DT);if(DeltaSpeed<=0)return;
 PushedCarryBodies.Add(Key);
 // Add a small physical impulse; do not replace velocity from an intentional throw.
 Body->AddImpulseAtLocation(Push*(Weight*DeltaSpeed),Point);
}
void UBBSBCharacterMovementComponent::ApplyImpactPhysicsForces(const FHitResult& Impact,const FVector& ImpactAcceleration,const FVector& ImpactVelocity)
{
 if(!FBBSBCarryMotion::Find(Impact.GetActor())) { Super::ApplyImpactPhysicsForces(Impact,ImpactAcceleration,ImpactVelocity);return; }
 if(!Impact.bBlockingHit)return;
 const FVector Desired=ImpactAcceleration.IsNearlyZero() ? ImpactVelocity:ImpactAcceleration.GetSafeNormal()*FMath::Max(double(GetMaxSpeed()),ImpactVelocity.Size());
 PushCarryBody(Impact.GetComponent(),-Impact.ImpactNormal,Desired,Impact.ImpactPoint);
}
void UBBSBCharacterMovementComponent::CapsuleTouched(UPrimitiveComponent* OverlappedComp,AActor* Other,UPrimitiveComponent* OtherComp,int32 OtherBodyIndex,bool bFromSweep,const FHitResult& SweepResult)
{
 if(!FBBSBCarryMotion::Find(Other)) { Super::CapsuleTouched(OverlappedComp,Other,OtherComp,OtherBodyIndex,bFromSweep,SweepResult);return; }
 if(!OtherComp || !UpdatedComponent)return;
 const FVector Direction=FVector::VectorPlaneProject(OtherComp->GetComponentLocation()-UpdatedComponent->GetComponentLocation(),GetGravityDirection()).GetSafeNormal();
 PushCarryBody(OtherComp,Direction,Velocity,OtherComp->GetComponentLocation());
}
void UBBSBCharacterMovementComponent::ApplyDownwardForce(float DeltaSeconds)
{
 auto* Base=CurrentFloor.HitResult.GetComponent();
 if(!Base || !FBBSBCarryMotion::Find(Base->GetOwner())) { Super::ApplyDownwardForce(DeltaSeconds);return; }
 if(!bEnablePhysicsInteraction || StandingDownwardForceScale<=0 || !CurrentFloor.HitResult.IsValidBlockingHit() || !Base->IsSimulatingPhysics())return;
 const float Weight=FMath::Max(.01f,Base->GetMass());
 const float Force=FMath::Max(0.f,FMath::Min3(FMath::Abs(GetGravityZ())*Mass*StandingDownwardForceScale,Weight*MaximumCarryPushAcceleration,MaximumCarryPushForce));
 Base->AddForceAtLocation(GetGravityDirection()*Force,CurrentFloor.HitResult.ImpactPoint,CurrentFloor.HitResult.BoneName);
}

ABBSBCharacter::ABBSBCharacter(const FObjectInitializer& ObjectInitializer)
	:Super(ObjectInitializer.SetDefaultSubobjectClass<UBBSBCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
 Respawn=CreateDefaultSubobject<UBBSBRespawnComponent>(TEXT("Respawn"));
 WorldMap=CreateDefaultSubobject<UBBSBWorldMapComponent>(TEXT("WorldMap"));
 RepairTool=CreateDefaultSubobject<UBBSBRepairToolComponent>(TEXT("RepairTool"));
	FieldActions = CreateDefaultSubobject<UBBSBFieldActionComponent>(TEXT("FieldActions"));
	Combat = CreateDefaultSubobject<UBBSBCombatComponent>(TEXT("Combat"));
	AimGaze = CreateDefaultSubobject<UBBSBAimGazeComponent>(TEXT("AimGaze"));
 Traversal=CreateDefaultSubobject<UBBSBTraversalComponent>(TEXT("Traversal"));
 Interaction=CreateDefaultSubobject<UBBSBInteractionComponent>(TEXT("Interaction"));
 ViewOcclusion=CreateDefaultSubobject<UBBSBViewOcclusionComponent>(TEXT("ViewOcclusion"));
 Hunting=CreateDefaultSubobject<UBBSBHuntingComponent>(TEXT("Hunting"));
 EquipmentGrowth=CreateDefaultSubobject<UBBSBEquipmentGrowthComponent>(TEXT("EquipmentGrowth"));
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;
 CameraBoom->bInheritRoll = false;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void ABBSBCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
 if(Traversal)
 {
  for(FKey Key:{EKeys::W,EKeys::Up})
  {
   PlayerInputComponent->BindKey(Key,IE_Pressed,Traversal.Get(),&UBBSBTraversalComponent::LadderUpPressed).bConsumeInput=false;
   PlayerInputComponent->BindKey(Key,IE_Released,Traversal.Get(),&UBBSBTraversalComponent::LadderUpReleased).bConsumeInput=false;
  }
  for(FKey Key:{EKeys::S,EKeys::Down})
  {
   PlayerInputComponent->BindKey(Key,IE_Pressed,Traversal.Get(),&UBBSBTraversalComponent::LadderDownPressed).bConsumeInput=false;
   PlayerInputComponent->BindKey(Key,IE_Released,Traversal.Get(),&UBBSBTraversalComponent::LadderDownReleased).bConsumeInput=false;
  }
 }
 for(const FKey& Key:{EKeys::LeftShift,EKeys::RightShift,BBSBGamepad::Dash})
 {
  PlayerInputComponent->BindKey(Key,IE_Pressed,Traversal.Get(),&UBBSBTraversalComponent::LadderHopPressed).bConsumeInput=false;
  PlayerInputComponent->BindKey(Key,IE_Released,Traversal.Get(),&UBBSBTraversalComponent::LadderHopReleased).bConsumeInput=false;
 }
	PlayerInputComponent->BindKey(EKeys::LeftShift,IE_Pressed,this,&ABBSBCharacter::DoDash);
	PlayerInputComponent->BindKey(EKeys::RightShift,IE_Pressed,this,&ABBSBCharacter::DoDash);
    PlayerInputComponent->BindKey(BBSBGamepad::Dash, IE_Pressed, this, &ABBSBCharacter::DoDash);
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ABBSBCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ABBSBCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABBSBCharacter::Move);
        EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &ABBSBCharacter::Move);
        EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, this, &ABBSBCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ABBSBCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ABBSBCharacter::Look);
	}
	else
	{
		UE_LOG(LogBBSB, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ABBSBCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void ABBSBCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void ABBSBCharacter::DoMove(float Right, float Forward)
{
	if (FieldActions)
	{
		FieldActions->RecordMoveInput(Right, Forward);
		if (!FieldActions->CanMove()) return;
	}
	if (Traversal && (Traversal->bGlideDashing || Traversal->IsWallJumpSteeringLocked())) return;
	if (GetController() != nullptr)
	{
  if(!GetController()->IsMoveInputIgnored() && FMath::Abs(Right)+FMath::Abs(Forward)>.05f)
   if(auto* G=UBBSBGuideSubsystem::Get(this))G->NotifyMoveInput();
  // find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		FRotator MoveView=Rotation;
		const auto* Buddy=FieldActions ? Cast<ABBSBBunniarCompanion>(FieldActions->InteractionEquipment()):nullptr;
		if((Combat && Combat->HasTargetLock()) || (Buddy && Buddy->bSurfaceViewLocked))
			if(const auto* PC=Cast<APlayerController>(GetController())) { FVector Eye;PC->GetPlayerViewPoint(Eye,MoveView); }
		const FRotator YawRotation(0, MoveView.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ABBSBCharacter::DoLook(float Yaw, float Pitch)
{
 if((Respawn && Respawn->IsSequenceActive()) || (Combat && Combat->HasTargetLock()))return;
	if (FieldActions && FieldActions->GetLookInputScale()<=0.f) return;
	if (GetController() != nullptr)
	{
  if(!GetController()->IsLookInputIgnored() && FMath::Abs(Yaw)+FMath::Abs(Pitch)>.01f)
   if(auto* G=UBBSBGuideSubsystem::Get(this))G->NotifyLookInput();
  // add yaw and pitch input to controller
		const float InputScale=FieldActions ? FieldActions->GetLookInputScale() : 1.f;
		AddControllerYawInput(Yaw*InputScale);
		AddControllerPitchInput(Pitch*InputScale);
	}
}

void ABBSBCharacter::DoJumpStart()
{
 if (Interaction && Interaction->bDialogueActive) return;
 if (const auto* Guides = UBBSBGuideSubsystem::Get(this); Guides && Guides->bGuideOpen) return;
 if(Respawn && Respawn->IsSequenceActive())return;
 // Controller confirm is owned by the open bag; keyboard Space stays live.
 if(Hunting && Hunting->bInventoryOpen)
  if(const auto* PC=Cast<APlayerController>(GetController());PC && (PC->IsInputKeyDown(BBSBGamepad::Jump) || PC->WasInputKeyJustPressed(BBSBGamepad::Jump)) && !PC->IsInputKeyDown(EKeys::SpaceBar) && !PC->WasInputKeyJustPressed(EKeys::SpaceBar))return;
	if (Traversal) Traversal->TryJump();
}

void ABBSBCharacter::DoJumpEnd()
{
	StopJumping(); // Releasing Space does not release an already opened glide.
}

void ABBSBCharacter::DoDash()
{
 if(Respawn && Respawn->IsSequenceActive())return;
 if(Traversal && Traversal->IsDashWallRecoveryActive()) { LastDashPressAt=-100;return; }
 if(Traversal && Traversal->IsOnLadder()) { LastDashPressAt=-100;Traversal->TryLadderHop();return; }
 if(Traversal && Traversal->IsParkourActive()) { LastDashPressAt=-100;Traversal->DropParkour();return; }
 if(Traversal && Traversal->IsWireTraversalActive()) { LastDashPressAt=-100;return; }
 if(!GetWorld()) return;
 const double Now=GetWorld()->GetRealTimeSeconds();
 const bool DoublePress=Now>=LastDashPressAt && Now-LastDashPressAt<=FMath::Clamp(SkyWireDoubleTapSeconds,.2f,.8f);
 // Consume the pair even if stock/path/action restrictions reject it. It must
 // never become a buffered wire after a recovery, cooldown, or blocked path.
 LastDashPressAt=DoublePress ? -100:Now;
 if(DoublePress && Traversal && Traversal->TrySkyWire()) return;
 if(FieldActions && FieldActions->IsDodging()) return;
 // Shift always uses the same directional dash, including when leaving glide.
 if (FieldActions && FieldActions->TryDodge())
  if(Traversal && Traversal->IsBunniarTraversalActive()) Traversal->EndGlide();
}
void ABBSBCharacter::Landed(const FHitResult& Hit)
{
 if (Traversal) Traversal->Landed(Hit);
 Super::Landed(Hit);
}

float ABBSBCharacter::TakeDamage(float Amount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	if ((FieldActions && FieldActions->IsDodgeInvulnerable()) || (EquipmentGrowth && EquipmentGrowth->IsConcertoInvulnerable())) return 0.f;
	if (Combat) { const float Before=Combat->Health; Combat->TakeCombatDamage(Amount,Causer); return Before-Combat->Health; }
	return Super::TakeDamage(Amount,Event,InstigatorController,Causer);
}

FRotator ABBSBCharacter::GetViewRotation() const
{
 return BBSBCameraRotation::ConstrainControl(Super::GetViewRotation(),FollowCamera ? FollowCamera->GetRelativeRotation():FRotator::ZeroRotator);
}

void ABBSBCharacter::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
 // Repair stale roll before it can persist as free-look state. GetViewRotation
 // also constrains the boom before its earlier tick, so no tilted frame leaks.
 if(IsLocallyControlled())if(auto* PC=Cast<APlayerController>(GetController()))
 {
  const FRotator Current=PC->GetControlRotation();
  const FRotator Safe=BBSBCameraRotation::ConstrainControl(Current,FollowCamera ? FollowCamera->GetRelativeRotation():FRotator::ZeroRotator);
  if(!Current.Equals(Safe,.0001))PC->SetControlRotation(Safe);
 }
	Super::CalcCamera(DeltaTime,OutResult);
 if(Traversal) Traversal->ApplyClimbCamera(DeltaTime,OutResult);
	// A release blend also finishes when Tab switches away from Bunniar.
	if(auto* Buddy=FieldActions ? Cast<ABBSBBunniarCompanion>(FieldActions->BunniarEquipment):nullptr) Buddy->ApplySurfaceFocus(DeltaTime,OutResult);
 if(Combat) Combat->ApplyTargetLockCamera(OutResult);
 if(EquipmentGrowth)EquipmentGrowth->ApplyConcertoCamera(DeltaTime,OutResult);
 if(Respawn)Respawn->ApplyCamera(DeltaTime,OutResult);
}

void ABBSBCharacter::FieldPress(int32 Channel) { if (FieldActions) FieldActions->FieldGesturePress(Channel); }
void ABBSBCharacter::FieldRelease(int32 Channel) { if (FieldActions) FieldActions->FieldGestureRelease(Channel); }
void ABBSBCharacter::FieldMotion(float X, float Y) { if (FieldActions) FieldActions->FieldGestureMotion(X,Y); }
void ABBSBCharacter::FieldDodge() { if (FieldActions) FieldActions->TryDodge(); }
void ABBSBCharacter::FieldReset() { if (FieldActions) FieldActions->ResetPracticeProps(); }
void ABBSBCharacter::FieldExercise(int32 GestureIndex) { if (FieldActions) FieldActions->ExerciseGesture(GestureIndex); }
void ABBSBCharacter::FieldView(float Yaw, float Pitch) { if (GetController()) GetController()->SetControlRotation(FRotator(Pitch,Yaw,0)); }
void ABBSBCharacter::CombatStatus() { if (Combat) UE_LOG(LogBBSB,Display,TEXT("Combat %s"),*Combat->StatusString()); }
void ABBSBCharacter::CombatParry(int32 Direction,bool bPressed) { if (Combat) { if (bPressed) Combat->ParryDown(Direction); else Combat->ParryUp(Direction); } }
void ABBSBCharacter::CombatPractice() { if (Combat) Combat->GoToPractice(); }
void ABBSBCharacter::CombatTarget(int32 Step) { if (Combat) Combat->CycleTarget(Step); }
void ABBSBCharacter::CombatVerify()
{
#if !UE_BUILD_SHIPPING
	for (TActorIterator<ABBSBWeaponVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	for (TActorIterator<ABBSBCombatVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	for (TActorIterator<ABBSBFormationVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	GetWorld()->SpawnActor<ABBSBCombatVerification>();
#endif
}
void ABBSBCharacter::CombatLabKey(FString KeyName,bool bPressed,float AxisAmount)
{
#if !UE_BUILD_SHIPPING
	const FKey Key{FName(*KeyName)};
	const TArray<FKey> Allowed={EKeys::LeftMouseButton,EKeys::RightMouseButton,EKeys::MiddleMouseButton,EKeys::LeftControl,EKeys::RightControl,EKeys::SpaceBar,EKeys::MouseScrollUp,EKeys::MouseScrollDown,EKeys::M,EKeys::Enter,EKeys::F,EKeys::Tab,EKeys::Escape,EKeys::Seven,EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5,EKeys::F6,EKeys::F7,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Q,EKeys::E,EKeys::W,EKeys::A,EKeys::S,EKeys::D,EKeys::LeftShift,EKeys::RightShift,EKeys::R,EKeys::BackSpace,EKeys::Gamepad_Special_Right};
	if (Key.IsGamepadKey() || Allowed.Contains(Key))
		if (APlayerController* PC=Cast<APlayerController>(GetController()))
   {
    const EInputEvent Event = Key.IsAnalog() ? IE_Axis : bPressed ? IE_Pressed : IE_Released;
    const float Amount = bPressed ? (Key.IsAnalog() ? FMath::Clamp(AxisAmount,-1.f,1.f) : 1.f) : 0.f;
    PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key,Event,Amount));
   }
#endif
}
void ABBSBCharacter::CombatFormationVerify()
{
#if !UE_BUILD_SHIPPING
	for (TActorIterator<ABBSBWeaponVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	for (TActorIterator<ABBSBCombatVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	for (TActorIterator<ABBSBFormationVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	GetWorld()->SpawnActor<ABBSBFormationVerification>();
#endif
}
void ABBSBCharacter::WeaponSelect(int32 Index)
{
	if (FieldActions && Index>=0 && Index<=6) FieldActions->SelectPrototypeWeapon(static_cast<EBBSBPrototypeWeapon>(Index));
}
void ABBSBCharacter::WeaponVerify()
{
#if !UE_BUILD_SHIPPING
	for (TActorIterator<ABBSBWeaponVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	for (TActorIterator<ABBSBCombatVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	for (TActorIterator<ABBSBFormationVerification> It(GetWorld()); It; ++It) if (!It->bComplete) return;
	GetWorld()->SpawnActor<ABBSBWeaponVerification>();
#endif
}
void ABBSBCharacter::FieldStatus()
{
	if (!FieldActions) return;
	UE_LOG(LogBBSB, Display, TEXT("Field Status %s pos=%s capture=%d dodge=%d cooldown=%.2f broken=%d gestures=%d,%d,%d,%d,%d"),
		*FieldActions->GetMovementLabel(),*GetActorLocation().ToCompactString(),FieldActions->IsGestureCaptured(),FieldActions->IsDodging(),
		FieldActions->GetDodgeCooldownRemaining(),FieldActions->PropsBroken,
		FieldActions->GestureCounts[0],FieldActions->GestureCounts[1],FieldActions->GestureCounts[2],FieldActions->GestureCounts[3],FieldActions->GestureCounts[4]);
}
