#include "UI/LuxMainMenuWidget.h"

#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/World.h"
#include "Framework/LuxSessionSubsystem.h"
#include "Framework/LuxStoveSubsystem.h"
#include "Kismet/KismetSystemLibrary.h"
#include "OnlineSubsystemNames.h"
#include "UI/LuxSettingsWidget.h"
#include "UI/LuxRoomEntryWidget.h"
#include "UI/LuxRoomOptions.h"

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
	RoomNameInput->OnTextChanged.AddDynamic(this, &ThisClass::OnRoomNameChanged);
	ConfirmCreateButton->OnClicked.AddDynamic(this, &ThisClass::HostRoom);
	RefreshRoomsButton->OnClicked.AddDynamic(this, &ThisClass::RefreshRooms);
}

void ULuxMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SessionSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>() : nullptr;
	if (SessionSubsystem)
	{
		SessionSubsystem->OnCreateSessionComplete.AddUniqueDynamic(this, &ThisClass::OnHostComplete);
		SessionSubsystem->OnLoginComplete.AddUniqueDynamic(this, &ThisClass::OnLoginComplete);
		SessionSubsystem->OnFindSessionsComplete.AddUniqueDynamic(this, &ThisClass::OnFindRoomsComplete);
		SessionSubsystem->OnJoinSessionComplete.AddUniqueDynamic(this, &ThisClass::OnJoinRoomComplete);
		if (SessionSubsystem->HasActiveSession() && GetWorld()->GetNetMode() == NM_Standalone)
		{
			SessionSubsystem->DestroySession();
		}
	}
	OnRoomNameChanged(RoomNameInput->GetText());
}

void ULuxMainMenuWidget::NativeDestruct()
{
	if (SessionSubsystem)
	{
		SessionSubsystem->OnCreateSessionComplete.RemoveDynamic(this, &ThisClass::OnHostComplete);
		SessionSubsystem->OnLoginComplete.RemoveDynamic(this, &ThisClass::OnLoginComplete);
		SessionSubsystem->OnFindSessionsComplete.RemoveDynamic(this, &ThisClass::OnFindRoomsComplete);
		SessionSubsystem->OnJoinSessionComplete.RemoveDynamic(this, &ThisClass::OnJoinRoomComplete);
	}
	SessionSubsystem = nullptr;
	Super::NativeDestruct();
}

void ULuxMainMenuWidget::OpenRooms()
{
	MenuNavigation->SetActiveWidgetIndex(1);
	RoomPages->SetVisibility(ESlateVisibility::Visible);
	RoomPages->SetActiveWidgetIndex(0);
	RefreshRooms();
}

void ULuxMainMenuWidget::OpenCreateRoom()
{
	bSearchingAfterLogin = false;
	RoomPages->SetActiveWidgetIndex(1);
	FString Nickname;
	const auto* Stove = GetGameInstance()->GetSubsystem<ULuxStoveSubsystem>();
	if (RoomNameInput->GetText().IsEmpty() && Stove && Stove->GetNickname(Nickname))
	{
		RoomNameInput->SetText(FText::FromString(Nickname));
	}
	OnRoomNameChanged(RoomNameInput->GetText());
	HostStatusText->SetText(FText::GetEmpty());
	RoomOptions->LoadOptions(false);
}

void ULuxMainMenuWidget::OpenPrivateRoom()
{
	bSearchingAfterLogin = false;
	RoomPages->SetActiveWidgetIndex(2);
}

void ULuxMainMenuWidget::GoBack()
{
	if (RoomPages->GetActiveWidgetIndex() != 0)
	{
		RoomPages->SetActiveWidgetIndex(0);
		RefreshRooms();
		return;
	}
	bSearchingAfterLogin = false;
	MenuNavigation->SetActiveWidgetIndex(0);
	RoomPages->SetVisibility(ESlateVisibility::Collapsed);
}

void ULuxMainMenuWidget::OpenSettings() { Settings->SetVisibility(ESlateVisibility::Visible); }

void ULuxMainMenuWidget::ExitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void ULuxMainMenuWidget::OnRoomNameChanged(const FText& Text)
{
	ConfirmCreateButton->SetIsEnabled(!Text.ToString().TrimStartAndEnd().IsEmpty());
}

void ULuxMainMenuWidget::HostRoom()
{
	const FString RoomName = RoomNameInput->GetText().ToString().TrimStartAndEnd();
	if (RoomName.IsEmpty())
	{
		return;
	}
	if (!SessionSubsystem || !GetWorld() || LobbyMap.IsNull())
	{
		HostStatusText->SetText(NSLOCTEXT("LuxMenu", "HostUnavailable", "\ubc29\uc744 \ub9cc\ub4e4 \uc218 \uc5c6\uc2b5\ub2c8\ub2e4."));
		return;
	}

	ConfirmCreateButton->SetIsEnabled(false);
	RoomNameInput->SetIsEnabled(false);
	RoomOptions->SetIsEnabled(false);
	CancelCreateButton->SetIsEnabled(false);
	MenuNavigation->SetIsEnabled(false);
	if (SessionSubsystem->GetOnlineSubsystemName() == EOS_SUBSYSTEM && !SessionSubsystem->IsLoggedIn())
	{
		bHostPending = true;
		HostStatusText->SetText(NSLOCTEXT("LuxMenu", "SigningIn", "\ub85c\uadf8\uc778 \uc911..."));
		if (!SessionSubsystem->IsOperationInProgress() && !SessionSubsystem->LoginEOS() && bHostPending)
		{
			OnLoginComplete(false);
		}
		return;
	}
	HostStatusText->SetText(NSLOCTEXT("LuxMenu", "CreatingRoom", "\ubc29 \uc0dd\uc131 \uc911..."));
	if (bSearchingRooms)
	{
		bHostPending = true;
		return;
	}
	const FName ListenMap(*LobbyMap.ToSoftObjectPath().GetLongPackageName());
	SessionSubsystem->Deathmatch = RoomOptions->ReadOptions();
	SessionSubsystem->bAllowJoinInProgress = RoomOptions->AllowsJoin();
	const bool bIsLAN = SessionSubsystem->GetOnlineSubsystemName() == NULL_SUBSYSTEM;
	if (!SessionSubsystem->CreateSession(6, bIsLAN, RoomName, ListenMap))
	{
		OnHostComplete(false, NAME_None);
	}
}

void ULuxMainMenuWidget::OnLoginComplete(bool bWasSuccessful)
{
	if (bSearchingAfterLogin)
	{
		bSearchingAfterLogin = false;
		if (bWasSuccessful)
		{
			RefreshRooms();
		}
		else
		{
			RefreshRoomsButton->SetIsEnabled(true);
			RoomListStatus->SetText(NSLOCTEXT("LuxMenu", "SearchLoginFailed", "\ub85c\uadf8\uc778\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4."));
		}
		return;
	}
	if (!bHostPending)
	{
		return;
	}
	bHostPending = false;
	if (bWasSuccessful)
	{
		HostRoom();
	}
	else
	{
		OnHostComplete(false, NAME_None);
		HostStatusText->SetText(NSLOCTEXT("LuxMenu", "LoginFailed", "\ub85c\uadf8\uc778\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4."));
	}
}

void ULuxMainMenuWidget::RefreshRooms()
{
	if (bSearchingRooms || bJoiningRoom)
	{
		return;
	}
	RoomList->ClearChildren();
	if (!SessionSubsystem)
	{
		RoomListStatus->SetText(NSLOCTEXT("LuxMenu", "SearchUnavailable", "\ubc29 \ubaa9\ub85d\uc744 \ubd88\ub7ec\uc62c \uc218 \uc5c6\uc2b5\ub2c8\ub2e4."));
		return;
	}

	RefreshRoomsButton->SetIsEnabled(false);
	if (SessionSubsystem->GetOnlineSubsystemName() == EOS_SUBSYSTEM && !SessionSubsystem->IsLoggedIn())
	{
		bSearchingAfterLogin = true;
		RoomListStatus->SetText(NSLOCTEXT("LuxMenu", "SearchSigningIn", "\ub85c\uadf8\uc778 \uc911..."));
		if (!SessionSubsystem->IsOperationInProgress() && !SessionSubsystem->LoginEOS() && bSearchingAfterLogin)
		{
			OnLoginComplete(false);
		}
		return;
	}

	bSearchingRooms = true;
	RoomListStatus->SetText(NSLOCTEXT("LuxMenu", "SearchingRooms", "\ubc29\uc744 \ucc3e\uace0 \uc788\uc2b5\ub2c8\ub2e4..."));
	const bool bIsLAN = SessionSubsystem->GetOnlineSubsystemName() == NULL_SUBSYSTEM;
	if (!SessionSubsystem->FindSessions(50, bIsLAN) && bSearchingRooms)
	{
		OnFindRoomsComplete(false, 0);
	}
}

void ULuxMainMenuWidget::OnFindRoomsComplete(bool bWasSuccessful, int32 ResultCount)
{
	if (!bSearchingRooms)
	{
		return;
	}
	bSearchingRooms = false;
	RefreshRoomsButton->SetIsEnabled(true);
	if (bHostPending)
	{
		bHostPending = false;
		HostRoom();
		return;
	}
	if (!bWasSuccessful || !RoomEntryClass)
	{
		RoomListStatus->SetText(NSLOCTEXT("LuxMenu", "SearchFailed", "\ubc29 \ubaa9\ub85d\uc744 \ubd88\ub7ec\uc624\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4."));
		return;
	}
	if (ResultCount == 0)
	{
		RoomListStatus->SetText(NSLOCTEXT("LuxMenu", "NoRooms", "\ucc38\uac00\ud560 \uc218 \uc788\ub294 \ubc29\uc774 \uc5c6\uc2b5\ub2c8\ub2e4."));
		return;
	}

	RoomListStatus->SetText(FText::GetEmpty());
	for (const FLuxSessionSearchResult& Result : SessionSubsystem->GetSearchResults())
	{
		ULuxRoomEntryWidget* Entry = CreateWidget<ULuxRoomEntryWidget>(GetOwningPlayer(), RoomEntryClass);
		Entry->SetRoom(Result);
		Entry->OnJoinRequested.BindUObject(this, &ThisClass::JoinRoom);
		RoomList->AddChild(Entry);
	}
}

void ULuxMainMenuWidget::JoinRoom(int32 ResultIndex)
{
	if (!SessionSubsystem || bJoiningRoom)
	{
		return;
	}
	bJoiningRoom = true;
	RoomList->SetIsEnabled(false);
	RefreshRoomsButton->SetIsEnabled(false);
	MenuNavigation->SetIsEnabled(false);
	RoomListStatus->SetText(NSLOCTEXT("LuxMenu", "JoiningRoom", "\ubc29\uc5d0 \ucc38\uac00\ud558\ub294 \uc911..."));
	if (!SessionSubsystem->JoinSession(ResultIndex) && bJoiningRoom)
	{
		OnJoinRoomComplete(false, NAME_None);
	}
}

void ULuxMainMenuWidget::OnJoinRoomComplete(bool bWasSuccessful, FName SessionName)
{
	if (!bJoiningRoom)
	{
		return;
	}
	bJoiningRoom = false;
	if (!bWasSuccessful)
	{
		RoomList->SetIsEnabled(true);
		RefreshRoomsButton->SetIsEnabled(true);
		MenuNavigation->SetIsEnabled(true);
		RoomListStatus->SetText(NSLOCTEXT("LuxMenu", "JoinFailed", "\ubc29\uc5d0 \ucc38\uac00\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4. \ubc29\uc774 \uc885\ub8cc\ub418\uc5c8\uac70\ub098 \uac00\ub4dd \ucc3c\uc9c0 \ud655\uc778\ud574 \uc8fc\uc138\uc694."));
	}
}

void ULuxMainMenuWidget::OnHostComplete(bool bWasSuccessful, FName SessionName)
{
	if (!bWasSuccessful)
	{
		MenuNavigation->SetIsEnabled(true);
		CancelCreateButton->SetIsEnabled(true);
		RoomNameInput->SetIsEnabled(true);
		RoomOptions->SetIsEnabled(true);
		OnRoomNameChanged(RoomNameInput->GetText());
		HostStatusText->SetText(NSLOCTEXT("LuxMenu", "HostFailed", "\ubc29\uc744 \ub9cc\ub4e4\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4."));
	}
}
