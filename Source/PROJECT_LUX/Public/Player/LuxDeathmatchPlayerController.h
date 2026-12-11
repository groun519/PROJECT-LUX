#pragma once

#include "CoreMinimal.h"
#include "Player/LuxPlayerController.h"
#include "LuxDeathmatchPlayerController.generated.h"

class UUserWidget;

UCLASS()
class PROJECT_LUX_API ALuxDeathmatchPlayerController : public ALuxPlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlayingState() override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "Deathmatch")
	TSubclassOf<UUserWidget> ScoreboardClass;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> Scoreboard;
};
