#include "Player/LuxViewBodyRotationComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Player/LuxCharacter.h"

float ULuxViewBodyRotationComponent::ResolveViewYaw(const ALuxCharacter& Character) const
{
	// Server movement receives ControlRotation before the remote camera cache.
	// Simulated proxies have no controller; their actor yaw carries view yaw.
	return FRotator::NormalizeAxis(Character.GetController()
		? Character.GetControlRotation().Yaw : Character.GetActorRotation().Yaw);
}

double ULuxViewBodyRotationComponent::ResolveNearestContinuousAngle(double ReferenceAngle, float NormalizedTargetYaw) const
{
	return ReferenceAngle + FMath::FindDeltaAngleDegrees(
		FRotator::NormalizeAxis(static_cast<float>(ReferenceAngle)),
		NormalizedTargetYaw
	);
}

ULuxViewBodyRotationComponent::ULuxViewBodyRotationComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetIsReplicatedByDefault(true);
}

void ULuxViewBodyRotationComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const ALuxCharacter* Character = Cast<ALuxCharacter>(GetOwner()))
	{
		InitializeRotationState(*Character);
		AddTickPrerequisiteComponent(Character->GetCharacterMovement());
		Character->GetMesh()->AddTickPrerequisiteComponent(this);
		// Simulated proxies consume the replicated canonical direction and do
		// not run the policy update locally. Authority and autonomous owners
		// retain ticking for server update and local prediction respectively.
		SetComponentTickEnabled(Character->HasAuthority() || Character->IsLocallyControlled());
		return;
	}

	SetComponentTickEnabled(false);
}

void ULuxViewBodyRotationComponent::InitializeRotationState(
	const ALuxCharacter& Character
)
{
	const float ActorYaw = FRotator::NormalizeAxis(Character.GetActorRotation().Yaw);
	const float ViewYaw = ResolveViewYaw(Character);
	VisualBodyYaw = ActorYaw;
	PresentationViewYaw = ViewYaw;
	PreviousPresentationViewYaw = ViewYaw;
	MovementDirectionYaw = ActorYaw;
	DesiredVisualBodyYaw = ActorYaw;
	ContinuousPresentationViewYaw = ResolveNearestContinuousAngle(ActorYaw, ViewYaw);
	ContinuousVisualBodyYaw = ActorYaw;
	BodyAngularVelocity = 0.0f;
	TurnIntentTravelDegrees = 0.0f;
	TurnInPlaceTargetYaw = ActorYaw;
	ActiveTurnInPlaceAngle = 0.0f;
	bTurnInPlaceActive = false;
	bMovingForPresentation = false;
	bMovementBodyAlignmentActive = false;
	bRotationInitialized = true;
}

void ULuxViewBodyRotationComponent::StartTurnInPlace(float SignedResidualYaw)
{
	const float RequiredCorrection = FMath::Max(
		FMath::Abs(SignedResidualYaw) - TurnInPlaceTargetResidual,
		45.0f
	);
	const float QuantizedAngle = FMath::Clamp(
		45.0f * FMath::RoundToFloat(RequiredCorrection / 45.0f),
		45.0f,
		180.0f
	);
	ActiveTurnInPlaceAngle = FMath::Sign(SignedResidualYaw) * QuantizedAngle;
	TurnIntentTravelDegrees = 0.0f;
	bTurnInPlaceActive = true;
	++TurnInPlaceRequestId;
	if (TurnInPlaceRequestId == 0)
	{
		++TurnInPlaceRequestId;
	}
}

void ULuxViewBodyRotationComponent::CancelTurnInPlace()
{
	bTurnInPlaceActive = false;
	ActiveTurnInPlaceAngle = 0.0f;
	TurnInPlaceTargetYaw = ContinuousVisualBodyYaw;
}

float ULuxViewBodyRotationComponent::UpdateViewState(float ViewYaw)
{
	PresentationViewYaw = FRotator::NormalizeAxis(ViewYaw);
	const float SignedViewDelta = FMath::FindDeltaAngleDegrees(
		PreviousPresentationViewYaw,
		PresentationViewYaw
	);
	PreviousPresentationViewYaw = PresentationViewYaw;
	// A large sampled view delta can be a flick, not a teleport. Like replicated
	// view yaw, this assumes less than 180 degrees between consecutive samples.
	ContinuousPresentationViewYaw += SignedViewDelta;
	return SignedViewDelta;
}

void ULuxViewBodyRotationComponent::UpdateMovementState(
	const ALuxCharacter& Character
)
{
	const FVector HorizontalVelocity(
		Character.GetVelocity().X,
		Character.GetVelocity().Y,
		0.0f
	);
	const float HorizontalSpeed = HorizontalVelocity.Size();
	bMovingForPresentation = bMovingForPresentation
		? HorizontalSpeed > MovementStopSpeed
		: HorizontalSpeed >= MovementStartSpeed;
	if (bMovingForPresentation && HorizontalSpeed > KINDA_SMALL_NUMBER)
	{
		MovementDirectionYaw = FRotator::NormalizeAxis(
			FMath::RadiansToDegrees(FMath::Atan2(
				HorizontalVelocity.Y,
				HorizontalVelocity.X
			))
		);
	}

	if (!bMovingForPresentation)
	{
		bMovementBodyAlignmentActive = false;
		return;
	}

	const float MovementFromViewMagnitude = FMath::Abs(
		FMath::FindDeltaAngleDegrees(
			PresentationViewYaw,
			MovementDirectionYaw
		)
	);
	// Forward and backward are the same body-facing intent: keep the torso
	// facing the view and let the locomotion blend space select 0 or 180.
	const float LongitudinalMovementMagnitude = FMath::Min(
		MovementFromViewMagnitude,
		180.0f - MovementFromViewMagnitude
	);
	bMovementBodyAlignmentActive = bMovementBodyAlignmentActive
		? LongitudinalMovementMagnitude <= LongitudinalMovementAlignmentExitAngle
		: LongitudinalMovementMagnitude <= LongitudinalMovementAlignmentEnterAngle;
}

bool ULuxViewBodyRotationComponent::UpdateStationaryTurn(
	float DeltaTime,
	float SignedViewDelta
)
{
	if (bMovingForPresentation)
	{
		TurnIntentTravelDegrees = 0.0f;
		CancelTurnInPlace();
		return false;
	}
	if (DeltaTime <= SMALL_NUMBER)
	{
		return true;
	}

	const double PreviousBodyYaw = ContinuousVisualBodyYaw;
	const double Residual = ContinuousPresentationViewYaw - PreviousBodyYaw;
	const double ResidualMagnitude = FMath::Abs(Residual);
	const bool bViewMoved = FMath::Abs(SignedViewDelta) > SMALL_NUMBER;
	const bool bLookingFarther = bViewMoved
		&& FMath::Sign(SignedViewDelta) == FMath::Sign(Residual);
	const bool bReversedTurn = bTurnInPlaceActive && bViewMoved
		&& FMath::Sign(SignedViewDelta) != FMath::Sign(ActiveTurnInPlaceAngle);
	if (bReversedTurn)
	{
		// Release the old committed target immediately; it must not keep pulling
		// the body right while the player has already started looking left.
		CancelTurnInPlace();
		TurnIntentTravelDegrees = 0.0f;
	}

	if (ResidualMagnitude < TurnInPlaceTriggerAngle || (bViewMoved && !bLookingFarther))
	{
		TurnIntentTravelDegrees = 0.0f;
	}
	else if (bLookingFarther)
	{
		// Count only the portion past the trigger, including the crossing frame.
		// Zero-input frames cannot request a turn (also tolerates sparse net updates).
		TurnIntentTravelDegrees += FMath::Min(
			FMath::Abs(SignedViewDelta),
			static_cast<float>(ResidualMagnitude - TurnInPlaceTriggerAngle)
		);
	}

	const bool bAnatomyRequiresTurn = ResidualMagnitude > MaximumViewBodyResidual;
	const bool bConfirmedTurn = bLookingFarther
		&& TurnIntentTravelDegrees >= TurnIntentConfirmationDegrees;
	const bool bWasTurning = bTurnInPlaceActive;
	if (!bTurnInPlaceActive && (bAnatomyRequiresTurn || bConfirmedTurn))
	{
		StartTurnInPlace(static_cast<float>(Residual));
		TurnInPlaceTargetYaw = ContinuousPresentationViewYaw
			- FMath::Sign(Residual) * TurnInPlaceTargetResidual;
	}
	if (!bTurnInPlaceActive)
	{
		BodyAngularVelocity = 0.0f;
		DesiredVisualBodyYaw = VisualBodyYaw;
		return true;
	}

	// Body policy owns the target. Clip duration/quantized angle never limit it.
	// On release retain the committed target; on continued input update it now.
	if (bLookingFarther || bAnatomyRequiresTurn)
	{
		TurnInPlaceTargetYaw = ContinuousPresentationViewYaw
			- FMath::Sign(Residual) * TurnInPlaceTargetResidual;
	}

	const double TargetDelta = TurnInPlaceTargetYaw - PreviousBodyYaw;
	const double ResponseAlpha = 1.0 - FMath::Exp(
		-DeltaTime / FMath::Max(StationaryBodyResponseTime, SMALL_NUMBER)
	);
	// Feed forward ongoing view motion, then close the remaining error. The
	// first flick uses the response/envelope instead of snapping to view centre.
	const double ViewStep = bWasTurning && bLookingFarther ? SignedViewDelta : 0.0;
	const double RemainingDelta = TargetDelta - ViewStep;
	double BodyStep = ViewStep + RemainingDelta * ResponseAlpha;
	BodyStep = FMath::Clamp(BodyStep, FMath::Min(0.0, TargetDelta), FMath::Max(0.0, TargetDelta));
	ContinuousVisualBodyYaw = PreviousBodyYaw + BodyStep;

	// Project the body into the anatomical envelope before any normalized
	// residual reaches animation. This also handles a single large flick.
	ContinuousVisualBodyYaw = FMath::Clamp(
		ContinuousVisualBodyYaw,
		ContinuousPresentationViewYaw - MaximumViewBodyResidual,
		ContinuousPresentationViewYaw + MaximumViewBodyResidual
	);
	BodyAngularVelocity = static_cast<float>(
		(ContinuousVisualBodyYaw - PreviousBodyYaw) / DeltaTime
	);
	VisualBodyYaw = FRotator::NormalizeAxis(static_cast<float>(ContinuousVisualBodyYaw));
	DesiredVisualBodyYaw = FRotator::NormalizeAxis(static_cast<float>(TurnInPlaceTargetYaw));
	if (FMath::Abs(TurnInPlaceTargetYaw - ContinuousVisualBodyYaw) < 0.25)
	{
		CancelTurnInPlace();
		DesiredVisualBodyYaw = VisualBodyYaw;
	}
	return true;
}

void ULuxViewBodyRotationComponent::UpdateMovingBody(float DeltaTime)
{
	const double ContinuousResidual =
		ContinuousPresentationViewYaw - ContinuousVisualBodyYaw;
	const float ContinuousResidualMagnitude = FMath::Abs(
		static_cast<float>(ContinuousResidual)
	);
	double DesiredContinuousBodyYaw = ContinuousVisualBodyYaw;
	float MaximumBodySpeed = 0.0f;
	bool bHasBodyTarget = false;
	if (bMovementBodyAlignmentActive)
	{
		DesiredContinuousBodyYaw = ResolveNearestContinuousAngle(
			ContinuousVisualBodyYaw,
			PresentationViewYaw
		);
		MaximumBodySpeed = MovementBodySpeed;
		bHasBodyTarget = true;
	}

	// Locomotion owns moving alignment; stationary intent is handled separately
	// by UpdateStationaryTurn and its distance-driven foot presentation.
	if (bMovingForPresentation && ContinuousResidualMagnitude > MovingSoftYawLimit)
	{
		const float LimitRange = FMath::Max(
			MovingHardYawLimit - MovingSoftYawLimit,
			KINDA_SMALL_NUMBER
		);
		const float CorrectionAlpha = FMath::SmoothStep(0.0f, 1.0f,
			(ContinuousResidualMagnitude - MovingSoftYawLimit) / LimitRange
		);
		const float DesiredResidualMagnitude = FMath::Lerp(
			ContinuousResidualMagnitude,
			MovingSoftYawLimit,
			CorrectionAlpha
		);
		const double AnatomicalBodyTarget = ContinuousPresentationViewYaw
			- FMath::Sign(ContinuousResidual) * DesiredResidualMagnitude;
		const double ExistingTargetResidual = bHasBodyTarget
			? FMath::Abs(
				ContinuousPresentationViewYaw - DesiredContinuousBodyYaw
			)
			: TNumericLimits<double>::Max();
		if (ExistingTargetResidual > DesiredResidualMagnitude)
		{
			DesiredContinuousBodyYaw = AnatomicalBodyTarget;
			MaximumBodySpeed = FMath::Max(
				MaximumBodySpeed,
				AnatomicalCorrectionBodySpeed
			);
			bHasBodyTarget = true;
		}
	}

	DesiredVisualBodyYaw = FRotator::NormalizeAxis(
		static_cast<float>(DesiredContinuousBodyYaw)
	);
	const double BodyTargetDelta =
		DesiredContinuousBodyYaw - ContinuousVisualBodyYaw;
	float DesiredBodyAngularVelocity = 0.0f;
	if (bHasBodyTarget && FMath::Abs(BodyTargetDelta) > KINDA_SMALL_NUMBER)
	{
		const float SpeedAlpha = FMath::SmoothStep(0.0f, 1.0f,
			FMath::Abs(static_cast<float>(BodyTargetDelta)) / FullSpeedBodyDelta
		);
		DesiredBodyAngularVelocity = FMath::Sign(BodyTargetDelta)
			* MaximumBodySpeed
			* SpeedAlpha;
	}

	const bool bSpeedingUpInSameDirection =
		FMath::Sign(DesiredBodyAngularVelocity) == FMath::Sign(BodyAngularVelocity)
		&& FMath::Abs(DesiredBodyAngularVelocity) > FMath::Abs(BodyAngularVelocity);
	BodyAngularVelocity = FMath::FInterpConstantTo(
		BodyAngularVelocity,
		DesiredBodyAngularVelocity,
		DeltaTime,
		bSpeedingUpInSameDirection
			? BodyAngularAcceleration
			: BodyAngularDeceleration
	);

	double BodyStep = BodyAngularVelocity * DeltaTime;
	if (
		bHasBodyTarget
		&& FMath::Sign(BodyStep) == FMath::Sign(BodyTargetDelta)
		&& FMath::Abs(BodyStep) > FMath::Abs(BodyTargetDelta)
	)
	{
		BodyStep = BodyTargetDelta;
		BodyAngularVelocity = 0.0f;
	}
	const double PreviousBodyYaw = ContinuousVisualBodyYaw;
	ContinuousVisualBodyYaw = FMath::Clamp(
		ContinuousVisualBodyYaw + BodyStep,
		ContinuousPresentationViewYaw - MaximumViewBodyResidual,
		ContinuousPresentationViewYaw + MaximumViewBodyResidual
	);
	BodyAngularVelocity = DeltaTime > SMALL_NUMBER
		? static_cast<float>((ContinuousVisualBodyYaw - PreviousBodyYaw) / DeltaTime) : 0.0f;
	VisualBodyYaw = FRotator::NormalizeAxis(
		static_cast<float>(ContinuousVisualBodyYaw)
	);
	if (!bHasBodyTarget)
	{
		DesiredVisualBodyYaw = VisualBodyYaw;
	}
}

void ULuxViewBodyRotationComponent::TickComponent(
	float DeltaTime,
	ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction
)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ALuxCharacter* Character = Cast<ALuxCharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	// Simulated proxies consume the server's canonical direction. The owning
	// client predicts locally, while authority updates the replicated value.
	if (Character->GetLocalRole() == ROLE_SimulatedProxy)
	{
		return;
	}

	if (!bRotationInitialized)
	{
		InitializeRotationState(*Character);
	}

	const float SignedViewDelta = UpdateViewState(ResolveViewYaw(*Character));
	UpdateMovementState(*Character);

	if (Character->IsDead())
	{
		CancelTurnInPlace();
		DesiredVisualBodyYaw = VisualBodyYaw;
		BodyAngularVelocity = 0.0f;
		return;
	}
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (Movement && Movement->IsFalling())
	{
		// Airborne locomotion owns the legs. Hold the current visual body yaw and
		// discard stationary turn intent so no stale foot turn plays on landing.
		TurnIntentTravelDegrees = 0.0f;
		CancelTurnInPlace();
		DesiredVisualBodyYaw = VisualBodyYaw;
		BodyAngularVelocity = 0.0f;
		return;
	}
	if (Character->IsCrouched())
	{
		// Standing foot-turn clips must not lift a crouched character upright.
		TurnIntentTravelDegrees = 0.0f;
		CancelTurnInPlace();
		UpdateMovingBody(DeltaTime);
		return;
	}

	if (UpdateStationaryTurn(DeltaTime, SignedViewDelta))
	{
		return;
	}
	UpdateMovingBody(DeltaTime);
}

void ULuxViewBodyRotationComponent::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ULuxViewBodyRotationComponent, VisualBodyYaw, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ULuxViewBodyRotationComponent, ActiveTurnInPlaceAngle, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ULuxViewBodyRotationComponent, TurnInPlaceRequestId, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ULuxViewBodyRotationComponent, bTurnInPlaceActive, COND_SkipOwner);
}

float ULuxViewBodyRotationComponent::GetVisualBodyYaw() const
{
	return VisualBodyYaw;
}

float ULuxViewBodyRotationComponent::GetPresentationViewYaw() const
{
	if (const ALuxCharacter* Character = Cast<ALuxCharacter>(GetOwner()))
	{
		return ResolveViewYaw(*Character);
	}

	return PresentationViewYaw;
}

float ULuxViewBodyRotationComponent::GetMovementDirectionYaw() const
{
	return MovementDirectionYaw;
}

float ULuxViewBodyRotationComponent::GetDesiredVisualBodyYaw() const
{
	return DesiredVisualBodyYaw;
}

float ULuxViewBodyRotationComponent::GetViewBodyResidualYaw() const
{
	return FMath::FindDeltaAngleDegrees(
		VisualBodyYaw,
		GetPresentationViewYaw()
	);
}

float ULuxViewBodyRotationComponent::GetBodyAngularVelocity() const
{
	return BodyAngularVelocity;
}

bool ULuxViewBodyRotationComponent::IsMovingForPresentation() const
{
	return bMovingForPresentation;
}

bool ULuxViewBodyRotationComponent::IsTurnInPlaceActive() const
{
	return bTurnInPlaceActive;
}

float ULuxViewBodyRotationComponent::GetActiveTurnInPlaceAngle() const
{
	return ActiveTurnInPlaceAngle;
}

int32 ULuxViewBodyRotationComponent::GetTurnInPlaceRequestId() const
{
	return static_cast<int32>(TurnInPlaceRequestId);
}
