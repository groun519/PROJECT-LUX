#include "Framework/LuxGameInstance.h"

#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "TimerManager.h"

void ULuxGameInstance::Init()
{
	Super::Init();
	const FString Language = UKismetInternationalizationLibrary::GetCurrentLanguage();
	if (!Language.StartsWith(TEXT("ko")) && !Language.StartsWith(TEXT("en")))
	{
		UKismetInternationalizationLibrary::SetCurrentLanguageAndLocale(TEXT("ko"), false);
	}

	MouseSensitivity = FMath::Clamp(MouseSensitivity, 0.1f, 3.0f);
	AimSensitivity = FMath::Clamp(AimSensitivity, 0.1f, 3.0f);
	MasterVolume = FMath::Clamp(MasterVolume, 0.0f, 1.0f);
	MusicVolume = FMath::Clamp(MusicVolume, 0.0f, 1.0f);
	EffectsVolume = FMath::Clamp(EffectsVolume, 0.0f, 1.0f);
	VoiceVolume = FMath::Clamp(VoiceVolume, 0.0f, 1.0f);
	MicrophoneGain = FMath::Clamp(MicrophoneGain, 0.0f, 2.0f);
	Brightness = FMath::Clamp(Brightness, 0.0f, 1.0f);
	ApplyDisplayPreferences();
}

void ULuxGameInstance::OnWorldChanged(UWorld* OldWorld, UWorld* NewWorld)
{
	Super::OnWorldChanged(OldWorld, NewWorld);
	if (NewWorld && NewWorld->IsGameWorld())
	{
		ApplySoundMix();
	}
}

void ULuxGameInstance::ApplySoundMix()
{
	const UAudioSettings* Audio = GetDefault<UAudioSettings>();
	USoundClass* Effects = Audio->GetDefaultSoundClass();
	if (!Effects)
	{
		return;
	}
	if (!UserMix)
	{
		UserMix = NewObject<USoundMix>(this);
		VoiceClass = Cast<USoundClass>(Audio->VoiPSoundClass.TryLoad());
	}
	// The engine's Master class does not enumerate these classes as children.
	UGameplayStatics::SetBaseSoundMix(this, UserMix);
	UGameplayStatics::SetSoundMixClassOverride(this, UserMix, Effects->ParentClass, MasterVolume, 1.f, 0.04f, false);
	UGameplayStatics::SetSoundMixClassOverride(this, UserMix, Effects, MasterVolume * EffectsVolume, 1.f, 0.04f);
	UGameplayStatics::SetSoundMixClassOverride(this, UserMix, Audio->GetDefaultMediaSoundClass(), MasterVolume * MusicVolume, 1.f, 0.04f);
	UGameplayStatics::SetSoundMixClassOverride(this, UserMix, VoiceClass, MasterVolume * VoiceVolume, 1.f, 0.04f);
}

void ULuxGameInstance::ApplyDisplayPreferences() const
{
	if (!GIsEditor && GEngine)
	{
		GEngine->DisplayGamma = 1.7f + Brightness;
		UGameplayStatics::SetSubtitlesEnabled(bSubtitles);
		IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlur.Amount"))->Set(bMotionBlur ? -1.f : 0.f, ECVF_SetByGameSetting);
	}
}

float ULuxGameInstance::GetPlayerVolume(const FString& Id) const
{
	const float* Value = PlayerVolumes.Find(Id);
	return Value ? FMath::Clamp(*Value, 0.f, 2.f) : 1.f;
}

void ULuxGameInstance::SetPlayerVolume(const FString& Id, float Volume)
{
	if (FMath::IsNearlyEqual(Volume, 1.f))
	{
		PlayerVolumes.Remove(Id);
	}
	else
	{
		PlayerVolumes.Add(Id, FMath::Clamp(Volume, 0.f, 2.f));
	}
	RequestSave();
}

void ULuxGameInstance::RequestSave()
{
	GetTimerManager().SetTimer(SaveTimer, this, &ThisClass::SavePreferences, 0.25f, false);
}

void ULuxGameInstance::SavePreferences()
{
	SaveConfig(CPF_Config, *GGameUserSettingsIni);
}

void ULuxGameInstance::Shutdown()
{
	if (GetTimerManager().IsTimerActive(SaveTimer))
	{
		SavePreferences();
	}
	Super::Shutdown();
}
