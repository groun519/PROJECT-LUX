#include "Player/LuxCharacterAnimInstance.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Curves/CurveVector.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetMathLibrary.h"
#include "Player/LuxCharacter.h"
#include "Player/LuxViewBodyRotationComponent.h"
#include "Weapons/LuxRevolver.h"

const FName RightHandBone(TEXT("hand_r"));
const FName RightUpperArmBone(TEXT("upperarm_r"));
const FName RightForearmBone(TEXT("lowerarm_r"));
const FName UpperSpineBone(TEXT("spine_03"));
constexpr float AimTraceRange = 10000.0f;
// The camera/muzzle fixed-point solve converges in a few passes because only
// the muzzle offset changes. Four keeps the previous accuracy without a
// twelve-pass worst case on every aiming character.
constexpr int32 MaximumAimSolveIterations = 4;
constexpr float AimSolveToleranceDegrees = 0.01f;
constexpr float JumpBlendInTime = 0.08f;
constexpr float JumpBlendOutTime = 0.10f;
constexpr float JumpFallBlendInTime = 0.28f;
constexpr float JumpFallStartTime = 2.40f;
// Land clips begin in the air; start at foot contact and skip trailing idle.
constexpr float JumpLandStartTime = 0.50f;
constexpr float JumpLandPlayRate = 2.5f;

FRotator ULuxCharacterAnimInstance::ScaleLookRotation(const FQuat& LookRotation, float Weight) const
{
	return FQuat::Slerp(
		FQuat::Identity,
		LookRotation,
		FMath::Clamp(Weight, 0.0f, 1.0f)
	).GetNormalized().Rotator();
}

FQuat ULuxCharacterAnimInstance::MakeMeshSpaceLookQuaternion(const FRotator& LookRotation) const
{
	return (
		FQuat(
			FVector::ForwardVector,
			FMath::DegreesToRadians(-LookRotation.Roll)
		)
		* FQuat(
			FVector::UpVector,
			FMath::DegreesToRadians(LookRotation.Yaw)
		)
	).GetNormalized();
}

FVector ULuxCharacterAnimInstance::ClampAimDirectionToCone(
	const FVector& ViewForward,
	const FVector& CandidateDirection,
	float MaximumAngleDegrees,
	bool& bOutClamped
) const
{
	const float ViewDot = FMath::Clamp(
		FVector::DotProduct(ViewForward, CandidateDirection),
		-1.0f,
		1.0f
	);
	const float AngleDegrees = FMath::RadiansToDegrees(FMath::Acos(ViewDot));
	if (AngleDegrees <= MaximumAngleDegrees)
	{
		return CandidateDirection;
	}

	const FVector RotationAxis = FVector::CrossProduct(
		ViewForward,
		CandidateDirection
	).GetSafeNormal();
	bOutClamped = true;
	return RotationAxis.IsNearlyZero()
		? ViewForward
		: FQuat(
			RotationAxis,
			FMath::DegreesToRadians(MaximumAngleDegrees)
		).RotateVector(ViewForward).GetSafeNormal();
}

struct FWeaponAimPoseSolution
{
	FVector HandComponentLocation = FVector::ZeroVector;
	FVector ElbowComponentLocation = FVector::ZeroVector;
	FVector PredictedMuzzleWorldLocation = FVector::ZeroVector;
	FQuat HandWorldRotation = FQuat::Identity;
	FRotator WeaponAimRotation = FRotator::ZeroRotator;
};

struct FWeaponAimTargetSolution
{
	UWorld* World = nullptr;
	const ALuxCharacter* HitCharacter = nullptr;
	FVector ViewForward = FVector::ForwardVector;
	FVector TargetWorldLocation = FVector::ZeroVector;
	float RawObstructionDistance = 0.0f;
	bool bConvergenceClamped = false;
};

struct FWeaponAimPoseContext
{
	float VisualBodyYaw = 0.0f;
	float MaximumLookYaw = 0.0f;
	float AimWeight = 0.0f;
	float ForearmLength = 0.0f;
	FVector ShoulderComponentLocation = FVector::ZeroVector;
	FVector HandOffsetFromShoulder = FVector::ZeroVector;
	FVector TorsoRight = FVector::ZeroVector;
	FVector MuzzleOffsetInHand = FVector::ZeroVector;
	FVector HandWorldScale = FVector::OneVector;
	FVector MeshWorldUp = FVector::UpVector;
	FQuat VisualBodyInComponentRotation = FQuat::Identity;
	FQuat HandToMuzzleRotation = FQuat::Identity;
	FTransform BodyComponentTransform = FTransform::Identity;

	FVector LimitHandCrossBody(const FVector& HandLocation) const
	{
		const FVector HipRight = VisualBodyInComponentRotation.RotateVector(FVector(-1.0f, 0.0f, 0.0f));
		const FVector BodyRight = FMath::Lerp(HipRight, TorsoRight, AimWeight).GetSafeNormal();
		const float HandSide = FVector::DotProduct(HandLocation - ShoulderComponentLocation, BodyRight);
		const float MinimumHandSide = FMath::Lerp(-12.0f, -6.0f, AimWeight);
		return HandLocation + BodyRight * FMath::Max(MinimumHandSide - HandSide, 0.0f);
	}
};

FWeaponAimTargetSolution ULuxCharacterAnimInstance::ResolveAimTarget(
	const ALuxCharacter& Character,
	const ALuxRevolver& Revolver,
	float MinimumConvergenceDistance
) const
{
	FWeaponAimTargetSolution Result;
	Result.World = Character.GetWorld();
	const FVector TraceStart = Character.GetPawnViewLocation();
	Result.ViewForward = Character.GetBaseAimRotation().Vector();
	const FVector TraceEnd = TraceStart + Result.ViewForward * AimTraceRange;
	FCollisionQueryParams QueryParams(
		SCENE_QUERY_STAT(LuxThirdPersonAim),
		true,
		&Character
	);
	QueryParams.AddIgnoredActor(&Revolver);
	FHitResult HitResult;
	const bool bHit = Result.World && Result.World->LineTraceSingleByChannel(
		HitResult,
		TraceStart,
		TraceEnd,
		ECC_Visibility,
		QueryParams
	);
	Result.HitCharacter = bHit
		? Cast<ALuxCharacter>(HitResult.GetActor())
		: nullptr;
	const FVector RawAimTarget = bHit ? HitResult.ImpactPoint : TraceEnd;
	Result.RawObstructionDistance = FVector::DotProduct(
		RawAimTarget - TraceStart,
		Result.ViewForward
	);
	// Preserve an animated character's exact surface hit. Static geometry
	// keeps the anti-fold clamp so near walls do not collapse the arm pose.
	const float ConvergenceDistance = Result.HitCharacter
		? FMath::Max(Result.RawObstructionDistance, KINDA_SMALL_NUMBER)
		: FMath::Max(
			Result.RawObstructionDistance,
			MinimumConvergenceDistance
		);
	Result.bConvergenceClamped = ConvergenceDistance
		> Result.RawObstructionDistance + KINDA_SMALL_NUMBER;
	Result.TargetWorldLocation = TraceStart
		+ Result.ViewForward * ConvergenceDistance;
	return Result;
}

FWeaponAimPoseSolution ULuxCharacterAnimInstance::SolvePoseForDirection(
	const FWeaponAimPoseContext& Context,
	const FVector& MuzzleDirection
) const
{
	FWeaponAimPoseSolution Solution;
	const FRotator DesiredMuzzleRotation = MuzzleDirection.Rotation();
	Solution.WeaponAimRotation = FRotator(
		0.0f,
		FMath::Clamp(
			FMath::FindDeltaAngleDegrees(
				Context.VisualBodyYaw,
				DesiredMuzzleRotation.Yaw
			),
			-Context.MaximumLookYaw,
			Context.MaximumLookYaw
		),
		-FMath::Clamp(DesiredMuzzleRotation.Pitch, -50.0f, 50.0f)
	);
	FRotator ArmAimRotation = Solution.WeaponAimRotation;
	ArmAimRotation.Roll = -FMath::Clamp(DesiredMuzzleRotation.Pitch, -50.0f, 85.0f);
	// Elevate before yaw so turning does not swing the aiming arm away from the view.
	const FQuat ArmAimInBodyRotation =
		FQuat(FVector::UpVector, FMath::DegreesToRadians(ArmAimRotation.Yaw))
		* FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-ArmAimRotation.Roll));
	const FQuat WeaponAimInComponentRotation = (
		Context.VisualBodyInComponentRotation
		* ArmAimInBodyRotation
	).GetNormalized();
	Solution.HandComponentLocation = Context.LimitHandCrossBody(Context.ShoulderComponentLocation
		+ WeaponAimInComponentRotation.RotateVector(
			Context.HandOffsetFromShoulder
		));
	const FVector HipElbowOffset(-40.0f, 0.0f, -25.0f);
	// Keep the relaxed elbow pole outside the body instead of rotating it with the view.
	Solution.ElbowComponentLocation = Context.ShoulderComponentLocation
		+ Context.VisualBodyInComponentRotation.RotateVector(HipElbowOffset);
	const FQuat DesiredMuzzleWorldRotation = FRotationMatrix::MakeFromXZ(
		MuzzleDirection,
		Context.MeshWorldUp
	).ToQuat();
	Solution.HandWorldRotation = (
		DesiredMuzzleWorldRotation * Context.HandToMuzzleRotation.Inverse()
	).GetNormalized();
	const FVector HandWorldLocation =
		Context.BodyComponentTransform.TransformPosition(
			Solution.HandComponentLocation
		);
	const FTransform PredictedHandWorldTransform(
		Solution.HandWorldRotation,
		HandWorldLocation,
		Context.HandWorldScale
	);
	Solution.PredictedMuzzleWorldLocation =
		PredictedHandWorldTransform.TransformPosition(
			Context.MuzzleOffsetInHand
		);
	return Solution;
}

FWeaponAimPoseSolution ULuxCharacterAnimInstance::ResolveWeaponPose(
	const FWeaponAimTargetSolution& AimTarget,
	const FWeaponAimPoseContext& Context,
	float MaximumParallaxDegrees,
	float ContactClearance,
	FVector& OutDesiredMuzzleForward,
	bool& bInOutConvergenceClamped
) const
{
	OutDesiredMuzzleForward = AimTarget.ViewForward;
	FWeaponAimPoseSolution Solution;
	if (AimTarget.HitCharacter)
	{
		const FVector ShoulderWorldLocation =
			Context.BodyComponentTransform.TransformPosition(
				Context.ShoulderComponentLocation
			);
		OutDesiredMuzzleForward = (
			AimTarget.TargetWorldLocation - ShoulderWorldLocation
		).GetSafeNormal();
		if (OutDesiredMuzzleForward.IsNearlyZero())
		{
			OutDesiredMuzzleForward = AimTarget.ViewForward;
		}
		Solution = SolvePoseForDirection(Context, OutDesiredMuzzleForward);
		const FVector MuzzleOffsetWorld =
			Solution.HandWorldRotation.RotateVector(
				Context.MuzzleOffsetInHand
			);
		const float NaturalMuzzleReach =
			Context.HandOffsetFromShoulder.Size()
			+ FMath::Max(
				FVector::DotProduct(
					MuzzleOffsetWorld,
					OutDesiredMuzzleForward
				),
				0.0f
			);
		const float TargetDistanceFromShoulder = FVector::DotProduct(
			AimTarget.TargetWorldLocation - ShoulderWorldLocation,
			OutDesiredMuzzleForward
		);
		const float DesiredMuzzleReach = FMath::Min(
			NaturalMuzzleReach,
			FMath::Max(TargetDistanceFromShoulder - ContactClearance, 0.0f)
		);
		Solution.PredictedMuzzleWorldLocation = ShoulderWorldLocation
			+ OutDesiredMuzzleForward * DesiredMuzzleReach;
		const FVector HandWorldLocation =
			Solution.PredictedMuzzleWorldLocation - MuzzleOffsetWorld;
		const FVector UnconstrainedHand = Context.BodyComponentTransform.InverseTransformPosition(HandWorldLocation);
		Solution.HandComponentLocation = Context.LimitHandCrossBody(UnconstrainedHand);
		if (!Solution.HandComponentLocation.Equals(UnconstrainedHand, KINDA_SMALL_NUMBER))
		{
			const FVector CorrectedHandWorld = Context.BodyComponentTransform.TransformPosition(Solution.HandComponentLocation);
			for (int32 Iteration = 0; Iteration < MaximumAimSolveIterations; ++Iteration)
			{
				const FTransform HandTransform(Solution.HandWorldRotation, CorrectedHandWorld, Context.HandWorldScale);
				Solution.PredictedMuzzleWorldLocation = HandTransform.TransformPosition(Context.MuzzleOffsetInHand);
				const FVector AimDirection = (AimTarget.TargetWorldLocation - Solution.PredictedMuzzleWorldLocation).GetSafeNormal();
				if (!AimDirection.IsNearlyZero())
				{
					OutDesiredMuzzleForward = AimDirection;
					Solution.HandWorldRotation = (FRotationMatrix::MakeFromXZ(AimDirection, Context.MeshWorldUp).ToQuat()
						* Context.HandToMuzzleRotation.Inverse()).GetNormalized();
				}
			}
			const FTransform FinalHandTransform(Solution.HandWorldRotation, CorrectedHandWorld, Context.HandWorldScale);
			Solution.PredictedMuzzleWorldLocation = FinalHandTransform.TransformPosition(Context.MuzzleOffsetInHand);
		}
		return Solution;
	}

	for (int32 Iteration = 0; Iteration < MaximumAimSolveIterations; ++Iteration)
	{
		Solution = SolvePoseForDirection(Context, OutDesiredMuzzleForward);
		const FVector CandidateDirection = (
			AimTarget.TargetWorldLocation
			- Solution.PredictedMuzzleWorldLocation
		).GetSafeNormal();
		const FVector RefinedMuzzleForward = CandidateDirection.IsNearlyZero()
			? AimTarget.ViewForward
			: ClampAimDirectionToCone(
				AimTarget.ViewForward,
				CandidateDirection,
				MaximumParallaxDegrees,
				bInOutConvergenceClamped
			);
		const float RefinementDegrees = FMath::RadiansToDegrees(
			FMath::Acos(FMath::Clamp(
				FVector::DotProduct(
					OutDesiredMuzzleForward,
					RefinedMuzzleForward
				),
				-1.0f,
				1.0f
			))
		);
		OutDesiredMuzzleForward = RefinedMuzzleForward;
		if (RefinementDegrees <= AimSolveToleranceDegrees)
		{
			break;
		}
	}
	return SolvePoseForDirection(Context, OutDesiredMuzzleForward);
}

float ULuxCharacterAnimInstance::ResolveWeaponObstruction(
	const FWeaponAimTargetSolution& AimTarget,
	const ALuxCharacter& Character,
	const ALuxRevolver& Revolver,
	const FWeaponAimPoseSolution& Pose,
	const FVector& DesiredMuzzleForward,
	float MuzzleOffsetMagnitude,
	float ProbeBehindMuzzle,
	float ProbeAheadMuzzle,
	float ProbeRadius,
	float Clearance,
	float MaximumPullback
) const
{
	if (!AimTarget.World)
	{
		return 0.0f;
	}

	const float ProbeBehindDistance = FMath::Max(
		ProbeBehindMuzzle,
		MuzzleOffsetMagnitude
	);
	const FVector ProbeStart = Pose.PredictedMuzzleWorldLocation
		- DesiredMuzzleForward * ProbeBehindDistance;
	const FVector ProbeEnd = Pose.PredictedMuzzleWorldLocation
		+ DesiredMuzzleForward * ProbeAheadMuzzle;
	FCollisionQueryParams QueryParams(
		SCENE_QUERY_STAT(LuxThirdPersonWeaponObstruction),
		false,
		&Character
	);
	QueryParams.AddIgnoredActor(&Revolver);
	if (AimTarget.HitCharacter)
	{
		QueryParams.AddIgnoredActor(AimTarget.HitCharacter);
	}
	FHitResult ObstructionHit;
	if (!AimTarget.World->SweepSingleByChannel(
		ObstructionHit,
		ProbeStart,
		ProbeEnd,
		FQuat::Identity,
		ECC_Visibility,
		FCollisionShape::MakeSphere(ProbeRadius),
		QueryParams
	))
	{
		return 0.0f;
	}

	const float AvailableMuzzleDistance = FMath::Max(
		0.0f,
		ObstructionHit.Distance - Clearance
	);
	return FMath::Clamp(
		ProbeBehindDistance - AvailableMuzzleDistance,
		0.0f,
		MaximumPullback
	);
}

void ULuxCharacterAnimInstance::SmoothWeaponPose(
	const FWeaponAimPoseSolution& TargetPose,
	const FQuat& TargetHandRotation,
	float DeltaSeconds,
	float ResponseSpeed,
	FVector& InOutHandLocation,
	FVector& InOutElbowLocation,
	FQuat& InOutHandRotation,
	bool& bInOutInitialized
) const
{
	if (!bInOutInitialized || DeltaSeconds <= 0.0f)
	{
		InOutHandLocation = TargetPose.HandComponentLocation;
		InOutElbowLocation = TargetPose.ElbowComponentLocation;
		InOutHandRotation = TargetHandRotation;
		bInOutInitialized = true;
		return;
	}

	const float BlendAlpha = 1.0f - FMath::Exp(
		-ResponseSpeed * DeltaSeconds
	);
	InOutHandLocation = FMath::Lerp(
		InOutHandLocation,
		TargetPose.HandComponentLocation,
		BlendAlpha
	);
	InOutElbowLocation = FMath::Lerp(
		InOutElbowLocation,
		TargetPose.ElbowComponentLocation,
		BlendAlpha
	);
	InOutHandRotation = FQuat::Slerp(
		InOutHandRotation,
		TargetHandRotation,
		BlendAlpha
	).GetNormalized();
}

void ULuxCharacterAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const APawn* Pawn = TryGetPawnOwner();
	if (!IsValid(Pawn))
	{
		ResetPresentationState();
		return;
	}

	const ALuxCharacter* Character = Cast<ALuxCharacter>(Pawn);
	const ULuxViewBodyRotationComponent* ViewBodyRotation =
		Character ? Character->GetViewBodyRotationComponent() : nullptr;
	UpdateLocomotion(*Pawn, Character, ViewBodyRotation);
	UpdatePresentationWeights(Character, DeltaSeconds);
	UpdateJumpPresentation(Character);
	UpdateTurnInPlace(Character, ViewBodyRotation);
	UpdateLookPresentation(Character, DeltaSeconds);
	UpdateWeaponPresentation(Character, DeltaSeconds);
}

void ULuxCharacterAnimInstance::ResetPresentationState()
{
	Speed = 0.0f;
	Direction = 0.0f;
	bIsCrouched = false;
	RootYawOffset = 0.0f;
	ViewBodyResidualYaw = 0.0f;
	RevolverUpperBodyWeight = 0.0f;
	RevolverAimWeight = 0.0f;
	ReloadHandIKWeight = 0.0f;
	TorsoLookShare = 0.0f;
	Spine01AimRotation = FRotator::ZeroRotator;
	Spine02AimRotation = FRotator::ZeroRotator;
	Spine03AimRotation = FRotator::ZeroRotator;
	ResetWeaponAimOutputs();
	RightClavicleAimRotation = FRotator::ZeroRotator;
	NeckLookRotation = FRotator::ZeroRotator;
	HeadLookRotation = FRotator::ZeroRotator;
	SmoothedHeadLookRotation = FRotator::ZeroRotator;
	SmoothedTorsoLookRotation = FRotator::ZeroRotator;
	bLookFrameInitialized = false;
	SmoothedWeaponObstructionPullback = 0.0f;
	bWeaponArmIKSmoothingInitialized = false;
	StopTurnInPlace(TurnInPlaceBlendOutTime);
	StopJumpMontage();
	bWasFalling = false;
	bPlayingFallLoop = false;
}

void ULuxCharacterAnimInstance::UpdateLocomotion(
	const APawn& Pawn,
	const ALuxCharacter* Character,
	const ULuxViewBodyRotationComponent* ViewBodyRotation
)
{
	FVector HorizontalVelocity = Pawn.GetVelocity();
	HorizontalVelocity.Z = 0.0f;
	Speed = HorizontalVelocity.Size();
	bIsCrouched = Character && Character->IsCrouched();

	if (Speed <= KINDA_SMALL_NUMBER)
	{
		Direction = 0.0f;
	}
	else
	{
		const float MovementReferenceYaw = ViewBodyRotation
			? ViewBodyRotation->GetVisualBodyYaw()
			: Pawn.GetActorRotation().Yaw;
		const FVector LocalVelocity = FRotator(
			0.0f,
			MovementReferenceYaw,
			0.0f
		).UnrotateVector(HorizontalVelocity);
		Direction = FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, LocalVelocity.X));
	}

	RootYawOffset = Character && ViewBodyRotation && !Character->IsDead()
		? FMath::FindDeltaAngleDegrees(
			Character->GetActorRotation().Yaw,
			ViewBodyRotation->GetVisualBodyYaw()
		)
		: 0.0f;
	ViewBodyResidualYaw = Character && ViewBodyRotation && !Character->IsDead()
		? ViewBodyRotation->GetViewBodyResidualYaw()
		: 0.0f;
}

void ULuxCharacterAnimInstance::UpdatePresentationWeights(
	const ALuxCharacter* Character,
	float DeltaSeconds
)
{
	const bool bUseRevolverUpperBody = Character
		&& !Character->IsDead()
		&& Character->GetEquippedRevolver();
	RevolverUpperBodyWeight = FMath::FInterpTo(
		RevolverUpperBodyWeight,
		bUseRevolverUpperBody ? 1.0f : 0.0f,
		DeltaSeconds,
		12.0f
	);
	RevolverAimWeight = FMath::FInterpTo(
		RevolverAimWeight,
		Character && Character->IsAiming() ? 1.0f : 0.0f,
		DeltaSeconds,
		12.0f
	);
}

void ULuxCharacterAnimInstance::UpdateLookPresentation(
	const ALuxCharacter* Character,
	float DeltaSeconds
)
{
	const ULuxViewBodyRotationComponent* ViewBody = Character
		? Character->GetViewBodyRotationComponent() : nullptr;
	const float BodyYaw = ViewBody ? ViewBody->GetVisualBodyYaw()
		: (Character ? Character->GetActorRotation().Yaw : 0.0f);
	if (bLookFrameInitialized)
	{
		// History is body-relative: transport it when the parent turns instead
		// of applying yesterday's local yaw on top of today's body rotation.
		const float BodyDelta = FMath::FindDeltaAngleDegrees(PreviousLookBodyYaw, BodyYaw);
		SmoothedHeadLookRotation.Yaw = FRotator::NormalizeAxis(SmoothedHeadLookRotation.Yaw - BodyDelta);
		SmoothedTorsoLookRotation.Yaw = FRotator::NormalizeAxis(SmoothedTorsoLookRotation.Yaw - BodyDelta);
	}
	PreviousLookBodyYaw = BodyYaw;
	bLookFrameInitialized = true;
	const FRotator ActorRelativeAimDelta = Character
		? UKismetMathLibrary::NormalizedDeltaRotator(
			Character->GetBaseAimRotation(),
			Character->GetActorRotation()
		)
		: FRotator::ZeroRotator;
	const float ClampedLookPitch = FMath::Clamp(
		ActorRelativeAimDelta.Pitch,
		-50.0f,
		50.0f
	);
	const float ClampedLookYaw = FMath::Clamp(
		ViewBodyResidualYaw,
		-MaximumLookYaw,
		MaximumLookYaw
	);
	// CharacterMesh0 is yawed -90 degrees relative to the actor. In mesh component
	// space, camera pitch therefore rotates around -X (Roll), while Yaw remains Z.
	const FRotator TargetLookRotation(0.0f, ClampedLookYaw, -ClampedLookPitch);
	const float TorsoUpPitchLimit = 25.0f;
	FRotator TargetTorsoLookRotation = TargetLookRotation;
	TargetTorsoLookRotation.Roll = FMath::Max(TargetTorsoLookRotation.Roll, -TorsoUpPitchLimit);
	SmoothedHeadLookRotation = FMath::RInterpTo(
		SmoothedHeadLookRotation,
		TargetLookRotation,
		DeltaSeconds,
		HeadLookResponseSpeed
	);
	SmoothedTorsoLookRotation = FMath::RInterpTo(
		SmoothedTorsoLookRotation,
		TargetTorsoLookRotation,
		DeltaSeconds,
		TorsoLookResponseSpeed
	);
	SmoothedHeadLookRotation.Yaw = FMath::Clamp(SmoothedHeadLookRotation.Yaw, -MaximumLookYaw, MaximumLookYaw);
	SmoothedTorsoLookRotation.Yaw = FMath::Clamp(SmoothedTorsoLookRotation.Yaw, -MaximumLookYaw, MaximumLookYaw);

	const FQuat TargetLookQuaternion = MakeMeshSpaceLookQuaternion(
		TargetLookRotation
	);
	const float LookAngleDegrees = FMath::RadiansToDegrees(
		TargetLookQuaternion.GetAngle()
	);
	const float ParticipationRange = FMath::Max(
		TorsoLookFullParticipationAngle - TorsoLookParticipationStartAngle,
		KINDA_SMALL_NUMBER
	);
	const float RawParticipationAlpha = FMath::Clamp(
		(LookAngleDegrees - TorsoLookParticipationStartAngle)
			/ ParticipationRange,
		0.0f,
		1.0f
	);
	const float ParticipationAlpha = RawParticipationAlpha
		* RawParticipationAlpha
		* (3.0f - 2.0f * RawParticipationAlpha);
	const float RelaxedTorsoLookShare = FMath::Lerp(
		RelaxedMinimumTorsoLookShare,
		RelaxedMaximumTorsoLookShare,
		ParticipationAlpha
	);
	const float TargetTorsoLookShare = FMath::Lerp(
		RelaxedTorsoLookShare,
		FMath::Max(RelaxedTorsoLookShare, AimingTorsoLookShare),
		RevolverAimWeight
	);
	TorsoLookShare = FMath::FInterpTo(
		TorsoLookShare,
		TargetTorsoLookShare,
		DeltaSeconds,
		TorsoLookResponseSpeed
	);
	TorsoLookShare = FMath::Clamp(TorsoLookShare, 0.0f, 1.0f);

	// Spine, neck, and head consume a single look budget. The head reacts first;
	// the torso follows on its own response while participating more at large
	// look angles and during ADS.
	const FQuat HeadLookQuaternion = MakeMeshSpaceLookQuaternion(
		SmoothedHeadLookRotation
	);
	const FQuat TorsoLookQuaternion = MakeMeshSpaceLookQuaternion(
		SmoothedTorsoLookRotation
	);
	Spine01AimRotation = ScaleLookRotation(
		TorsoLookQuaternion,
		TorsoLookShare * 0.25f
	);
	Spine02AimRotation = ScaleLookRotation(
		TorsoLookQuaternion,
		TorsoLookShare * 0.30f
	);
	Spine03AimRotation = ScaleLookRotation(
		TorsoLookQuaternion,
		TorsoLookShare * 0.45f
	);
	const float HeadLookShare = 1.0f - TorsoLookShare;
	NeckLookRotation = ScaleLookRotation(
		HeadLookQuaternion,
		0.35f * HeadLookShare
	);
	HeadLookRotation = ScaleLookRotation(
		HeadLookQuaternion,
		0.65f * HeadLookShare
	);
	const float HeadPitchCompensation = -FMath::Min(
		FMath::Max(-SmoothedHeadLookRotation.Roll - TorsoUpPitchLimit, 0.0f),
		FMath::Max(SmoothedTorsoLookRotation.Roll - SmoothedHeadLookRotation.Roll, 0.0f)
	) * TorsoLookShare;
	NeckLookRotation.Roll += HeadPitchCompensation * 0.35f;
	HeadLookRotation.Roll += HeadPitchCompensation * 0.65f;
}

void ULuxCharacterAnimInstance::UpdateWeaponPresentation(
	const ALuxCharacter* Character,
	float DeltaSeconds
)
{
	const ALuxRevolver* Revolver = Character && !Character->IsDead() ? Character->GetEquippedRevolver() : nullptr;
	const float ReloadMontagePositionSeconds = Revolver ? Revolver->GetThirdPersonReloadMontagePositionSeconds() : -1.0f;
	float TargetWeight = 0.0f;
	if (ReloadMontagePositionSeconds >= 0.0f && ReloadHandPositionPath && ReloadHandRotationPath && ReloadGunHandOffsetPath)
	{
		const FVector TargetPosition = ReloadHandPositionPath->GetVectorValue(ReloadMontagePositionSeconds);
		const FVector Rotation = ReloadHandRotationPath->GetVectorValue(ReloadMontagePositionSeconds);
		const FRotator TargetRotation(Rotation.X, Rotation.Y, Rotation.Z);
		const FVector TargetGunOffset = ReloadGunHandOffsetPath->GetVectorValue(ReloadMontagePositionSeconds);
		// The montage jumps between the open hold and individual round insertions.
		// Interpolate the IK targets so those jumps do not snap the hands.
		if (ReloadHandIKWeight <= KINDA_SMALL_NUMBER)
		{
			ReloadHandIKTarget = TargetPosition;
			ReloadHandIKRotation = TargetRotation;
			ReloadGunHandIKOffset = TargetGunOffset;
		}
		else
		{
			ReloadHandIKTarget = FMath::VInterpTo(ReloadHandIKTarget, TargetPosition, DeltaSeconds, 25.0f);
			ReloadHandIKRotation = FMath::RInterpTo(ReloadHandIKRotation, TargetRotation, DeltaSeconds, 25.0f);
			ReloadGunHandIKOffset = FMath::VInterpTo(ReloadGunHandIKOffset, TargetGunOffset, DeltaSeconds, 25.0f);
		}
		TargetWeight = 1.0f;
	}
	ReloadHandIKWeight = FMath::FInterpTo(ReloadHandIKWeight, TargetWeight, DeltaSeconds, 18.0f);

	UpdateWeaponAim(Character, DeltaSeconds);
	// Only ADS adds a clavicle rotation; hip fire uses the arm IK without it.
	RightClavicleAimRotation = RevolverAimWeight > KINDA_SMALL_NUMBER
		? ScaleLookRotation(
			MakeMeshSpaceLookQuaternion(WeaponAimRotation),
			AimingRightClavicleAimShare
				* RevolverAimWeight
				* RevolverUpperBodyWeight
		)
		: FRotator::ZeroRotator;
}

UAnimSequence* ULuxCharacterAnimInstance::ResolveTurnInPlaceSequence(
	float SignedTurnAngle
) const
{
	const bool bTurnRight = SignedTurnAngle > 0.0f;
	const float AbsoluteAngle = FMath::Abs(SignedTurnAngle);
	const TSoftObjectPtr<UAnimSequence>* Sequence = nullptr;
	if (AbsoluteAngle < 67.5f)
	{
		Sequence = bTurnRight ? &Turn45Right : &Turn45Left;
	}
	else if (AbsoluteAngle < 112.5f)
	{
		Sequence = bTurnRight ? &Turn90Right : &Turn90Left;
	}
	else if (AbsoluteAngle < 157.5f)
	{
		Sequence = bTurnRight ? &Turn135Right : &Turn135Left;
	}
	else
	{
		Sequence = bTurnRight ? &Turn180Right : &Turn180Left;
	}
	return Sequence ? Sequence->LoadSynchronous() : nullptr;
}

void ULuxCharacterAnimInstance::StopTurnInPlace(float BlendOutSeconds)
{
	if (ActiveTurnInPlaceMontage && Montage_IsActive(ActiveTurnInPlaceMontage))
	{
		Montage_Stop(BlendOutSeconds, ActiveTurnInPlaceMontage);
	}
	ActiveTurnInPlaceMontage = nullptr;
	ActiveTurnInPlaceDirection = 0.0f;
}

void ULuxCharacterAnimInstance::UpdateTurnInPlace(
	const ALuxCharacter* Character,
	const ULuxViewBodyRotationComponent* ViewBodyRotation
)
{
	const bool bCanPlayTurn = Character
		&& !Character->IsDead()
		&& !Character->IsCrouched()
		&& ViewBodyRotation
		&& (!ActiveJumpMontage || !Montage_IsActive(ActiveJumpMontage))
		&& Speed < TurnInPlaceCancelSpeed;
	if (!bCanPlayTurn)
	{
		StopTurnInPlace(TurnInPlaceBlendOutTime);
		return;
	}

	const bool bBodyTurning = ViewBodyRotation->IsTurnInPlaceActive();
	const float TurnDirection = FMath::Sign(ViewBodyRotation->GetActiveTurnInPlaceAngle());
	if (ActiveTurnInPlaceMontage && Montage_IsActive(ActiveTurnInPlaceMontage))
	{
		// Coalesce same-direction requests. Even if the body settles first, let
		// the foot step finish on its own clock instead of cutting it mid-stride.
		if (!bBodyTurning || TurnDirection == ActiveTurnInPlaceDirection)
		{
			return;
		}
		StopTurnInPlace(TurnInPlaceBlendOutTime);
	}
	if (!bBodyTurning)
	{
		return;
	}

	UAnimSequence* Sequence = ResolveTurnInPlaceSequence(
		ViewBodyRotation->GetActiveTurnInPlaceAngle()
	);
	if (!Sequence)
	{
		return;
	}

	StopTurnInPlace(TurnInPlaceBlendOutTime);
	ActiveTurnInPlaceMontage = PlaySlotAnimationAsDynamicMontage(
		Sequence,
		TurnInPlaceSlotName,
		TurnInPlaceBlendInTime,
		TurnInPlaceBlendOutTime,
		TurnInPlacePlayRate,
		1
	);
	if (ActiveTurnInPlaceMontage)
	{
		// Root lock leaves yaw ownership with ViewBody. A continuing turn starts
		// another complete step only after this clip reaches its natural blend-out.
		ActiveTurnInPlaceDirection = TurnDirection;
	}
}

void ULuxCharacterAnimInstance::UpdateJumpPresentation(
	const ALuxCharacter* Character
)
{
	const UCharacterMovementComponent* Movement = Character
		? Character->GetCharacterMovement() : nullptr;
	if (!Character || Character->IsDead() || !Movement)
	{
		StopJumpMontage();
		bWasFalling = false;
		bPlayingFallLoop = false;
		return;
	}

	const bool bIsFalling = Movement->IsFalling();
	const TSoftObjectPtr<UAnimSequence>* NextSequence = nullptr;
	if (bIsFalling && !bWasFalling)
	{
		StopTurnInPlace(TurnInPlaceBlendOutTime);
		bJumpUsesLeftFoot = !bJumpUsesLeftFoot;
		bPlayingFallLoop = Character->GetVelocity().Z <= 0.0f;
		NextSequence = bPlayingFallLoop
			? &JumpLoopFall : (bJumpUsesLeftFoot ? &JumpStartLeft : &JumpStartRight);
	}
	else if (bIsFalling && !bPlayingFallLoop && Character->GetVelocity().Z <= 0.0f)
	{
		bPlayingFallLoop = true;
		NextSequence = &JumpLoopFall;
	}
	else if (!bIsFalling && bWasFalling)
	{
		bPlayingFallLoop = false;
		NextSequence = bJumpUsesLeftFoot ? &JumpLandLeft : &JumpLandRight;
	}
	if (NextSequence)
	{
		if (UAnimSequence* Sequence = NextSequence->LoadSynchronous())
		{
			// Playing in the same slot blends out the previous jump montage.
			const bool bEnteringFallLoop = NextSequence == &JumpLoopFall;
			ActiveJumpMontage = PlaySlotAnimationAsDynamicMontage(
				Sequence, TurnInPlaceSlotName,
				bEnteringFallLoop ? JumpFallBlendInTime : JumpBlendInTime,
				JumpBlendOutTime,
				bIsFalling ? 1.0f : JumpLandPlayRate,
				bPlayingFallLoop ? 1000 : 1,
				-1.0f,
				bEnteringFallLoop ? JumpFallStartTime
					: (bIsFalling ? 0.0f : JumpLandStartTime)
			);
		}
		else
		{
			StopJumpMontage();
		}
	}
	bWasFalling = bIsFalling;
}

void ULuxCharacterAnimInstance::StopJumpMontage()
{
	if (ActiveJumpMontage && Montage_IsActive(ActiveJumpMontage))
	{
		Montage_Stop(JumpBlendOutTime, ActiveJumpMontage);
	}
	ActiveJumpMontage = nullptr;
}

void ULuxCharacterAnimInstance::ResetWeaponAimOutputs()
{
	// Per-frame outputs only. Keep smoothing history until aim becomes invalid
	// or the presentation lifecycle resets, as in the original call sites.
	WeaponAimRotation = FRotator::ZeroRotator;
	WeaponArmIKWeight = 0.0f;
	WeaponObstructionAlpha = 0.0f;
	RightHandAimRotation = FRotator::ZeroRotator;
	RightHandIKEffectorLocation = FVector::ZeroVector;
	RightElbowIKTargetLocation = FVector::ZeroVector;
	AimTargetWorldLocation = FVector::ZeroVector;
	MuzzleAimErrorDegrees = 0.0f;
	RawAimObstructionDistance = 0.0f;
	bAimConvergenceClamped = false;
}

void ULuxCharacterAnimInstance::UpdateWeaponAim(
	const ALuxCharacter* Character,
	float DeltaSeconds
)
{
	USkeletalMeshComponent* BodyMesh = GetSkelMeshComponent();
	const float PreviousWeaponArmIKWeight = WeaponArmIKWeight;
	ResetWeaponAimOutputs();
	if (
		!Character
		|| !BodyMesh
		|| !BodyMesh->DoesSocketExist(RightUpperArmBone)
		|| !BodyMesh->DoesSocketExist(RightHandBone)
		|| !BodyMesh->DoesSocketExist(RightForearmBone)
		|| !BodyMesh->DoesSocketExist(UpperSpineBone)
	)
	{
		SmoothedWeaponObstructionPullback = 0.0f;
		bWeaponArmIKSmoothingInitialized = false;
		return;
	}

	const ALuxRevolver* Revolver = Character->GetEquippedRevolver();
	WeaponArmIKWeight = FMath::FInterpTo(
		PreviousWeaponArmIKWeight,
		Revolver && !Character->IsDead() && Revolver->CanAim() ? RevolverUpperBodyWeight : 0.0f,
		DeltaSeconds,
		12.0f
	);
	FTransform MuzzleWorldTransform;
	if (
		WeaponArmIKWeight <= KINDA_SMALL_NUMBER
		|| !Revolver
		|| !Revolver->GetThirdPersonMuzzleTransform(MuzzleWorldTransform)
	)
	{
		WeaponArmIKWeight = 0.0f;
		SmoothedWeaponObstructionPullback = 0.0f;
		bWeaponArmIKSmoothingInitialized = false;
		return;
	}
	const FTransform HandWorldTransform = BodyMesh->GetSocketTransform(
		RightHandBone,
		RTS_World
	);

	const FWeaponAimTargetSolution AimTarget = ResolveAimTarget(
		*Character,
		*Revolver,
		MinimumAimConvergenceDistance
	);
	AimTargetWorldLocation = AimTarget.TargetWorldLocation;
	RawAimObstructionDistance = AimTarget.RawObstructionDistance;
	bAimConvergenceClamped = AimTarget.bConvergenceClamped;

	const ULuxViewBodyRotationComponent* ViewBodyRotation =
		Character->GetViewBodyRotationComponent();
	FWeaponAimPoseContext PoseContext;
	PoseContext.VisualBodyYaw = ViewBodyRotation
		? ViewBodyRotation->GetVisualBodyYaw()
		: Character->GetActorRotation().Yaw;
	PoseContext.MaximumLookYaw = MaximumLookYaw;
	PoseContext.AimWeight = RevolverAimWeight;
	PoseContext.VisualBodyInComponentRotation = FQuat(
		FVector::UpVector,
		FMath::DegreesToRadians(RootYawOffset)
	);
	PoseContext.ShoulderComponentLocation = BodyMesh->GetSocketTransform(
		RightUpperArmBone,
		RTS_Component
	).GetLocation();
	PoseContext.TorsoRight = (PoseContext.ShoulderComponentLocation
		- BodyMesh->GetSocketTransform(UpperSpineBone, RTS_Component).GetLocation()).GetSafeNormal2D();
	PoseContext.ForearmLength = (BodyMesh->GetSocketTransform(RightHandBone, RTS_Component).GetLocation()
		- BodyMesh->GetSocketTransform(RightForearmBone, RTS_Component).GetLocation()).Size();
	PoseContext.HandOffsetFromShoulder = AimHandOffsetFromShoulder
		* FMath::Lerp(0.8f, 1.0f, RevolverAimWeight);
	PoseContext.HandToMuzzleRotation = (
		HandWorldTransform.GetRotation().Inverse()
		* MuzzleWorldTransform.GetRotation()
	).GetNormalized();
	PoseContext.MuzzleOffsetInHand = HandWorldTransform.InverseTransformPosition(
		MuzzleWorldTransform.GetLocation()
	);
	PoseContext.HandWorldScale = HandWorldTransform.GetScale3D();
	PoseContext.MeshWorldUp = BodyMesh->GetUpVector();
	PoseContext.BodyComponentTransform = BodyMesh->GetComponentTransform();

	FVector DesiredMuzzleForward = AimTarget.ViewForward;
	FWeaponAimPoseSolution Solution = ResolveWeaponPose(
		AimTarget,
		PoseContext,
		MaximumAimParallaxDegrees,
		WeaponObstructionProbeRadius + WeaponObstructionClearance,
		DesiredMuzzleForward,
		bAimConvergenceClamped
	);

	// Resolve collision from the un-obstructed pose only. The pulled-back hand
	// never feeds the next frame's sweep, preventing the contact oscillation that
	// occurs when IK output is reused as collision input.
	const float TargetObstructionPullback = ResolveWeaponObstruction(
		AimTarget,
		*Character,
		*Revolver,
		Solution,
		DesiredMuzzleForward,
		PoseContext.MuzzleOffsetInHand.Size(),
		WeaponObstructionProbeBehindMuzzle,
		WeaponObstructionProbeAheadMuzzle,
		WeaponObstructionProbeRadius,
		WeaponObstructionClearance,
		MaximumWeaponObstructionPullback
	);
	const float ObstructionResponseSpeed =
		TargetObstructionPullback > SmoothedWeaponObstructionPullback
			? WeaponObstructionEnterSpeed
			: WeaponObstructionReleaseSpeed;
	SmoothedWeaponObstructionPullback = FMath::FInterpConstantTo(
		SmoothedWeaponObstructionPullback,
		TargetObstructionPullback,
		DeltaSeconds,
		ObstructionResponseSpeed
	);
	WeaponObstructionAlpha = MaximumWeaponObstructionPullback > SMALL_NUMBER
		? FMath::Clamp(
			SmoothedWeaponObstructionPullback
				/ MaximumWeaponObstructionPullback,
			0.0f,
			1.0f
		)
		: 0.0f;
	const FVector HandPullbackWorld =
		-DesiredMuzzleForward * SmoothedWeaponObstructionPullback;
	Solution.HandComponentLocation +=
		PoseContext.BodyComponentTransform.InverseTransformVectorNoScale(
			HandPullbackWorld
		);
	const FVector AimElbowTarget = Solution.HandComponentLocation
		- PoseContext.BodyComponentTransform.InverseTransformVectorNoScale(DesiredMuzzleForward) * PoseContext.ForearmLength
		+ PoseContext.TorsoRight * 10.0f;
	Solution.ElbowComponentLocation = FMath::Lerp(
		Solution.ElbowComponentLocation, AimElbowTarget, RevolverAimWeight
	);

	WeaponAimRotation = Solution.WeaponAimRotation;
	const FQuat CurrentComponentRotation = BodyMesh->GetComponentQuat();
	const FQuat TargetRightHandAimRotation = (
		CurrentComponentRotation.Inverse()
		* Solution.HandWorldRotation
	).GetNormalized();
	if (bWeaponArmIKSmoothingInitialized)
	{
		const FQuat PreviousToCurrent = (
			CurrentComponentRotation.Inverse() * PreviousWeaponComponentRotation
		).GetNormalized();
		SmoothedRightHandIKEffectorLocation = PreviousToCurrent.RotateVector(SmoothedRightHandIKEffectorLocation);
		SmoothedRightElbowIKTargetLocation = PreviousToCurrent.RotateVector(SmoothedRightElbowIKTargetLocation);
		SmoothedRightHandAimRotation = (PreviousToCurrent * SmoothedRightHandAimRotation).GetNormalized();
	}
	PreviousWeaponComponentRotation = CurrentComponentRotation;
	SmoothWeaponPose(
		Solution,
		TargetRightHandAimRotation,
		DeltaSeconds,
		WeaponArmIKResponseSpeed,
		SmoothedRightHandIKEffectorLocation,
		SmoothedRightElbowIKTargetLocation,
		SmoothedRightHandAimRotation,
		bWeaponArmIKSmoothingInitialized
	);
	RightHandIKEffectorLocation = SmoothedRightHandIKEffectorLocation;
	RightElbowIKTargetLocation = SmoothedRightElbowIKTargetLocation;
	RightHandAimRotation = SmoothedRightHandAimRotation.Rotator();
	MuzzleAimErrorDegrees = FMath::RadiansToDegrees(
		FMath::Acos(FMath::Clamp(
			FVector::DotProduct(
				MuzzleWorldTransform.GetUnitAxis(EAxis::X),
				DesiredMuzzleForward
			),
			-1.0f,
			1.0f
		))
	);
}
