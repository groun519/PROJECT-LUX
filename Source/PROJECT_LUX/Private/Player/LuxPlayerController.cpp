#include "Player/LuxPlayerController.h"

#include "Debug/LuxCheatManager.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/World.h"
#include "Framework/LuxSessionSubsystem.h"
#include "Framework/LuxStoveSubsystem.h"
#include "Interaction/LuxInteractable.h"
#include "Player/LuxCharacter.h"
#include "UI/LuxInGameMenuWidget.h"
#include "UI/LuxInteractionPromptWidget.h"
#include "Weapons/LuxRevolver.h"

ALuxPlayerController::ALuxPlayerController()
{
	CheatClass = ULuxCheatManager::StaticClass();
}

void ALuxPlayerController::BeginPlayingState()
{
	Super::BeginPlayingState();

	if (IsLocalController())
	{
		FString Nickname;
		const ULuxStoveSubsystem* Stove = GetGameInstance()->GetSubsystem<ULuxStoveSubsystem>();
		if (Stove && Stove->GetNickname(Nickname))
		{
			SetName(Nickname);
		}
	}

	if (IsLocalController() && (!InGameMenu || !InGameMenu->IsInViewport()))
	{
		SetShowMouseCursor(false);
		SetInputMode(FInputModeGameOnly());
	}
}

void ALuxPlayerController::PlayerTick(float DeltaSeconds)
{
	Super::PlayerTick(DeltaSeconds);
	if (IsLocalController())
	{
		UpdateInteractionFocus();
	}
}

void ALuxPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (MenuAction)
	{
		CastChecked<UEnhancedInputComponent>(InputComponent)->BindAction(MenuAction, ETriggerEvent::Started, this, &ThisClass::OpenInGameMenu);
	}
	if (InteractAction)
	{
		CastChecked<UEnhancedInputComponent>(InputComponent)->BindAction(InteractAction, ETriggerEvent::Started, this, &ThisClass::Interact);
	}
}

void ALuxPlayerController::OpenLobbyTerminal(bool bStartCombat)
{
	OpenInGameMenu();
	if (InGameMenu)
	{
		InGameMenu->OpenLobbyTerminal(bStartCombat);
	}
}

void ALuxPlayerController::ShowMatchResult()
{
	OpenInGameMenu();
	if (InGameMenu)
	{
		InGameMenu->ShowResult();
	}
}

void ALuxPlayerController::OpenInGameMenu()
{
	if (!IsLocalController() || !InGameMenuClass || (InGameMenu && InGameMenu->IsInViewport()))
	{
		return;
	}
	if (!InGameMenu)
	{
		InGameMenu = CreateWidget<ULuxInGameMenuWidget>(this, InGameMenuClass);
	}
	InGameMenu->AddToViewport(100);
	FocusedInteractable.Reset();
	if (InteractionPrompt)
	{
		InteractionPrompt->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (ALuxCharacter* ControlledCharacter = Cast<ALuxCharacter>(GetPawn()))
	{
		ControlledCharacter->CancelHeldActions();
	}
	InputComponent->bBlockInput = true;
	SetShowMouseCursor(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(InGameMenu->TakeWidget());
	SetInputMode(InputMode);
}

void ALuxPlayerController::UpdateInteractionFocus()
{
	AActor* Target = nullptr;
	const ALuxCharacter* ControlledCharacter = Cast<ALuxCharacter>(GetPawn());
	if (ControlledCharacter && !ControlledCharacter->IsDead() && (!InGameMenu || !InGameMenu->IsInViewport()))
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		GetPlayerViewPoint(ViewLocation, ViewRotation);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LuxInteraction), false, ControlledCharacter);
		Params.AddIgnoredActor(ControlledCharacter->GetEquippedRevolver());
		FHitResult Hit;
		GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * 250.0f, ECC_Visibility, Params);
		if (AActor* HitActor = Hit.GetActor(); HitActor && HitActor->Implements<ULuxInteractable>())
		{
			Target = HitActor;
		}
	}

	if (FocusedInteractable.Get() == Target && !FocusedInteractable.IsStale())
	{
		return;
	}
	FocusedInteractable = Target;
	if (Target && !InteractionPrompt && InteractionPromptClass)
	{
		InteractionPrompt = CreateWidget<ULuxInteractionPromptWidget>(this, InteractionPromptClass);
		InteractionPrompt->AddToViewport(50);
	}
	if (InteractionPrompt)
	{
		if (Target)
		{
			const auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
			const TArray<FKey> Keys = Input ? Input->QueryKeysMappedToAction(InteractAction) : TArray<FKey>();
			InteractionPrompt->SetInteractionLabel(ILuxInteractable::Execute_GetInteractionLabel(Target),
				Keys.IsEmpty() ? FText::GetEmpty() : Keys[0].GetDisplayName());
		}
		InteractionPrompt->SetVisibility(Target ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void ALuxPlayerController::Interact()
{
	UpdateInteractionFocus();
	if (AActor* Target = FocusedInteractable.Get())
	{
		ILuxInteractable::Execute_Interact(Target, this);
	}
}

void ALuxPlayerController::CloseInGameMenu()
{
	if (InGameMenu)
	{
		InGameMenu->RemoveFromParent();
	}
	InputComponent->bBlockInput = false;
	SetShowMouseCursor(false);
	SetInputMode(FInputModeGameOnly());
}

ULuxSessionSubsystem* ALuxPlayerController::GetLuxSessionSubsystem() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<ULuxSessionSubsystem>() : nullptr;
}

ALuxRevolver* ALuxPlayerController::GetEquippedRevolver() const
{
	const ALuxCharacter* LuxCharacter = Cast<ALuxCharacter>(GetPawn());
	return LuxCharacter ? LuxCharacter->GetEquippedRevolver() : nullptr;
}

void ALuxPlayerController::LuxSessionCreate(int32 MaxPlayers, bool bIsLAN)
{
	if (ULuxSessionSubsystem* SessionSubsystem = GetLuxSessionSubsystem())
	{
		SessionSubsystem->CreateSession(MaxPlayers, bIsLAN);
	}
}

void ALuxPlayerController::LuxSessionFind(int32 MaxSearchResults, bool bIsLAN)
{
	if (ULuxSessionSubsystem* SessionSubsystem = GetLuxSessionSubsystem())
	{
		SessionSubsystem->FindSessions(MaxSearchResults, bIsLAN);
	}
}

void ALuxPlayerController::LuxSessionJoin(int32 SearchResultIndex)
{
	if (ULuxSessionSubsystem* SessionSubsystem = GetLuxSessionSubsystem())
	{
		SessionSubsystem->JoinSession(SearchResultIndex);
	}
}

void ALuxPlayerController::LuxSessionFindAndJoin(bool bIsLAN)
{
	ULuxSessionSubsystem* SessionSubsystem = GetLuxSessionSubsystem();
	if (!SessionSubsystem || bDevelopmentJoinFirstResult)
	{
		return;
	}

	// Development-only convenience for session validation; this does not define the final join UX.
	bDevelopmentJoinFirstResult = true;
	SessionSubsystem->OnFindSessionsComplete.RemoveDynamic(this, &ALuxPlayerController::HandleDevelopmentFindSessionsComplete);
	SessionSubsystem->OnFindSessionsComplete.AddDynamic(this, &ALuxPlayerController::HandleDevelopmentFindSessionsComplete);
	if (!SessionSubsystem->FindSessions(50, bIsLAN))
	{
		SessionSubsystem->OnFindSessionsComplete.RemoveDynamic(this, &ALuxPlayerController::HandleDevelopmentFindSessionsComplete);
		bDevelopmentJoinFirstResult = false;
	}
}

void ALuxPlayerController::LuxSessionDestroy()
{
	if (ULuxSessionSubsystem* SessionSubsystem = GetLuxSessionSubsystem())
	{
		SessionSubsystem->DestroySession();
	}
}

void ALuxPlayerController::LuxSessionStatus()
{
	const ULuxSessionSubsystem* SessionSubsystem = GetLuxSessionSubsystem();
	if (!SessionSubsystem)
	{
		UE_LOG(LogTemp, Warning, TEXT("LuxSessionStatus: Session Subsystem is unavailable."));
		return;
	}

	UE_LOG(
		LogTemp,
		Display,
		TEXT("LuxSessionStatus: OSS=%s Active=%s Busy=%s SearchResults=%d"),
		*SessionSubsystem->GetOnlineSubsystemName().ToString(),
		*SessionSubsystem->GetActiveSessionName().ToString(),
		SessionSubsystem->IsOperationInProgress() ? TEXT("true") : TEXT("false"),
		SessionSubsystem->GetSearchResults().Num()
	);
}

void ALuxPlayerController::LuxLoadRound(FString RoundType, int32 ReloadPosition)
{
#if UE_BUILD_SHIPPING
	(void)RoundType;
	(void)ReloadPosition;
	return;
#else
	if (ReloadPosition < 1 || ReloadPosition > ALuxRevolver::ChamberCount)
	{
		UE_LOG(LogTemp, Warning, TEXT("LuxLoadRound: reload position must be between 1 and 6."));
		return;
	}

	ELuxRevolverRoundType ParsedRoundType = ELuxRevolverRoundType::Empty;
	if (RoundType.Equals(TEXT("Live"), ESearchCase::IgnoreCase))
	{
		ParsedRoundType = ELuxRevolverRoundType::Live;
	}
	else if (RoundType.Equals(TEXT("Blank"), ESearchCase::IgnoreCase))
	{
		ParsedRoundType = ELuxRevolverRoundType::Blank;
	}
	else if (RoundType.Equals(TEXT("Rubber"), ESearchCase::IgnoreCase))
	{
		ParsedRoundType = ELuxRevolverRoundType::Rubber;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("LuxLoadRound: expected Live, Blank, or Rubber."));
		return;
	}

	if (HasAuthority())
	{
		if (ALuxRevolver* Revolver = GetEquippedRevolver())
		{
			// This development driver intentionally enters through the production insertion path.
			Revolver->BeginRoundInsertion(ReloadPosition, ParsedRoundType);
		}
		return;
	}

	ServerLoadRoundForDevelopment(ParsedRoundType, static_cast<uint8>(ReloadPosition));
#endif
}

void ALuxPlayerController::ServerLoadRoundForDevelopment_Implementation(
	ELuxRevolverRoundType RoundType,
	uint8 ReloadPosition)
{
#if UE_BUILD_SHIPPING
	(void)RoundType;
	(void)ReloadPosition;
#else
	if (ALuxRevolver* Revolver = GetEquippedRevolver())
	{
		// This development driver intentionally enters through the production insertion path.
		Revolver->BeginRoundInsertion(ReloadPosition, RoundType);
	}
#endif
}

void ALuxPlayerController::HandleDevelopmentFindSessionsComplete(bool bWasSuccessful, int32 ResultCount)
{
	ULuxSessionSubsystem* SessionSubsystem = GetLuxSessionSubsystem();
	if (!SessionSubsystem)
	{
		bDevelopmentJoinFirstResult = false;
		return;
	}

	SessionSubsystem->OnFindSessionsComplete.RemoveDynamic(this, &ALuxPlayerController::HandleDevelopmentFindSessionsComplete);
	bDevelopmentJoinFirstResult = false;
	if (bWasSuccessful && ResultCount > 0)
	{
		SessionSubsystem->JoinSession(0);
	}
}
