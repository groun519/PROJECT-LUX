#include "Weapons/LuxRevolver.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Player/LuxCharacter.h"
#include "Player/LuxCharacterMovementComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

const FName R21WeaponSocket(TEXT("38"));
const FName ThirdPersonHandBone(TEXT("hand_r"));
const FVector R21WeaponGripLocation(-8.018609, 3.509527, -1.799098);
const FRotator R21WeaponGripRotation(17.229283, 72.287198, 1.505405);
const FName R21WeaponMuzzleBone(TEXT("Slide_1"));
// SKM_Revolver_NoClip has no muzzle socket. These project-owned anchors sit
// at the barrel opening while following the Marketplace mesh's barrel bone.
const FVector R21WeaponMuzzleBoneOffset(-0.004073, -5.387779, -0.123886);
const FRotator R21WeaponMuzzleBoneRotation(-0.010194, 179.969855, 0.0);
const TStaticArray<FName, ALuxRevolver::ChamberCount> R21BulletBones = {
	FName(TEXT("Bullet_1")),
	FName(TEXT("Bullet_2")),
	FName(TEXT("Bullet_3")),
	FName(TEXT("Bullet_4")),
	FName(TEXT("Bullet_5")),
	FName(TEXT("Bullet_6"))
};
// The R21 sequence inserts into the six visible cylinder positions without rotating
// the Drum bone. These windows were verified by scrubbing the source animation.
constexpr float R21RoundInsertStartSeconds[ALuxRevolver::ChamberCount] = {
	2.67f,
	3.47f,
	4.37f,
	5.28f,
	6.27f,
	7.34f
};
constexpr float R21RoundInsertCommitSeconds[ALuxRevolver::ChamberCount] = {
	3.17f,
	4.07f,
	5.01f,
	5.94f,
	6.91f,
	7.94f
};

bool ALuxRevolver::TryGetR21RoundInsertWindow(int32 ReloadPosition, float& OutStartSeconds, float& OutCommitSeconds) const
{
	if (ReloadPosition < 1 || ReloadPosition > ALuxRevolver::ChamberCount)
	{
		return false;
	}

	const int32 WindowIndex = ReloadPosition - 1;
	OutStartSeconds = R21RoundInsertStartSeconds[WindowIndex];
	OutCommitSeconds = R21RoundInsertCommitSeconds[WindowIndex];
	return true;
}

const TCHAR* ALuxRevolver::LexToString(ELuxRevolverRoundType RoundType) const
{
	switch (RoundType)
	{
	case ELuxRevolverRoundType::Empty:
		return TEXT("Empty");
	case ELuxRevolverRoundType::Live:
		return TEXT("Live");
	case ELuxRevolverRoundType::Blank:
		return TEXT("Blank");
	case ELuxRevolverRoundType::Rubber:
		return TEXT("Rubber");
	default:
		return TEXT("Unknown");
	}
}

ALuxRevolver::ALuxRevolver()
{
	PrimaryActorTick.bCanEverTick = false;
	bNetUseOwnerRelevancy = true;
	SetReplicates(true);
	SetReplicateMovement(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	FirstPersonWeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FirstPersonWeaponMesh"));
	FirstPersonWeaponMesh->SetupAttachment(RootComponent);
	FirstPersonWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FirstPersonWeaponMesh->SetGenerateOverlapEvents(false);
	FirstPersonWeaponMesh->SetOnlyOwnerSee(true);
	FirstPersonWeaponMesh->SetCastShadow(false);
	FirstPersonWeaponMesh->bCastDynamicShadow = false;

	ThirdPersonWeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ThirdPersonWeaponMesh"));
	ThirdPersonWeaponMesh->SetupAttachment(RootComponent);
	ThirdPersonWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThirdPersonWeaponMesh->SetGenerateOverlapEvents(false);
	ThirdPersonWeaponMesh->SetOwnerNoSee(true);

	FirstPersonMuzzleAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("FirstPersonMuzzleAnchor"));
	FirstPersonMuzzleAnchor->SetupAttachment(FirstPersonWeaponMesh, R21WeaponMuzzleBone);
	FirstPersonMuzzleAnchor->SetRelativeLocationAndRotation(
		R21WeaponMuzzleBoneOffset,
		R21WeaponMuzzleBoneRotation
	);

	ThirdPersonMuzzleAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("ThirdPersonMuzzleAnchor"));
	ThirdPersonMuzzleAnchor->SetupAttachment(ThirdPersonWeaponMesh, R21WeaponMuzzleBone);
	ThirdPersonMuzzleAnchor->SetRelativeLocationAndRotation(
		R21WeaponMuzzleBoneOffset,
		R21WeaponMuzzleBoneRotation
	);

	for (ELuxRevolverRoundType& RoundType : ChamberRoundTypes)
	{
		RoundType = ELuxRevolverRoundType::Empty;
	}
}

void ALuxRevolver::BeginPlay()
{
	Super::BeginPlay();
	ResolvePresentationAssets();
	RefreshBulletVisuals();
}

void ALuxRevolver::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALuxRevolver, LoadedMask);
	DOREPLIFETIME(ALuxRevolver, CurrentChamberIndex);
	DOREPLIFETIME(ALuxRevolver, bCylinderOpen);
	DOREPLIFETIME(ALuxRevolver, FireSequence);
	DOREPLIFETIME(ALuxRevolver, DryFireSequence);
	DOREPLIFETIME(ALuxRevolver, bRoundInsertionPending);
	DOREPLIFETIME(ALuxRevolver, ActiveReloadPosition);
	DOREPLIFETIME(ALuxRevolver, ReloadSequence);
	DOREPLIFETIME(ALuxRevolver, RoundInsertSequence);
}

void ALuxRevolver::PostNetInit()
{
	Super::PostNetInit();
	// Initial JIP state is not a new cosmetic event.
	bPresentationReplicationReady = true;
}

int32 ALuxRevolver::GetChamberCount() const
{
	return ChamberCount;
}

uint8 ALuxRevolver::GetLoadedMask() const
{
	return LoadedMask;
}

uint8 ALuxRevolver::GetCurrentChamberIndex() const
{
	return CurrentChamberIndex;
}

bool ALuxRevolver::IsCylinderOpen() const
{
	return bCylinderOpen;
}

bool ALuxRevolver::CanAim() const
{
	return !bCylinderOpen;
}

bool ALuxRevolver::IsChamberLoaded(int32 ChamberIndex) const
{
	return IsValidChamberIndex(ChamberIndex) && (LoadedMask & (1u << ChamberIndex)) != 0;
}

int32 ALuxRevolver::GetChamberIndexForReloadPosition(int32 ReloadPosition) const
{
	if (ReloadPosition < 1 || ReloadPosition > ChamberCount || !IsValidChamberIndex(CurrentChamberIndex))
	{
		return INDEX_NONE;
	}

	return (CurrentChamberIndex + ReloadPosition - 1) % ChamberCount;
}

bool ALuxRevolver::IsReloadPositionLoaded(int32 ReloadPosition) const
{
	return IsChamberLoaded(GetChamberIndexForReloadPosition(ReloadPosition));
}

void ALuxRevolver::RequestFire()
{
	uint16 RequestId = 0;
	if (IsLocallyPresented())
	{
		do
		{
			++NextLocalFireRequestId;
		} while (NextLocalFireRequestId == 0);
		RequestId = NextLocalFireRequestId;

		const UWorld* World = GetWorld();
		const double LocalTimeSeconds = World ? World->GetTimeSeconds() : 0.0;
		const ELocalFirePrediction Prediction = PredictLocalFire(LocalTimeSeconds);
		LocalFirePredictions.Add(RequestId, Prediction);
		if (Prediction != ELocalFirePrediction::None)
		{
			PlayFirePresentation(Prediction == ELocalFirePrediction::Dry);
		}
	}

	if (HasAuthority())
	{
		bool bDryFire = false;
		const bool bAccepted = ResolveServerFire(bDryFire);
		if (IsLocallyPresented())
		{
			ConfirmLocalFire(RequestId, bAccepted, bDryFire);
		}
		else
		{
			ClientConfirmFire(RequestId, bAccepted, bDryFire);
		}
		return;
	}

	ServerFire(RequestId);
}

void ALuxRevolver::AttachPresentationVisualsTo(
	USkeletalMeshComponent* FirstPersonArms,
	USkeletalMeshComponent* ThirdPersonBody
)
{
	if (FirstPersonWeaponMesh && FirstPersonArms)
	{
		ensureMsgf(
			FirstPersonArms->DoesSocketExist(R21WeaponSocket),
			TEXT("R21 First Person Arms is missing required weapon socket '%s'."),
			*R21WeaponSocket.ToString()
		);
		FirstPersonWeaponMesh->AttachToComponent(
			FirstPersonArms,
			FAttachmentTransformRules::SnapToTargetNotIncludingScale,
			R21WeaponSocket
		);
	}

	if (ThirdPersonWeaponMesh && ThirdPersonBody)
	{
		ThirdPersonWeaponMesh->AttachToComponent(
			ThirdPersonBody,
			FAttachmentTransformRules::SnapToTargetNotIncludingScale,
			ThirdPersonHandBone
		);
		// Reuse the R21 hand socket offset without modifying the Marketplace skeleton.
		ThirdPersonWeaponMesh->SetRelativeLocationAndRotation(
			R21WeaponGripLocation,
			R21WeaponGripRotation
		);
	}

	RefreshBulletVisuals();
}

void ALuxRevolver::StopOwnerPresentation()
{
	StopReloadPresentation();
	StopThirdPersonReloadPresentation();
}

void ALuxRevolver::RequestOpenCylinder()
{
	if (HasAuthority())
	{
		TryOpenCylinder();
		return;
	}

	ServerOpenCylinder();
}

FVector ALuxRevolver::GetFirstPersonMuzzleLocation() const
{
	return FirstPersonMuzzleAnchor->GetComponentLocation();
}

bool ALuxRevolver::GetThirdPersonMuzzleTransform(FTransform& OutTransform) const
{
	if (!ThirdPersonMuzzleAnchor || !ThirdPersonWeaponMesh)
	{
		return false;
	}

	// The R21 revolver barrel runs along mesh-local +Y. The Niagara anchor has
	// its own effect-facing rotation, so it cannot be used as the ballistic axis.
	const FVector BarrelForward = ThirdPersonWeaponMesh->GetRightVector();
	const FVector BarrelUp = ThirdPersonWeaponMesh->GetUpVector();
	OutTransform = FTransform(
		FRotationMatrix::MakeFromXZ(BarrelForward, BarrelUp).ToQuat(),
		ThirdPersonMuzzleAnchor->GetComponentLocation()
	);
	return true;
}

void ALuxRevolver::OnRep_LoadedMask()
{
	RefreshBulletVisuals();
}

void ALuxRevolver::OnRep_CylinderOpen(bool bWasCylinderOpen)
{
	if (!bPresentationReplicationReady || bWasCylinderOpen == bCylinderOpen)
	{
		return;
	}

	if (IsLocallyPresented())
	{
		PlayCylinderPresentation(bCylinderOpen);
	}
	else if (IsRemotelyPresented())
	{
		PlayThirdPersonCylinderPresentation(bCylinderOpen);
	}
}

void ALuxRevolver::OnRep_FireSequence()
{
	// The owner reconciles by request id; non-owners consume the generic replicated event.
	if (bPresentationReplicationReady && IsRemotelyPresented())
	{
		PlayThirdPersonFirePresentation(false);
	}
}

void ALuxRevolver::OnRep_DryFireSequence()
{
	// The owner reconciles by request id; non-owners consume the generic replicated event.
	if (bPresentationReplicationReady && IsRemotelyPresented())
	{
		PlayThirdPersonFirePresentation(true);
	}
}

void ALuxRevolver::OnRep_ReloadSequence()
{
	if (!bPresentationReplicationReady)
	{
		return;
	}

	float StartSeconds = 0.0f;
	float CommitSeconds = 0.0f;
	if (!TryGetR21RoundInsertWindow(ActiveReloadPosition, StartSeconds, CommitSeconds))
	{
		return;
	}

	if (IsLocallyPresented())
	{
		PlayReloadPresentation(StartSeconds);
	}
	else if (IsRemotelyPresented())
	{
		PlayThirdPersonReloadPresentation(StartSeconds);
	}
}

void ALuxRevolver::OnRep_RoundInsertSequence()
{
	if (!bPresentationReplicationReady)
	{
		return;
	}

	if (IsLocallyPresented())
	{
		PlayRoundInsertPresentation();
	}
	else if (IsRemotelyPresented())
	{
		PlayThirdPersonRoundInsertPresentation();
	}
}

void ALuxRevolver::RequestCloseCylinder()
{
	if (HasAuthority())
	{
		TryCloseCylinder();
		return;
	}

	ServerCloseCylinder();
}

bool ALuxRevolver::BeginRoundInsertion(int32 ReloadPosition, ELuxRevolverRoundType RoundType)
{
	ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	const int32 ChamberIndex = GetChamberIndexForReloadPosition(ReloadPosition);
	float StartSeconds = 0.0f;
	float CommitSeconds = 0.0f;
	if (
		!HasAuthority()
		|| !CanManipulateCylinder(EquippedCharacter)
		|| !bCylinderOpen
		|| bRoundInsertionPending
		|| RoundType <= ELuxRevolverRoundType::Empty
		|| RoundType > ELuxRevolverRoundType::Rubber
		|| !IsValidChamberIndex(ChamberIndex)
		|| ChamberRoundTypes[ChamberIndex] != ELuxRevolverRoundType::Empty
		|| !TryGetR21RoundInsertWindow(ReloadPosition, StartSeconds, CommitSeconds)
	)
	{
		LastReloadResultForDevelopment = TEXT("Rejected");
		return false;
	}

	PendingRoundType = RoundType;
	PendingRoundChamberIndex = static_cast<uint8>(ChamberIndex);
	ActiveReloadPosition = static_cast<uint8>(ReloadPosition);
	bRoundInsertionPending = true;
	++ReloadSequence;
	LastReloadResultForDevelopment = TEXT("InsertPending");
	ForceNetUpdate();
	if (IsLocallyPresented())
	{
		PlayReloadPresentation(StartSeconds);
	}
	else if (IsRemotelyPresented())
	{
		PlayThirdPersonReloadPresentation(StartSeconds);
	}

	const float SafePlayRate = FMath::Max(ReloadPresentationPlayRate, 0.1f);
	const float CommitDelaySeconds = FMath::Max(
		CommitSeconds - StartSeconds,
		0.05f
	) / SafePlayRate;
	if (!GetWorld())
	{
		CommitPendingRoundInsertion();
	}
	else
	{
		GetWorld()->GetTimerManager().SetTimer(
			RoundInsertionTimer,
			this,
			&ALuxRevolver::CommitPendingRoundInsertion,
			CommitDelaySeconds,
			false
		);
	}

	return true;
}

bool ALuxRevolver::IsRoundInsertionPending() const
{
	return bRoundInsertionPending;
}

int32 ALuxRevolver::GetReloadSequence() const
{
	return ReloadSequence;
}

int32 ALuxRevolver::GetRoundInsertSequence() const
{
	return RoundInsertSequence;
}

int32 ALuxRevolver::GetActiveReloadPosition() const
{
	return ActiveReloadPosition;
}

float ALuxRevolver::GetThirdPersonReloadMontagePositionSeconds() const
{
	const UAnimInstance* AnimInstance = ThirdPersonWeaponMesh ? ThirdPersonWeaponMesh->GetAnimInstance() : nullptr;
	return AnimInstance && ResolvedWeaponSingleRoundReloadMontage
		&& AnimInstance->Montage_IsActive(ResolvedWeaponSingleRoundReloadMontage)
		? AnimInstance->Montage_GetPosition(ResolvedWeaponSingleRoundReloadMontage)
		: -1.0f;
}

UAnimMontage* ALuxRevolver::GetSingleRoundReloadMontage() const
{
	return ResolvedSingleRoundReloadMontage;
}

int32 ALuxRevolver::GetFireSequence() const
{
	return FireSequence;
}

int32 ALuxRevolver::GetDryFireSequence() const
{
	return DryFireSequence;
}

ELuxRevolverRoundType ALuxRevolver::GetRoundTypeForAuthority(int32 ChamberIndex) const
{
	if (!HasAuthority() || !IsValidChamberIndex(ChamberIndex))
	{
		return ELuxRevolverRoundType::Empty;
	}

	return ChamberRoundTypes[ChamberIndex];
}

bool ALuxRevolver::SetChamberRoundTypeForDevelopment(int32 ChamberIndex, ELuxRevolverRoundType RoundType)
{
	if (
		!HasAuthority()
		|| !IsValidChamberIndex(ChamberIndex)
		|| RoundType > ELuxRevolverRoundType::Rubber
	)
	{
		return false;
	}

	ChamberRoundTypes[ChamberIndex] = RoundType;
	RefreshLoadedMask();
	ForceNetUpdate();
	return true;
}

bool ALuxRevolver::SetPublicStateForDevelopment(int32 ChamberIndex, bool bOpen)
{
	if (!HasAuthority() || !IsValidChamberIndex(ChamberIndex))
	{
		return false;
	}

	CurrentChamberIndex = static_cast<uint8>(ChamberIndex);
	bCylinderOpen = bOpen;
	ForceNetUpdate();
	return true;
}

FString ALuxRevolver::DescribeChambersForDevelopment() const
{
	if (!HasAuthority())
	{
		return TEXT("AuthorityOnly");
	}

	TArray<FString> ChamberDescriptions;
	ChamberDescriptions.Reserve(ChamberCount);
	for (const ELuxRevolverRoundType RoundType : ChamberRoundTypes)
	{
		ChamberDescriptions.Emplace(LexToString(RoundType));
	}

	return FString::Join(ChamberDescriptions, TEXT(","));
}

FString ALuxRevolver::DescribeLastFireResultForDevelopment() const
{
	return HasAuthority() ? LastFireResultForDevelopment.ToString() : TEXT("AuthorityOnly");
}

ALuxCharacter* ALuxRevolver::GetLastNonLethalHitForDevelopment() const
{
	return HasAuthority() ? LastNonLethalHitForDevelopment.Get() : nullptr;
}

FString ALuxRevolver::DescribeLastReloadResultForDevelopment() const
{
	return HasAuthority() ? LastReloadResultForDevelopment.ToString() : TEXT("AuthorityOnly");
}

int32 ALuxRevolver::GetOwnerFirePresentationCountForDevelopment() const
{
	return OwnerFirePresentationCount;
}

int32 ALuxRevolver::GetOwnerDryFirePresentationCountForDevelopment() const
{
	return OwnerDryFirePresentationCount;
}

void ALuxRevolver::ServerFire_Implementation(uint16 RequestId)
{
	bool bDryFire = false;
	const bool bAccepted = ResolveServerFire(bDryFire);
	ClientConfirmFire(RequestId, bAccepted, bDryFire);
}

void ALuxRevolver::ClientConfirmFire_Implementation(uint16 RequestId, bool bAccepted, bool bDryFire)
{
	ConfirmLocalFire(RequestId, bAccepted, bDryFire);
}

void ALuxRevolver::ConfirmLocalFire(uint16 RequestId, bool bAccepted, bool bDryFire)
{
	const ELocalFirePrediction* Prediction = LocalFirePredictions.Find(RequestId);
	if (bAccepted)
	{
		const ELocalFirePrediction AuthoritativeResult =
			bDryFire ? ELocalFirePrediction::Dry : ELocalFirePrediction::Loaded;
		if (!Prediction || *Prediction == ELocalFirePrediction::None)
		{
			PlayFirePresentation(bDryFire);
		}
		else if (*Prediction != AuthoritativeResult)
		{
			// Public chamber replication will converge the next prediction. Do not double-play this shot.
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("LuxRevolver: local fire prediction disagreed with authoritative public result.")
			);
		}
	}

	LocalFirePredictions.Remove(RequestId);
}

bool ALuxRevolver::ResolveServerFire(bool& bOutDryFire)
{
	bOutDryFire = false;
	ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	const UWorld* World = GetWorld();
	const double ServerTimeSeconds = World ? World->GetTimeSeconds() : 0.0;
	if (!CanFire(EquippedCharacter, ServerTimeSeconds))
	{
		LastFireResultForDevelopment = TEXT("Rejected");
		return false;
	}

	LastFireServerTimeSeconds = ServerTimeSeconds;
	CastChecked<ULuxCharacterMovementComponent>(EquippedCharacter->GetCharacterMovement())->BlockSprint(0.3f);
	LastNonLethalHitForDevelopment.Reset();
	const ELuxRevolverRoundType RoundType = ChamberRoundTypes[CurrentChamberIndex];

	if (RoundType == ELuxRevolverRoundType::Empty)
	{
		bOutDryFire = true;
		++DryFireSequence;
		LastFireResultForDevelopment = TEXT("DryFire");
		OnDryFire.Broadcast(this);
		AdvanceCurrentChamber();
		ForceNetUpdate();
		if (IsRemotelyPresented())
		{
			PlayThirdPersonFirePresentation(true);
		}
		return true;
	}

	FHitResult HitResult;
	// Blank shots use the same cosmetic path without applying the trace result.
	ALuxCharacter* HitCharacter = TraceCharacter(EquippedCharacter, HitResult);

	if (RoundType == ELuxRevolverRoundType::Live)
	{
		LastFireResultForDevelopment = TEXT("Live");
		if (HitCharacter)
		{
			HitCharacter->DieFromHit(HitResult, RagdollImpulseStrength, EquippedCharacter->GetController());
		}
		else if (AActor* HitActor = HitResult.GetActor())
		{
			UGameplayStatics::ApplyPointDamage(HitActor, 1.0f, (HitResult.TraceEnd - HitResult.TraceStart).GetSafeNormal(),
				HitResult, EquippedCharacter->GetController(), this, UDamageType::StaticClass());
		}
	}
	else if (RoundType == ELuxRevolverRoundType::Blank)
	{
		LastFireResultForDevelopment = TEXT("Blank");
	}
	else
	{
		LastFireResultForDevelopment = TEXT("Rubber");
		if (HitCharacter)
		{
			LastNonLethalHitForDevelopment = HitCharacter;
			OnNonLethalHit.Broadcast(this, HitCharacter);
			UE_LOG(
				LogTemp,
				Display,
				TEXT("LuxRevolver: Rubber round registered non-lethal hit on [%s]."),
				*HitCharacter->GetName()
			);
		}
	}

	MulticastBulletTrail(HitResult.bBlockingHit ? HitResult.ImpactPoint : HitResult.TraceEnd);
	++FireSequence;
	ConsumeCurrentRoundAndAdvance();
	ForceNetUpdate();
	if (IsRemotelyPresented())
	{
		PlayThirdPersonFirePresentation(false);
	}
	return true;
}

void ALuxRevolver::ServerOpenCylinder_Implementation()
{
	TryOpenCylinder();
}

void ALuxRevolver::ServerCloseCylinder_Implementation()
{
	TryCloseCylinder();
}

bool ALuxRevolver::CanFire(const ALuxCharacter* EquippedCharacter, double ServerTimeSeconds) const
{
	return HasAuthority()
		&& EquippedCharacter
		&& EquippedCharacter->GetEquippedRevolver() == this
		&& !EquippedCharacter->IsDead()
		&& !bCylinderOpen
		&& IsValidChamberIndex(CurrentChamberIndex)
		&& (
			LastFireServerTimeSeconds < 0.0
			|| ServerTimeSeconds - LastFireServerTimeSeconds >= MinimumFireIntervalSeconds
		);
}

bool ALuxRevolver::CanManipulateCylinder(const ALuxCharacter* EquippedCharacter) const
{
	return HasAuthority()
		&& EquippedCharacter
		&& EquippedCharacter->GetEquippedRevolver() == this
		&& !EquippedCharacter->IsDead();
}

ALuxRevolver::ELocalFirePrediction ALuxRevolver::PredictLocalFire(double LocalTimeSeconds)
{
	const ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	if (
		!IsLocallyPresented()
		|| !EquippedCharacter
		|| EquippedCharacter->GetEquippedRevolver() != this
		|| EquippedCharacter->IsDead()
		|| bCylinderOpen
		|| !IsValidChamberIndex(CurrentChamberIndex)
		|| (
			LastLocalFirePresentationTimeSeconds >= 0.0
			&& LocalTimeSeconds - LastLocalFirePresentationTimeSeconds < MinimumFireIntervalSeconds
		)
	)
	{
		return ELocalFirePrediction::None;
	}

	LastLocalFirePresentationTimeSeconds = LocalTimeSeconds;
	// Occupancy is public; exact Live / Blank / Rubber identity remains server-only.
	return IsChamberLoaded(CurrentChamberIndex)
		? ELocalFirePrediction::Loaded
		: ELocalFirePrediction::Dry;
}

void ALuxRevolver::ClearPendingRoundInsertion()
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(RoundInsertionTimer);
	}

	bRoundInsertionPending = false;
	PendingRoundType = ELuxRevolverRoundType::Empty;
	PendingRoundChamberIndex = ChamberCount;
}

void ALuxRevolver::CommitPendingRoundInsertion()
{
	ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	const ELuxRevolverRoundType RoundType = PendingRoundType;
	const int32 ChamberIndex = PendingRoundChamberIndex;
	ClearPendingRoundInsertion();

	if (
		!CanManipulateCylinder(EquippedCharacter)
		|| !bCylinderOpen
		|| RoundType <= ELuxRevolverRoundType::Empty
		|| RoundType > ELuxRevolverRoundType::Rubber
		|| !IsValidChamberIndex(ChamberIndex)
		|| ChamberRoundTypes[ChamberIndex] != ELuxRevolverRoundType::Empty
	)
	{
		LastReloadResultForDevelopment = TEXT("Rejected");
		ForceNetUpdate();
		return;
	}

	ChamberRoundTypes[ChamberIndex] = RoundType;
	++RoundInsertSequence;
	LastReloadResultForDevelopment = TEXT("Inserted");
	RefreshLoadedMask();
	ForceNetUpdate();
	if (IsLocallyPresented())
	{
		PlayRoundInsertPresentation();
	}
	else if (IsRemotelyPresented())
	{
		PlayThirdPersonRoundInsertPresentation();
	}
}

bool ALuxRevolver::IsValidChamberIndex(int32 ChamberIndex) const
{
	return ChamberIndex >= 0 && ChamberIndex < ChamberCount;
}

bool ALuxRevolver::IsLocallyPresented() const
{
	const ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	return EquippedCharacter && EquippedCharacter->IsLocallyControlled();
}

void ALuxRevolver::ResolvePresentationAssets()
{
	ResolvedSingleRoundReloadMontage = SingleRoundReloadMontage.LoadSynchronous();
	ResolvedWeaponSingleRoundReloadMontage = WeaponSingleRoundReloadMontage.LoadSynchronous();
	ResolvedAimFireMontage = AimFireMontage.LoadSynchronous();
	ResolvedWeaponAimFireMontage = WeaponAimFireMontage.LoadSynchronous();
	ResolvedHipFireMontage = HipFireMontage.LoadSynchronous();
	ResolvedWeaponHipFireMontage = WeaponHipFireMontage.LoadSynchronous();
	ResolvedThirdPersonHipFireAnimation = ThirdPersonHipFireAnimation.LoadSynchronous();
	ResolvedThirdPersonAimFireAnimation = ThirdPersonAimFireAnimation.LoadSynchronous();
	ResolvedThirdPersonReloadAnimation = ThirdPersonReloadAnimation.LoadSynchronous();
	ResolvedMuzzleFlashSystem = MuzzleFlashSystem.LoadSynchronous();
	ResolvedBulletTrailSystem = BulletTrailSystem.LoadSynchronous();
	ResolvedDryFireSound = DryFireSound.LoadSynchronous();
	ResolvedCylinderOpenSound = CylinderOpenSound.LoadSynchronous();
	ResolvedCylinderCloseSound = CylinderCloseSound.LoadSynchronous();

	ensureMsgf(ResolvedSingleRoundReloadMontage, TEXT("Missing required R21 arms reload montage."));
	ensureMsgf(ResolvedWeaponSingleRoundReloadMontage, TEXT("Missing required R21 weapon reload montage."));
	ensureMsgf(ResolvedAimFireMontage, TEXT("Missing required R21 arms aim-fire montage."));
	ensureMsgf(ResolvedWeaponAimFireMontage, TEXT("Missing required R21 weapon aim-fire montage."));
	ensureMsgf(ResolvedHipFireMontage, TEXT("Missing required R21 arms hip-fire montage."));
	ensureMsgf(ResolvedWeaponHipFireMontage, TEXT("Missing required R21 weapon hip-fire montage."));
	ensureMsgf(ResolvedThirdPersonHipFireAnimation, TEXT("Missing retargeted third-person hip-fire animation."));
	ensureMsgf(ResolvedThirdPersonAimFireAnimation, TEXT("Missing retargeted third-person aim-fire animation."));
	ensureMsgf(ResolvedThirdPersonReloadAnimation, TEXT("Missing retargeted third-person reload animation."));
	ensureMsgf(ResolvedMuzzleFlashSystem, TEXT("Missing required muzzle flash system."));
	ensureMsgf(ResolvedDryFireSound, TEXT("Missing required R21 dry-fire sound."));
	ensureMsgf(ResolvedCylinderOpenSound, TEXT("Missing required R21 cylinder-open sound."));
	ensureMsgf(ResolvedCylinderCloseSound, TEXT("Missing required R21 cylinder-close sound."));
}

bool ALuxRevolver::IsRemotelyPresented() const
{
	const ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	return GetNetMode() != NM_DedicatedServer
		&& EquippedCharacter
		&& !EquippedCharacter->IsLocallyControlled();
}

void ALuxRevolver::PlayCylinderPresentation(bool bNowOpen)
{
	PlaySoundForOwner(bNowOpen ? ResolvedCylinderOpenSound : ResolvedCylinderCloseSound);
	if (bNowOpen)
	{
		PlayReloadPresentation();
		ScheduleCylinderOpenPoseHold(
			CylinderOpenPosePositionSeconds / FMath::Max(ReloadPresentationPlayRate, 0.1f)
		);
	}
	else
	{
		StopReloadPresentation();
	}
}

void ALuxRevolver::MulticastBulletTrail_Implementation(FVector_NetQuantize EndLocation)
{
	if (GetNetMode() == NM_DedicatedServer || !ResolvedBulletTrailSystem)
	{
		return;
	}

	const USceneComponent* Muzzle = IsLocallyPresented() ? FirstPersonMuzzleAnchor : ThirdPersonMuzzleAnchor;
	if (!Muzzle)
	{
		return;
	}
	const FVector Start = Muzzle->GetComponentLocation();
	const FVector Travel = EndLocation - Start;
	const float Distance = Travel.Size();
	if (Distance <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float TravelSeconds = FMath::Clamp(Distance / 30000.0f, 0.05f, 0.3f);
	constexpr float TrailSeconds = 0.25f;
	UNiagaraComponent* Trail = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
		this, ResolvedBulletTrailSystem, Start, Travel.Rotation(), FVector::OneVector,
		true, false, ENCPoolMethod::None, true
	);
	if (!Trail)
	{
		return;
	}
	Trail->SetVariablePosition(TEXT("User.SpawnPosition"), Start);
	Trail->SetVariableFloat(TEXT("User.InitialSpeed"), Distance / TravelSeconds);
	Trail->SetVariableFloat(TEXT("User.TrailDuration"), TrailSeconds);
	Trail->Activate(true);

	FLatentActionInfo MoveAction;
	MoveAction.CallbackTarget = Trail;
	MoveAction.Linkage = INDEX_NONE;
	UKismetSystemLibrary::MoveComponentTo(
		Trail, EndLocation, Travel.Rotation(), false, false, TravelSeconds, false,
		EMoveComponentAction::Move, MoveAction
	);
	FTimerHandle HitTimer;
	GetWorldTimerManager().SetTimer(
		HitTimer, FTimerDelegate::CreateUObject(Trail, &UNiagaraComponent::SetVariableBool, FName(TEXT("User.Hit")), true),
		TravelSeconds, false
	);
	FTimerHandle FinishTimer;
	GetWorldTimerManager().SetTimer(FinishTimer, Trail, &UNiagaraComponent::DeactivateImmediate, TravelSeconds + TrailSeconds, false);
}

void ALuxRevolver::PlayFirePresentation(bool bDryFire)
{
	if (!IsLocallyPresented())
	{
		return;
	}

	ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	if (bDryFire)
	{
		++OwnerDryFirePresentationCount;
		PlaySoundForOwner(ResolvedDryFireSound, R21WeaponSocket);
		return;
	}
	++OwnerFirePresentationCount;

	const bool bAiming = EquippedCharacter && EquippedCharacter->IsAiming();
	if (EquippedCharacter)
	{
		EquippedCharacter->PlayFirstPersonMontage(
			bAiming ? ResolvedAimFireMontage : ResolvedHipFireMontage
		);
	}
	if (FirstPersonWeaponMesh)
	{
		if (UAnimInstance* AnimInstance = FirstPersonWeaponMesh->GetAnimInstance())
		{
			AnimInstance->Montage_Play(
				bAiming ? ResolvedWeaponAimFireMontage : ResolvedWeaponHipFireMontage
			);
		}
	}

	// The R21 weapon montage already contains the trigger and one fire sound notify.
	SpawnMuzzleFlashFor(
		FirstPersonMuzzleAnchor,
		FirstPersonMuzzleFlashScale,
		FirstPersonMuzzleFlashDurationSeconds);
}

void ALuxRevolver::PlayReloadPresentation(float StartPositionSeconds)
{
	if (!IsLocallyPresented())
	{
		return;
	}

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(CylinderOpenPoseTimer);
	}

	if (ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner()))
	{
		EquippedCharacter->PlayFirstPersonMontage(
			ResolvedSingleRoundReloadMontage,
			ReloadPresentationPlayRate,
			StartPositionSeconds
		);
	}
	if (FirstPersonWeaponMesh)
	{
		if (UAnimInstance* AnimInstance = FirstPersonWeaponMesh->GetAnimInstance())
		{
			AnimInstance->Montage_Play(
				ResolvedWeaponSingleRoundReloadMontage,
				ReloadPresentationPlayRate,
				EMontagePlayReturnType::MontageLength,
				StartPositionSeconds
			);
		}
	}
}

void ALuxRevolver::PlayRoundInsertPresentation()
{
	ScheduleCylinderOpenPoseHold(RoundInsertSettleDelaySeconds);
}

void ALuxRevolver::ScheduleCylinderOpenPoseHold(float DelaySeconds)
{
	if (!GetWorld())
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(CylinderOpenPoseTimer);
	GetWorld()->GetTimerManager().SetTimer(
		CylinderOpenPoseTimer,
		this,
		&ALuxRevolver::HoldCylinderOpenPresentation,
		FMath::Max(DelaySeconds, KINDA_SMALL_NUMBER),
		false
	);
}

void ALuxRevolver::HoldCylinderOpenPresentation()
{
	const FAlphaBlendArgs ReturnBlend(0.2f);
	ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	if (IsLocallyPresented() && EquippedCharacter)
	{
		if (USkeletalMeshComponent* Arms = EquippedCharacter->GetFirstPersonArms())
		{
			if (UAnimInstance* AnimInstance = Arms->GetAnimInstance())
			{
				AnimInstance->Montage_Pause(ResolvedSingleRoundReloadMontage);
				AnimInstance->Montage_PlayWithBlendIn(
					ResolvedSingleRoundReloadMontage,
					ReturnBlend,
					1.0f,
					EMontagePlayReturnType::MontageLength,
					CylinderOpenPosePositionSeconds
				);
				AnimInstance->Montage_Pause(ResolvedSingleRoundReloadMontage);
			}
		}
		if (FirstPersonWeaponMesh)
		{
			if (UAnimInstance* AnimInstance = FirstPersonWeaponMesh->GetAnimInstance())
			{
				AnimInstance->Montage_Pause(ResolvedWeaponSingleRoundReloadMontage);
				AnimInstance->Montage_PlayWithBlendIn(
					ResolvedWeaponSingleRoundReloadMontage,
					ReturnBlend,
					1.0f,
					EMontagePlayReturnType::MontageLength,
					CylinderOpenPosePositionSeconds
				);
				AnimInstance->Montage_Pause(ResolvedWeaponSingleRoundReloadMontage);
			}
		}
		return;
	}

	if (IsRemotelyPresented() && EquippedCharacter)
	{
		if (USkeletalMeshComponent* BodyMesh = EquippedCharacter->GetMesh())
		{
			if (UAnimInstance* AnimInstance = BodyMesh->GetAnimInstance())
			{
				if (UAnimMontage* ActiveMontage = AnimInstance->GetCurrentActiveMontage())
				{
					AnimInstance->Montage_Pause(ActiveMontage);
					AnimInstance->Montage_PlayWithBlendIn(
						ActiveMontage,
						ReturnBlend,
						1.0f,
						EMontagePlayReturnType::MontageLength,
						CylinderOpenPosePositionSeconds
					);
					AnimInstance->Montage_Pause(ActiveMontage);
				}
			}
		}
		if (ThirdPersonWeaponMesh)
		{
			if (UAnimInstance* AnimInstance = ThirdPersonWeaponMesh->GetAnimInstance())
			{
				AnimInstance->Montage_Pause(ResolvedWeaponSingleRoundReloadMontage);
				AnimInstance->Montage_PlayWithBlendIn(
					ResolvedWeaponSingleRoundReloadMontage,
					ReturnBlend,
					1.0f,
					EMontagePlayReturnType::MontageLength,
					CylinderOpenPosePositionSeconds
				);
				AnimInstance->Montage_Pause(ResolvedWeaponSingleRoundReloadMontage);
			}
		}
	}
}

void ALuxRevolver::SpawnMuzzleFlashFor(
	USceneComponent* MuzzleAnchor,
	float Scale,
	float DurationSeconds) const
{
	if (!MuzzleAnchor || !ResolvedMuzzleFlashSystem || !GetWorld())
	{
		return;
	}

	UNiagaraComponent* MuzzleFlashComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
		ResolvedMuzzleFlashSystem,
		MuzzleAnchor,
		NAME_None,
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		FVector(FMath::Max(Scale, 0.01f)),
		EAttachLocation::KeepRelativeOffset,
		false,
		ENCPoolMethod::None,
		true
	);
	if (!MuzzleFlashComponent)
	{
		return;
	}

	const TWeakObjectPtr<UNiagaraComponent> WeakMuzzleFlash(MuzzleFlashComponent);
	FTimerHandle MuzzleFlashTimer;
	GetWorld()->GetTimerManager().SetTimer(
		MuzzleFlashTimer,
		FTimerDelegate::CreateLambda([WeakMuzzleFlash]()
		{
			if (UNiagaraComponent* Component = WeakMuzzleFlash.Get())
			{
				Component->DeactivateImmediate();
				Component->DestroyComponent();
			}
		}),
		FMath::Max(DurationSeconds, 0.01f),
		false
	);
}

void ALuxRevolver::PlaySoundForOwner(USoundBase* Sound, FName SocketName) const
{
	const ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	USkeletalMeshComponent* FirstPersonArms = EquippedCharacter ? EquippedCharacter->GetFirstPersonArms() : nullptr;
	if (IsLocallyPresented() && Sound && FirstPersonArms)
	{
		UGameplayStatics::SpawnSoundAttached(Sound, FirstPersonArms, SocketName);
	}
}

void ALuxRevolver::PlayThirdPersonCylinderPresentation(bool bNowOpen)
{
	PlaySoundForRemote(bNowOpen ? ResolvedCylinderOpenSound : ResolvedCylinderCloseSound);
	if (bNowOpen)
	{
		PlayThirdPersonReloadPresentation();
		ScheduleCylinderOpenPoseHold(
			CylinderOpenPosePositionSeconds / FMath::Max(ReloadPresentationPlayRate, 0.1f)
		);
	}
	else
	{
		StopThirdPersonReloadPresentation();
	}
}

void ALuxRevolver::PlayThirdPersonFirePresentation(bool bDryFire)
{
	if (!IsRemotelyPresented() || !ThirdPersonWeaponMesh)
	{
		return;
	}

	if (bDryFire)
	{
		PlaySoundForRemote(ResolvedDryFireSound);
		return;
	}

	const ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	const bool bAiming = EquippedCharacter && EquippedCharacter->IsAiming();
	if (ALuxCharacter* MutableCharacter = Cast<ALuxCharacter>(GetOwner()))
	{
		MutableCharacter->PlayThirdPersonUpperBodyAnimation(
			bAiming ? ResolvedThirdPersonAimFireAnimation : ResolvedThirdPersonHipFireAnimation
		);
	}
	if (UAnimInstance* AnimInstance = ThirdPersonWeaponMesh->GetAnimInstance())
	{
		AnimInstance->Montage_Play(
			bAiming ? ResolvedWeaponAimFireMontage : ResolvedWeaponHipFireMontage
		);
	}

	// The R21 weapon montage already contains the trigger and one fire sound notify.
	SpawnMuzzleFlashFor(
		ThirdPersonMuzzleAnchor,
		ThirdPersonMuzzleFlashScale,
		ThirdPersonMuzzleFlashDurationSeconds);
}

void ALuxRevolver::PlayThirdPersonReloadPresentation(float StartPositionSeconds)
{
	if (!IsRemotelyPresented() || !ThirdPersonWeaponMesh)
	{
		return;
	}

	if (UAnimInstance* AnimInstance = ThirdPersonWeaponMesh->GetAnimInstance())
	{
		AnimInstance->Montage_Play(
			ResolvedWeaponSingleRoundReloadMontage,
			ReloadPresentationPlayRate,
			EMontagePlayReturnType::MontageLength,
			StartPositionSeconds
		);
	}
	if (ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner()))
	{
		EquippedCharacter->PlayThirdPersonUpperBodyAnimation(
			ResolvedThirdPersonReloadAnimation,
			ReloadPresentationPlayRate,
			StartPositionSeconds
		);
	}
}

void ALuxRevolver::PlayThirdPersonRoundInsertPresentation()
{
	ScheduleCylinderOpenPoseHold(RoundInsertSettleDelaySeconds);
}

void ALuxRevolver::PlaySoundForRemote(USoundBase* Sound) const
{
	if (IsRemotelyPresented() && Sound && ThirdPersonWeaponMesh)
	{
		UGameplayStatics::SpawnSoundAttached(Sound, ThirdPersonWeaponMesh);
	}
}

void ALuxRevolver::StopReloadPresentation()
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(CylinderOpenPoseTimer);
	}
	if (ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner()))
	{
		EquippedCharacter->StopFirstPersonMontages();
	}
	if (FirstPersonWeaponMesh)
	{
		if (UAnimInstance* AnimInstance = FirstPersonWeaponMesh->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.15f);
		}
	}
}

void ALuxRevolver::StopThirdPersonReloadPresentation()
{
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(CylinderOpenPoseTimer);
	}
	if (ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner()))
	{
		EquippedCharacter->StopThirdPersonUpperBodyAnimation();
	}
	if (ThirdPersonWeaponMesh)
	{
		if (UAnimInstance* AnimInstance = ThirdPersonWeaponMesh->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.15f);
		}
	}
}

bool ALuxRevolver::TryCloseCylinder()
{
	ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	if (!CanManipulateCylinder(EquippedCharacter) || !bCylinderOpen || bRoundInsertionPending)
	{
		LastReloadResultForDevelopment = TEXT("Rejected");
		return false;
	}

	bCylinderOpen = false;
	LastReloadResultForDevelopment = TEXT("Closed");
	ForceNetUpdate();
	if (IsLocallyPresented())
	{
		PlayCylinderPresentation(false);
	}
	else if (IsRemotelyPresented())
	{
		PlayThirdPersonCylinderPresentation(false);
	}
	return true;
}

bool ALuxRevolver::TryOpenCylinder()
{
	ALuxCharacter* EquippedCharacter = Cast<ALuxCharacter>(GetOwner());
	if (!CanManipulateCylinder(EquippedCharacter) || bCylinderOpen || bRoundInsertionPending)
	{
		LastReloadResultForDevelopment = TEXT("Rejected");
		return false;
	}

	bCylinderOpen = true;
	LastReloadResultForDevelopment = TEXT("Opened");
	ForceNetUpdate();
	if (IsLocallyPresented())
	{
		PlayCylinderPresentation(true);
	}
	else if (IsRemotelyPresented())
	{
		PlayThirdPersonCylinderPresentation(true);
	}
	return true;
}

ALuxCharacter* ALuxRevolver::TraceCharacter(const ALuxCharacter* EquippedCharacter, FHitResult& OutHit) const
{
	if (!EquippedCharacter || !GetWorld())
	{
		return nullptr;
	}

	FVector TraceStart;
	FRotator ViewRotation;
	EquippedCharacter->GetActorEyesViewPoint(TraceStart, ViewRotation);
	const FVector TraceEnd = TraceStart + ViewRotation.Vector() * TraceRange;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(LuxRevolverFire), true, EquippedCharacter);
	QueryParams.AddIgnoredActor(this);
	GetWorld()->LineTraceSingleByChannel(
		OutHit,
		TraceStart,
		TraceEnd,
		ECC_Visibility,
		QueryParams
	);
	return Cast<ALuxCharacter>(OutHit.GetActor());
}

void ALuxRevolver::ConsumeCurrentRoundAndAdvance()
{
	ChamberRoundTypes[CurrentChamberIndex] = ELuxRevolverRoundType::Empty;
	AdvanceCurrentChamber();
	RefreshLoadedMask();
}

void ALuxRevolver::AdvanceCurrentChamber()
{
	CurrentChamberIndex = static_cast<uint8>((CurrentChamberIndex + 1) % ChamberCount);
}

void ALuxRevolver::RefreshLoadedMask()
{
	uint8 NewLoadedMask = 0;
	for (int32 ChamberIndex = 0; ChamberIndex < ChamberCount; ++ChamberIndex)
	{
		if (ChamberRoundTypes[ChamberIndex] != ELuxRevolverRoundType::Empty)
		{
			NewLoadedMask |= static_cast<uint8>(1u << ChamberIndex);
		}
	}

	LoadedMask = NewLoadedMask;
	RefreshBulletVisuals();
}

void ALuxRevolver::RefreshBulletVisuals()
{
	for (int32 ChamberIndex = 0; ChamberIndex < ChamberCount; ++ChamberIndex)
	{
		const FName BulletBone = R21BulletBones[ChamberIndex];
		const bool bLoaded = (LoadedMask & (1u << ChamberIndex)) != 0;
		for (USkeletalMeshComponent* WeaponMesh : {FirstPersonWeaponMesh.Get(), ThirdPersonWeaponMesh.Get()})
		{
			if (!WeaponMesh || !WeaponMesh->DoesSocketExist(BulletBone))
			{
				continue;
			}

			if (bLoaded)
			{
				WeaponMesh->UnHideBoneByName(BulletBone);
			}
			else
			{
				WeaponMesh->HideBoneByName(BulletBone, PBO_None);
			}
		}
	}
}
