#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BWCampus.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class USkyLightComponent;

struct FBWVenue
{
    FString Name;
    FVector Center; // Surface under the pitch, centimetres.
    float Radius;
};

UCLASS()
class BOOKWARFARE_API ABWCampus : public AActor
{
    GENERATED_BODY()

public:
    ABWCampus();
    static FVector FromMap(float EastM, float SouthM, float HeightM);
    static const TArray<FBWVenue>& GetVenues();
    bool IsSurveyReady() const { return bSurveyReady; }

protected:
    virtual void BeginPlay() override;

private:
    bool bSurveyReady = false;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SurveyGround;
    UPROPERTY() TObjectPtr<USkyLightComponent> Daylight;
    UPROPERTY() TObjectPtr<UMaterialInterface> SurveyMaterial;
    UPROPERTY() TObjectPtr<UStaticMesh> TreeCrown;
    UPROPERTY() TObjectPtr<UStaticMesh> TreeStem;
    UPROPERTY() TObjectPtr<UStaticMesh> Evergreen;
};
