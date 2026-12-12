#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "LuxGameInstance.generated.h"

class USoundClass;
class USoundMix;

UCLASS(Config = GameUserSettings)
class PROJECT_LUX_API ULuxGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void OnWorldChanged(UWorld* OldWorld, UWorld* NewWorld) override;
	virtual void Shutdown() override;

	void ApplySoundMix();
	USoundClass* GetVoiceClass() const { return VoiceClass; }
	void ApplyDisplayPreferences() const;
	void RequestSave();
	float GetPlayerVolume(const FString& Id) const;
	void SetPlayerVolume(const FString& Id, float Volume);

	UPROPERTY(Config) float MouseSensitivity = 1.0f;
	UPROPERTY(Config) float AimSensitivity = 1.0f;
	UPROPERTY(Config) bool bToggleAim = false;
	UPROPERTY(Config) bool bToggleCrouch = false;

	UPROPERTY(Config) float MasterVolume = 1.0f;
	UPROPERTY(Config) float MusicVolume = 0.8f;
	UPROPERTY(Config) float EffectsVolume = 1.0f;
	UPROPERTY(Config) float VoiceVolume = 1.0f;
	UPROPERTY(Config) FString MicrophoneDevice;
	UPROPERTY(Config) bool bMicrophoneMuted = false;
	UPROPERTY(Config) float MicrophoneGain = 1.0f;

	UPROPERTY(Config) float Brightness = 0.5f;
	UPROPERTY(Config) bool bMotionBlur = true;
	UPROPERTY(Config) bool bSubtitles = true;

private:
	void SavePreferences();
	FTimerHandle SaveTimer;
	UPROPERTY(Transient) TObjectPtr<USoundMix> UserMix;
	UPROPERTY(Transient) TObjectPtr<USoundClass> VoiceClass;
	UPROPERTY(Config) TMap<FString, float> PlayerVolumes;
};
