#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "LuxInteractable.generated.h"

class ALuxPlayerController;

UINTERFACE(BlueprintType)
class PROJECT_LUX_API ULuxInteractable : public UInterface
{
	GENERATED_BODY()
};

class PROJECT_LUX_API ILuxInteractable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionLabel() const;

	// Called locally; gameplay-changing interactions must be validated by the server.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void Interact(ALuxPlayerController* Player);
};
