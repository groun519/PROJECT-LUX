#include "Player/LuxPlayerState.h"

FString ALuxPlayerState::GetVoiceId() const
{
	if (!GetUniqueId().IsValid())
	{
		return {};
	}
	// EOS player IDs contain EpicId|ProductUserId. Voice callbacks use only the latter.
	const FString Id = GetUniqueId()->ToString();
	FString ProductId;
	return Id.Split(TEXT("|"), nullptr, &ProductId) ? ProductId : Id;
}
