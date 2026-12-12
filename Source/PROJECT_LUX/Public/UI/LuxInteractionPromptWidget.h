#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LuxInteractionPromptWidget.generated.h"

class UTextBlock;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxInteractionPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetInteractionLabel(const FText& Label, const FText& Key);

private:
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PromptText;
};
