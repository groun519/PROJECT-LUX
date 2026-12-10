#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LuxMenuPlayerController.generated.h"

class UUserWidget;

UCLASS()
class PROJECT_LUX_API ALuxMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	TSubclassOf<UUserWidget> MenuWidgetClass;
};
