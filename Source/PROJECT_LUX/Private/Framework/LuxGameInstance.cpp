#include "Framework/LuxGameInstance.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "TimerManager.h"

void ULuxGameInstance::Init()
{
	Super::Init();
	const FString Language = UKismetInternationalizationLibrary::GetCurrentLanguage();
	if (!Language.StartsWith(TEXT("ko")) && !Language.StartsWith(TEXT("en")))
	{
		UKismetInternationalizationLibrary::SetCurrentLanguageAndLocale(TEXT("ko"), false);
	}
}

void ULuxGameInstance::Shutdown()
{
	if (GetTimerManager().IsTimerActive(SensitivitySaveTimer))
	{
		SaveSensitivity();
	}
	Super::Shutdown();
}

void ULuxGameInstance::SetMouseSensitivity(float Value)
{
	MouseSensitivity = FMath::Clamp(Value, 0.1f, 3.0f);
	GetTimerManager().SetTimer(SensitivitySaveTimer, this, &ThisClass::SaveSensitivity, 0.25f, false);
}

void ULuxGameInstance::SetAimSensitivity(float Value)
{
	AimSensitivity = FMath::Clamp(Value, 0.1f, 3.0f);
	GetTimerManager().SetTimer(SensitivitySaveTimer, this, &ThisClass::SaveSensitivity, 0.25f, false);
}

void ULuxGameInstance::SaveSensitivity()
{
	SaveConfig(CPF_Config, *GGameUserSettingsIni);
}
