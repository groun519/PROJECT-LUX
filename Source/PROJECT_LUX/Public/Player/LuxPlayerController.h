#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LuxPlayerController.generated.h"

enum class ELuxRevolverRoundType : uint8;
class ALuxRevolver;
class ULuxSessionSubsystem;
class ULuxInGameMenuWidget;
class ULuxInteractionPromptWidget;
class UInputAction;

UCLASS()
class PROJECT_LUX_API ALuxPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ALuxPlayerController();
	virtual void BeginPlayingState() override;
	virtual void PlayerTick(float DeltaSeconds) override;
	virtual void SetupInputComponent() override;
	void CloseInGameMenu();
	void OpenLobbyTerminal();

	UFUNCTION(Exec)
	void LuxSessionCreate(int32 MaxPlayers = 6, bool bIsLAN = true);

	UFUNCTION(Exec)
	void LuxSessionFind(int32 MaxSearchResults = 50, bool bIsLAN = true);

	UFUNCTION(Exec)
	void LuxSessionJoin(int32 SearchResultIndex = 0);

	UFUNCTION(Exec)
	void LuxSessionFindAndJoin(bool bIsLAN = true);

	UFUNCTION(Exec)
	void LuxSessionDestroy();

	UFUNCTION(Exec)
	void LuxSessionStatus();

	UFUNCTION(Exec, BlueprintCallable, Category = "Development|Revolver", meta = (DevelopmentOnly))
	void LuxLoadRound(FString RoundType, int32 ReloadPosition = 1);

private:
	void OpenInGameMenu();
	void ShowInGameMenu(bool bFromLobbyTerminal);
	void UpdateInteractionFocus();
	void Interact();
	ULuxSessionSubsystem* GetLuxSessionSubsystem() const;
	ALuxRevolver* GetEquippedRevolver() const;

	UFUNCTION(Server, Reliable)
	void ServerLoadRoundForDevelopment(ELuxRevolverRoundType RoundType, uint8 ReloadPosition);

	UFUNCTION()
	void HandleDevelopmentFindSessionsComplete(bool bWasSuccessful, int32 ResultCount);

	bool bDevelopmentJoinFirstResult = false;

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	TObjectPtr<UInputAction> MenuAction;

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	TSubclassOf<ULuxInGameMenuWidget> InGameMenuClass;

	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	TSubclassOf<ULuxInteractionPromptWidget> InteractionPromptClass;

	UPROPERTY(Transient)
	TObjectPtr<ULuxInGameMenuWidget> InGameMenu;

	UPROPERTY(Transient)
	TObjectPtr<ULuxInteractionPromptWidget> InteractionPrompt;

	TWeakObjectPtr<AActor> FocusedInteractable;
};
