#include "UI/LuxInGameMenuWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/LuxDeathmatchGameState.h"
#include "Framework/LuxSessionSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "InputCoreTypes.h"
#include "Player/LuxPlayerController.h"
#include "UI/LuxRoomOptions.h"
#include "UI/LuxSettingsWidget.h"

void ULuxInGameMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	ResumeButton->OnClicked.AddDynamic(this, &ThisClass::Resume);
	StartCombatButton->OnClicked.AddDynamic(this, &ThisClass::StartCombat);
	ManageButton->OnClicked.AddDynamic(this, &ThisClass::OpenRoom);
	BackButton->OnClicked.AddDynamic(this, &ThisClass::Back);
	ApplyButton->OnClicked.AddDynamic(this, &ThisClass::ApplyRoom);
	RestartButton->OnClicked.AddDynamic(this, &ThisClass::AskRestart);
	LobbyButton->OnClicked.AddDynamic(this, &ThisClass::AskLobby);
	ConfirmButton->OnClicked.AddDynamic(this, &ThisClass::Confirm);
	CancelButton->OnClicked.AddDynamic(this, &ThisClass::Back);
	RematchButton->OnClicked.AddDynamic(this, &ThisClass::AskRestart);
	ReturnButton->OnClicked.AddDynamic(this, &ThisClass::AskLobby);
	ExitButton->OnClicked.AddDynamic(this, &ThisClass::LeaveRoom);
	SettingsButton->OnClicked.AddDynamic(this, &ThisClass::OpenSettings);
	LeaveButton->OnClicked.AddDynamic(this, &ThisClass::LeaveRoom);
}

void ULuxInGameMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	const UWorld* World = GetWorld();
	const bool bHost = World->GetNetMode() == NM_ListenServer;
	bInMatch = World->GetGameState<ALuxDeathmatchGameState>() != nullptr;
	SetPage(MenuPage);
	StartCombatButton->SetVisibility(ESlateVisibility::Collapsed);
	ManageButton->SetVisibility(bHost && bInMatch ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	StatusText->SetText(FText::GetEmpty());
}

void ULuxInGameMenuWidget::NativeDestruct()
{
	if (ULuxSessionSubsystem* Session = GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>())
	{
		Session->OnDestroySessionComplete.RemoveDynamic(this, &ThisClass::OnLeaveComplete);
	}
	Super::NativeDestruct();
}

FReply ULuxInGameMenuWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
	if (KeyEvent.GetKey() == EKeys::Escape)
	{
		if (ResultPage->GetVisibility() != ESlateVisibility::Collapsed)
		{
			return FReply::Handled();
		}
		if (MenuPage->GetVisibility() == ESlateVisibility::Collapsed || Settings->GetVisibility() != ESlateVisibility::Collapsed)
		{
			Back();
		}
		else
		{
			Resume();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, KeyEvent);
}

void ULuxInGameMenuWidget::Resume()
{
	if (!bLeaving)
	{
		GetOwningPlayer<ALuxPlayerController>()->CloseInGameMenu();
	}
}

void ULuxInGameMenuWidget::OpenLobbyTerminal(bool bStartCombat)
{
	const UWorld* World = GetWorld();
	if (UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) != LobbyMap.ToSoftObjectPath().GetLongPackageName())
	{
		return;
	}
	if (World->GetNetMode() != NM_ListenServer)
	{
		StatusText->SetText(NSLOCTEXT("LuxMenu", "HostOnly", "방장만 사용할 수 있습니다."));
		return;
	}
	(bStartCombat ? StartCombatButton : ManageButton)->SetVisibility(ESlateVisibility::Visible);
}

void ULuxInGameMenuWidget::StartCombat()
{
	if (StartCombatButton->GetVisibility() == ESlateVisibility::Visible)
	{
		RoomOptions->LoadOptions(false);
		Travel(false);
	}
}

void ULuxInGameMenuWidget::SetPage(UWidget* Page)
{
	Settings->SetVisibility(ESlateVisibility::Collapsed);
	for (UWidget* Candidate : { MenuPage.Get(), ManagePage.Get(), ConfirmPage.Get(), ResultPage.Get() })
	{
		Candidate->SetVisibility(Candidate == Page ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void ULuxInGameMenuWidget::Back()
{
	SetPage(ConfirmPage->GetVisibility() == ESlateVisibility::Visible ? ManagePage : MenuPage);
	SetKeyboardFocus();
}

void ULuxInGameMenuWidget::OpenRoom()
{
	RoomOptions->LoadOptions(bInMatch);
	RestartButton->SetVisibility(bInMatch ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	LobbyButton->SetVisibility(RestartButton->GetVisibility());
	SetPage(ManagePage);
}

void ULuxInGameMenuWidget::ApplyRoom()
{
	if (GetWorld()->GetNetMode() != NM_ListenServer || bLeaving || GetWorld()->IsInSeamlessTravel() || !GetWorld()->NextURL.IsEmpty())
	{
		return;
	}
	const FLuxDeathmatchSettings Options = RoomOptions->ReadOptions();
	if (bInMatch && UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()) != Options.Map.ToSoftObjectPath().GetLongPackageName())
	{
		Ask(EAction::ChangeMap, NSLOCTEXT("LuxMenu", "ChangeMap", "맵을 변경하고 점수를 초기화할까요?"));
		return;
	}
	auto* Room = GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>();
	Room->Deathmatch = Options;
	Room->bAllowJoinInProgress = RoomOptions->AllowsJoin();
	if (bInMatch)
	{
		Room->SetRoomOpen(Room->bAllowJoinInProgress);
	}
	Back();
}

void ULuxInGameMenuWidget::AskRestart()
{
	Ask(EAction::Restart, NSLOCTEXT("LuxMenu", "Restart", "현재 점수를 초기화하고 다시 시작할까요?"));
}

void ULuxInGameMenuWidget::AskLobby()
{
	Ask(EAction::Lobby, NSLOCTEXT("LuxMenu", "ToLobby", "경기를 종료하고 모두 로비로 돌아갈까요?"));
}

void ULuxInGameMenuWidget::Ask(EAction Action, const FText& Message)
{
	PendingAction = Action;
	if (ResultPage->GetVisibility() == ESlateVisibility::Visible)
	{
		Confirm();
		return;
	}
	ConfirmText->SetText(Message);
	SetPage(ConfirmPage);
}

void ULuxInGameMenuWidget::Confirm()
{
	if (PendingAction == EAction::Restart)
	{
		RoomOptions->LoadOptions(true);
	}
	Travel(PendingAction == EAction::Lobby);
}

void ULuxInGameMenuWidget::Travel(bool bLobby)
{
	if (bLeaving || GetWorld()->IsInSeamlessTravel() || GetWorld()->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	auto* Room = GetGameInstance()->GetSubsystem<ULuxSessionSubsystem>();
	const FLuxDeathmatchSettings Options = bLobby ? Room->Deathmatch : RoomOptions->ReadOptions();
	const bool bJoin = bLobby ? Room->bAllowJoinInProgress : RoomOptions->AllowsJoin();
	if (Room->TravelToRoomMap(bLobby ? LobbyMap : Options.Map, bLobby || bJoin))
	{
		Room->Deathmatch = Options;
		Room->bAllowJoinInProgress = bJoin;
		return;
	}
	const FText Error = NSLOCTEXT("LuxMenu", "TravelFailed", "맵을 불러올 수 없습니다.");
	if (ResultPage->GetVisibility() == ESlateVisibility::Visible)
	{
		MatchLabel->SetText(Error);
	}
	else
	{
		SetPage(MenuPage);
		StatusText->SetText(Error);
	}
}

void ULuxInGameMenuWidget::ShowResult()
{
	const auto* State = GetWorld()->GetGameState<ALuxDeathmatchGameState>();
	const TArray<FLuxStanding> Table = State->GetStandings();
	Winner->SetText(FText::Format(NSLOCTEXT("LuxMenu", "Winner", "{0} 승리"), FText::FromString(Table[0].Name)));
	FString Names;
	FString Scores;
	for (int32 Index = 0; Index < Table.Num(); ++Index)
	{
		const TCHAR* Prefix = Index ? TEXT("\n") : TEXT("");
		Names += FString::Printf(TEXT("%s%02d    %s"), Prefix, Index + 1, *Table[Index].Name);
		Scores += FString::Printf(TEXT("%s%d"), Prefix, Table[Index].Score);
	}
	Rankings->SetText(FText::FromString(Names));
	Points->SetText(FText::FromString(Scores));
	const bool bHost = GetWorld()->GetNetMode() == NM_ListenServer;
	RematchButton->SetVisibility(bHost ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	ReturnButton->SetVisibility(RematchButton->GetVisibility());
	Waiting->SetVisibility(bHost ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	ExitButton->SetVisibility(Waiting->GetVisibility());
	SetPage(ResultPage);
	SetKeyboardFocus();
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
		if (AGameModeBase* Host = GetWorld()->GetAuthGameMode())
		{
			Host->ReturnToMainMenuHost();
		}
		else
		{
			GetGameInstance()->ReturnToMainMenu();
		}
	}
	else
	{
		LeaveButton->SetIsEnabled(true);
		UTextBlock* Message = ResultPage->GetVisibility() == ESlateVisibility::Visible ? Waiting : StatusText;
		Message->SetText(NSLOCTEXT("LuxMenu", "LeaveFailed", "\ubc29\uc5d0\uc11c \ub098\uac00\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4."));
	}
}
