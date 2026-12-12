#include "UI/LuxRoomOptions.h"

#include "Components/ComboBoxString.h"
#include "Engine/World.h"

void ULuxRoomOptions::LoadOptions(bool bInMatch)
{
	const auto* Room = GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>();
	const FLuxDeathmatchSettings& Settings = Room->Deathmatch;

	Mode->ClearOptions();
	Mode->AddOption(NSLOCTEXT("LuxMenu", "Deathmatch", "데스매치").ToString());
	Mode->SetSelectedIndex(0);
	Join->ClearOptions();
	Join->AddOption(NSLOCTEXT("LuxMenu", "Allow", "허용").ToString());
	Join->AddOption(NSLOCTEXT("LuxMenu", "Deny", "차단").ToString());
	Join->SetSelectedIndex(Room->bAllowJoinInProgress ? 0 : 1);

	const FString Map = bInMatch ? UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName())
		: Settings.Map.ToSoftObjectPath().GetLongPackageName();
	MapChoice->ClearOptions();
	MapChoice->AddOption(NSLOCTEXT("LuxMenu", "SmallMap", "소형   /   Clinic").ToString());
	MapChoice->AddOption(NSLOCTEXT("LuxMenu", "MediumMap", "중형   /   Transfer").ToString());
	MapChoice->AddOption(NSLOCTEXT("LuxMenu", "LargeMap", "대형   /   Freight").ToString());
	MapChoice->SetSelectedIndex(Map == Small.ToSoftObjectPath().GetLongPackageName() ? 0
		: Map == Large.ToSoftObjectPath().GetLongPackageName() ? 2 : 1);

	Limit->ClearOptions();
	Limit->AddOption(NSLOCTEXT("LuxMenu", "Unlimited", "무제한").ToString());
	for (int32 Score : { 10, 20, 30, 50 })
	{
		Limit->AddOption(FString::FromInt(Score));
	}
	Limit->SetSelectedOption(Settings.ScoreLimit ? FString::FromInt(Settings.ScoreLimit) : Limit->GetOptionAtIndex(0));
	Limit->SetIsEnabled(!bInMatch);
	Respawn->SetSelectedOption(FString::FromInt(Settings.RespawnSeconds));
}

FLuxDeathmatchSettings ULuxRoomOptions::ReadOptions() const
{
	const int32 Index = MapChoice->GetSelectedIndex();
	const int32 Score = Limit->GetSelectedIndex() > 0 ? FCString::Atoi(*Limit->GetSelectedOption()) : 0;
	return {
		Index == 0 ? Small : Index == 2 ? Large : Medium,
		Limit->GetIsEnabled() ? Score : GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>()->Deathmatch.ScoreLimit,
		Respawn->GetSelectedIndex() != INDEX_NONE ? FCString::Atoi(*Respawn->GetSelectedOption()) : 3
	};
}

bool ULuxRoomOptions::AllowsJoin() const
{
	return Join->GetSelectedIndex() == 0;
}
