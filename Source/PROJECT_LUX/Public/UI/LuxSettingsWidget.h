#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ComboBoxString.h"
#include "LuxSettingsWidget.generated.h"

class UButton;
class UCanvasPanel;
class UEnhancedInputUserSettings;
class UTextBlock;
class UWidgetSwitcher;
struct FGameplayTagContainer;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	void SelectPage(int32 PageIndex);
	void UpdateOptionLanguage(bool bEnglish);
	void RefreshKeyBindings();
	void OnKeyBindingChanged(UObject* Sender, UE::FieldNotification::FFieldId Field);
	void SaveKeyBindings(const FGameplayTagContainer& Failure);
	UFUNCTION() void ResetKeyBindings();
	UFUNCTION() void ShowDisplay();
	UFUNCTION() void ShowAudio();
	UFUNCTION() void ShowControls();
	UFUNCTION() void ShowGame();
	UFUNCTION() void CloseSettings();
	UFUNCTION() void OnMouseSensitivityChanged(float Value);
	UFUNCTION() void OnAimSensitivityChanged(float Value);
	UFUNCTION() void OnLanguageChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidgetSwitcher> SettingsPages;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> DisplayButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AudioButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ControlsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GameButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UCanvasPanel> ControlsPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResetDefaultsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BindingStatus;

	UPROPERTY(Transient) TObjectPtr<UEnhancedInputUserSettings> InputSettings;
	bool bRefreshingKeys = false;
};
