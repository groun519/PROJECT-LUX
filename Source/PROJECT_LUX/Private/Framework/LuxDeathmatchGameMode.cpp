#include "Framework/LuxDeathmatchGameMode.h"

#include "EngineUtils.h"
#include "Environment/LuxExplosiveCanister.h"
#include "Framework/LuxDeathmatchGameState.h"
#include "Framework/LuxSessionSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/LuxCharacter.h"
#include "Player/LuxDeathmatchPlayerController.h"
#include "TimerManager.h"
#include "Weapons/LuxRevolver.h"

ALuxDeathmatchGameMode::ALuxDeathmatchGameMode()
{
	GameStateClass = ALuxDeathmatchGameState::StaticClass();
}

void ALuxDeathmatchGameMode::InitGameState()
{
	Super::InitGameState();
	GetGameState<ALuxDeathmatchGameState>()->ScoreLimit = GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>()->Deathmatch.ScoreLimit;
}

bool ALuxDeathmatchGameMode::HasMatchEnded() const
{
	return GameState && GameState->HasMatchEnded();
}

FString ALuxDeathmatchGameMode::InitNewPlayer(APlayerController* Player, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	if (HasMatchEnded() || (!Player->IsLocalController() && !GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>()->bAllowJoinInProgress))
	{
		return TEXT("MatchClosed");
	}
	return Super::InitNewPlayer(Player, UniqueId, Options, Portal);
}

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
	if (HasMatchEnded())
	{
		return;
	}
	AController* Victim = Character->GetController();
	if (Killer && Killer != Victim && Killer->PlayerState)
	{
		Killer->PlayerState->SetScore(Killer->PlayerState->GetScore() + 1.0f);
		const int32 Limit = GetGameState<ALuxDeathmatchGameState>()->ScoreLimit;
		if (Limit > 0 && Killer->PlayerState->GetScore() >= Limit)
		{
			FinishMatch();
			return;
		}
	}

	const int32 Delay = GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>()->Deathmatch.RespawnSeconds;
	if (ALuxDeathmatchPlayerController* Player = Cast<ALuxDeathmatchPlayerController>(Victim))
	{
		Player->ClientStartRespawn(GameState->GetServerWorldTimeSeconds() + Delay, Delay);
	}
	FTimerHandle RespawnTimer;
	GetWorldTimerManager().SetTimer(RespawnTimer, FTimerDelegate::CreateUObject(this, &ThisClass::Respawn,
		TWeakObjectPtr<AController>(Victim), TWeakObjectPtr<ALuxCharacter>(Character)), Delay, false);
}

void ALuxDeathmatchGameMode::Respawn(TWeakObjectPtr<AController> Victim, TWeakObjectPtr<ALuxCharacter> OldCharacter)
{
	if (!OldCharacter.IsValid() || HasMatchEnded())
	{
		return;
	}
	const bool bRestart = Victim.IsValid() && Victim->GetPawn() == OldCharacter.Get();
	if (bRestart)
	{
		Victim->UnPossess();
	}
	OldCharacter->Destroy();
	if (bRestart)
	{
		RestartPlayer(Victim.Get());
	}
}

void ALuxDeathmatchGameMode::FinishMatch()
{
	GetGameState<ALuxDeathmatchGameState>()->FinishMatch();
	GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>()->SetRoomOpen(false);
	GetWorldTimerManager().ClearAllTimersForObject(this);
	for (TActorIterator<ALuxCharacter> It(GetWorld()); It; ++It)
	{
		It->SetCanBeDamaged(false);
		if (!It->IsDead())
		{
			It->GetCharacterMovement()->DisableMovement();
		}
	}
	for (TActorIterator<ALuxExplosiveCanister> It(GetWorld()); It; ++It)
	{
		It->SetCanBeDamaged(false);
		GetWorldTimerManager().ClearAllTimersForObject(*It);
	}
}
