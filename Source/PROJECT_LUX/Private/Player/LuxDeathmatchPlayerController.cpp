#include "Player/LuxDeathmatchPlayerController.h"

#include "UI/LuxDeathmatchScoreboard.h"

void ALuxDeathmatchPlayerController::BeginPlayingState()
{
	Super::BeginPlayingState();
	if (IsLocalController() && ScoreboardClass && !Scoreboard)
	{
		Scoreboard = CreateWidget<ULuxDeathmatchScoreboard>(this, ScoreboardClass);
		Scoreboard->AddToViewport();
	}
}

void ALuxDeathmatchPlayerController::ClientStartRespawn_Implementation(double Deadline, int32 Duration)
{
	if (Scoreboard)
	{
		Scoreboard->StartRespawn(Deadline, Duration);
	}
}
