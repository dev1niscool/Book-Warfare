#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "BWBotController.generated.h"

class ABWCharacter;
struct FBWVenue;

UCLASS()
class BOOKWARFARE_API ABWBotController : public AAIController
{
    GENERATED_BODY()
public:
    ABWBotController();
    virtual void Tick(float DeltaSeconds) override;

private:
    void StartLap(ABWCharacter* Book, const FBWVenue& Field, double Now);
    void SkateLap(ABWCharacter* Book, const FBWVenue& Field, float DeltaSeconds, double Now);
    ABWCharacter* NextPartner(int32 House, const FBWVenue& Field);

    TWeakObjectPtr<ABWCharacter> Skater;
    TWeakObjectPtr<ABWCharacter> Partner;
    FVector LastPosition = FVector::ZeroVector;
    double Angle = 0;
    double TurnRate = .32;
    double Lane = .5;
    double NextCheck = 0;
    double NextPass = 0;
    double NextHop = 0;
    double NextPartnerCheck = 0;
    double ChangePartnerAt = 0;
    int32 PartnerIndex = 0;
    int32 VenueIndex = INDEX_NONE;
    int32 RoundNumber = INDEX_NONE;
};
