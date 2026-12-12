#include "UI/LuxSettingsWidget.h"

#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/InputKeySelector.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/LuxGameInstance.h"
#include "Framework/LuxProximityVoiceSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/LuxPlayerState.h"
#include "TimerManager.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "VoiceChat.h"

void ULuxSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Preferences = GetGameInstance<ULuxGameInstance>();
	if (!Preferences)
	{
		return;
	}
	OnNativeVisibilityChanged.AddUObject(this, &ThisClass::OnVisibilityChange);
	DisplayButton->OnClicked.AddDynamic(this, &ThisClass::ShowDisplay);
	AudioButton->OnClicked.AddDynamic(this, &ThisClass::ShowAudio);
	ControlsButton->OnClicked.AddDynamic(this, &ThisClass::ShowControls);
	GameButton->OnClicked.AddDynamic(this, &ThisClass::ShowGame);
	VoiceButton->OnClicked.AddDynamic(this, &ThisClass::ShowVoice);
	BackButton->OnClicked.AddDynamic(this, &ThisClass::CloseSettings);
	CloseButton->OnClicked.AddDynamic(this, &ThisClass::CloseSettings);
	ResetDefaultsButton->OnClicked.AddDynamic(this, &ThisClass::ResetKeyBindings);
	KeepDisplayButton->OnClicked.AddDynamic(this, &ThisClass::KeepDisplay);
	RevertDisplayButton->OnClicked.AddDynamic(this, &ThisClass::RevertDisplay);

	if (const auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetOwningLocalPlayer()))
	{
		InputSettings = Input->GetUserSettings();
	}
	for (UWidget* Child : ControlsPage->GetAllChildren())
	{
		if (UInputKeySelector* Selector = Cast<UInputKeySelector>(Child))
		{
			Selector->AddFieldValueChangedDelegate(UInputKeySelector::FFieldNotificationClassDescriptor::SelectedKey,
				FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::OnKeyBindingChanged));
		}
	}
	for (USlider* Slider : { MouseSensitivity.Get(), AimSensitivity.Get() })
	{
		Slider->SetMinValue(0.1f);
		Slider->SetMaxValue(3.f);
	}
	BindSlider(MouseSensitivity, Preferences->MouseSensitivity);
	BindSlider(AimSensitivity, Preferences->AimSensitivity);
	BindSlider(MasterVolume, Preferences->MasterVolume);
	BindSlider(MusicVolume, Preferences->MusicVolume);
	BindSlider(EffectsVolume, Preferences->EffectsVolume);
	BindSlider(VoiceVolume, Preferences->VoiceVolume);
	BindSlider(MicrophoneGain, Preferences->MicrophoneGain);
	BindSlider(Brightness, Preferences->Brightness);
	BindSlider(PlayerVolume, 1.f);

	RefreshOptions();
	for (UComboBoxString* Choice : { WindowMode.Get(), Resolution.Get(), FrameLimit.Get(), VerticalSync.Get(),
		Quality.Get(), MotionBlur.Get() })
	{
		Choice->AddFieldValueChangedDelegate(UComboBoxString::FFieldNotificationClassDescriptor::SelectedOption,
			FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::OnDisplayChanged));
	}
	Language->OnSelectionChanged.AddDynamic(this, &ThisClass::OnLanguageChanged);
	Subtitles->OnSelectionChanged.AddDynamic(this, &ThisClass::OnGameChanged);
	CrouchMode->OnSelectionChanged.AddDynamic(this, &ThisClass::OnGameChanged);
	AimMode->OnSelectionChanged.AddDynamic(this, &ThisClass::OnGameChanged);
	MicrophoneDevice->OnSelectionChanged.AddDynamic(this, &ThisClass::OnMicrophoneChanged);
	MicrophoneMute->OnSelectionChanged.AddDynamic(this, &ThisClass::OnMuteChanged);
	VoicePlayer->OnSelectionChanged.AddDynamic(this, &ThisClass::OnPlayerChanged);
	RefreshPlayerVolume();
	SelectPage(0);
}

void ULuxSettingsWidget::NativeDestruct()
{
	if (GetWorld())
	{
		OnVisibilityChange(ESlateVisibility::Collapsed);
	}
	Super::NativeDestruct();
}

void ULuxSettingsWidget::OnVisibilityChange(ESlateVisibility InVisibility)
{
	if (InVisibility == ESlateVisibility::Collapsed || InVisibility == ESlateVisibility::Hidden)
	{
		RevertDisplay();
		GetWorld()->GetTimerManager().ClearTimer(VoiceRefreshTimer);
	}
	else
	{
		SelectPage(SettingsPages->GetActiveWidgetIndex());
	}
}

void ULuxSettingsWidget::SelectPage(int32 PageIndex)
{
	if (PageIndex != 0)
	{
		RevertDisplay();
	}
	GetWorld()->GetTimerManager().ClearTimer(VoiceRefreshTimer);
	if (PageIndex == 4)
	{
		RefreshVoice();
		GetWorld()->GetTimerManager().SetTimer(VoiceRefreshTimer, this, &ThisClass::RefreshVoice, 1.f, true);
	}
	SettingsPages->SetActiveWidgetIndex(PageIndex);
	const bool bControls = SettingsPages->GetActiveWidget() == ControlsPage;
	ResetDefaultsButton->SetVisibility(bControls ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bControls)
	{
		BindingStatus->SetText(FText::GetEmpty());
		RefreshKeyBindings();
	}
	UButton* Buttons[] = { DisplayButton, AudioButton, ControlsButton, GameButton, VoiceButton };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Buttons); ++Index)
	{
		FButtonStyle Style = Buttons[Index]->GetStyle();
		Style.Normal.TintColor = FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, Index == PageIndex ? 1.0f : 0.0f));
		Style.NormalForeground = FSlateColor(Index == PageIndex
			? FLinearColor(0.78f, 0.87f, 0.83f)
			: FLinearColor(0.31f, 0.37f, 0.34f));
		Buttons[Index]->SetStyle(Style);
	}
}

void ULuxSettingsWidget::RefreshKeyBindings()
{
	TGuardValue<bool> Refreshing(bRefreshing, true);
	ResetDefaultsButton->SetIsEnabled(InputSettings != nullptr);
	for (UWidget* Child : ControlsPage->GetAllChildren())
	{
		if (UInputKeySelector* Selector = Cast<UInputKeySelector>(Child))
		{
			// Each selector is named after its IMC mapping, including the four IA_Move directions.
			const FPlayerKeyMapping* Mapping = InputSettings
				? InputSettings->FindCurrentMappingForSlot(Selector->GetFName(), EPlayerMappableKeySlot::First) : nullptr;
			Selector->SetIsEnabled(Mapping != nullptr);
			Selector->SetSelectedKey(Mapping ? FInputChord(Mapping->GetCurrentKey()) : FInputChord());
		}
	}
}

void ULuxSettingsWidget::OnKeyBindingChanged(UObject* Sender, UE::FieldNotification::FFieldId Field)
{
	if (bRefreshing || !InputSettings)
	{
		return;
	}

	const auto* Selector = CastChecked<UInputKeySelector>(Sender);
	const FKey Key = Selector->GetSelectedKey().Key;
	const FName Name = Selector->GetFName();
	const FPlayerKeyMapping* Mapping = InputSettings->FindCurrentMappingForSlot(Name, EPlayerMappableKeySlot::First);
	if (!Mapping || Key == Mapping->GetCurrentKey())
	{
		BindingStatus->SetText(FText::GetEmpty());
		return;
	}

	TArray<FName> Conflicts;
	if (!Key.IsBindableToActions() || Key == EKeys::Escape || Key == EKeys::Tilde
		|| Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three
		|| Key == EKeys::Four || Key == EKeys::Five || Key == EKeys::Six)
	{
		BindingStatus->SetText(NSLOCTEXT("LuxControls", "Reserved", "사용할 수 없는 키입니다."));
	}
	else if (InputSettings->GetActiveKeyProfile()->GetMappingNamesForKey(Key, Conflicts) > 0)
	{
		BindingStatus->SetText(NSLOCTEXT("LuxControls", "Conflict", "이미 사용 중인 키입니다."));
	}
	else
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = Name;
		Args.Slot = EPlayerMappableKeySlot::First;
		Args.NewKey = Key;
		FGameplayTagContainer Failure;
		InputSettings->MapPlayerKey(Args, Failure);
		SaveKeyBindings(Failure);
		return;
	}
	RefreshKeyBindings();
}

void ULuxSettingsWidget::ResetKeyBindings()
{
	FGameplayTagContainer Failure;
	InputSettings->ResetKeyProfileIdToDefault(InputSettings->GetActiveKeyProfileId(), Failure);
	SaveKeyBindings(Failure);
}

void ULuxSettingsWidget::SaveKeyBindings(const FGameplayTagContainer& Failure)
{
	if (Failure.IsEmpty())
	{
		InputSettings->AsyncSaveSettings();
		BindingStatus->SetText(FText::GetEmpty());
	}
	else
	{
		BindingStatus->SetText(NSLOCTEXT("LuxControls", "Failed", "키 설정을 변경할 수 없습니다."));
	}
	RefreshKeyBindings();
}

void ULuxSettingsWidget::ShowDisplay() { SelectPage(0); }
void ULuxSettingsWidget::ShowAudio() { SelectPage(1); }
void ULuxSettingsWidget::ShowControls() { SelectPage(2); }
void ULuxSettingsWidget::ShowGame() { SelectPage(3); }
void ULuxSettingsWidget::ShowVoice() { SelectPage(4); }
void ULuxSettingsWidget::CloseSettings() { SetVisibility(ESlateVisibility::Collapsed); }

void ULuxSettingsWidget::BindSlider(USlider* Slider, float Value)
{
	Slider->SetValue(Value);
	UpdatePercentage(Slider, Value);
	Slider->AddFieldValueChangedDelegate(USlider::FFieldNotificationClassDescriptor::Value,
		FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::OnSliderChanged));
}

void ULuxSettingsWidget::UpdatePercentage(USlider* Slider, float Value)
{
	if (auto* Label = Cast<UTextBlock>(GetWidgetFromName(FName(Slider->GetName() + TEXT("Value")))))
	{
		Label->SetText(FText::AsPercent(Value));
	}
}

void ULuxSettingsWidget::OnSliderChanged(UObject* Sender, UE::FieldNotification::FFieldId Field)
{
	auto* Slider = CastChecked<USlider>(Sender);
	const float Value = FMath::RoundToFloat(Slider->GetValue() * 100.f) / 100.f;
	UpdatePercentage(Slider, Value);
	if (bRefreshing)
	{
		return;
	}
	if (Slider == MouseSensitivity)
	{
		Preferences->MouseSensitivity = Value;
	}
	else if (Slider == AimSensitivity)
	{
		Preferences->AimSensitivity = Value;
	}
	else if (Slider == Brightness)
	{
		Preferences->Brightness = Value;
		Preferences->ApplyDisplayPreferences();
	}
	else if (Slider == MicrophoneGain)
	{
		Preferences->MicrophoneGain = Value;
		GetWorld()->GetSubsystem<ULuxProximityVoiceSubsystem>()->ApplyMicrophoneLevels();
	}
	else if (Slider == PlayerVolume)
	{
		const int32 Index = VoicePlayer->GetSelectedIndex();
		if (Players.IsValidIndex(Index))
		{
			Preferences->SetPlayerVolume(Players[Index].Key, Value);
			GetWorld()->GetSubsystem<ULuxProximityVoiceSubsystem>()->ApplyPlayerVolume(Players[Index].Key);
		}
		return;
	}
	else
	{
		if (Slider == MasterVolume) Preferences->MasterVolume = Value;
		if (Slider == MusicVolume) Preferences->MusicVolume = Value;
		if (Slider == EffectsVolume) Preferences->EffectsVolume = Value;
		if (Slider == VoiceVolume) Preferences->VoiceVolume = Value;
		Preferences->ApplySoundMix();
		if (Slider == MasterVolume || Slider == VoiceVolume)
		{
			GetWorld()->GetSubsystem<ULuxProximityVoiceSubsystem>()->ApplyOutputVolume();
		}
	}
	Preferences->RequestSave();
}

void ULuxSettingsWidget::OnGameChanged(FString Item, ESelectInfo::Type Type)
{
	if (!bRefreshing)
	{
		Preferences->bToggleCrouch = CrouchMode->GetSelectedIndex() == 1;
		Preferences->bToggleAim = AimMode->GetSelectedIndex() == 1;
		const bool bEnableSubtitles = Subtitles->GetSelectedIndex() == 1;
		if (Preferences->bSubtitles != bEnableSubtitles)
		{
			Preferences->bSubtitles = bEnableSubtitles;
			Preferences->ApplyDisplayPreferences();
		}
		Preferences->RequestSave();
	}
}

void ULuxSettingsWidget::OnLanguageChanged(FString Item, ESelectInfo::Type Type)
{
	if (!bRefreshing && UKismetInternationalizationLibrary::SetCurrentLanguageAndLocale(
		Item == TEXT("English") ? TEXT("en") : TEXT("ko"), true))
	{
		RefreshOptions();
	}
}

void ULuxSettingsWidget::SetChoices(UComboBoxString* Combo, const TArray<FText>& Options, int32 Selected)
{
	Combo->ClearOptions();
	for (const FText& Option : Options)
	{
		Combo->AddOption(Option.ToString());
	}
	Combo->SetSelectedIndex(Selected);
}

void ULuxSettingsWidget::RefreshOptions()
{
	TGuardValue<bool> Refreshing(bRefreshing, true);
	const TArray<FText> OffOn = { NSLOCTEXT("LuxSettings", "Off", "끔"), NSLOCTEXT("LuxSettings", "On", "켬") };
	const TArray<FText> Modes = { NSLOCTEXT("LuxSettings", "Hold", "누르고 있기"), NSLOCTEXT("LuxSettings", "Toggle", "눌러서 전환") };
	SetChoices(AimMode, Modes, Preferences->bToggleAim);
	SetChoices(CrouchMode, Modes, Preferences->bToggleCrouch);
	SetChoices(Subtitles, OffOn, Preferences->bSubtitles);
	SetChoices(MicrophoneMute, OffOn, Preferences->bMicrophoneMuted);
	Language->SetSelectedIndex(UKismetInternationalizationLibrary::GetCurrentLanguage().StartsWith(TEXT("ko")) ? 0 : 1);

	const auto* Video = UGameUserSettings::GetGameUserSettings();
	SetChoices(WindowMode, { NSLOCTEXT("LuxSettings", "Fullscreen", "전체 화면"),
		NSLOCTEXT("LuxSettings", "Borderless", "테두리 없는 창"), NSLOCTEXT("LuxSettings", "Window", "창 모드") }, Video->GetFullscreenMode());
	RefreshResolution();
	const int32 Limit = FMath::RoundToInt(Video->GetFrameRateLimit());
	FrameLimit->ClearOptions();
	FrameLimit->AddOption(NSLOCTEXT("LuxSettings", "Unlimited", "제한 없음").ToString());
	for (int32 Rate : { 60, 120, 144 })
	{
		FrameLimit->AddOption(FString::FromInt(Rate));
	}
	if (Limit > 0 && FrameLimit->FindOptionIndex(FString::FromInt(Limit)) == INDEX_NONE)
	{
		FrameLimit->AddOption(FString::FromInt(Limit));
	}
	FrameLimit->SetSelectedOption(Limit > 0 ? FString::FromInt(Limit) : FrameLimit->GetOptionAtIndex(0));
	SetChoices(VerticalSync, OffOn, Video->IsVSyncEnabled());
	SetChoices(MotionBlur, OffOn, Preferences->bMotionBlur);
	TArray<FText> Presets = { NSLOCTEXT("LuxSettings", "Low", "낮음"), NSLOCTEXT("LuxSettings", "Medium", "보통"),
		NSLOCTEXT("LuxSettings", "High", "높음"), NSLOCTEXT("LuxSettings", "VeryHigh", "매우 높음") };
	int32 Level = Video->GetOverallScalabilityLevel();
	if (!Presets.IsValidIndex(Level))
	{
		Level = Presets.Add(NSLOCTEXT("LuxSettings", "Custom", "사용자 설정"));
	}
	SetChoices(Quality, Presets, Level);
	// These engine-wide options would also change the editor running PIE.
	for (UComboBoxString* Choice : { WindowMode.Get(), FrameLimit.Get(), VerticalSync.Get(), Quality.Get() })
	{
		Choice->SetIsEnabled(!GIsEditor);
	}
}

void ULuxSettingsWidget::RefreshResolution()
{
	TGuardValue<bool> Refreshing(bRefreshing, true);
	const auto* Video = UGameUserSettings::GetGameUserSettings();
	const auto Mode = Video->GetFullscreenMode();
	Resolutions.Reset();
	if (Mode == EWindowMode::Fullscreen)
	{
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	}
	else if (Mode == EWindowMode::Windowed)
	{
		UKismetSystemLibrary::GetConvenientWindowedResolutions(Resolutions);
	}
	const FIntPoint Current = Mode == EWindowMode::WindowedFullscreen ? Video->GetDesktopResolution() : Video->GetScreenResolution();
	const int32 Selected = Resolutions.AddUnique(Current);
	Resolution->ClearOptions();
	for (const FIntPoint& Size : Resolutions)
	{
		Resolution->AddOption(FString::Printf(TEXT("%d × %d"), Size.X, Size.Y));
	}
	Resolution->SetSelectedIndex(Selected);
	Resolution->SetIsEnabled(!GIsEditor && Resolutions.Num() > 1);
}

void ULuxSettingsWidget::OnDisplayChanged(UObject* Sender, UE::FieldNotification::FFieldId Field)
{
	const auto* Choice = CastChecked<UComboBoxString>(Sender);
	const int32 Index = Choice->GetSelectedIndex();
	if (bRefreshing || Index == INDEX_NONE)
	{
		return;
	}
	auto* Video = UGameUserSettings::GetGameUserSettings();
	if (Choice == MotionBlur)
	{
		Preferences->bMotionBlur = Index == 1;
		Preferences->ApplyDisplayPreferences();
		Preferences->RequestSave();
		return;
	}
	if (GIsEditor)
	{
		return;
	}
	if (Choice == WindowMode || Choice == Resolution)
	{
		if (Choice == WindowMode)
		{
			Video->SetFullscreenMode(static_cast<EWindowMode::Type>(Index));
			if (Index == EWindowMode::WindowedFullscreen)
			{
				Video->SetScreenResolution(Video->GetDesktopResolution());
			}
			RefreshResolution();
		}
		else if (Resolutions.IsValidIndex(Index))
		{
			Video->SetScreenResolution(Resolutions[Index]);
		}
		Video->ApplyResolutionSettings(false);
		KeepDisplayButton->SetVisibility(ESlateVisibility::Visible);
		RevertDisplayButton->SetVisibility(ESlateVisibility::Visible);
		DisplayCountdown->SetVisibility(ESlateVisibility::HitTestInvisible);
		SecondsLeft = 15;
		UpdateCountdown();
		GetWorld()->GetTimerManager().SetTimer(DisplayTimer, this, &ThisClass::UpdateCountdown, 1.f, true);
		return;
	}
	if (Choice == FrameLimit)
	{
		Video->SetFrameRateLimit(Index == 0 ? 0.f : FCString::Atof(*Choice->GetSelectedOption()));
	}
	else if (Choice == VerticalSync)
	{
		Video->SetVSyncEnabled(Index == 1);
	}
	else if (Choice == Quality && Index < 4)
	{
		Video->SetOverallScalabilityLevel(Index);
		if (Quality->GetOptionCount() > 4)
		{
			Quality->RemoveOption(Quality->GetOptionAtIndex(4));
		}
	}
	Video->ApplyNonResolutionSettings();
	if (!DisplayTimer.IsValid())
	{
		Video->SaveSettings();
	}
}

void ULuxSettingsWidget::UpdateCountdown()
{
	if (SecondsLeft == 0)
	{
		RevertDisplay();
		return;
	}
	DisplayCountdown->SetText(FText::Format(NSLOCTEXT("LuxSettings", "Countdown", "{0}초 후 원래 화면으로 돌아갑니다."), SecondsLeft));
	--SecondsLeft;
}

void ULuxSettingsWidget::KeepDisplay()
{
	UGameUserSettings::GetGameUserSettings()->ConfirmVideoMode();
	EndPreview();
}

void ULuxSettingsWidget::RevertDisplay()
{
	if (DisplayTimer.IsValid())
	{
		auto* Video = UGameUserSettings::GetGameUserSettings();
		Video->RevertVideoMode();
		Video->ApplyResolutionSettings(false);
		EndPreview();
		RefreshOptions();
	}
}

void ULuxSettingsWidget::EndPreview()
{
	GetWorld()->GetTimerManager().ClearTimer(DisplayTimer);
	KeepDisplayButton->SetVisibility(ESlateVisibility::Collapsed);
	RevertDisplayButton->SetVisibility(ESlateVisibility::Collapsed);
	DisplayCountdown->SetVisibility(ESlateVisibility::Collapsed);
	UGameUserSettings::GetGameUserSettings()->SaveSettings();
}

void ULuxSettingsWidget::UpdateVoiceList(UComboBoxString* Combo, TArray<TPair<FString, FString>>& Current,
	TArray<TPair<FString, FString>> Items, const FString& Selected)
{
	if (Combo->IsOpen() || Items == Current)
	{
		return;
	}

	TGuardValue<bool> Refreshing(bRefreshing, true);
	Current = MoveTemp(Items);
	Combo->ClearOptions();
	int32 SelectedIndex = 0;
	for (int32 Index = 0; Index < Current.Num(); ++Index)
	{
		const auto& Item = Current[Index];
		FString Name = Item.Value;
		for (int32 Suffix = 2; Combo->FindOptionIndex(Name) != INDEX_NONE; ++Suffix)
		{
			Name = FString::Printf(TEXT("%s (%d)"), *Item.Value, Suffix);
		}
		Combo->AddOption(Name);
		if (Item.Key == Selected)
		{
			SelectedIndex = Index;
		}
	}
	Combo->SetSelectedIndex(SelectedIndex);
	Combo->SetToolTipText(FText::FromString(Combo->GetSelectedOption()));
	if (Combo == VoicePlayer)
	{
		RefreshPlayerVolume();
	}
	else
	{
		MicrophoneDevice->SetIsEnabled(Current.Num() > 1);
	}
}

void ULuxSettingsWidget::RefreshVoice()
{
	const auto* Voice = GetWorld()->GetSubsystem<ULuxProximityVoiceSubsystem>();
	TArray<TPair<FString, FString>> Devices;
	Devices.Emplace(FString(), NSLOCTEXT("LuxSettings", "SystemDefault", "시스템 기본값").ToString());
	for (const FVoiceChatDeviceInfo& Device : Voice->GetMicrophones())
	{
		if (!Device.Id.IsEmpty())
		{
			Devices.Emplace(Device.Id, Device.DisplayName);
		}
	}
	UpdateVoiceList(MicrophoneDevice, Microphones, MoveTemp(Devices), Preferences->MicrophoneDevice);

	TArray<TPair<FString, FString>> Others;
	if (const AGameStateBase* State = GetWorld()->GetGameState())
	{
		for (const APlayerState* Entry : State->PlayerArray)
		{
			const auto* Player = Cast<ALuxPlayerState>(Entry);
			if (!Player || Player == GetOwningPlayerState() || Player->IsABot())
			{
				continue;
			}
			FString Id = Player->GetVoiceId();
			if (!Id.IsEmpty())
			{
				Others.Emplace(MoveTemp(Id), Player->GetPlayerName());
			}
		}
	}
	const int32 Index = VoicePlayer->GetSelectedIndex();
	const FString Selected = Players.IsValidIndex(Index) ? Players[Index].Key : FString();
	UpdateVoiceList(VoicePlayer, Players, MoveTemp(Others), Selected);
}

void ULuxSettingsWidget::RefreshPlayerVolume()
{
	TGuardValue<bool> Refreshing(bRefreshing, true);
	const int32 Index = VoicePlayer->GetSelectedIndex();
	const bool bHasPlayer = Players.IsValidIndex(Index);
	VoicePlayer->SetIsEnabled(bHasPlayer);
	PlayerVolume->SetIsEnabled(bHasPlayer);
	PlayerVolume->SetValue(bHasPlayer ? Preferences->GetPlayerVolume(Players[Index].Key) : 1.f);
	VoiceHint->SetText(bHasPlayer
		? NSLOCTEXT("LuxSettings", "VoiceHint", "0%로 설정하면 선택한 플레이어의 목소리가 들리지 않습니다.")
		: NSLOCTEXT("LuxSettings", "VoiceEmpty", "방에 다른 플레이어가 있으면 음량을 조절할 수 있습니다."));
}

void ULuxSettingsWidget::OnPlayerChanged(FString Item, ESelectInfo::Type Type)
{
	if (!bRefreshing)
	{
		VoicePlayer->SetToolTipText(FText::FromString(Item));
		RefreshPlayerVolume();
	}
}

void ULuxSettingsWidget::OnMicrophoneChanged(FString Item, ESelectInfo::Type Type)
{
	const int32 Index = MicrophoneDevice->GetSelectedIndex();
	if (!bRefreshing && Microphones.IsValidIndex(Index))
	{
		MicrophoneDevice->SetToolTipText(FText::FromString(Item));
		Preferences->MicrophoneDevice = Microphones[Index].Key;
		GetWorld()->GetSubsystem<ULuxProximityVoiceSubsystem>()->ApplyMicrophoneDevice();
		Preferences->RequestSave();
	}
}

void ULuxSettingsWidget::OnMuteChanged(FString Item, ESelectInfo::Type Type)
{
	if (!bRefreshing)
	{
		Preferences->bMicrophoneMuted = MicrophoneMute->GetSelectedIndex() == 1;
		GetWorld()->GetSubsystem<ULuxProximityVoiceSubsystem>()->ApplyMicrophoneLevels();
		Preferences->RequestSave();
	}
}
