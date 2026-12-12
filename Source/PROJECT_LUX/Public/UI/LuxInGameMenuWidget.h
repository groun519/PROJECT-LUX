#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LuxInGameMenuWidget.generated.h"

class UButton;
class UTextBlock;
class ULuxRoomOptions;
class ULuxSettingsWidget;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxInGameMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void OpenLobbyTerminal(bool bStartCombat);
	void ShowResult();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;

private:
	enum class EAction : uint8 { ChangeMap, Restart, Lobby };

	UFUNCTION() void Resume();
	UFUNCTION() void StartCombat();
	UFUNCTION() void OpenRoom();
	UFUNCTION() void ApplyRoom();
	UFUNCTION() void AskRestart();
	UFUNCTION() void AskLobby();
	UFUNCTION() void Confirm();
	UFUNCTION() void Back();
	UFUNCTION() void OpenSettings();
	UFUNCTION() void LeaveRoom();
	UFUNCTION() void OnLeaveComplete(bool bSucceeded, FName SessionName);

	void Ask(EAction Action, const FText& Message);
	void SetPage(UWidget* Page);
	void Travel(bool bLobby);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> MenuPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ManagePage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ConfirmPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ResultPage;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<ULuxRoomOptions> RoomOptions;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ManageButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ApplyButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RestartButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LobbyButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> BackButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ConfirmButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CancelButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ConfirmText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MatchLabel;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Winner;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Rankings;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Points;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Waiting;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RematchButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ReturnButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ExitButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResumeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> StartCombatButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SettingsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LeaveButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<ULuxSettingsWidget> Settings;
	UPROPERTY(EditDefaultsOnly, Category = "Lobby", meta = (AllowPrivateAccess = "true")) TSoftObjectPtr<UWorld> LobbyMap;

	EAction PendingAction = EAction::ChangeMap;
	bool bInMatch = false;
	bool bLeaving = false;
};
