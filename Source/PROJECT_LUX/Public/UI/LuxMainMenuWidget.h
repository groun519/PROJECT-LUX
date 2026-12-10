#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LuxMainMenuWidget.generated.h"

class UButton;
class ULuxSettingsWidget;
class UWidgetSwitcher;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION() void OpenRooms();
	UFUNCTION() void OpenCreateRoom();
	UFUNCTION() void OpenPrivateRoom();
	UFUNCTION() void GoBack();
	UFUNCTION() void OpenSettings();
	UFUNCTION() void ExitGame();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidgetSwitcher> MenuNavigation;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidgetSwitcher> RoomPages;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<ULuxSettingsWidget> Settings;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> JoinButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CreateRoomButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> PrivateRoomButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CancelCreateButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CancelPrivateButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SettingsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ExitButton;
};
