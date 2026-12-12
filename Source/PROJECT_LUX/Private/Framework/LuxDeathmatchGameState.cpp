#include "Framework/LuxDeathmatchGameState.h"

#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

void ALuxDeathmatchGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALuxDeathmatchGameState, ScoreLimit);
	DOREPLIFETIME(ALuxDeathmatchGameState, FinalStandings);
}

TArray<FLuxStanding> ALuxDeathmatchGameState::GetStandings() const
{
	if (HasMatchEnded())
	{
		return FinalStandings;
	}

	TArray<FLuxStanding> Standings;
	for (const APlayerState* Player : PlayerArray)
	{
		Standings.Add({ Player->GetPlayerName(), FMath::RoundToInt(Player->GetScore()) });
	}
	Standings.Sort([](const FLuxStanding& A, const FLuxStanding& B)
	{
		return A.Score != B.Score ? A.Score > B.Score : A.Name < B.Name;
	});
	return Standings;
}

void ALuxDeathmatchGameState::FinishMatch()
{
	FinalStandings = GetStandings();
	ForceNetUpdate();
}
