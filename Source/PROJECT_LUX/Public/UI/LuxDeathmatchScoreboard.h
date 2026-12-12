#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LuxDeathmatchScoreboard.generated.h"

class UTextBlock;

UCLASS(Abstract)
class PROJECT_LUX_API ULuxDeathmatchScoreboard : public UUserWidget
{
	GENERATED_BODY()

public:
	void StartRespawn(double Deadline, int32 Duration);

protected:
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Heading;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Scores;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RespawnNumber;

	float RefreshTime = 0.0f;
	double RespawnAt = 0.0;
	float RespawnDuration = 0.0f;
	float Remaining = 0.0f;
};
