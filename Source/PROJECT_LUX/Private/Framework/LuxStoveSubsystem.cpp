#include "Framework/LuxStoveSubsystem.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

#if WITH_STOVE_PCSDK
#include "stove_api.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogLuxStove, Log, All);

bool ULuxStoveSubsystem::Start(FLuxStoveStartComplete Completion)
{
#if WITH_STOVE_PCSDK
	if (GIsEditor)
	{
		UE_LOG(LogLuxStove, Warning, TEXT("STOVE launcher authentication requires a standalone game process."));
		return false;
	}
	if (bInitialized)
	{
		Completion.ExecuteIfBound(true);
		return true;
	}
	if (bStarting || GameId.IsEmpty() || AppKey.IsEmpty())
	{
		UE_LOG(LogLuxStove, Warning, TEXT("STOVE SDK is busy or its GameId/AppKey is not configured."));
		return false;
	}
	if (!SdkLibrary)
	{
		const FString LibraryPath = GIsEditor
			? FPaths::Combine(FPaths::ProjectDir(), TEXT("ThirdParty/StovePCSDK/dll/x64/BaseSDK.dll"))
			: FPaths::Combine(FPlatformProcess::BaseDir(), TEXT("BaseSDK.dll"));
		SdkLibrary = FPlatformProcess::GetDllHandle(*FPaths::ConvertRelativePathToFull(LibraryPath));
		if (!SdkLibrary)
		{
			UE_LOG(LogLuxStove, Error, TEXT("Could not load the STOVE PC SDK library."));
			return false;
		}
	}

	IStoveRestartAppIfNecessaryParam* Parameters = static_cast<IStoveRestartAppIfNecessaryParam*>(
		Stove_CreateParam(k_EStoveBaseTypeKind_RestartAppIfNecessaryParam));
	if (!Parameters)
	{
		return false;
	}
	Parameters->SetEnvironment(*Environment);
	Parameters->SetGameId(*GameId);
	Parameters->SetAppKey(*AppKey);
	Parameters->SetWaitTimeMilliSec(60000);
	Parameters->SetLaunchStoveLauncher(true);
	StartCompletion = MoveTemp(Completion);
	bStarting = true;
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::Tick));
	Stove_RestartAppIfNecessary(Parameters, &ThisClass::OnLauncherChecked, this);
	Parameters->Destroy();
	return true;
#else
	UE_LOG(LogLuxStove, Warning, TEXT("STOVE PC SDK is not installed for this build."));
	return false;
#endif
}

void ULuxStoveSubsystem::OnLauncherChecked(const IStoveCallbackResult* Result, const IStoveRestartAppIfNecessaryOutcome* Outcome)
{
#if WITH_STOVE_PCSDK
	if (Result && Result->GetUserData())
	{
		static_cast<ULuxStoveSubsystem*>(Result->GetUserData())->FinishLauncherCheck(Result, Outcome);
	}
#endif
}

void ULuxStoveSubsystem::FinishLauncherCheck(const IStoveCallbackResult* Result, const IStoveRestartAppIfNecessaryOutcome* Outcome)
{
#if WITH_STOVE_PCSDK
	if (!bStarting)
	{
		return;
	}
	bStarting = false;
	if (Result->GetResult() && Result->GetResult()->IsSuccessful() && Outcome)
	{
		if (Outcome->IsRestartRequired())
		{
			FPlatformMisc::RequestExit(false);
		}
		else
		{
			IStoveResult* InitResult = Stove_Initialize(nullptr);
			bInitialized = InitResult && InitResult->IsSuccessful();
			if (InitResult)
			{
				if (!bInitialized)
				{
					UE_LOG(LogLuxStove, Warning, TEXT("STOVE initialization failed: %u"), InitResult->GetResultCode());
					if (IStoveResult* CleanupResult = Stove_Uninitialize())
					{
						CleanupResult->Destroy();
					}
				}
				InitResult->Destroy();
			}
		}
	}
	else
	{
		UE_LOG(LogLuxStove, Warning, TEXT("STOVE launcher verification failed: %u"),
			Result->GetResult() ? Result->GetResult()->GetResultCode() : 0);
	}
	FLuxStoveStartComplete Completion = MoveTemp(StartCompletion);
	Completion.ExecuteIfBound(bInitialized);
#endif
}

bool ULuxStoveSubsystem::GetAccessToken(FString& OutToken) const
{
	OutToken.Reset();
#if WITH_STOVE_PCSDK
	if (!bInitialized)
	{
		return false;
	}
	wchar_t Token[4096] = {};
	IStoveResult* Result = Stove_GetAccessToken(Token, UE_ARRAY_COUNT(Token));
	const bool bSucceeded = Result && Result->IsSuccessful();
	if (Result)
	{
		Result->Destroy();
	}
	if (bSucceeded)
	{
		OutToken = Token;
	}
	return bSucceeded && !OutToken.IsEmpty();
#else
	return false;
#endif
}

bool ULuxStoveSubsystem::GetNickname(FString& OutNickname) const
{
	OutNickname.Reset();
#if WITH_STOVE_PCSDK
	if (!bInitialized)
	{
		return false;
	}
	IStoveUser* User = nullptr;
	IStoveResult* Result = Stove_GetUser(&User);
	if (Result && Result->IsSuccessful() && User && User->GetNickName())
	{
		OutNickname = User->GetNickName();
		OutNickname.TrimStartAndEndInline();
	}
	if (User)
	{
		User->Destroy();
	}
	if (Result)
	{
		Result->Destroy();
	}
#endif
	return !OutNickname.IsEmpty();
}

bool ULuxStoveSubsystem::Tick(float DeltaTime)
{
#if WITH_STOVE_PCSDK
	Stove_RunCallback();
#endif
	if (!bStarting && !bInitialized)
	{
		TickHandle.Reset();
		return false;
	}
	return true;
}

void ULuxStoveSubsystem::Deinitialize()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
#if WITH_STOVE_PCSDK
	const bool bNeedsUninitialize = bInitialized || bStarting;
#endif
	StartCompletion.Unbind();
	bStarting = false;
#if WITH_STOVE_PCSDK
	if (bNeedsUninitialize)
	{
		if (IStoveResult* Result = Stove_Uninitialize())
		{
			Result->Destroy();
		}
	}
#endif
	bInitialized = false;
	if (SdkLibrary)
	{
		FPlatformProcess::FreeDllHandle(SdkLibrary);
		SdkLibrary = nullptr;
	}
	Super::Deinitialize();
}
