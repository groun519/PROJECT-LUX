#include "UI/LuxMenuPlayerController.h"

#include "Blueprint/UserWidget.h"

void ALuxMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController() && MenuWidgetClass)
	{
		if (UUserWidget* Menu = CreateWidget<UUserWidget>(this, MenuWidgetClass))
		{
			Menu->AddToViewport();
			SetShowMouseCursor(true);
			SetInputMode(FInputModeUIOnly());
		}
	}
}
