#pragma once

#include "CoreMinimal.h"
#include "Framework/LuxGameState.h"
#include "LuxDeathmatchGameState.generated.h"

USTRUCT()
struct FLuxStanding
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() int32 Score = 0;
};

UCLASS()
class PROJECT_LUX_API ALuxDeathmatchGameState : public ALuxGameState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool HasMatchEnded() const override { return !FinalStandings.IsEmpty(); }

	TArray<FLuxStanding> GetStandings() const;
	void FinishMatch();

	UPROPERTY(Replicated)
	int32 ScoreLimit = 0;

private:
	// Freeze the table before anyone can leave the result screen.
	UPROPERTY(Replicated)
	TArray<FLuxStanding> FinalStandings;
};
