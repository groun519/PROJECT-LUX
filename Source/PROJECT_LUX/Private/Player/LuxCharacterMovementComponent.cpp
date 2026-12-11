#include "Player/LuxCharacterMovementComponent.h"

#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "Player/LuxCharacter.h"
#include "Weapons/LuxRevolver.h"

class FLuxSavedMove : public FSavedMove_Character
{
public:
	virtual void Clear() override
	{
		FSavedMove_Character::Clear();
		bSavedWantsToSprint = false;
	}

	virtual uint8 GetCompressedFlags() const override
	{
		return FSavedMove_Character::GetCompressedFlags() | (bSavedWantsToSprint ? FLAG_Custom_0 : 0);
	}

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const override
	{
		return bSavedWantsToSprint == static_cast<const FLuxSavedMove*>(NewMove.Get())->bSavedWantsToSprint
			&& FSavedMove_Character::CanCombineWith(NewMove, Character, MaxDelta);
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
	{
		FSavedMove_Character::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);
		bSavedWantsToSprint = CastChecked<ULuxCharacterMovementComponent>(Character->GetCharacterMovement())->WantsToSprint();
	}

	virtual void PrepMoveFor(ACharacter* Character) override
	{
		FSavedMove_Character::PrepMoveFor(Character);
		CastChecked<ULuxCharacterMovementComponent>(Character->GetCharacterMovement())->SetWantsToSprint(bSavedWantsToSprint);
	}

private:
	bool bSavedWantsToSprint = false;
};

class FLuxNetworkPredictionData_Client : public FNetworkPredictionData_Client_Character
{
public:
	using FNetworkPredictionData_Client_Character::FNetworkPredictionData_Client_Character;

	virtual FSavedMovePtr AllocateNewMove() override
	{
		return FSavedMovePtr(new FLuxSavedMove());
	}
};

ULuxCharacterMovementComponent::ULuxCharacterMovementComponent()
{
	MaxWalkSpeed = 300.0f;
	MaxWalkSpeedCrouched = 150.0f;
}

bool ULuxCharacterMovementComponent::CanCrouchInCurrentState() const
{
	return Super::CanCrouchInCurrentState() && IsMovingOnGround();
}

float ULuxCharacterMovementComponent::GetMaxSpeed() const
{
	const ALuxCharacter* Character = Cast<ALuxCharacter>(GetCharacterOwner());
	const ALuxRevolver* Revolver = Character ? Character->GetEquippedRevolver() : nullptr;
	if (Revolver && Revolver->IsCylinderOpen() && (IsMovingOnGround() || IsFalling()))
	{
		return MaxWalkSpeedCrouched;
	}
	const UWorld* World = GetWorld();
	if (bWantsToSprint && (!World || World->GetTimeSeconds() >= SprintBlockedUntil)
		&& !IsCrouching() && (IsMovingOnGround() || IsFalling()))
	{
		return MaxSprintSpeed;
	}
	return Super::GetMaxSpeed();
}

void ULuxCharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
}

FNetworkPredictionData_Client* ULuxCharacterMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		ULuxCharacterMovementComponent* MutableThis = const_cast<ULuxCharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FLuxNetworkPredictionData_Client(*this);
	}
	return ClientPredictionData;
}

void ULuxCharacterMovementComponent::SetWantsToSprint(bool bNewWantsToSprint)
{
	bWantsToSprint = bNewWantsToSprint;
}

bool ULuxCharacterMovementComponent::WantsToSprint() const
{
	return bWantsToSprint;
}

void ULuxCharacterMovementComponent::BlockSprint(float Duration)
{
	SprintBlockedUntil = GetWorld()->GetTimeSeconds() + Duration;
}
