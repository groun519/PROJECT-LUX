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
	return bStartsCombat
		? NSLOCTEXT("LuxInteraction", "LabDoor", "전투 시작")
		: NSLOCTEXT("LuxInteraction", "LobbyTerminal", "실험 관리");
}

void ALuxLobbyTerminal::Interact_Implementation(ALuxPlayerController* Player)
{
	if (Player && Player->IsLocalController())
	{
		Player->OpenLobbyTerminal(bStartsCombat);
	}
}
