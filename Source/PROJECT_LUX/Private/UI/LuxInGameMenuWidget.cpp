#include "UI/LuxInGameMenuWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Framework/LuxSessionSubsystem.h"
#include "InputCoreTypes.h"
#include "Player/LuxPlayerController.h"
#include "UI/LuxSettingsWidget.h"

void ULuxInGameMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	ResumeButton->OnClicked.AddDynamic(this, &ThisClass::Resume);
	SettingsButton->OnClicked.AddDynamic(this, &ThisClass::OpenSettings);
	LeaveButton->OnClicked.AddDynamic(this, &ThisClass::LeaveRoom);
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
