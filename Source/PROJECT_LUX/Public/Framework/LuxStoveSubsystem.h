#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LuxStoveSubsystem.generated.h"

struct IStoveCallbackResult;
struct IStoveRestartAppIfNecessaryOutcome;
DECLARE_DELEGATE_OneParam(FLuxStoveStartComplete, bool);

UCLASS(Config = Game)
class PROJECT_LUX_API ULuxStoveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	bool Start(FLuxStoveStartComplete Completion);
	bool GetAccessToken(FString& OutToken) const;
	bool GetNickname(FString& OutNickname) const;

private:
	static void OnLauncherChecked(const IStoveCallbackResult* Result, const IStoveRestartAppIfNecessaryOutcome* Outcome);
	void FinishLauncherCheck(const IStoveCallbackResult* Result, const IStoveRestartAppIfNecessaryOutcome* Outcome);
	bool Tick(float DeltaTime);

	UPROPERTY(Config)
	FString Environment = TEXT("sandbox");

	UPROPERTY(Config)
	FString GameId;

	UPROPERTY(Config)
	FString AppKey;

	FLuxStoveStartComplete StartCompletion;
	FTSTicker::FDelegateHandle TickHandle;
	void* SdkLibrary = nullptr;
	bool bInitialized = false;
	bool bStarting = false;
};
