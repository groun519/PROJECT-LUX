#pragma once

#include "Animation/AnimNotifies/AnimNotify_PlaySound.h"
#include "LuxFootstepNotify.generated.h"

UCLASS(meta = (DisplayName = "Lux Footstep"))
class PROJECT_LUX_API ULuxFootstepNotify : public UAnimNotify_PlaySound
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
