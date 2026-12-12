#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Framework/LuxSessionSubsystem.h"
#include "LuxRoomOptions.generated.h"

class UComboBoxString;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxRoomOptions : public UUserWidget
{
	GENERATED_BODY()

public:
	void LoadOptions(bool bInMatch);
	FLuxDeathmatchSettings ReadOptions() const;
	bool AllowsJoin() const;

private:
	UPROPERTY(EditDefaultsOnly, Category = "Maps") TSoftObjectPtr<UWorld> Small;
	UPROPERTY(EditDefaultsOnly, Category = "Maps") TSoftObjectPtr<UWorld> Medium;
	UPROPERTY(EditDefaultsOnly, Category = "Maps") TSoftObjectPtr<UWorld> Large;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> Mode;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> Join;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> MapChoice;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> Limit;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> Respawn;
};
