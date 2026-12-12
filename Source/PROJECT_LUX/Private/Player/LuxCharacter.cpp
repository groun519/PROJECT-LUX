#include "Player/LuxCharacter.h"

#include "Camera/CameraComponent.h"
#include "CascadeFunctionLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/LuxGameInstance.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"
#include "Player/LuxFirstPersonAnimInstance.h"
#include "Player/LuxCharacterMovementComponent.h"
#include "Player/LuxPlayerController.h"
#include "Player/LuxViewBodyRotationComponent.h"
#include "TimerManager.h"
#include "Weapons/LuxRevolver.h"

ALuxCharacter::ALuxCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<ULuxCharacterMovementComponent>(CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	// UE's default 0.05 air control makes short jumps barely steerable.
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(64.0f);
	GetCapsuleComponent()->InitCapsuleSize(34.0f, 96.0f);
	// Movement owns the capsule. Presentation traces use the animated Physics
	// Asset below so nearby aim and weapon obstruction match the visible body.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	USkeletalMeshComponent* ThirdPersonMesh = GetMesh();
	ThirdPersonMesh->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -96.0), FRotator(0.0, -90.0, 0.0));
	ThirdPersonMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ThirdPersonMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	ThirdPersonMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	ThirdPersonMesh->SetGenerateOverlapEvents(false);
	ThirdPersonMesh->SetOwnerNoSee(true);

	StandingViewPoint = CreateDefaultSubobject<USceneComponent>(TEXT("StandingViewPoint"));
	StandingViewPoint->SetupAttachment(GetCapsuleComponent());
	StandingViewPoint->SetRelativeLocation(FVector(0.0, 0.0, 64.0));

	CrouchedViewPoint = CreateDefaultSubobject<USceneComponent>(TEXT("CrouchedViewPoint"));
	CrouchedViewPoint->SetupAttachment(GetCapsuleComponent());
	CrouchedViewPoint->SetRelativeLocation(FVector(0.0, 0.0, 44.0));

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(StandingViewPoint->GetRelativeLocation());
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetFieldOfView(DefaultFieldOfView);

	FirstPersonArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonArms"));
	FirstPersonArms->SetupAttachment(FirstPersonCamera);
	FirstPersonArms->SetRelativeLocationAndRotation(
		// Exact R21 mesh-to-camera offset measured from its reference character.
		FVector(-1.5, 0.0, -162.7),
		FRotator(0.0, -90.0, 0.0)
	);
	FirstPersonArms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonArms->SetGenerateOverlapEvents(false);
	FirstPersonArms->SetOnlyOwnerSee(true);
	FirstPersonArms->SetCastShadow(false);
	FirstPersonArms->bCastDynamicShadow = false;

	RevolverAttachPoint = CreateDefaultSubobject<USceneComponent>(TEXT("RevolverAttachPoint"));
	RevolverAttachPoint->SetupAttachment(GetCapsuleComponent());

	ViewBodyRotationComponent = CreateDefaultSubobject<ULuxViewBodyRotationComponent>(
		TEXT("ViewBodyRotationComponent")
	);

}

void ALuxCharacter::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(IsLocallyControlled());
	if (IsLocallyControlled())
	{
		FirstPersonCamera->SetRelativeLocation(
			(IsCrouched() ? CrouchedViewPoint : StandingViewPoint)->GetRelativeLocation());
	}
	UpdateFirstPersonAimAnimation();

	if (HasAuthority())
	{
		SpawnDefaultRevolver();
	}
}

void ALuxCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bLocalAimIntent && EquippedRevolver && !EquippedRevolver->CanAim())
	{
		SetAiming(false);
	}
	UpdateFirstPersonPresentation(DeltaSeconds);
}

FVector ALuxCharacter::GetPawnViewLocation() const
{
	return (IsCrouched() ? CrouchedViewPoint : StandingViewPoint)->GetComponentLocation();
}

void ALuxCharacter::Destroyed()
{
	if (HasAuthority() && IsValid(EquippedRevolver))
	{
		EquippedRevolver->Destroy();
		EquippedRevolver = nullptr;
	}

	Super::Destroyed();
}

void ALuxCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALuxCharacter, EquippedRevolver);
	DOREPLIFETIME(ALuxCharacter, DeathState);
	DOREPLIFETIME_CONDITION(ALuxCharacter, bIsAiming, COND_SkipOwner);
}

ALuxRevolver* ALuxCharacter::GetEquippedRevolver() const
{
	return EquippedRevolver;
}

bool ALuxCharacter::IsDead() const
{
	return DeathState.bIsDead;
}

bool ALuxCharacter::IsAiming() const
{
	return (!EquippedRevolver || EquippedRevolver->CanAim())
		&& (IsLocallyControlled() ? bLocalAimIntent : bIsAiming);
}

bool ALuxCharacter::GetLocalAimIntentForDevelopment() const
{
	return bLocalAimIntent;
}

bool ALuxCharacter::SetAimingForDevelopment(bool bNewAiming)
{
	if (!HasAuthority())
	{
		return false;
	}

	bIsAiming = bNewAiming && !DeathState.bIsDead
		&& (!EquippedRevolver || EquippedRevolver->CanAim());
	ForceNetUpdate();
	return true;
}

USkeletalMeshComponent* ALuxCharacter::GetFirstPersonArms() const
{
	return FirstPersonArms;
}

void ALuxCharacter::PlayFirstPersonMontage(
	UAnimMontage* Montage,
	float PlayRate,
	float StartPositionSeconds
)
{
	if (!IsLocallyControlled() || !Montage || !FirstPersonArms)
	{
		return;
	}

	if (UAnimInstance* AnimInstance = FirstPersonArms->GetAnimInstance())
	{
		AnimInstance->Montage_Play(
			Montage,
			PlayRate,
			EMontagePlayReturnType::MontageLength,
			StartPositionSeconds
		);
	}
}

void ALuxCharacter::PlayThirdPersonUpperBodyAnimation(
	UAnimSequenceBase* Animation,
	float PlayRate,
	float StartPositionSeconds
)
{
	if (IsLocallyControlled() || !Animation)
	{
		return;
	}

	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->PlaySlotAnimationAsDynamicMontage(
			Animation,
			TEXT("DefaultSlot"),
			0.1f,
			0.15f,
			PlayRate,
			1,
			-1.0f,
			StartPositionSeconds
		);
	}
}

void ALuxCharacter::StopFirstPersonMontages(float BlendOutSeconds)
{
	if (FirstPersonArms)
	{
		if (UAnimInstance* AnimInstance = FirstPersonArms->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(BlendOutSeconds);
		}
	}
}

void ALuxCharacter::StopThirdPersonUpperBodyAnimation(float BlendOutSeconds)
{
	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->StopAllMontages(BlendOutSeconds);
	}
}

bool ALuxCharacter::Die()
{
	return DieFromHit(FHitResult(), 0.0f);
}

bool ALuxCharacter::DieFromHit(const FHitResult& Hit, float ImpulseStrength, AController* Killer, bool bPlayHitEffect)
{
	if (!HasAuthority() || !CanBeDamaged() || DeathState.bIsDead)
	{
		return false;
	}
	if (bPlayHitEffect && Hit.bBlockingHit)
	{
		MulticastPlayHitEffect(Hit.ImpactPoint, (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal());
	}

	DeathState.InitialVelocity = GetVelocity();
	DeathState.ImpulseStrength = FMath::Max(0.0f, ImpulseStrength);
	FClosestPointOnPhysicsAsset ClosestBody;
	if (Hit.bBlockingHit && GetMesh()->GetClosestPointOnPhysicsAsset(Hit.ImpactPoint, ClosestBody, false))
	{
		DeathState.ImpactBone = ClosestBody.BoneName;
		DeathState.ImpactOffset = GetMesh()->GetSocketTransform(ClosestBody.BoneName).InverseTransformPosition(Hit.ImpactPoint);
		DeathState.ImpactDirection = (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal();
	}
	DeathState.bIsDead = true;
	bIsAiming = false;
	bLocalAimIntent = false;
	ApplyDeathState();
	ForceNetUpdate();
	OnDied.Broadcast(this, Killer);
	return true;
}

void ALuxCharacter::MulticastPlayHitEffect_Implementation(FVector_NetQuantize Location, FVector_NetQuantizeNormal Direction)
{
	if (HitEffect && GetNetMode() != NM_DedicatedServer)
	{
		UCascadeFunctionLibrary::SpawnEmitterAtLocation(this, HitEffect, Location, Direction.Rotation(), FVector(0.8f));
	}
}

void ALuxCharacter::OnRep_EquippedRevolver()
{
	AttachEquippedRevolver();
}

void ALuxCharacter::OnRep_DeathState()
{
	if (DeathState.bIsDead)
	{
		ApplyDeathState();
	}
}

void ALuxCharacter::ApplyDeathState()
{
	FVector ImpactLocation = FVector::ZeroVector;
	if (!DeathState.ImpactBone.IsNone())
	{
		ImpactLocation = GetMesh()->GetSocketTransform(DeathState.ImpactBone).TransformPosition(DeathState.ImpactOffset);
	}
	bIsAiming = false;
	bLocalAimIntent = false;
	UpdateFirstPersonAimAnimation();
	if (FirstPersonCamera)
	{
		FirstPersonCamera->SetFieldOfView(DefaultFieldOfView);
	}
	SetActorTickEnabled(false);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (EquippedRevolver)
	{
		EquippedRevolver->StopOwnerPresentation();
	}
	else
	{
		StopFirstPersonMontages();
	}
	if (FirstPersonArms)
	{
		FirstPersonArms->SetVisibility(false, true);
	}
	StopThirdPersonUpperBodyAnimation(0.0f);
	GetMesh()->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetAllBodiesSimulatePhysics(true);
	GetMesh()->SetAllPhysicsLinearVelocity(DeathState.InitialVelocity);
	GetMesh()->WakeAllRigidBodies();
	if (!DeathState.ImpactBone.IsNone())
	{
		GetMesh()->AddImpulseAtLocation(DeathState.ImpactDirection * DeathState.ImpulseStrength, ImpactLocation, DeathState.ImpactBone);
	}
}

void ALuxCharacter::AttachEquippedRevolver()
{
	if (EquippedRevolver && RevolverAttachPoint)
	{
		EquippedRevolver->AttachToComponent(
			RevolverAttachPoint,
			FAttachmentTransformRules::SnapToTargetNotIncludingScale
		);
		EquippedRevolver->AttachPresentationVisualsTo(FirstPersonArms, GetMesh());
	}
}

void ALuxCharacter::SpawnDefaultRevolver()
{
	if (EquippedRevolver || !GetWorld())
	{
		return;
	}
	if (!ensureMsgf(DefaultRevolverClass, TEXT("Default revolver class is not configured.")))
	{
		return;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.Instigator = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	EquippedRevolver = GetWorld()->SpawnActor<ALuxRevolver>(
		DefaultRevolverClass,
		GetActorTransform(),
		SpawnParameters
	);
	AttachEquippedRevolver();
	ForceNetUpdate();
}

void ALuxCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	SetActorTickEnabled(true);
	UpdateFirstPersonAimAnimation();

	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
		LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;

	if (InputSubsystem && PlayerMappingContext)
	{
		// Removing first keeps repeated possession/restart paths from stacking this context.
		InputSubsystem->RemoveMappingContext(PlayerMappingContext);
		InputSubsystem->AddMappingContext(PlayerMappingContext, 0);
	}
}

void ALuxCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInputComponent = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	if (MoveAction)
	{
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ALuxCharacter::Move);
	}
	if (LookAction)
	{
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ALuxCharacter::Look);
	}
	if (FireAction)
	{
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &ALuxCharacter::Fire);
	}
	if (ReloadAction)
	{
		EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &ALuxCharacter::Reload);
	}
	if (AimAction)
	{
		EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &ALuxCharacter::AimStarted);
		EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &ALuxCharacter::AimStopped);
		EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Canceled, this, &ALuxCharacter::AimStopped);
	}
	if (JumpAction)
	{
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Canceled, this, &ACharacter::StopJumping);
	}
	if (CrouchAction)
	{
		EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Started, this, &ALuxCharacter::CrouchStarted);
		EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Completed, this, &ALuxCharacter::CrouchStopped);
		EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Canceled, this, &ALuxCharacter::CrouchStopped);
	}
	if (SprintAction)
	{
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &ALuxCharacter::SprintStarted);
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &ALuxCharacter::SprintStopped);
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &ALuxCharacter::SprintStopped);
	}

	// Until the inventory phase supplies an actual carried round, number keys are a
	// non-Shipping Live-round driver for validating the final manual chamber flow.
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ALuxCharacter::ReloadPosition1);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ALuxCharacter::ReloadPosition2);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ALuxCharacter::ReloadPosition3);
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ALuxCharacter::ReloadPosition4);
	PlayerInputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ALuxCharacter::ReloadPosition5);
	PlayerInputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ALuxCharacter::ReloadPosition6);
}

void ALuxCharacter::AimStarted(const FInputActionValue& Value)
{
	if (Value.Get<bool>())
	{
		const ULuxGameInstance* Settings = GetGameInstance<ULuxGameInstance>();
		SetAiming(!Settings || !Settings->bToggleAim || !bLocalAimIntent);
	}
}

void ALuxCharacter::AimStopped(const FInputActionValue& Value)
{
	const ULuxGameInstance* Settings = GetGameInstance<ULuxGameInstance>();
	if (!Settings || !Settings->bToggleAim)
	{
		SetAiming(false);
	}
}

void ALuxCharacter::CancelHeldActions()
{
	SetAiming(false);
	UnCrouch();
	StopJumping();
	bSprintHeld = false;
	CastChecked<ULuxCharacterMovementComponent>(GetCharacterMovement())->SetWantsToSprint(false);
}

void ALuxCharacter::SetAiming(bool bNewAiming)
{
	bNewAiming = bNewAiming && !DeathState.bIsDead
		&& (!EquippedRevolver || EquippedRevolver->CanAim());
	if (bLocalAimIntent == bNewAiming)
	{
		return;
	}

	bLocalAimIntent = bNewAiming;
	UpdateFirstPersonAimAnimation();
	if (HasAuthority())
	{
		bIsAiming = bNewAiming;
		ForceNetUpdate();
	}
	else
	{
		ServerSetAiming(bNewAiming);
	}
}

void ALuxCharacter::ServerSetAiming_Implementation(bool bNewAiming)
{
	bIsAiming = bNewAiming && !DeathState.bIsDead
		&& (!EquippedRevolver || EquippedRevolver->CanAim());
	ForceNetUpdate();
}

void ALuxCharacter::UpdateFirstPersonAimAnimation()
{
	ULuxFirstPersonAnimInstance* AnimInstance =
		FirstPersonArms ? Cast<ULuxFirstPersonAnimInstance>(FirstPersonArms->GetAnimInstance()) : nullptr;
	if (AnimInstance)
	{
		AnimInstance->SetAiming(IsAiming() && !DeathState.bIsDead);
	}
}

void ALuxCharacter::UpdateFirstPersonPresentation(float DeltaSeconds)
{
	if (!IsLocallyControlled() || !FirstPersonCamera)
	{
		return;
	}

	const float TargetFieldOfView = IsAiming() && !DeathState.bIsDead ? AimFieldOfView : DefaultFieldOfView;
	FirstPersonCamera->SetFieldOfView(FMath::FInterpTo(
		FirstPersonCamera->FieldOfView,
		TargetFieldOfView,
		DeltaSeconds,
		AimInterpolationSpeed
	));
	const FVector TargetLocation = (IsCrouched() ? CrouchedViewPoint : StandingViewPoint)->GetRelativeLocation();
	FirstPersonCamera->SetRelativeLocation(FMath::VInterpTo(
		FirstPersonCamera->GetRelativeLocation(),
		TargetLocation,
		DeltaSeconds,
		12.0f
	));
	UpdateFirstPersonWeaponObstruction(DeltaSeconds);
}

void ALuxCharacter::UpdateFirstPersonWeaponObstruction(float DeltaSeconds)
{
	float TargetPullback = 0.0f;
	float TargetPoseAlpha = 0.0f;
	if (EquippedRevolver)
	{
		const FVector ViewLocation = FirstPersonCamera->GetComponentLocation();
		const FVector ViewForward = FirstPersonCamera->GetForwardVector();
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(LuxFirstPersonWeaponObstruction), false, this);
		QueryParams.AddIgnoredActor(EquippedRevolver);
		FHitResult PoseHit;
		if (!IsAiming() && GetWorld()->SweepSingleByChannel(
			PoseHit,
			ViewLocation,
			ViewLocation + ViewForward * 70.0f,
			FQuat::Identity,
			ECC_Visibility,
			FCollisionShape::MakeSphere(2.0f),
			QueryParams))
		{
			// The pose probe is camera-based so changing the pose cannot change its own target.
			TargetPoseAlpha = FMath::Clamp((70.0f - PoseHit.Distance) / 25.0f, 0.0f, 1.0f);
		}
		// Remove the previous correction before tracing so the trace cannot feed back on itself.
		const FVector MuzzleLocation = EquippedRevolver->GetFirstPersonMuzzleLocation()
			+ ViewForward * FirstPersonWeaponPullback;
		const float MuzzleDistance = FVector::DotProduct(MuzzleLocation - ViewLocation, ViewForward);
		if (MuzzleDistance > 0.0f)
		{
			FHitResult Hit;
			if (GetWorld()->SweepSingleByChannel(
				Hit,
				ViewLocation,
				MuzzleLocation + ViewForward * 5.0f,
				FQuat::Identity,
				ECC_Visibility,
				FCollisionShape::MakeSphere(2.0f),
				QueryParams))
			{
				TargetPullback = FMath::Clamp(
					FVector::DotProduct(MuzzleLocation - Hit.Location, ViewForward) + 5.0f,
					0.0f,
					FMath::Max(MuzzleDistance - 12.0f, 0.0f));
			}
		}
	}
	if (ULuxFirstPersonAnimInstance* AnimInstance = Cast<ULuxFirstPersonAnimInstance>(FirstPersonArms->GetAnimInstance()))
	{
		AnimInstance->WeaponObstructionAlpha = FMath::FInterpTo(
			AnimInstance->WeaponObstructionAlpha, TargetPoseAlpha, DeltaSeconds, 12.0f);
	}

	const float PullbackSpeed = TargetPullback > FirstPersonWeaponPullback ? 600.0f : 180.0f;
	const float NewPullback = FMath::FInterpConstantTo(
		FirstPersonWeaponPullback, TargetPullback, DeltaSeconds, PullbackSpeed);
	FVector ArmsLocation = FirstPersonArms->GetRelativeLocation();
	ArmsLocation.X += FirstPersonWeaponPullback - NewPullback;
	FirstPersonArms->SetRelativeLocation(ArmsLocation);
	FirstPersonWeaponPullback = NewPullback;
}

void ALuxCharacter::CrouchStarted(const FInputActionValue& Value)
{
	if (!DeathState.bIsDead && Value.Get<bool>())
	{
		const ULuxGameInstance* Settings = GetGameInstance<ULuxGameInstance>();
		const bool bToggle = Settings && Settings->bToggleCrouch;
		if (bToggle && GetCharacterMovement()->bWantsToCrouch)
		{
			UnCrouch();
		}
		else if (!bToggle || GetCharacterMovement()->IsMovingOnGround())
		{
			Crouch();
		}
	}
}

void ALuxCharacter::CrouchStopped(const FInputActionValue& Value)
{
	const ULuxGameInstance* Settings = GetGameInstance<ULuxGameInstance>();
	if (!Settings || !Settings->bToggleCrouch)
	{
		UnCrouch();
	}
}

void ALuxCharacter::SprintStarted(const FInputActionValue& Value)
{
	if (!DeathState.bIsDead && Value.Get<bool>())
	{
		bSprintHeld = true;
		if (!GetWorldTimerManager().IsTimerActive(SprintLockTimer))
		{
			CastChecked<ULuxCharacterMovementComponent>(GetCharacterMovement())->SetWantsToSprint(true);
		}
	}
}

void ALuxCharacter::SprintStopped(const FInputActionValue& Value)
{
	(void)Value;
	bSprintHeld = false;
	CastChecked<ULuxCharacterMovementComponent>(GetCharacterMovement())->SetWantsToSprint(false);
}

void ALuxCharacter::Fire(const FInputActionValue& Value)
{
	if (!DeathState.bIsDead && Value.Get<bool>() && EquippedRevolver
		&& !EquippedRevolver->IsCylinderOpen() && !GetWorldTimerManager().IsTimerActive(SprintFireTimer))
	{
		const ULuxFirstPersonAnimInstance* Anim = FirstPersonArms
			? Cast<ULuxFirstPersonAnimInstance>(FirstPersonArms->GetAnimInstance()) : nullptr;
		const bool bDelayFire = Anim && Anim->bIsRunning;
		const float FireDelay = bDelayFire ? 0.15f : 0.0f;
		CastChecked<ULuxCharacterMovementComponent>(GetCharacterMovement())->SetWantsToSprint(false);
		GetWorldTimerManager().SetTimer(SprintLockTimer, this, &ALuxCharacter::RestoreSprint, FireDelay + 0.3f, false);
		if (bDelayFire)
		{
			PendingSprintFireWeapon = EquippedRevolver;
			GetWorldTimerManager().SetTimer(SprintFireTimer, this, &ALuxCharacter::FireAfterSprint, FireDelay, false);
		}
		else
		{
			EquippedRevolver->RequestFire();
		}
	}
}

void ALuxCharacter::FireAfterSprint()
{
	if (!DeathState.bIsDead && PendingSprintFireWeapon.IsValid() && PendingSprintFireWeapon.Get() == EquippedRevolver)
	{
		GetWorldTimerManager().SetTimer(SprintLockTimer, this, &ALuxCharacter::RestoreSprint, 0.3f, false);
		EquippedRevolver->RequestFire();
	}
	PendingSprintFireWeapon.Reset();
}

void ALuxCharacter::RestoreSprint()
{
	CastChecked<ULuxCharacterMovementComponent>(GetCharacterMovement())->SetWantsToSprint(bSprintHeld && !DeathState.bIsDead);
}

void ALuxCharacter::Reload(const FInputActionValue& Value)
{
	if (DeathState.bIsDead || !Value.Get<bool>() || !EquippedRevolver)
	{
		return;
	}

	if (!EquippedRevolver->IsCylinderOpen())
	{
		SetAiming(false);
		EquippedRevolver->RequestOpenCylinder();
	}
	else if (!EquippedRevolver->IsRoundInsertionPending())
	{
		EquippedRevolver->RequestCloseCylinder();
	}
}

ULuxViewBodyRotationComponent* ALuxCharacter::GetViewBodyRotationComponent() const
{
	return ViewBodyRotationComponent;
}

void ALuxCharacter::ReloadPosition1()
{
	ReloadAtPosition(1);
}

void ALuxCharacter::ReloadPosition2()
{
	ReloadAtPosition(2);
}

void ALuxCharacter::ReloadPosition3()
{
	ReloadAtPosition(3);
}

void ALuxCharacter::ReloadPosition4()
{
	ReloadAtPosition(4);
}

void ALuxCharacter::ReloadPosition5()
{
	ReloadAtPosition(5);
}

void ALuxCharacter::ReloadPosition6()
{
	ReloadAtPosition(6);
}

void ALuxCharacter::ReloadAtPosition(int32 ReloadPosition)
{
#if UE_BUILD_SHIPPING
	(void)ReloadPosition;
#else
	if (
		DeathState.bIsDead
		|| !EquippedRevolver
		|| !EquippedRevolver->IsCylinderOpen()
		|| EquippedRevolver->IsRoundInsertionPending()
		|| EquippedRevolver->IsReloadPositionLoaded(ReloadPosition)
	)
	{
		return;
	}

	if (ALuxPlayerController* PlayerController = Cast<ALuxPlayerController>(GetController()))
	{
		PlayerController->LuxLoadRound(TEXT("Live"), ReloadPosition);
	}
#endif
}

void ALuxCharacter::Move(const FInputActionValue& Value)
{
	if (!Controller)
	{
		return;
	}

	const FVector2D Movement = Value.Get<FVector2D>();
	const FRotator YawRotation(0.0, Controller->GetControlRotation().Yaw, 0.0);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Movement.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Movement.X);
}

void ALuxCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookAxis = Value.Get<FVector2D>();
	const ULuxGameInstance* Settings = GetGameInstance<ULuxGameInstance>();
	const float Sensitivity = Settings
		? Settings->MouseSensitivity * (IsAiming() ? Settings->AimSensitivity : 1.0f)
		: 1.0f;
	AddControllerYawInput(LookAxis.X * Sensitivity);
	AddControllerPitchInput(LookAxis.Y * Sensitivity);
}
