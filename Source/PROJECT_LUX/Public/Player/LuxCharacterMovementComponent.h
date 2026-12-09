#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "LuxCharacterMovementComponent.generated.h"

UCLASS()
class PROJECT_LUX_API ULuxCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual bool CanCrouchInCurrentState() const override;
};
