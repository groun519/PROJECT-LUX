#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ComboBoxString.h"
#include "LuxSettingsWidget.generated.h"

class UButton;
class UCanvasPanel;
class UEnhancedInputUserSettings;
class ULuxGameInstance;
class USlider;
class UTextBlock;
class UWidgetSwitcher;
struct FGameplayTagContainer;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

private:
	void SelectPage(int32 PageIndex);
	void OnVisibilityChange(ESlateVisibility InVisibility);
	UFUNCTION() void ShowDisplay();
	UFUNCTION() void ShowAudio();
	UFUNCTION() void ShowControls();
	UFUNCTION() void ShowGame();
	UFUNCTION() void ShowVoice();
	UFUNCTION() void CloseSettings();

	void RefreshOptions();
	void SetChoices(UComboBoxString* Combo, const TArray<FText>& Options, int32 Selected);
	void BindSlider(USlider* Slider, float Value);
	void OnSliderChanged(UObject* Sender, UE::FieldNotification::FFieldId Field);
	void UpdatePercentage(USlider* Slider, float Value);
	UFUNCTION() void OnGameChanged(FString Item, ESelectInfo::Type Type);
	UFUNCTION() void OnLanguageChanged(FString Item, ESelectInfo::Type Type);

	void RefreshResolution();
	void OnDisplayChanged(UObject* Sender, UE::FieldNotification::FFieldId Field);
	void UpdateCountdown();
	void EndPreview();
	UFUNCTION() void KeepDisplay();
	UFUNCTION() void RevertDisplay();

	void RefreshVoice();
	void UpdateVoiceList(UComboBoxString* Combo, TArray<TPair<FString, FString>>& Current, TArray<TPair<FString, FString>> Items, const FString& Selected);
	void RefreshPlayerVolume();
	UFUNCTION() void OnPlayerChanged(FString Item, ESelectInfo::Type Type);
	UFUNCTION() void OnMicrophoneChanged(FString Item, ESelectInfo::Type Type);
	UFUNCTION() void OnMuteChanged(FString Item, ESelectInfo::Type Type);

	void RefreshKeyBindings();
	void OnKeyBindingChanged(UObject* Sender, UE::FieldNotification::FFieldId Field);
	void SaveKeyBindings(const FGameplayTagContainer& Failure);
	UFUNCTION() void ResetKeyBindings();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidgetSwitcher> SettingsPages;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> DisplayButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> AudioButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ControlsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> GameButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> VoiceButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> WindowMode;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> Resolution;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> FrameLimit;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> VerticalSync;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> Quality;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> MotionBlur;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> Brightness;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> KeepDisplayButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RevertDisplayButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> DisplayCountdown;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> MasterVolume;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> MusicVolume;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> EffectsVolume;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> VoiceVolume;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> MicrophoneDevice;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> MicrophoneMute;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> MicrophoneGain;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> VoicePlayer;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> PlayerVolume;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> VoiceHint;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> Subtitles;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> Language;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> CrouchMode;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UComboBoxString> AimMode;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> MouseSensitivity;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> AimSensitivity;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UCanvasPanel> ControlsPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResetDefaultsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> BindingStatus;

	UPROPERTY(Transient) TObjectPtr<UEnhancedInputUserSettings> InputSettings;
	UPROPERTY(Transient) TObjectPtr<ULuxGameInstance> Preferences;
	bool bRefreshing = false;
	TArray<FIntPoint> Resolutions;
	TArray<TPair<FString, FString>> Microphones;
	TArray<TPair<FString, FString>> Players;
	FTimerHandle VoiceRefreshTimer;
	FTimerHandle DisplayTimer;
	int32 SecondsLeft = 0;
};
