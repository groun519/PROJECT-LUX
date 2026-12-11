#include "Framework/LuxDeathmatchGameMode.h"

#include "GameFramework/PlayerState.h"
#include "Player/LuxCharacter.h"
#include "TimerManager.h"
#include "Weapons/LuxRevolver.h"

bool ALuxDeathmatchGameMode::ShouldSpawnAtStartSpot(AController* Player)
{
	return false;
}

void ALuxDeathmatchGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	Super::FinishRestartPlayer(NewPlayer, StartRotation);

	if (ALuxCharacter* Character = Cast<ALuxCharacter>(NewPlayer->GetPawn()))
	{
		Character->OnDied.AddUObject(this, &ThisClass::HandleCharacterDied);
		TWeakObjectPtr<ALuxCharacter> WeakCharacter = Character;
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [WeakCharacter]()
		{
			ALuxCharacter* SpawnedCharacter = WeakCharacter.Get();
			if (SpawnedCharacter && SpawnedCharacter->GetEquippedRevolver())
			{
				ALuxRevolver* Revolver = SpawnedCharacter->GetEquippedRevolver();
				for (int32 Index = 0; Index < 3; ++Index)
				{
					const int32 ChamberIndex = (Revolver->GetCurrentChamberIndex() + Index) % ALuxRevolver::ChamberCount;
					Revolver->SetChamberRoundTypeForDevelopment(ChamberIndex, ELuxRevolverRoundType::Live);
				}
			}
		}));
	}
}

void ALuxDeathmatchGameMode::HandleCharacterDied(ALuxCharacter* Character, AController* Killer)
{
	AController* Victim = Character->GetController();
	if (Killer && Killer != Victim && Killer->PlayerState)
	{
		Killer->PlayerState->SetScore(Killer->PlayerState->GetScore() + 1.0f);
	}

	TWeakObjectPtr<AController> WeakVictim = Victim;
	TWeakObjectPtr<ALuxCharacter> WeakCharacter = Character;
	FTimerHandle RespawnTimer;
	GetWorldTimerManager().SetTimer(RespawnTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakVictim, WeakCharacter]()
	{
		AController* Controller = WeakVictim.Get();
		ALuxCharacter* OldCharacter = WeakCharacter.Get();
		if (Controller && OldCharacter && Controller->GetPawn() == OldCharacter)
		{
			Controller->UnPossess();
			OldCharacter->Destroy();
			RestartPlayer(Controller);
		}
		else if (OldCharacter)
		{
			OldCharacter->Destroy();
		}
	}), 3.0f, false);
}
