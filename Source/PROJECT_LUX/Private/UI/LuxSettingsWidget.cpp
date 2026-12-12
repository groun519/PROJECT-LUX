#include "UI/LuxSettingsWidget.h"

#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/InputKeySelector.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/LuxGameInstance.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "UserSettings/EnhancedInputUserSettings.h"

void ULuxSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	DisplayButton->OnClicked.AddDynamic(this, &ThisClass::ShowDisplay);
	AudioButton->OnClicked.AddDynamic(this, &ThisClass::ShowAudio);
	ControlsButton->OnClicked.AddDynamic(this, &ThisClass::ShowControls);
	GameButton->OnClicked.AddDynamic(this, &ThisClass::ShowGame);
	BackButton->OnClicked.AddDynamic(this, &ThisClass::CloseSettings);
	CloseButton->OnClicked.AddDynamic(this, &ThisClass::CloseSettings);
	ResetDefaultsButton->OnClicked.AddDynamic(this, &ThisClass::ResetKeyBindings);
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
	if (ULuxGameInstance* GameInstance = GetGameInstance<ULuxGameInstance>())
	{
		if (USlider* MouseSlider = Cast<USlider>(GetWidgetFromName(TEXT("ControlsPageSlider1"))))
		{
			MouseSlider->SetMinValue(0.1f);
			MouseSlider->SetMaxValue(3.0f);
			MouseSlider->SetValue(GameInstance->GetMouseSensitivity());
			MouseSlider->OnValueChanged.AddDynamic(this, &ThisClass::OnMouseSensitivityChanged);
		}
		if (USlider* AimSlider = Cast<USlider>(GetWidgetFromName(TEXT("ControlsPageSlider2"))))
		{
			AimSlider->SetMinValue(0.1f);
			AimSlider->SetMaxValue(3.0f);
			AimSlider->SetValue(GameInstance->GetAimSensitivity());
			AimSlider->OnValueChanged.AddDynamic(this, &ThisClass::OnAimSensitivityChanged);
		}
	}
	if (UComboBoxString* Language = Cast<UComboBoxString>(GetWidgetFromName(TEXT("GamePageChoice2"))))
	{
		Language->SetSelectedIndex(UKismetInternationalizationLibrary::GetCurrentLanguage().StartsWith(TEXT("ko")) ? 0 : 1);
		Language->OnSelectionChanged.AddDynamic(this, &ThisClass::OnLanguageChanged);
	}
	UpdateOptionLanguage(!UKismetInternationalizationLibrary::GetCurrentLanguage().StartsWith(TEXT("ko")));
	SelectPage(0);
}

void ULuxSettingsWidget::SelectPage(int32 PageIndex)
{
	SettingsPages->SetActiveWidgetIndex(PageIndex);
	const bool bControls = SettingsPages->GetActiveWidget() == ControlsPage;
	ResetDefaultsButton->SetVisibility(bControls ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bControls)
	{
		BindingStatus->SetText(FText::GetEmpty());
		RefreshKeyBindings();
	}
	UButton* Buttons[] = { DisplayButton, AudioButton, ControlsButton, GameButton };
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
	TGuardValue<bool> Refreshing(bRefreshingKeys, true);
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
	if (bRefreshingKeys || !InputSettings)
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
void ULuxSettingsWidget::CloseSettings() { SetVisibility(ESlateVisibility::Collapsed); }

void ULuxSettingsWidget::OnMouseSensitivityChanged(float Value)
{
	if (ULuxGameInstance* GameInstance = GetGameInstance<ULuxGameInstance>())
	{
		GameInstance->SetMouseSensitivity(Value);
	}
}

void ULuxSettingsWidget::OnAimSensitivityChanged(float Value)
{
	if (ULuxGameInstance* GameInstance = GetGameInstance<ULuxGameInstance>())
	{
		GameInstance->SetAimSensitivity(Value);
	}
}

void ULuxSettingsWidget::OnLanguageChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	const bool bEnglish = SelectedItem == TEXT("English");
	if (UKismetInternationalizationLibrary::SetCurrentLanguageAndLocale(bEnglish ? TEXT("en") : TEXT("ko"), true))
	{
		UpdateOptionLanguage(bEnglish);
	}
}

void ULuxSettingsWidget::UpdateOptionLanguage(bool bEnglish)
{
	const TPair<FString, FString> Translations[] = {
		{TEXT("전체 화면"), TEXT("Fullscreen")},
		{TEXT("테두리 없는 창"), TEXT("Borderless")},
		{TEXT("창 모드"), TEXT("Windowed")},
		{TEXT("제한 없음"), TEXT("Unlimited")},
		{TEXT("끔"), TEXT("Off")},
		{TEXT("켬"), TEXT("On")},
		{TEXT("높음"), TEXT("High")},
		{TEXT("매우 높음"), TEXT("Very High")},
		{TEXT("보통"), TEXT("Medium")},
		{TEXT("낮음"), TEXT("Low")},
		{TEXT("누르고 있기"), TEXT("Hold")},
		{TEXT("눌러서 전환"), TEXT("Toggle")},
	};
	const FName ComboNames[] = {
		TEXT("DisplayPageChoice1"), TEXT("DisplayPageChoice3"), TEXT("DisplayPageChoice4"),
		TEXT("DisplayPageChoice6"), TEXT("DisplayPageChoice7"), TEXT("GamePageChoice1"),
		TEXT("GamePageChoice3"), TEXT("GamePageChoice4"),
	};
	for (FName Name : ComboNames)
	{
		if (UComboBoxString* Combo = Cast<UComboBoxString>(GetWidgetFromName(Name)))
		{
			const int32 SelectedIndex = Combo->GetSelectedIndex();
			TArray<FString> Options;
			for (int32 Index = 0; Index < Combo->GetOptionCount(); ++Index)
			{
				FString Option = Combo->GetOptionAtIndex(Index);
				for (const TPair<FString, FString>& Translation : Translations)
				{
					if (Option == Translation.Key || Option == Translation.Value)
					{
						Option = bEnglish ? Translation.Value : Translation.Key;
						break;
					}
				}
				Options.Add(MoveTemp(Option));
			}
			Combo->ClearOptions();
			for (const FString& Option : Options)
			{
				Combo->AddOption(Option);
			}
			if (Options.IsValidIndex(SelectedIndex))
			{
				Combo->SetSelectedIndex(SelectedIndex);
			}
		}
	}
}
