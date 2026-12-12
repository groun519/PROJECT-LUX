#include "UI/LuxInteractionPromptWidget.h"

#include "Components/TextBlock.h"

void ULuxInteractionPromptWidget::SetInteractionLabel(const FText& Label, const FText& Key)
{
	PromptText->SetText(Key.IsEmpty() ? Label : FText::Format(NSLOCTEXT("LuxInteraction", "Prompt", "{0}  {1}"), Key, Label));
}
