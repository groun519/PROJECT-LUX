#include "UI/LuxDeathmatchScoreboard.h"

#include "Components/TextBlock.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

void ULuxDeathmatchScoreboard::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	RefreshTime -= DeltaTime;
	if (RefreshTime > 0.0f)
	{
		return;
	}
	RefreshTime = 0.25f;

	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState)
	{
		return;
	}

	TArray<TObjectPtr<APlayerState>> Players = GameState->PlayerArray;
	Players.Sort([](const APlayerState& A, const APlayerState& B)
	{
		return A.GetScore() > B.GetScore();
	});

	FString Text;
	for (const APlayerState* Player : Players)
	{
		if (!Text.IsEmpty())
		{
			Text += TEXT("\n");
		}
		Text += FString::Printf(TEXT("%s   %d"), *Player->GetPlayerName(), FMath::RoundToInt(Player->GetScore()));
	}
	Scores->SetText(FText::FromString(Text));
}
