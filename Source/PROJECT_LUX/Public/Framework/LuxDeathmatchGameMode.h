#pragma once

#include "CoreMinimal.h"
#include "Framework/LuxGameMode.h"
#include "LuxDeathmatchGameMode.generated.h"

class ALuxCharacter;

UCLASS()
class PROJECT_LUX_API ALuxDeathmatchGameMode : public ALuxGameMode
{
	GENERATED_BODY()

public:
	ALuxDeathmatchGameMode();
	virtual void InitGameState() override;
	virtual bool HasMatchEnded() const override;

protected:
	virtual FString InitNewPlayer(APlayerController* Player, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal) override;
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override;

private:
	void HandleCharacterDied(ALuxCharacter* Character, AController* Killer);
	void FinishMatch();
	void Respawn(TWeakObjectPtr<AController> Victim, TWeakObjectPtr<ALuxCharacter> OldCharacter);
};
