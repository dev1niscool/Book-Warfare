#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "BWBotController.generated.h"

class ABWBook;

UCLASS()
class BOOKWARFARE_API ABWBotController : public AAIController
{
    GENERATED_BODY()
public:
    ABWBotController();
    virtual void Tick(float DeltaSeconds) override;

private:
    TWeakObjectPtr<ABWBook> Target;
    double NextAttempt = 0;
    double PickAgain = 0;
    float Side = 1;
};
