#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BWMenuSession.generated.h"

// Failed client travel can replace the controller with a new one on the default map.
UCLASS()
class UBWMenuSession : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    FString TravelIssue;
    double ReportedAt = 0;
};
