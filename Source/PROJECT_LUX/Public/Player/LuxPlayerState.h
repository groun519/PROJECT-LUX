#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "LuxPlayerState.generated.h"

UCLASS()
class PROJECT_LUX_API ALuxPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	FString GetVoiceId() const;
};
