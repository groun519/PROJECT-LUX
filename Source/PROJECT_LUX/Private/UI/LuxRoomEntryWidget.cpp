#include "UI/LuxRoomEntryWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Framework/LuxSessionSubsystem.h"

void ULuxRoomEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	JoinRoomButton->OnClicked.AddDynamic(this, &ThisClass::JoinRoom);
}

void ULuxRoomEntryWidget::SetRoom(const FLuxSessionSearchResult& Result)
{
	ResultIndex = Result.ResultIndex;
	RoomNameText->SetText(Result.RoomName.IsEmpty()
		? NSLOCTEXT("LuxMenu", "UnnamedRoom", "\uc774\ub984 \uc5c6\ub294 \ubc29")
		: FText::FromString(Result.RoomName));
	PlayerCountText->SetText(FText::Format(INVTEXT("{0} / {1}"), Result.CurrentPlayers, Result.MaxPlayers));
	JoinRoomButton->SetIsEnabled(Result.CurrentPlayers < Result.MaxPlayers);
}

void ULuxRoomEntryWidget::JoinRoom()
{
	OnJoinRequested.ExecuteIfBound(ResultIndex);
}
