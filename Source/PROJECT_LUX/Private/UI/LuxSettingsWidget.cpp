#include "UI/LuxSettingsWidget.h"

#include "Components/Button.h"
#include "Components/WidgetSwitcher.h"

void ULuxSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	DisplayButton->OnClicked.AddDynamic(this, &ThisClass::ShowDisplay);
	AudioButton->OnClicked.AddDynamic(this, &ThisClass::ShowAudio);
	ControlsButton->OnClicked.AddDynamic(this, &ThisClass::ShowControls);
	GameButton->OnClicked.AddDynamic(this, &ThisClass::ShowGame);
	BackButton->OnClicked.AddDynamic(this, &ThisClass::CloseSettings);
	CloseButton->OnClicked.AddDynamic(this, &ThisClass::CloseSettings);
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
