#pragma once

#include "CoreMinimal.h"
#include "Player/LuxPlayerController.h"
#include "LuxDeathmatchPlayerController.generated.h"

class ULuxDeathmatchScoreboard;

UCLASS()
class PROJECT_LUX_API ALuxDeathmatchPlayerController : public ALuxPlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlayingState() override;

	UFUNCTION(Client, Reliable)
	void ClientStartRespawn(double Deadline, int32 Duration);

private:
	UPROPERTY(EditDefaultsOnly, Category = "Deathmatch")
	TSubclassOf<ULuxDeathmatchScoreboard> ScoreboardClass;

	UPROPERTY(Transient)
	TObjectPtr<ULuxDeathmatchScoreboard> Scoreboard;
};
