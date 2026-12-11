#include "Player/LuxFirstPersonAnimInstance.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/LuxCharacterMovementComponent.h"

void ULuxFirstPersonAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	bIsMoving = Character && Character->GetCharacterMovement()->IsMovingOnGround()
		&& Character->GetVelocity().SizeSquared2D() > FMath::Square(3.0f);
	const ULuxCharacterMovementComponent* Movement = Character
		? Cast<ULuxCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	bIsRunning = bIsMoving && !LuxAim && Movement && Movement->GetMaxSpeed() > Movement->MaxWalkSpeed;
}

void ULuxFirstPersonAnimInstance::SetAiming(bool bNewAiming)
{
	LuxAim = bNewAiming;
}

bool ULuxFirstPersonAnimInstance::IsAiming() const
{
	return LuxAim;
}
