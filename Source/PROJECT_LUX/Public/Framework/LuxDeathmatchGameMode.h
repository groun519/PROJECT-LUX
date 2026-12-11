#pragma once

#include "CoreMinimal.h"
#include "Framework/LuxGameMode.h"
#include "LuxDeathmatchGameMode.generated.h"

class ALuxCharacter;

// Rules for the temporary combat test map.
UCLASS()
class PROJECT_LUX_API ALuxDeathmatchGameMode : public ALuxGameMode
{
	GENERATED_BODY()

protected:
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override;

private:
	void HandleCharacterDied(ALuxCharacter* Character, AController* Killer);
};
