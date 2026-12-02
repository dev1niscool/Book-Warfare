#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "BWBotController.generated.h"

class ABWCharacter;

UCLASS()
class BOOKWARFARE_API ABWBotController : public AAIController
{
    GENERATED_BODY()
public:
    ABWBotController();
    virtual void Tick(float DeltaSeconds) override;

private:
    ABWCharacter* ChooseReader() const;
    ABWCharacter* NearbyPartner(const ABWCharacter& Book, int32 House) const;
    bool HasOpenApproach(const ABWCharacter& Book, const FVector& Point) const;
    void PickTravelDirection(ABWCharacter& Book, const FVector& Goal);
    void RememberReader(const ABWCharacter& Book, ABWCharacter* Reader);
    FVector NextFootstep(const ABWCharacter& Book, const FVector& Reader);

    TWeakObjectPtr<ABWCharacter> Skater;
    TWeakObjectPtr<ABWCharacter> Leader;
    TWeakObjectPtr<ABWCharacter> Partner;
    TArray<FVector> Footsteps;
    FVector StartPlace=FVector::ZeroVector;
    FVector LastPosition=FVector::ZeroVector;
    FVector WalkDirection=FVector::ZeroVector;
    double Angle=0, TurnRate=.31, LapRadius=580;
    double NextLook=0, NextMove=0, NextPass=0, NextHop=0, NextCheck=0, NextRegroup=0;
    int32 DetourSide=1;
};
