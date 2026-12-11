#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LuxGameMode.generated.h"

UCLASS()
class PROJECT_LUX_API ALuxGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALuxGameMode();

protected:
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;

	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	bool bPlayersCanBeDamaged = true;
};
