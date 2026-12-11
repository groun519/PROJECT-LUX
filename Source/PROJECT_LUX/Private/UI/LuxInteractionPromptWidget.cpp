#include "UI/LuxInteractionPromptWidget.h"

#include "Components/TextBlock.h"

void ULuxInteractionPromptWidget::SetInteractionLabel(const FText& Label)
{
	PromptText->SetText(FText::Format(NSLOCTEXT("LuxInteraction", "Prompt", "F  {0}"), Label));
}
