#include "UI/LuxMainMenuWidget.h"

#include "Components/Button.h"
#include "Components/WidgetSwitcher.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/LuxSettingsWidget.h"

void ULuxMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	JoinButton->OnClicked.AddDynamic(this, &ThisClass::OpenRooms);
	CreateRoomButton->OnClicked.AddDynamic(this, &ThisClass::OpenCreateRoom);
	PrivateRoomButton->OnClicked.AddDynamic(this, &ThisClass::OpenPrivateRoom);
	CancelCreateButton->OnClicked.AddDynamic(this, &ThisClass::GoBack);
	CancelPrivateButton->OnClicked.AddDynamic(this, &ThisClass::GoBack);
	BackButton->OnClicked.AddDynamic(this, &ThisClass::GoBack);
	SettingsButton->OnClicked.AddDynamic(this, &ThisClass::OpenSettings);
	ExitButton->OnClicked.AddDynamic(this, &ThisClass::ExitGame);
}

void ULuxMainMenuWidget::OpenRooms()
{
	MenuNavigation->SetActiveWidgetIndex(1);
	RoomPages->SetVisibility(ESlateVisibility::Visible);
	RoomPages->SetActiveWidgetIndex(0);
}

void ULuxMainMenuWidget::OpenCreateRoom() { RoomPages->SetActiveWidgetIndex(1); }
void ULuxMainMenuWidget::OpenPrivateRoom() { RoomPages->SetActiveWidgetIndex(2); }

void ULuxMainMenuWidget::GoBack()
{
	if (RoomPages->GetActiveWidgetIndex() != 0)
	{
		RoomPages->SetActiveWidgetIndex(0);
		return;
	}
	MenuNavigation->SetActiveWidgetIndex(0);
	RoomPages->SetVisibility(ESlateVisibility::Collapsed);
}

void ULuxMainMenuWidget::OpenSettings() { Settings->SetVisibility(ESlateVisibility::Visible); }

void ULuxMainMenuWidget::ExitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
