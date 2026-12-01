#include "Interaction/BBSBInteraction.h"
#include "Input/BBSBGamepad.h"
#include "Interaction/BBSBDialogueText.h"
#include "Interaction/BBSBInteractable.h"
#include "Interaction/BBSBDragMotion.h"
#include "BBSBCharacter.h"
#include "Character/BBSBTraversal.h"
#include "Caravan/BBSBCaravan.h"
#include "Combat/BBSBCombatVisuals.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

UBBSBInteractionComponent::UBBSBInteractionComponent()
{
 PrimaryComponentTick.bCanEverTick=true;PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
 static ConstructorHelpers::FObjectFinder<UTexture2D> Hero(TEXT("/Game/BBSB/UI/Dialogue/T_Portrait_Reparado.T_Portrait_Reparado"));ReparadoPortrait=Hero.Object;
 static ConstructorHelpers::FObjectFinder<UTexture2D> Buddy(TEXT("/Game/BBSB/UI/Dialogue/T_Portrait_Bunniar.T_Portrait_Bunniar"));BunniarPortrait=Buddy.Object;
 static ConstructorHelpers::FObjectFinder<UTexture2D> Partner(TEXT("/Game/BBSB/UI/Dialogue/T_Portrait_Partner.T_Portrait_Partner"));DefaultPartnerPortrait=Partner.Object;
 auto Expressions=[&](TMap<EBBSBDialogueExpression,TObjectPtr<UTexture2D>>& Into,const TCHAR* Character)
 {
  const TCHAR* Names[]={TEXT("Neutral"),TEXT("Warm"),TEXT("Annoyed"),TEXT("Surprised")};
  for(int32 I=0;I<4;++I)
  {
   const FString Name=FString::Printf(TEXT("T_Dialogue_%s_%s"),Character,Names[I]);
   ConstructorHelpers::FObjectFinder<UTexture2D> Texture(*(TEXT("/Game/BBSB/UI/Dialogue/Illustrated/")+Name+TEXT(".")+Name));
   if(Texture.Succeeded())Into.Add(static_cast<EBBSBDialogueExpression>(I),Texture.Object);
  }
 };
 Expressions(ReparadoExpressions,TEXT("Reparado"));Expressions(BunniarExpressions,TEXT("Bunniar"));
 static ConstructorHelpers::FObjectFinder<UTexture2D> PartnerCut(TEXT("/Game/BBSB/UI/Dialogue/Illustrated/T_Dialogue_Partner_Neutral.T_Dialogue_Partner_Neutral"));
 if(PartnerCut.Succeeded())DefaultPartnerExpressions.Add(EBBSBDialogueExpression::Neutral,PartnerCut.Object);
}
void UBBSBInteractionComponent::BeginPlay()
{
 Super::BeginPlay();Player=Cast<ABBSBCharacter>(GetOwner());
 BindControls();
 for(TActorIterator<AActor> It(GetWorld());It;++It)RegisterInteractionCandidate(*It);
 SpawnedHandle=GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this,&UBBSBInteractionComponent::RegisterInteractionCandidate));
}
void UBBSBInteractionComponent::BindControls()
{
 if(Controls) return;
 if(auto* PC=Player ? Cast<APlayerController>(Player->GetController()):nullptr)
 {
  Controls=NewObject<UInputComponent>(this,TEXT("BunniarDialogueControls"));Controls->RegisterComponent();Controls->Priority=40;
  // Dynamic bindings below do not consume keys outside a conversation.
  for (const FKey& Key : {EKeys::Enter, EKeys::SpaceBar})
   Controls->BindKey(Key, IE_Pressed, this, &UBBSBInteractionComponent::AdvanceDialogue).bConsumeInput=bDialogueActive;
  for (const FKey& Key : {EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Bottom})
   Controls->BindKey(Key, IE_Pressed, this, &UBBSBInteractionComponent::HandleDialoguePadButton).bConsumeInput=bDialogueActive;
  // Keep Backspace from reaching gameplay reset commands while talking.
  Controls->KeyBindings.Emplace_GetRef(FInputChord(EKeys::BackSpace),IE_Pressed).bConsumeInput=bDialogueActive;
  PC->PushInputComponent(Controls);
 }
}
void UBBSBInteractionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
 EndDialogue();
 if(GetWorld() && SpawnedHandle.IsValid())GetWorld()->RemoveOnActorSpawnedHandler(SpawnedHandle);
 InteractionCandidates.Reset();QuickFocusActor=nullptr;
 if(auto* PC=Player ? Cast<APlayerController>(Player->GetController()):nullptr) if(Controls) PC->PopInputComponent(Controls);
 Super::EndPlay(Reason);
}
bool UBBSBInteractionComponent::BeginDialogue(ABBSBInteractionNPC* NPC)
{
 if(Player && Player->Traversal && Player->Traversal->IsWireTraversalActive()) return false;
 auto* PC=Player ? Cast<APlayerController>(Player->GetController()):nullptr;
 if(!PC || !IsValid(NPC) || NPC->DialogueLineCount()==0 || Player->Combat->bDead || Player->Combat->IsStageLocked()) return false;
 if(bDialogueActive && ActiveNPC==NPC) return !bDialogueClosing;
 AActor* CurrentView=PC->GetViewTarget();
 const bool ReturningCamera=CurrentView && CurrentView->ActorHasTag(TEXT("BBSBDialogueCamera")) && PreviousViewTarget.IsValid();
 const TWeakObjectPtr<AActor> RestoreView=(bDialogueActive || ReturningCamera) ? PreviousViewTarget:TWeakObjectPtr<AActor>(CurrentView);
 if(bDialogueActive) EndDialogue();
 ActiveNPC=NPC;LineIndex=0;PreviousViewTarget=RestoreView.IsValid() ? RestoreView.Get():static_cast<AActor*>(Player.Get());bDialogueActive=true;bDialogueClosing=false;bCameraReturning=false;DialogueCloseElapsed=0;
 bFramingReady=false;ReparadoExpression=BunniarExpression=PartnerExpression=EBBSBDialogueExpression::Neutral;UpdateSpeaker(0,true);
 SyncDialogueText(true);
 PC->SetIgnoreMoveInput(true);PC->SetIgnoreLookInput(true);bOwnMoveIgnore=bOwnLookIgnore=true;
 Player->GetCharacterMovement()->StopMovementImmediately();
 FActorSpawnParameters P;P.ObjectFlags|=RF_Transient;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 DialogueCamera=GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(),FTransform::Identity,P);
 if(!DialogueCamera) { EndDialogue();return false; }
 DialogueCamera->Tags.Add(TEXT("BBSBDialogueCamera"));
 DialogueCamera->GetCameraComponent()->PostProcessSettings=Player->GetFollowCamera()->PostProcessSettings;
 DialogueCamera->GetCameraComponent()->PostProcessBlendWeight=Player->GetFollowCamera()->PostProcessBlendWeight;
 UpdateCamera();PC->SetViewTargetWithBlend(DialogueCamera,CameraBlendSeconds);
 if(Controls) for(auto& Binding:Controls->KeyBindings) Binding.bConsumeInput=true;
 return true;
}
void UBBSBInteractionComponent::HandleDialoguePadButton(FKey Key)
{
 if (Key == BBSBGamepad::Confirm()) AdvanceDialogue();
}

void UBBSBInteractionComponent::AdvanceDialogue()
{
 if(!bDialogueActive || bDialogueClosing || !IsValid(ActiveNPC)) return;
 SyncDialogueText(false);
 if (!IsDialogueLineComplete())
 {
  PresentationElapsed=FMath::Max(PresentationElapsed,PresentationIntroSeconds());
  BubbleRevealElapsed=FMath::Max(.05f,BubbleGrowSeconds);
  DialogueText->Complete();
  return;
 }
 if (LineIndex + 1 >= ActiveNPC->DialogueLineCount()) RequestDialogueClose();
 else
 {
  ++LineIndex;
  UpdateSpeaker(0);
  SyncDialogueText(true);
 }
}
void UBBSBInteractionComponent::RequestDialogueClose()
{
 if(bDialogueClosing)return;
 if(!bDialogueActive || !Player || !GetWorld() || !GetWorld()->IsGameWorld() || !IsValid(ActiveNPC) || PresentationElapsed<=0)
 { EndDialogue();return; }
 ClosingBubbleFrom=BubbleRevealProgress();bDialogueClosing=true;DialogueCloseElapsed=0;
 if(auto* PC=Cast<APlayerController>(Player->GetController());PC && PC->GetViewTarget()==DialogueCamera)
 {
  PC->SetViewTargetWithBlend(PreviousViewTarget.IsValid() ? PreviousViewTarget.Get():Player.Get(),FMath::Max(.05f,DialogueCloseDuration()),VTBlend_EaseInOut,2.f,true);
  bCameraReturning=true;
 }
}
void UBBSBInteractionComponent::EndDialogue()
{
 if(!bDialogueActive && !bOwnMoveIgnore && !bOwnLookIgnore) return;
 bDialogueActive=bDialogueClosing=false;ActiveNPC=nullptr;bFramingReady=false;PresentationElapsed=BubbleRevealElapsed=DialogueCloseElapsed=0;
 DialogueText.Reset();
 if(auto* PC=Player ? Cast<APlayerController>(Player->GetController()):nullptr)
 {
  if(bOwnMoveIgnore) PC->SetIgnoreMoveInput(false);
  if(bOwnLookIgnore) PC->SetIgnoreLookInput(false);
  if(!bCameraReturning && PC->GetViewTarget()==DialogueCamera) PC->SetViewTargetWithBlend(PreviousViewTarget.IsValid() ? PreviousViewTarget.Get():Player.Get(),CameraBlendSeconds);
 }
 // Keep the weak return target while the outgoing camera still owns the blend.
 bOwnMoveIgnore=bOwnLookIgnore=false;
 // Keep the camera alive through the outgoing blend.
 if(DialogueCamera) { DialogueCamera->SetLifeSpan(FMath::Max(CameraBlendSeconds,bCameraReturning ? DialogueCloseDuration():.0f)+.1f);DialogueCamera=nullptr; }bCameraReturning=false;
 if(Controls) for(auto& Binding:Controls->KeyBindings) Binding.bConsumeInput=false;
}
void UBBSBInteractionComponent::TickComponent(float DT,ELevelTick Type,FActorComponentTickFunction* Function)
{
 Super::TickComponent(DT,Type,Function);
 BindControls();UpdateQuickInteraction();
 if(!bDialogueActive) return;
 if(!IsValid(ActiveNPC) || LineIndex>=ActiveNPC->DialogueLineCount() || !Player || Player->Combat->bDead || Player->Combat->IsStageLocked() || FVector::Dist(Player->GetActorLocation(),ActiveNPC->GetActorLocation())>1000) { EndDialogue();return; }
 if(bDialogueClosing)
 {
  DialogueCloseElapsed+=FMath::Max(0.f,DT);UpdateBunniarPortraitAttachment(DT,false);
  if(DialogueCloseElapsed>=DialogueCloseDuration())EndDialogue();
  return;
 }
 UpdateSpeaker(DT);UpdateCamera();
}
ABBSBInteractionNPC::ABBSBInteractionNPC()
{
 PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostPhysics;
 BodyTarget=CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyTarget"));SetRootComponent(BodyTarget);BodyTarget->InitCapsuleSize(30,90);
 BodyTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);BodyTarget->SetCollisionResponseToAllChannels(ECR_Ignore);BodyTarget->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
 Body=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mannequin"));Body->SetupAttachment(BodyTarget);Body->SetRelativeLocation(FVector(0,0,-90));Body->SetRelativeRotation(FRotator(0,-90,0));Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
 static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));if(Manny.Succeeded()) Body->SetSkeletalMeshAsset(Manny.Object);
 static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));IdleAnimation=Idle.Object;
 HeadTarget=CreateDefaultSubobject<USphereComponent>(TEXT("HeadTarget"));HeadTarget->SetupAttachment(BodyTarget);HeadTarget->InitSphereRadius(18);HeadTarget->SetRelativeLocation(FVector(0,0,75));
 FaceTarget=CreateDefaultSubobject<USphereComponent>(TEXT("FaceTarget"));FaceTarget->SetupAttachment(BodyTarget);FaceTarget->InitSphereRadius(10);FaceTarget->SetRelativeLocation(FVector(14,0,76));
 for(auto* Target:{HeadTarget.Get(),FaceTarget.Get()}) { Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Target->SetCollisionResponseToAllChannels(ECR_Ignore);Target->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block); }
 DisplayName=FText::FromString(TEXT("상단원 (시제품)"));Lines={FText::FromString(TEXT("응, 불렀어? 버니아는 편하게 돌려보내도 돼.")),FText::FromString(TEXT("다음 길을 살펴보는 중이었어. 준비되면 같이 가자."))};Tags.Add(TEXT("BBSBInteractable"));
}
void ABBSBInteractionNPC::BeginPlay() { Super::BeginPlay();Body->SetAnimInstanceClass(UBBSBNPCAnimInstance::StaticClass()); }
FVector ABBSBInteractionNPC::HeadPoint() const { return Body->DoesSocketExist(TEXT("head")) ? Body->GetSocketLocation(TEXT("head")):GetActorLocation()+FVector(0,0,75); }
void ABBSBInteractionNPC::ResolveAttachment(UPrimitiveComponent*& Component,FVector& Point,FVector& Normal,const FVector& LaunchPoint) const
{
 const FVector Head=HeadPoint();Normal=(LaunchPoint-Head).GetSafeNormal();
 if(Normal.IsNearlyZero())Normal=HeadTarget->GetForwardVector();
 // The attachment faces its real launch point, regardless of which generous
 // selection sphere the aim ray touched. Front coverage can silence dialogue.
 const FVector Local=HeadTarget->GetComponentQuat().UnrotateVector(Normal);
 const bool Face=Local.X>.45f && FMath::Abs(Local.Z)<.80f;
 Component=Face ? static_cast<UPrimitiveComponent*>(FaceTarget.Get()):static_cast<UPrimitiveComponent*>(HeadTarget.Get());
 Point=Head+Normal*(Face ? FaceAttachmentForward:HeadAttachmentHeight);
}
void ABBSBInteractionNPC::BunniarAttached_Implementation(ABBSBBunniarCompanion* Buddy,FVector Point,FVector Normal)
{
 AttachedBuddy=Buddy;
 if(auto* Player=Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));Player && Player->Interaction)Player->Interaction->BeginDialogue(this);
}
void ABBSBInteractionNPC::BunniarArrived_Implementation(ABBSBBunniarCompanion* Buddy)
{
 if(AttachedBuddy.Get()!=Buddy || !Buddy || !Buddy->bSurfaceAttached) return;
 bBunniarAttached=true;bFaceCovered=Buddy->SurfaceComponent==FaceTarget;++AttachReactions;ReactionAt=GetWorld()->GetTimeSeconds();
 if(auto* Player=Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(this,0))) if(auto* Interaction=Player->FindComponentByClass<UBBSBInteractionComponent>()) Interaction->BeginDialogue(this);
}
void ABBSBInteractionNPC::BunniarReleased_Implementation(ABBSBBunniarCompanion* Buddy)
{
 if(AttachedBuddy.Get()!=Buddy) return;
 if(bBunniarAttached) { ++ReleaseReactions;ReactionAt=RecallAt=GetWorld()->GetTimeSeconds(); }
 bBunniarAttached=bFaceCovered=false;
 // Keep the returning companion as a temporary gaze target; dialogue owns its own lifetime.
}
void ABBSBInteractionNPC::Tick(float DT)
{
 Super::Tick(DT);const double Now=GetWorld()->GetTimeSeconds();
 const FQuat HeadWorld=Body->GetSocketTransform(TEXT("head")).GetRotation();
 if(!bHeadFrameReady) { NeutralHeadRelative=GetActorQuat().Inverse()*HeadWorld;bHeadFrameReady=true; }
 const FQuat HeadDelta=(HeadWorld*(GetActorQuat()*NeutralHeadRelative).Inverse()).GetNormalized();
 const FQuat Frame=(HeadDelta*GetActorQuat()).GetNormalized();
 HeadTarget->SetWorldLocationAndRotation(HeadPoint(),Frame);
 FaceTarget->SetWorldLocationAndRotation(HeadPoint()+Frame.GetForwardVector()*15+Frame.GetUpVector(),Frame);
 const float Age=Now-ReactionAt,Amplitude=bCaravanMember ? FamiliarRecoilDegrees:StrangerRecoilDegrees;
 HeadReaction=FRotator(Age<.8f ? FMath::Sin(Age*24)*FMath::Exp(-Age*6)*Amplitude:0,0,0);
 if(!bCaravanMember && (bBunniarAttached || Now-RecallAt<2.0))
 {
  auto* Player=UGameplayStatics::GetPlayerCharacter(this,0);
  FVector Target=Player ? Player->GetActorLocation()+FVector(0,0,60):GetActorLocation()+GetActorForwardVector()*100;
  if(Now-RecallAt<.5 && AttachedBuddy.IsValid()) Target=AttachedBuddy->GetActorLocation();
  FRotator Look=((Target-HeadPoint()).Rotation()-GetActorRotation()).GetNormalized();
  HeadReaction.Yaw=FMath::Clamp(Look.Yaw,-55.f,55.f);HeadReaction.Pitch+=FMath::Clamp(Look.Pitch,-20.f,20.f)*.5f;
 }
}
void ABBSBInteractionNPC::EndPlay(const EEndPlayReason::Type Reason)
{
 if(AttachedBuddy.IsValid() && AttachedBuddy->bSurfaceAttached && AttachedBuddy->SurfaceComponent && AttachedBuddy->SurfaceComponent->GetOwner()==this) AttachedBuddy->ReleaseSurface();
 Super::EndPlay(Reason);
}

ABBSBCarryObject::ABBSBCarryObject()
{
 PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PrePhysics;
 Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CarryBody"));SetRootComponent(Body);Body->SetMobility(EComponentMobility::Movable);Body->SetCollisionProfileName(TEXT("PhysicsActor"));Body->SetNotifyRigidBodyCollision(true);Body->BodyInstance.bUseCCD=true;
 Grabbable = CreateDefaultSubobject<UBBSBGrabbable>(TEXT("Grabbable"));
 HeldMovement=CreateDefaultSubobject<UBBSBCarryMovementComponent>(TEXT("CarryMovement"));HeldMovement->PrimaryComponentTick.bCanEverTick=false;HeldMovement->SetUpdatedComponent(Body);
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));Body->SetStaticMesh(Cube.Object);
 CarryMotion=MakeUnique<FBBSBCarryMotion>(*this,Body,HeldMovement,Grabbable,
   FBBSBCarryStateRef{bBroken,bCarried,bManipulating,bCarryBlocked,CarryBlockingSurface,CarryBlockingNormal,CarryPenetrationDepth,BlockedTravel,HoldDistance,CarryVelocity,CarryGoal,LastThrowVelocity},
   [this]() { return CarrySettingsSnapshot(); },
   [this](FVector Velocity,float DT) { return AdvanceThrowVelocity(Velocity,DT); },
   [this](FVector Velocity) { ReleaseCarryPhysics(Velocity); });
 Tags.Add(TEXT("BBSBInteractable"));Tags.Add(TEXT("BBSBAttackable"));
}
FBBSBCarrySettings ABBSBCarryObject::CarrySettingsSnapshot() const
{
 FBBSBCarrySettings Settings;
 Settings.DragCentimetersPerPixel=DragCentimetersPerPixel;
 Settings.FollowSpeed=FollowSpeed;
 Settings.MaximumOrbitSpeed=MaximumOrbitSpeed;
 Settings.FollowObstacleBypass=FollowObstacleBypass;
 Settings.PickupAlignSeconds=PickupAlignSeconds;
 Settings.MaximumThrowSpeed=MaximumThrowSpeed;
 Settings.ForwardThrowSpeed=ForwardThrowSpeed;
 Settings.WheelRotationDegrees=WheelRotationDegrees;
 Settings.VelocitySampleSeconds=VelocitySampleSeconds;
 Settings.BlockedReleaseFraction=BlockedReleaseFraction;
 return Settings;
}
void ABBSBCarryObject::OnConstruction(const FTransform& Transform)
{
 Super::OnConstruction(Transform);Body->SetRelativeScale3D(Size/100.f);BBSBCombatVisuals::Tint(Body,Color);
}
void ABBSBCarryObject::BeginPlay()
{
 Super::BeginPlay();Home=GetActorTransform();Health=MaximumHealth;if(ActorHasTag(TEXT("BBSBStepCrate")))Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);NormalPawnResponse=Body->GetCollisionResponseToChannel(ECC_Pawn);NormalCameraResponse=Body->GetCollisionResponseToChannel(ECC_Camera);Body->SetMassOverrideInKg(NAME_None,MassKg,true);Body->SetSimulatePhysics(true);Body->OnComponentHit.AddDynamic(this,&ABBSBCarryObject::OnBodyHit);InitializeCarrySafety();
}
UPrimitiveComponent* ABBSBCarryObject::CarrySurfaceComponent() const { return Body; }
bool ABBSBCarryObject::TraceCarryAim(FVector From,FVector To,FHitResult& Hit) const
{
 if(!Body || !Body->GetStaticMesh())return false;
 // Use the rendered pose, but keep the box in mesh space so a rotated crate
 // never gains the empty corners of a world-aligned bounding box.
 FTransform Frame=Body->GetComponentTransform();
 const FBox Bounds=Body->GetStaticMesh()->GetBoundingBox();
 Frame.SetLocation(Body->Bounds.Origin-Frame.TransformVector(Bounds.GetCenter()));
 FVector Point,Normal;float Time=0;
 if(!FMath::LineExtentBoxIntersection(Bounds,Frame.InverseTransformPosition(From),Frame.InverseTransformPosition(To),FVector::ZeroVector,Point,Normal,Time))return false;
 Hit=FHitResult(const_cast<ABBSBCarryObject*>(this),Body,Frame.TransformPosition(Point),Frame.TransformVectorNoScale(Normal).GetSafeNormal());
 Hit.bBlockingHit=true;Hit.Distance=FVector::Distance(From,Hit.ImpactPoint);return true;
}
void ABBSBCarryObject::PreserveCarryClick(float Distance,FVector ViewOffset) { CarryMotion->PreserveCarryClick(Distance,ViewOffset); }
float ABBSBCarryObject::DamageForSpeed(float Speed) const { return Speed<MinimumImpactSpeed ? 0.f:FMath::Max(0.f,Speed)*.01f*ImpactDamagePerMeterPerSecond; }
void ABBSBCarryObject::BunniarAttached_Implementation(ABBSBBunniarCompanion* Buddy,FVector Point,FVector Normal) { CarryMotion->Attach(Buddy,Point); }
void ABBSBCarryObject::BunniarArrived_Implementation(ABBSBBunniarCompanion* Buddy) { CarryMotion->Arrive(Buddy); }
bool ABBSBCarryObject::BeginManipulation() { return CarryMotion->BeginManipulation(); }
void ABBSBCarryObject::EndManipulation(bool bFlick) { CarryMotion->EndManipulation(bFlick); }
void ABBSBCarryObject::MoveFromPointer(FVector2D Delta) { CarryMotion->MoveFromPointer(Delta); }
void ABBSBCarryObject::RotateFromWheel(float Steps) { CarryMotion->RotateFromWheel(Steps); }
const ACharacter* ABBSBCarryObject::CarryingCharacter() const { return CarryMotion->CarryingCharacter(); }
void ABBSBCarryObject::Tick(float DT)
{
 Super::Tick(DT);if(bBroken) { TickCarrySafety(DT,Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(this,0)));return; }
 auto* Player=Cast<ABBSBCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
 if(bCarried)CarryMotion->TickHeld(DT);
 else
 {
  TickStepCratePhysics(DT,Player);
  PrePhysicsVelocity=Body->GetPhysicsLinearVelocity();
  RestoreReleasedPawnCollision();
  TickCarrySafety(DT,Player);
 }
}
FVector ABBSBCarryObject::AdvanceThrowVelocity(FVector Velocity, float DeltaSeconds) const
{
 if (Body->IsGravityEnabled()) Velocity.Z += GetWorld()->GetGravityZ() * DeltaSeconds;
 return Velocity;
}

TArray<FVector> ABBSBCarryObject::ForwardThrowPreviewPath() const
{
 return BuildForwardThrowPreview().Points;
}

FBBSBCarryThrowPreview ABBSBCarryObject::BuildForwardThrowPreview() const { return CarryMotion->BuildForwardThrowPreview(); }
bool ABBSBCarryObject::ThrowForward() { return CarryMotion->ThrowForward(); }
void ABBSBCarryObject::BunniarReleased_Implementation(ABBSBBunniarCompanion* Buddy) { CarryMotion->Release(Buddy); }
void ABBSBCarryObject::ReleaseCarryPhysics(FVector Velocity)
{
 PrepareStepCrateSimulation();PawnIgnoreUntil=GetWorld()->GetTimeSeconds();RestoreReleasedPawnCollision();
 Body->SetSimulatePhysics(true);Body->SetPhysicsLinearVelocity(Velocity);PrePhysicsVelocity=Velocity;
}
void ABBSBCarryObject::OnBodyHit(UPrimitiveComponent* Component,AActor* Other,UPrimitiveComponent* OtherComponent,FVector Impulse,const FHitResult& Hit)
{
 if(bBroken || bCarried || !Other || !OtherComponent) return;
 const double Now=GetWorld()->GetTimeSeconds();
 if(const double* Last=Contacts.Find(OtherComponent);Last && Now-*Last<.12) return;
 FVector OtherVelocity=OtherComponent->GetComponentVelocity();
 if(auto* Object=Cast<ABBSBCarryObject>(Other)) OtherVelocity=Object->PrePhysicsVelocity;
 LastImpactSpeed=FMath::Max(0.f,float(-FVector::DotProduct(PrePhysicsVelocity-OtherVelocity,Hit.ImpactNormal)));
 LastImpactDamage=DamageForSpeed(LastImpactSpeed);if(LastImpactDamage<=0) return;
 Contacts.Add(OtherComponent,Now);
 TakeDamage(LastImpactDamage,FDamageEvent(),nullptr,Other);
 if(!Cast<ABBSBCarryObject>(Other) && (Cast<ABBSBBreakableProp>(Other) || Cast<ABBSBInkEnemy>(Other))) UGameplayStatics::ApplyDamage(Other,LastImpactDamage,nullptr,this,nullptr);
}
float ABBSBCarryObject::TakeDamage(float Amount,const FDamageEvent& Event,AController* Controller,AActor* Causer)
{
 if(bBroken || Amount<=0) return 0;
 const float Applied=FMath::Min(Health,Amount);Health-=Applied;if(Health<=0) BreakObject();return Applied;
}
void ABBSBCarryObject::BreakObject()
{
 bBroken=true;CarryMotion->EndPlay();bCarried=bManipulating=false;
 Body->SetSimulatePhysics(false);Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);Body->SetVisibility(false);Body->SetRenderCustomDepth(false);
 for(int32 I=0;I<4;++I)
 {
  auto* Piece=GetWorld()->SpawnActor<AStaticMeshActor>(GetActorLocation()+FVector((I&1 ? 1:-1)*Size.X*.2f,(I&2 ? 1:-1)*Size.Y*.2f,5),GetActorRotation());
  if(!Piece) continue;auto* Mesh=Piece->GetStaticMeshComponent();Mesh->SetMobility(EComponentMobility::Movable);Mesh->SetStaticMesh(Body->GetStaticMesh());Mesh->SetWorldScale3D(Size/100.f*.4f);Mesh->SetMaterial(0,Body->GetMaterial(0));Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));Mesh->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);Mesh->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);Mesh->SetSimulatePhysics(true);Mesh->SetPhysicsLinearVelocity(PrePhysicsVelocity*.25f+FVector((I&1 ? 1:-1)*40,(I&2 ? 1:-1)*40,80));Piece->SetLifeSpan(4);
 }
}
void ABBSBCarryObject::ResetObject()
{
 CarryMotion->EndPlay();Body->SetSimulatePhysics(false);SetActorTransform(Home);bBroken=bCarried=bManipulating=false;Health=MaximumHealth;CarryMotion->ClearMotion();Contacts.Reset();CarryVelocity=LastThrowVelocity=PrePhysicsVelocity=FVector::ZeroVector;LastImpactDamage=LastImpactSpeed=0;Body->SetVisibility(true);Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);Body->SetCollisionResponseToChannel(ECC_Pawn,NormalPawnResponse);Body->SetCollisionResponseToChannel(ECC_Camera,NormalCameraResponse);PawnIgnoreUntil=-1;BlockedTravel=0;bCarryBlocked=false;PrepareStepCrateSimulation();Body->SetSimulatePhysics(true);
}
void ABBSBCarryObject::EndPlay(const EEndPlayReason::Type Reason) { CarryMotion->EndPlay();Super::EndPlay(Reason); }

