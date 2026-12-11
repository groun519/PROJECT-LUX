#include "UI/LuxSettingsWidget.h"

#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/WidgetSwitcher.h"
#include "Framework/LuxGameInstance.h"
#include "Kismet/KismetInternationalizationLibrary.h"

void ULuxSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	DisplayButton->OnClicked.AddDynamic(this, &ThisClass::ShowDisplay);
	AudioButton->OnClicked.AddDynamic(this, &ThisClass::ShowAudio);
	ControlsButton->OnClicked.AddDynamic(this, &ThisClass::ShowControls);
	GameButton->OnClicked.AddDynamic(this, &ThisClass::ShowGame);
	BackButton->OnClicked.AddDynamic(this, &ThisClass::CloseSettings);
	CloseButton->OnClicked.AddDynamic(this, &ThisClass::CloseSettings);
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
