#include "Interaction/LuxLobbyTerminal.h"

#include "Components/StaticMeshComponent.h"
#include "Player/LuxPlayerController.h"

ALuxLobbyTerminal::ALuxLobbyTerminal()
{
	TerminalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TerminalMesh"));
	SetRootComponent(TerminalMesh);
	TerminalMesh->SetCollisionProfileName(TEXT("BlockAll"));
}

FText ALuxLobbyTerminal::GetInteractionLabel_Implementation() const
{
	return NSLOCTEXT("LuxInteraction", "LobbyTerminal", "\uc2e4\ud5d8 \uad00\ub9ac");
}

void ALuxLobbyTerminal::Interact_Implementation(ALuxPlayerController* Player)
{
	if (Player && Player->IsLocalController())
	{
		Player->OpenLobbyTerminal();
	}
}
