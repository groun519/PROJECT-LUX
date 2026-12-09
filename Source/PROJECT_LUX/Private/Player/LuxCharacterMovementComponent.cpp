#include "Player/LuxCharacterMovementComponent.h"

bool ULuxCharacterMovementComponent::CanCrouchInCurrentState() const
{
	return Super::CanCrouchInCurrentState() && IsMovingOnGround();
}
