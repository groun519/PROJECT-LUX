#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LuxMainMenuWidget.generated.h"

class UButton;
class UEditableTextBox;
class ULuxSessionSubsystem;
class ULuxSettingsWidget;
class UTextBlock;
class UWidgetSwitcher;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION() void OpenRooms();
	UFUNCTION() void OpenCreateRoom();
	UFUNCTION() void OpenPrivateRoom();
	UFUNCTION() void GoBack();
	UFUNCTION() void OpenSettings();
	UFUNCTION() void ExitGame();
	UFUNCTION() void OnRoomNameChanged(const FText& Text);
	UFUNCTION() void HostRoom();
	UFUNCTION() void StartCombatTest();
	UFUNCTION() void LeaveRoom();
	UFUNCTION() void OnHostComplete(bool bWasSuccessful, FName SessionName);
	UFUNCTION() void OnLoginComplete(bool bWasSuccessful);
	UFUNCTION() void OnLeaveComplete(bool bWasSuccessful, FName SessionName);
	void ShowLobby();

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
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> RoomNameInput;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ConfirmCreateButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HostStatusText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LobbyRoomName;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LobbyStatusText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LeaveLobbyButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> StartCombatTestButton;
	UPROPERTY(EditDefaultsOnly, Category = "Test", meta = (AllowPrivateAccess = "true")) TSoftObjectPtr<UWorld> CombatTestMap;

	UPROPERTY(Transient) TObjectPtr<ULuxSessionSubsystem> SessionSubsystem;
	bool bLeavingLobby = false;
	bool bHostingAfterLogin = false;
};
