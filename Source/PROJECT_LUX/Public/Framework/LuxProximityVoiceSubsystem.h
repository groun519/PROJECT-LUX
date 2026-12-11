#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LuxProximityVoiceSubsystem.generated.h"

class UAudioComponent;
class IVoiceChatUser;

struct FLuxVoiceFrame
{
	FString PlayerId;
	TArray<int16> Samples;
	int32 SampleRate = 0;
	int32 Channels = 0;
};

UCLASS()
class PROJECT_LUX_API ULuxProximityVoiceSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
	IVoiceChatUser* GetCurrentVoiceUser() const;
	void BindVoice();
	void OnUnmixedAudio(TArrayView<int16> Samples, int32 SampleRate, int32 Channels, bool bIsSilence, const FString& ChannelName, const FString& PlayerId);
	void OnMixedAudio(TArrayView<int16> Samples, int32 SampleRate, int32 Channels, bool bIsSilence, const FString& ChannelName, const FString& PlayerId);
	void PlayFrame(const FLuxVoiceFrame& Frame);
	void ClearSpeakers();

	IVoiceChatUser* VoiceUser = nullptr;
	FDelegateHandle UnmixedHandle;
	FDelegateHandle MixedHandle;
	FCriticalSection AudioLock;
	TArray<FLuxVoiceFrame> PendingFrames;
	bool bUseProximity = false;
	bool bMuteMixedAudio = true;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UAudioComponent>> Speakers;
};
