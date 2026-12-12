#include "UI/LuxDeathmatchScoreboard.h"

#include "Components/TextBlock.h"
#include "Framework/LuxDeathmatchGameState.h"
#include "Player/LuxPlayerController.h"
#include "Rendering/DrawElements.h"

void ULuxDeathmatchScoreboard::StartRespawn(double Deadline, int32 Duration)
{
	RespawnAt = Deadline;
	RespawnDuration = Duration;
}

void ULuxDeathmatchScoreboard::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const auto* State = GetWorld()->GetGameState<ALuxDeathmatchGameState>();
	if (!State)
	{
		return;
	}
	if (State->HasMatchEnded())
	{
		SetVisibility(ESlateVisibility::Collapsed);
		GetOwningPlayer<ALuxPlayerController>()->ShowMatchResult();
		return;
	}

	if (RespawnAt > 0.0)
	{
		const int32 PreviousSecond = FMath::CeilToInt(Remaining);
		Remaining = FMath::Clamp<float>(RespawnAt - State->GetServerWorldTimeSeconds(), 0.0f, RespawnDuration);
		if (Remaining > 0.0f)
		{
			const int32 Second = FMath::CeilToInt(Remaining);
			if (Second != PreviousSecond)
			{
				RespawnNumber->SetVisibility(ESlateVisibility::HitTestInvisible);
				RespawnNumber->SetText(FText::AsNumber(Second));
			}
			RespawnNumber->SetRenderOpacity(FMath::Min(1.0f, (RespawnDuration - Remaining) / 0.12f));
		}
		else
		{
			RespawnAt = 0.0;
			RespawnNumber->SetVisibility(ESlateVisibility::Collapsed);
		}
		GetCachedWidget()->Invalidate(EInvalidateWidgetReason::Paint);
	}

	RefreshTime -= DeltaTime;
	if (RefreshTime > 0.0f)
	{
		return;
	}
	RefreshTime = 0.25f;
	Heading->SetText(State->ScoreLimit ? FText::Format(NSLOCTEXT("LuxMenu", "KillLimit", "KILLS   /   {0}"), State->ScoreLimit)
		: NSLOCTEXT("LuxMenu", "Kills", "KILLS"));
	FString Text;
	for (const FLuxStanding& Player : State->GetStandings())
	{
		if (!Text.IsEmpty())
		{
			Text += TEXT("\n");
		}
		Text += FString::Printf(TEXT("%s   %d"), *Player.Name, Player.Score);
	}
	Scores->SetText(FText::FromString(Text));
}

int32 ULuxDeathmatchScoreboard::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	Layer = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	if (Remaining <= 0.0f)
	{
		return Layer;
	}

	const FVector2D Size = Geometry.GetLocalSize();
	const FVector2D Center(Size.X * 0.5, Size.Y - 118.0);
	const float Fraction = Remaining / RespawnDuration;
	const float Alpha = RespawnNumber->GetRenderOpacity();
	TArray<FVector2D> Points;
	const int32 Steps = FMath::CeilToInt(96.0f * Fraction);
	Points.Reserve(Steps + 1);
	for (int32 Index = 0; Index <= Steps; ++Index)
	{
		const double Angle = UE_DOUBLE_TWO_PI * Fraction * Index / Steps;
		Points.Add(Center - FVector2D(FMath::Sin(Angle), FMath::Cos(Angle)) * 44.0);
	}
	const FPaintGeometry Paint = Geometry.ToPaintGeometry();
	FSlateDrawElement::MakeLines(Elements, ++Layer, Paint, Points, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.55f * Alpha), true, 6.0f);
	FSlateDrawElement::MakeLines(Elements, ++Layer, Paint, Points, ESlateDrawEffect::None, FLinearColor(0.57f, 0.82f, 0.76f, Alpha), true, 3.5f);
	return Layer;
}
