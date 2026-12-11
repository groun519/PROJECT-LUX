#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "LuxCharacterMovementComponent.generated.h"

UCLASS()
class PROJECT_LUX_API ULuxCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	ULuxCharacterMovementComponent();

	virtual bool CanCrouchInCurrentState() const override;
	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

	void SetWantsToSprint(bool bNewWantsToSprint);
	bool WantsToSprint() const;
	void BlockSprint(float Duration);

private:
	UPROPERTY(EditDefaultsOnly, Category = "Character Movement: Walking", meta = (ClampMin = "0.0"))
	float MaxSprintSpeed = 600.0f;

	bool bWantsToSprint = false;
	double SprintBlockedUntil = 0.0;
};
