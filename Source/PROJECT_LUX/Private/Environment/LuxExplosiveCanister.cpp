#include "Environment/LuxExplosiveCanister.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "Player/LuxCharacter.h"

ALuxExplosiveCanister::ALuxExplosiveCanister()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

void ALuxExplosiveCanister::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALuxExplosiveCanister, bExploded);
}

float ALuxExplosiveCanister::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bExploded || DamageAmount <= 0.0f || !DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		return 0.0f;
	}

	const FVector Origin = Mesh->Bounds.Origin;
	bExploded = true;
	OnRep_Exploded();
	MulticastExplosion(Origin);
	ForceNetUpdate();

	// This first radius test does not account for walls between the blast and a player.
	for (TActorIterator<ALuxCharacter> It(GetWorld()); It; ++It)
	{
		ALuxCharacter* Character = *It;
		const FVector CharacterLocation = Character->GetActorLocation();
		if (FVector::DistSquared(Origin, CharacterLocation) > FMath::Square(400.0f))
		{
			continue;
		}

		FVector Direction = (CharacterLocation - Origin).GetSafeNormal();
		if (Direction.IsNearlyZero())
		{
			Direction = FVector::UpVector;
		}
		FHitResult BlastHit;
		BlastHit.bBlockingHit = true;
		BlastHit.ImpactPoint = CharacterLocation;
		BlastHit.TraceStart = CharacterLocation - Direction;
		BlastHit.TraceEnd = CharacterLocation;
		Character->DieFromHit(BlastHit, 15000.0f, EventInstigator, false);
	}
	return DamageAmount;
}

void ALuxExplosiveCanister::OnRep_Exploded()
{
	if (bExploded)
	{
		Mesh->SetVisibility(false);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ALuxExplosiveCanister::MulticastExplosion_Implementation(FVector_NetQuantize Location)
{
	if (ExplosionEffect && GetNetMode() != NM_DedicatedServer)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ExplosionEffect, Location);
	}
}
