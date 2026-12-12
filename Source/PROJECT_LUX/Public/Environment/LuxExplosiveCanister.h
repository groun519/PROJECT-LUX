#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LuxExplosiveCanister.generated.h"

class UNiagaraSystem;
class UStaticMeshComponent;

UCLASS()
class PROJECT_LUX_API ALuxExplosiveCanister : public AActor
{
	GENERATED_BODY()

public:
	ALuxExplosiveCanister();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

private:
	void TryRespawn();

	UFUNCTION()
	void OnRep_Exploded();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastExplosion(FVector_NetQuantize Location);

	UPROPERTY(VisibleAnywhere, Category = "Canister")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditDefaultsOnly, Category = "Canister")
	TObjectPtr<UNiagaraSystem> ExplosionEffect;

	UPROPERTY(ReplicatedUsing = OnRep_Exploded)
	bool bExploded = false;
};
