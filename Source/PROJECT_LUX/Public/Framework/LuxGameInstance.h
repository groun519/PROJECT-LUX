#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "LuxGameInstance.generated.h"

UCLASS(Config = GameUserSettings)
class PROJECT_LUX_API ULuxGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;
	float GetMouseSensitivity() const { return MouseSensitivity; }
	float GetAimSensitivity() const { return AimSensitivity; }
	void SetMouseSensitivity(float Value);
	void SetAimSensitivity(float Value);

private:
	void SaveSensitivity();
	FTimerHandle SensitivitySaveTimer;

	UPROPERTY(Config)
	float MouseSensitivity = 1.0f;

	UPROPERTY(Config)
	float AimSensitivity = 1.0f;
};
