#include "Player/LuxFootstepNotify.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

void ULuxFootstepNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	const ACharacter* Character = MeshComp ? Cast<ACharacter>(MeshComp->GetOwner()) : nullptr;
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		Super::Notify(MeshComp, Animation, EventReference);
		return;
	}
	if (!Sound || !Movement->IsMovingOnGround())
	{
		return;
	}

	// Sprint intent is not replicated to observers; current walk/sprint speeds are 300/600.
	const float Volume = Movement->IsCrouching() ? 0.5f
		: (Character->GetVelocity().SizeSquared2D() > FMath::Square(Movement->MaxWalkSpeed * 1.5f) ? 1.0f : 0.75f);
	UGameplayStatics::SpawnSoundAttached(Sound, MeshComp, AttachName, FVector::ZeroVector,
		EAttachLocation::SnapToTarget, false, VolumeMultiplier * Volume, PitchMultiplier);
}
