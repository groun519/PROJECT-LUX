#include "UI/LuxInGameMenuWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/LuxSessionSubsystem.h"
#include "InputCoreTypes.h"
#include "Player/LuxPlayerController.h"
#include "UI/LuxSettingsWidget.h"

void ULuxInGameMenuWidget::SetLobbyTerminalContext(bool bFromTerminal)
{
	bLobbyTerminalContext = bFromTerminal;
}

void ULuxInGameMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	ResumeButton->OnClicked.AddDynamic(this, &ThisClass::Resume);
	StartCombatButton->OnClicked.AddDynamic(this, &ThisClass::StartCombat);
	SettingsButton->OnClicked.AddDynamic(this, &ThisClass::OpenSettings);
	LeaveButton->OnClicked.AddDynamic(this, &ThisClass::LeaveRoom);
}

void ULuxInGameMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	const UWorld* World = GetWorld();
	const bool bCanStart = bLobbyTerminalContext && World && World->GetNetMode() == NM_ListenServer && !LobbyMap.IsNull()
		&& UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == LobbyMap.ToSoftObjectPath().GetLongPackageName();
	StartCombatButton->SetVisibility(bCanStart ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	StatusText->SetText(bLobbyTerminalContext && !bCanStart
		? NSLOCTEXT("LuxMenu", "HostStartsCombat", "\ud638\uc2a4\ud2b8\ub9cc \uc804\ud22c\ub97c \uc2dc\uc791\ud560 \uc218 \uc788\uc2b5\ub2c8\ub2e4.")
		: FText::GetEmpty());
}

void ULuxInGameMenuWidget::NativeDestruct()
{
	if (ULuxSessionSubsystem* Session = GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>())
	{
		Session->OnDestroySessionComplete.RemoveDynamic(this, &ThisClass::OnLeaveComplete);
	}
	Super::NativeDestruct();
}

FReply ULuxInGameMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
	if (KeyEvent.GetKey() == EKeys::Escape)
	{
		if (Settings->GetVisibility() != ESlateVisibility::Collapsed)
		{
			Settings->SetVisibility(ESlateVisibility::Collapsed);
			SetKeyboardFocus();
		}
		else
		{
			Resume();
		}
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, KeyEvent);
}

void ULuxInGameMenuWidget::Resume()
{
	if (!bLeaving)
	{
		GetOwningPlayer<ALuxPlayerController>()->CloseInGameMenu();
	}
}

void ULuxInGameMenuWidget::StartCombat()
{
	UWorld* World = GetWorld();
	if (bLobbyTerminalContext && !bLeaving && World && World->GetNetMode() == NM_ListenServer && !CombatTestMap.IsNull())
	{
		World->ServerTravel(CombatTestMap.ToSoftObjectPath().GetLongPackageName() + TEXT("?listen?-game"));
	}
}

void ULuxInGameMenuWidget::OpenSettings()
{
	if (!bLeaving)
	{
		Settings->SetVisibility(ESlateVisibility::Visible);
	}
}

void ULuxInGameMenuWidget::LeaveRoom()
{
	ULuxSessionSubsystem* Session = GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>();
	if (!Session || bLeaving)
	{
		return;
	}
	bLeaving = true;
	LeaveButton->SetIsEnabled(false);
	Session->OnDestroySessionComplete.AddUniqueDynamic(this, &ThisClass::OnLeaveComplete);
	if (!Session->DestroySession() && bLeaving)
	{
		OnLeaveComplete(false, NAME_None);
	}
}

void ULuxInGameMenuWidget::OnLeaveComplete(bool bSucceeded, FName SessionName)
{
	GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>()->OnDestroySessionComplete.RemoveDynamic(this, &ThisClass::OnLeaveComplete);
	bLeaving = false;
	if (bSucceeded)
	{
		GetGameInstance()->ReturnToMainMenu();
	}
	else
	{
		LeaveButton->SetIsEnabled(true);
		StatusText->SetText(NSLOCTEXT("LuxMenu", "LeaveFailed", "\ubc29\uc5d0\uc11c \ub098\uac00\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4."));
	}
}
