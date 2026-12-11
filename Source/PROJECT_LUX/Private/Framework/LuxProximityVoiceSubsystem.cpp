#include "Framework/LuxProximityVoiceSubsystem.h"

#include "Components/AudioComponent.h"
#include "Framework/LuxDeathmatchGameMode.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "IOnlineSubsystemEOS.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Misc/ScopeLock.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "VoiceChat.h"

bool ULuxProximityVoiceSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId ULuxProximityVoiceSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(ULuxProximityVoiceSubsystem, STATGROUP_Tickables);
}

IVoiceChatUser* ULuxProximityVoiceSubsystem::GetCurrentVoiceUser() const
{
	IOnlineSubsystem* Online = Online::GetSubsystem(GetWorld());
	if (!Online || Online->GetSubsystemName() != EOS_SUBSYSTEM)
	{
		return nullptr;
	}

	const IOnlineIdentityPtr Identity = Online->GetIdentityInterface();
	const FUniqueNetIdPtr LocalId = Identity.IsValid() && Identity->GetLoginStatus(0) == ELoginStatus::LoggedIn
		? Identity->GetUniquePlayerId(0) : nullptr;
	if (!LocalId.IsValid())
	{
		return nullptr;
	}
	return static_cast<IOnlineSubsystemEOS*>(Online)->GetVoiceChatUserInterface(*LocalId);
}

void ULuxProximityVoiceSubsystem::BindVoice()
{
	VoiceUser = GetCurrentVoiceUser();
	if (VoiceUser)
	{
		UnmixedHandle = VoiceUser->RegisterOnVoiceChatBeforeRecvUnmixedAudioRenderedDelegate(
			FOnVoiceChatBeforeRecvAudioRenderedDelegate::FDelegate::CreateUObject(this, &ThisClass::OnUnmixedAudio));
		MixedHandle = VoiceUser->RegisterOnVoiceChatBeforeRecvMixedAudioRenderedDelegate(
			FOnVoiceChatBeforeRecvAudioRenderedDelegate::FDelegate::CreateUObject(this, &ThisClass::OnMixedAudio));
	}
}

void ULuxProximityVoiceSubsystem::Tick(float DeltaTime)
{
	if (VoiceUser && GetCurrentVoiceUser() != VoiceUser)
	{
		VoiceUser = nullptr;
		UnmixedHandle.Reset();
		MixedHandle.Reset();
		{
			FScopeLock Lock(&AudioLock);
			PendingFrames.Reset();
		}
		ClearSpeakers();
	}
	if (!VoiceUser)
	{
		BindVoice();
	}

	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const bool bIsDeathmatch = GameState && GameState->GameModeClass && GameState->GameModeClass->IsChildOf(ALuxDeathmatchGameMode::StaticClass());
	TArray<FLuxVoiceFrame> Frames;
	{
		FScopeLock Lock(&AudioLock);
		bUseProximity = bIsDeathmatch;
		// Until the game mode is known, do not play unattenuated lobby voice.
		bMuteMixedAudio = bIsDeathmatch || !GameState || !GameState->GameModeClass;
		Swap(Frames, PendingFrames);
	}
	if (!bIsDeathmatch)
	{
		ClearSpeakers();
		return;
	}
	for (auto It = Speakers.CreateIterator(); It; ++It)
	{
		if (!IsValid(It.Value()))
		{
			It.RemoveCurrent();
		}
	}

	for (const FLuxVoiceFrame& Frame : Frames)
	{
		PlayFrame(Frame);
	}
}

void ULuxProximityVoiceSubsystem::OnUnmixedAudio(TArrayView<int16> Samples, int32 SampleRate, int32 Channels, bool bIsSilence, const FString& ChannelName, const FString& PlayerId)
{
	FScopeLock Lock(&AudioLock);
	if (!bUseProximity || PlayerId.IsEmpty() || Channels < 1 || SampleRate <= 0 || PendingFrames.Num() >= 60)
	{
		return;
	}
	FLuxVoiceFrame& Frame = PendingFrames.AddDefaulted_GetRef();
	Frame.PlayerId = PlayerId;
	Frame.SampleRate = SampleRate;
	Frame.Channels = Channels;
	Frame.Samples.Append(Samples.GetData(), Samples.Num());
}

void ULuxProximityVoiceSubsystem::OnMixedAudio(TArrayView<int16> Samples, int32 SampleRate, int32 Channels, bool bIsSilence, const FString& ChannelName, const FString& PlayerId)
{
	FScopeLock Lock(&AudioLock);
	if (bMuteMixedAudio)
	{
		// The test currently has one lobby channel. Private channels need separate routing.
		FMemory::Memzero(Samples.GetData(), Samples.Num() * sizeof(int16));
	}
}

void ULuxProximityVoiceSubsystem::PlayFrame(const FLuxVoiceFrame& Frame)
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	APawn* SpeakerPawn = nullptr;
	for (const APlayerState* Player : GameState->PlayerArray)
	{
		if (!Player || !Player->GetUniqueId().IsValid())
		{
			continue;
		}
		FString EpicId;
		FString ProductId;
		Player->GetUniqueId()->ToString().Split(TEXT("|"), &EpicId, &ProductId);
		if (ProductId == Frame.PlayerId)
		{
			SpeakerPawn = Player->GetPawn();
			break;
		}
	}
	if (!SpeakerPawn || SpeakerPawn->IsLocallyControlled())
	{
		return;
	}

	UAudioComponent* Audio = Speakers.FindRef(Frame.PlayerId);
	if (!IsValid(Audio))
	{
		Speakers.Remove(Frame.PlayerId);
		Audio = nullptr;
	}
	USoundWaveProcedural* Wave = Audio ? Cast<USoundWaveProcedural>(Audio->Sound) : nullptr;
	if (Audio && (Audio->GetAttachParent() != SpeakerPawn->GetRootComponent()
		|| !Wave || Wave->GetSampleRateForCurrentPlatform() != Frame.SampleRate))
	{
		Audio->DestroyComponent();
		Speakers.Remove(Frame.PlayerId);
		Audio = nullptr;
		Wave = nullptr;
	}
	if (!Audio)
	{
		Audio = NewObject<UAudioComponent>(SpeakerPawn);
		Audio->bAutoActivate = false;
		Audio->bAutoDestroy = false;
		Audio->bOverrideAttenuation = true;
		Audio->AttenuationOverrides.bAttenuate = true;
		Audio->AttenuationOverrides.bSpatialize = true;
		// Initial test range: full volume within 3 m, fading out by 15 m.
		Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(300.0f);
		Audio->AttenuationOverrides.FalloffDistance = 1200.0f;
		Audio->SetupAttachment(SpeakerPawn->GetRootComponent());
		Audio->SetRelativeLocation(FVector(0.0f, 0.0f, SpeakerPawn->BaseEyeHeight));
		Audio->RegisterComponent();
		Wave = NewObject<USoundWaveProcedural>(Audio);
		Wave->SetSampleRate(Frame.SampleRate);
		Wave->NumChannels = 1;
		Wave->Duration = INDEFINITELY_LOOPING_DURATION;
		Audio->SetSound(Wave);
		Speakers.Add(Frame.PlayerId, Audio);
	}

	TArray<int16> Mono;
	Mono.Reserve(Frame.Samples.Num() / Frame.Channels);
	for (int32 Index = 0; Index + Frame.Channels <= Frame.Samples.Num(); Index += Frame.Channels)
	{
		int32 Sum = 0;
		for (int32 Channel = 0; Channel < Frame.Channels; ++Channel)
		{
			Sum += Frame.Samples[Index + Channel];
		}
		Mono.Add(static_cast<int16>(Sum / Frame.Channels));
	}
	if (Wave->GetAvailableAudioByteCount() > Frame.SampleRate * static_cast<int32>(sizeof(int16)) / 2)
	{
		Wave->ResetAudio();
	}
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Mono.GetData()), Mono.Num() * sizeof(int16));
	if (!Audio->IsPlaying())
	{
		Audio->Play();
	}
}

void ULuxProximityVoiceSubsystem::ClearSpeakers()
{
	for (const TPair<FString, TObjectPtr<UAudioComponent>>& Entry : Speakers)
	{
		if (IsValid(Entry.Value))
		{
			Entry.Value->DestroyComponent();
		}
	}
	Speakers.Empty();
}

void ULuxProximityVoiceSubsystem::Deinitialize()
{
	if (VoiceUser && GetCurrentVoiceUser() == VoiceUser)
	{
		VoiceUser->UnregisterOnVoiceChatBeforeRecvUnmixedAudioRenderedDelegate(UnmixedHandle);
		VoiceUser->UnregisterOnVoiceChatBeforeRecvMixedAudioRenderedDelegate(MixedHandle);
	}
	VoiceUser = nullptr;
	ClearSpeakers();
	Super::Deinitialize();
}
