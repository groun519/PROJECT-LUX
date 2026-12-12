#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/LuxInteractable.h"
#include "LuxLobbyTerminal.generated.h"

class UStaticMeshComponent;

UCLASS()
class PROJECT_LUX_API ALuxLobbyTerminal : public AActor, public ILuxInteractable
{
	GENERATED_BODY()

public:
	ALuxLobbyTerminal();
	virtual FText GetInteractionLabel_Implementation() const override;
	virtual void Interact_Implementation(ALuxPlayerController* Player) override;

private:
	UPROPERTY(EditInstanceOnly, Category = "Terminal")
	bool bStartsCombat = false;

	UPROPERTY(VisibleAnywhere, Category = "Terminal")
	TObjectPtr<UStaticMeshComponent> TerminalMesh;
};
