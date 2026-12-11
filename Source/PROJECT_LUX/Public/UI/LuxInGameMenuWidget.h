#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LuxInGameMenuWidget.generated.h"

class UButton;
class UTextBlock;
class ULuxSettingsWidget;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxInGameMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetLobbyTerminalContext(bool bFromTerminal);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;

private:
	UFUNCTION() void Resume();
	UFUNCTION() void StartCombat();
	UFUNCTION() void OpenSettings();
	UFUNCTION() void LeaveRoom();
	UFUNCTION() void OnLeaveComplete(bool bSucceeded, FName SessionName);

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ResumeButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> StartCombatButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> SettingsButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LeaveButton;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<ULuxSettingsWidget> Settings;
	UPROPERTY(EditDefaultsOnly, Category = "Lobby", meta = (AllowPrivateAccess = "true")) TSoftObjectPtr<UWorld> LobbyMap;
	UPROPERTY(EditDefaultsOnly, Category = "Lobby", meta = (AllowPrivateAccess = "true")) TSoftObjectPtr<UWorld> CombatTestMap;

	bool bLeaving = false;
	bool bLobbyTerminalContext = false;
};
