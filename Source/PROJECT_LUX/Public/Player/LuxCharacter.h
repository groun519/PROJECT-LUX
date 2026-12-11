#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Character.h"
#include "LuxCharacter.generated.h"

class UCameraComponent;
class UAnimMontage;
class UAnimSequenceBase;
class UInputAction;
class UInputMappingContext;
class UParticleSystem;
class USceneComponent;
class USkeletalMeshComponent;
class ULuxViewBodyRotationComponent;
class ALuxRevolver;
class ALuxCharacter;
struct FInputActionValue;

DECLARE_MULTICAST_DELEGATE_TwoParams(FLuxCharacterDied, ALuxCharacter*, AController*);

USTRUCT()
struct FLuxDeathState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bIsDead = false;

	UPROPERTY()
	FName ImpactBone = NAME_None;

	UPROPERTY()
	FVector_NetQuantizeNormal ImpactDirection = FVector::ZeroVector;

	UPROPERTY()
	FVector_NetQuantize10 ImpactOffset = FVector::ZeroVector;

	UPROPERTY()
	FVector_NetQuantize10 InitialVelocity = FVector::ZeroVector;

	UPROPERTY()
	float ImpulseStrength = 0.0f;
};

UCLASS()
class PROJECT_LUX_API ALuxCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALuxCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Destroyed() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual FVector GetPawnViewLocation() const override;

	UFUNCTION(BlueprintPure, Category = "Revolver")
	ALuxRevolver* GetEquippedRevolver() const;

	UFUNCTION(BlueprintPure, Category = "State")
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "Revolver")
	bool IsAiming() const;

	UFUNCTION(BlueprintPure, Category = "Revolver|Development", meta = (DevelopmentOnly))
	bool GetLocalAimIntentForDevelopment() const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Revolver|Development", meta = (DevelopmentOnly))
	bool SetAimingForDevelopment(bool bNewAiming);

	USkeletalMeshComponent* GetFirstPersonArms() const;
	void PlayFirstPersonMontage(
		UAnimMontage* Montage,
		float PlayRate = 1.0f,
		float StartPositionSeconds = 0.0f
	);
	void PlayThirdPersonUpperBodyAnimation(
		UAnimSequenceBase* Animation,
		float PlayRate = 1.0f,
		float StartPositionSeconds = 0.0f
	);
	void StopFirstPersonMontages(float BlendOutSeconds = 0.15f);
	void StopThirdPersonUpperBodyAnimation(float BlendOutSeconds = 0.15f);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "State")
	bool Die();
	bool DieFromHit(const FHitResult& Hit, float ImpulseStrength, AController* Killer = nullptr, bool bPlayHitEffect = true);
	FLuxCharacterDied OnDied;
	void CancelHeldActions();

	ULuxViewBodyRotationComponent* GetViewBodyRotationComponent() const;

private:
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayHitEffect(FVector_NetQuantize Location, FVector_NetQuantizeNormal Direction);

	UFUNCTION(Server, Reliable)
	void ServerSetAiming(bool bNewAiming);

	UFUNCTION()
	void OnRep_EquippedRevolver();

	UFUNCTION()
	void OnRep_DeathState();

	void ApplyDeathState();
	void AttachEquippedRevolver();
	void AimStarted(const FInputActionValue& Value);
	void AimStopped(const FInputActionValue& Value);
	void SetAiming(bool bNewAiming);
	void UpdateFirstPersonAimAnimation();
	void UpdateFirstPersonPresentation(float DeltaSeconds);
	void UpdateFirstPersonWeaponObstruction(float DeltaSeconds);
	void Fire(const FInputActionValue& Value);
	void FireAfterSprint();
	void RestoreSprint();
	void Reload(const FInputActionValue& Value);
	void ReloadPosition1();
	void ReloadPosition2();
	void ReloadPosition3();
	void ReloadPosition4();
	void ReloadPosition5();
	void ReloadPosition6();
	void ReloadAtPosition(int32 ReloadPosition);
	void SpawnDefaultRevolver();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void CrouchStarted(const FInputActionValue& Value);
	void CrouchStopped(const FInputActionValue& Value);
	void SprintStarted(const FInputActionValue& Value);
	void SprintStopped(const FInputActionValue& Value);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> StandingViewPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> CrouchedViewPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "View", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> FirstPersonArms;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Revolver", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> RevolverAttachPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "View Body Rotation", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ULuxViewBodyRotationComponent> ViewBodyRotationComponent;

	UPROPERTY(EditDefaultsOnly, Category = "Revolver")
	TSubclassOf<ALuxRevolver> DefaultRevolverClass;

	UPROPERTY(EditDefaultsOnly, Category = "Presentation")
	TObjectPtr<UParticleSystem> HitEffect;

	UPROPERTY(ReplicatedUsing = OnRep_EquippedRevolver, VisibleInstanceOnly, BlueprintReadOnly, Category = "Revolver", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ALuxRevolver> EquippedRevolver;

	UPROPERTY(ReplicatedUsing = OnRep_DeathState, VisibleInstanceOnly, Category = "State")
	FLuxDeathState DeathState;

	// Server-authoritative state for remote presentation. The owner uses bLocalAimIntent immediately.
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Revolver", meta = (AllowPrivateAccess = "true"))
	bool bIsAiming = false;

	bool bLocalAimIntent = false;
	bool bSprintHeld = false;
	FTimerHandle SprintFireTimer;
	FTimerHandle SprintLockTimer;
	TWeakObjectPtr<ALuxRevolver> PendingSprintFireWeapon;
	float FirstPersonWeaponPullback = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View", meta = (ClampMin = "30.0", ClampMax = "120.0"))
	float DefaultFieldOfView = 90.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View", meta = (ClampMin = "30.0", ClampMax = "120.0"))
	float AimFieldOfView = 65.0f;

	UPROPERTY(EditDefaultsOnly, Category = "View", meta = (ClampMin = "0.1"))
	float AimInterpolationSpeed = 12.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> PlayerMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;
};
