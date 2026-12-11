#pragma once

#include "Animation/AnimInstance.h"
#include "CoreMinimal.h"
#include "LuxCharacterAnimInstance.generated.h"

class UAnimMontage;
class UAnimSequence;
class UCurveVector;
class ALuxCharacter;
class ALuxRevolver;
struct FWeaponAimPoseSolution;
struct FWeaponAimTargetSolution;
struct FWeaponAimPoseContext;

UCLASS(Transient, Blueprintable)
class PROJECT_LUX_API ULuxCharacterAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float Speed = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float Direction = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	bool bIsCrouched = false;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float RootYawOffset = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Locomotion")
	float ViewBodyResidualYaw = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	float RevolverUpperBodyWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	float RevolverAimWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	float TorsoLookShare = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator Spine01AimRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator Spine02AimRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator Spine03AimRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator WeaponAimRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator RightClavicleAimRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	float WeaponArmIKWeight = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	float ReloadHandIKWeight = 0.0f;

	// Left-hand IK target in hand_r bone space.
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FVector ReloadHandIKTarget = FVector::ZeroVector;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator ReloadHandIKRotation = FRotator::ZeroRotator;

	// Right-hand IK offset in hand_r bone space.
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FVector ReloadGunHandIKOffset = FVector::ZeroVector;

	/** Normalized amount the weapon/hand is compressed by nearby geometry. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	float WeaponObstructionAlpha = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FVector RightHandIKEffectorLocation = FVector::ZeroVector;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FVector RightElbowIKTargetLocation = FVector::ZeroVector;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator RightHandAimRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator NeckLookRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson")
	FRotator HeadLookRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson|Debug")
	FVector AimTargetWorldLocation = FVector::ZeroVector;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson|Debug")
	float MuzzleAimErrorDegrees = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson|Debug")
	float RawAimObstructionDistance = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Revolver|ThirdPerson|Debug")
	bool bAimConvergenceClamped = false;

private:
	FRotator ScaleLookRotation(const FQuat& LookRotation, float Weight) const;
	FQuat MakeMeshSpaceLookQuaternion(const FRotator& LookRotation) const;
	FVector ClampAimDirectionToCone(
		const FVector& ViewForward, const FVector& CandidateDirection,
		float MaximumAngleDegrees, bool& bOutClamped
	) const;
	FWeaponAimTargetSolution ResolveAimTarget(
		const ALuxCharacter& Character, const ALuxRevolver& Revolver,
		float MinimumConvergenceDistance
	) const;
	FWeaponAimPoseSolution SolvePoseForDirection(
		const FWeaponAimPoseContext& Context, const FVector& MuzzleDirection
	) const;
	FWeaponAimPoseSolution ResolveWeaponPose(
		const FWeaponAimTargetSolution& AimTarget, const FWeaponAimPoseContext& Context,
		float MaximumParallaxDegrees, float ContactClearance,
		FVector& OutDesiredMuzzleForward, bool& bInOutConvergenceClamped
	) const;
	float ResolveWeaponObstruction(
		const FWeaponAimTargetSolution& AimTarget, const ALuxCharacter& Character,
		const ALuxRevolver& Revolver, const FWeaponAimPoseSolution& Pose,
		const FVector& DesiredMuzzleForward, float MuzzleOffsetMagnitude,
		float ProbeBehindMuzzle, float ProbeAheadMuzzle, float ProbeRadius,
		float Clearance, float MaximumPullback
	) const;
	void SmoothWeaponPose(
		const FWeaponAimPoseSolution& TargetPose, const FQuat& TargetHandRotation,
		float DeltaSeconds, float ResponseSpeed, FVector& InOutHandLocation,
		FVector& InOutElbowLocation, FQuat& InOutHandRotation, bool& bInOutInitialized
	) const;

	void ResetPresentationState();
	void ResetWeaponAimOutputs();
	void UpdateLocomotion(
		const class APawn& Pawn,
		const class ALuxCharacter* Character,
		const class ULuxViewBodyRotationComponent* ViewBodyRotation
	);
	void UpdatePresentationWeights(
		const class ALuxCharacter* Character,
		float DeltaSeconds
	);
	void UpdateLookPresentation(
		const class ALuxCharacter* Character,
		float DeltaSeconds
	);
	void UpdateWeaponPresentation(
		const class ALuxCharacter* Character,
		float DeltaSeconds
	);

	void UpdateTurnInPlace(
		const class ALuxCharacter* Character,
		const class ULuxViewBodyRotationComponent* ViewBodyRotation
	);
	void StopTurnInPlace(float BlendOutSeconds);
	UAnimSequence* ResolveTurnInPlaceSequence(float SignedTurnAngle) const;
	void UpdateJumpPresentation(const class ALuxCharacter* Character);
	void StopJumpMontage();

	void UpdateWeaponAim(
		const class ALuxCharacter* Character,
		float DeltaSeconds
	);

	FRotator SmoothedHeadLookRotation = FRotator::ZeroRotator;
	FRotator SmoothedTorsoLookRotation = FRotator::ZeroRotator;
	float PreviousLookBodyYaw = 0.0f;
	bool bLookFrameInitialized = false;
	float SmoothedWeaponObstructionPullback = 0.0f;
	FVector SmoothedRightHandIKEffectorLocation = FVector::ZeroVector;
	FVector SmoothedRightElbowIKTargetLocation = FVector::ZeroVector;
	FQuat SmoothedRightHandAimRotation = FQuat::Identity;
	FQuat PreviousWeaponComponentRotation = FQuat::Identity;
	bool bWeaponArmIKSmoothingInitialized = false;
	float ActiveTurnInPlaceDirection = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveTurnInPlaceMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveJumpMontage;

	bool bWasFalling = false;
	bool bPlayingFallLoop = false;
	bool bJumpUsesLeftFoot = false;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	FName TurnInPlaceSlotName = TEXT("TurnInPlaceSlot");

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0"))
	float TurnInPlaceBlendInTime = 0.12f;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0"))
	float TurnInPlaceBlendOutTime = 0.12f;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.0"))
	float TurnInPlaceCancelSpeed = 5.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float TurnInPlacePlayRate = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	TSoftObjectPtr<UAnimSequence> Turn45Left;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	TSoftObjectPtr<UAnimSequence> Turn45Right;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	TSoftObjectPtr<UAnimSequence> Turn90Left;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	TSoftObjectPtr<UAnimSequence> Turn90Right;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	TSoftObjectPtr<UAnimSequence> Turn135Left;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	TSoftObjectPtr<UAnimSequence> Turn135Right;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	TSoftObjectPtr<UAnimSequence> Turn180Left;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Turn In Place")
	TSoftObjectPtr<UAnimSequence> Turn180Right;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Jump")
	TSoftObjectPtr<UAnimSequence> JumpStartLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Jump")
	TSoftObjectPtr<UAnimSequence> JumpStartRight;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Jump")
	TSoftObjectPtr<UAnimSequence> JumpLoopFall;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Jump")
	TSoftObjectPtr<UAnimSequence> JumpLandLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Locomotion|Jump")
	TSoftObjectPtr<UAnimSequence> JumpLandRight;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Look", meta = (ClampMin = "0.0"))
	float HeadLookResponseSpeed = 20.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Look", meta = (ClampMin = "0.0"))
	float TorsoLookResponseSpeed = 14.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RelaxedMinimumTorsoLookShare = 0.05f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RelaxedMaximumTorsoLookShare = 0.45f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Look", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AimingTorsoLookShare = 0.60f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Look", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float TorsoLookParticipationStartAngle = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Look", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float TorsoLookFullParticipationAngle = 60.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Look", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float MaximumLookYaw = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AimingRightClavicleAimShare = 0.20f;

	// Authored A_Lux_TP_Revolver_Aim hand position relative to upperarm_r in
	// CharacterMesh0 component space at the neutral presentation direction.
	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|IK")
	FVector AimHandOffsetFromShoulder = FVector(8.65f, 54.37f, -0.08f);

	// First-person hand motion adjusted for the third-person hand and arm lengths.
	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Reload")
	TObjectPtr<UCurveVector> ReloadHandPositionPath;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Reload")
	TObjectPtr<UCurveVector> ReloadHandRotationPath;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Reload")
	TObjectPtr<UCurveVector> ReloadGunHandOffsetPath;

	// Exponential response speed 15 reaches roughly 95% of a new target in 0.2 s.
	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|IK", meta = (ClampMin = "0.0"))
	float WeaponArmIKResponseSpeed = 15.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim", meta = (ClampMin = "50.0"))
	float MinimumAimConvergenceDistance = 200.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim", meta = (ClampMin = "1.0", ClampMax = "45.0"))
	float MaximumAimParallaxDegrees = 20.0f;

	// The sweep starts behind the muzzle so it covers the revolver body and the
	// hand, then extends slightly ahead to react before visible penetration.
	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|Obstruction", meta = (ClampMin = "0.0"))
	float WeaponObstructionProbeBehindMuzzle = 30.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|Obstruction", meta = (ClampMin = "0.0"))
	float WeaponObstructionProbeAheadMuzzle = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|Obstruction", meta = (ClampMin = "0.0"))
	float WeaponObstructionProbeRadius = 4.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|Obstruction", meta = (ClampMin = "0.0"))
	float WeaponObstructionClearance = 2.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|Obstruction", meta = (ClampMin = "0.0"))
	float MaximumWeaponObstructionPullback = 50.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|Obstruction", meta = (ClampMin = "0.0"))
	float WeaponObstructionEnterSpeed = 180.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver|ThirdPerson|Aim|Obstruction", meta = (ClampMin = "0.0"))
	float WeaponObstructionReleaseSpeed = 120.0f;
};
