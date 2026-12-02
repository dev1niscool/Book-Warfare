#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "BWPlayerState.generated.h"

UCLASS()
class BOOKWARFARE_API ABWPlayerState : public APlayerState
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) int32 House = INDEX_NONE;
    UPROPERTY(Replicated) int32 Streak = 0;
    UPROPERTY(Replicated) int32 TotalStamps = 0;
    double LastStampAt = -100000.0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};
