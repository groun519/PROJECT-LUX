#include "Framework/LuxGameMode.h"

#include "Framework/LuxGameState.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Player/LuxPlayerController.h"
#include "Player/LuxPlayerState.h"

ALuxGameMode::ALuxGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ALuxPlayerController::StaticClass();
	PlayerStateClass = ALuxPlayerState::StaticClass();
	GameStateClass = ALuxGameState::StaticClass();
}

void ALuxGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	Super::FinishRestartPlayer(NewPlayer, StartRotation);
	if (APawn* Pawn = NewPlayer->GetPawn())
	{
		Pawn->SetCanBeDamaged(bPlayersCanBeDamaged);
	}
}
