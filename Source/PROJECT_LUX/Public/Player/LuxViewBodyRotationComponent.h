#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "LuxViewBodyRotationComponent.generated.h"

/**
 * Owns the gameplay-facing policy for separating the view direction from the
 * visual body direction. Animation derives its root offset from this state.
 */
UCLASS(ClassGroup = (LUX), meta = (BlueprintSpawnableComponent))
class PROJECT_LUX_API ULuxViewBodyRotationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULuxViewBodyRotationComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(
		float DeltaTime,
		ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction
	) override;
	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;

	/** Direction the third-person visual body should face, in world yaw degrees. */
	UFUNCTION(BlueprintPure, Category = "View Body Rotation")
	float GetVisualBodyYaw() const;

	/** Current view yaw used by third-person presentation. */
	UFUNCTION(BlueprintPure, Category = "View Body Rotation")
	float GetPresentationViewYaw() const;

	/** Last valid horizontal travel direction, in world yaw degrees. */
	UFUNCTION(BlueprintPure, Category = "View Body Rotation")
	float GetMovementDirectionYaw() const;

	/** Current policy target for the visual body, in world yaw degrees. */
	UFUNCTION(BlueprintPure, Category = "View Body Rotation")
	float GetDesiredVisualBodyYaw() const;

	/** View yaw relative to the canonical visual body direction. */
	UFUNCTION(BlueprintPure, Category = "View Body Rotation")
	float GetViewBodyResidualYaw() const;

	UFUNCTION(BlueprintPure, Category = "View Body Rotation")
	float GetBodyAngularVelocity() const;

	UFUNCTION(BlueprintPure, Category = "View Body Rotation")
	bool IsMovingForPresentation() const;

	/** True while stationary body motion is being presented by a foot turn. */
	UFUNCTION(BlueprintPure, Category = "View Body Rotation|Turn In Place")
	bool IsTurnInPlaceActive() const;

	/** Signed authored turn size. Positive yaw selects the right-turn clip. */
	UFUNCTION(BlueprintPure, Category = "View Body Rotation|Turn In Place")
	float GetActiveTurnInPlaceAngle() const;

	/** Changes once for every new turn so animation can consume each request once. */
	UFUNCTION(BlueprintPure, Category = "View Body Rotation|Turn In Place")
	int32 GetTurnInPlaceRequestId() const;

private:
	friend class FLuxStationaryTurnTest;
	float ResolveViewYaw(const class ALuxCharacter& Character) const;
	double ResolveNearestContinuousAngle(double ReferenceAngle, float NormalizedTargetYaw) const;
	void InitializeRotationState(const class ALuxCharacter& Character);
	float UpdateViewState(float ViewYaw);
	void UpdateMovementState(const class ALuxCharacter& Character);
	bool UpdateStationaryTurn(float DeltaTime, float SignedViewDelta);
	void UpdateMovingBody(float DeltaTime);
	void StartTurnInPlace(float SignedResidualYaw);
	void CancelTurnInPlace();

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Movement", meta = (ClampMin = "0.0"))
	float MovementStartSpeed = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Movement", meta = (ClampMin = "0.0"))
	float MovementStopSpeed = 5.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Movement", meta = (ClampMin = "0.0"))
	float MovementBodySpeed = 300.0f;

	// Longitudinal travel (forward or backward relative to the view) aligns the
	// body to the view. Sideways travel remains directional locomotion.
	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Movement", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float LongitudinalMovementAlignmentEnterAngle = 50.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Movement", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float LongitudinalMovementAlignmentExitAngle = 70.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Turn In Place", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float TurnInPlaceTriggerAngle = 60.0f;

	// A completed step deliberately leaves some view/body separation so the
	// head and torso still lead the body instead of snapping perfectly forward.
	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Turn In Place", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float TurnInPlaceTargetResidual = 20.0f;

	// After crossing the trigger, the view must keep travelling this many
	// degrees in the same direction. A stopped side look therefore never turns.
	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Turn In Place", meta = (ClampMin = "0.0"))
	float TurnIntentConfirmationDegrees = 12.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Response", meta = (ClampMin = "0.01"))
	float StationaryBodyResponseTime = 0.20f;

	// Bounds the residual before it is normalized for Look/weapon consumers.
	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Anatomy", meta = (ClampMin = "1.0", ClampMax = "170.0"))
	float MaximumViewBodyResidual = 100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Anatomy", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float MovingSoftYawLimit = 45.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Anatomy", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float MovingHardYawLimit = 55.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Anatomy", meta = (ClampMin = "0.0"))
	float AnatomicalCorrectionBodySpeed = 180.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Response", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float FullSpeedBodyDelta = 45.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Response", meta = (ClampMin = "0.0"))
	float BodyAngularAcceleration = 720.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View Body Rotation|Response", meta = (ClampMin = "0.0"))
	float BodyAngularDeceleration = 900.0f;

	// Canonical body direction; foot-turn fields below only describe its pose.
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "View Body Rotation", meta = (AllowPrivateAccess = "true"))
	float VisualBodyYaw = 0.0f;

	UPROPERTY(Replicated)
	float ActiveTurnInPlaceAngle = 0.0f;

	UPROPERTY(Replicated)
	uint16 TurnInPlaceRequestId = 0;

	UPROPERTY(Replicated)
	bool bTurnInPlaceActive = false;

	float PresentationViewYaw = 0.0f;
	float PreviousPresentationViewYaw = 0.0f;
	float MovementDirectionYaw = 0.0f;
	float DesiredVisualBodyYaw = 0.0f;
	float BodyAngularVelocity = 0.0f;
	float TurnIntentTravelDegrees = 0.0f;
	double TurnInPlaceTargetYaw = 0.0;
	double ContinuousPresentationViewYaw = 0.0;
	double ContinuousVisualBodyYaw = 0.0;
	bool bMovingForPresentation = false;
	bool bMovementBodyAlignmentActive = false;
	bool bRotationInitialized = false;
};
