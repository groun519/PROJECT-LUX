#include "Player/LuxDeathmatchPlayerController.h"

#include "Blueprint/UserWidget.h"

void ALuxDeathmatchPlayerController::BeginPlayingState()
{
	Super::BeginPlayingState();
	if (IsLocalController() && ScoreboardClass && !Scoreboard)
	{
		Scoreboard = CreateWidget<UUserWidget>(this, ScoreboardClass);
		Scoreboard->AddToViewport();
	}
}
