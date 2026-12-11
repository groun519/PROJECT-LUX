#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LuxDeathmatchScoreboard.generated.h"

class UTextBlock;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxDeathmatchScoreboard : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Scores;

	float RefreshTime = 0.0f;
};
