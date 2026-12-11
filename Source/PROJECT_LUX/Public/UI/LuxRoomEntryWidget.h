#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LuxRoomEntryWidget.generated.h"

class UButton;
class UTextBlock;
struct FLuxSessionSearchResult;

DECLARE_DELEGATE_OneParam(FLuxRoomJoinRequested, int32);

UCLASS(Abstract)
class PROJECT_LUX_API ULuxRoomEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetRoom(const FLuxSessionSearchResult& Result);
	FLuxRoomJoinRequested OnJoinRequested;

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION() void JoinRoom();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RoomNameText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerCountText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> JoinRoomButton;

	int32 ResultIndex = INDEX_NONE;
};
