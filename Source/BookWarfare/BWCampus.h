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
    // These describe this peer's local package, independently of the server's result.
    bool IsSurveyReady() const { return SurveyState == ESurveyState::Ready; }
    bool HasSurveyFailed() const { return SurveyState == ESurveyState::Failed; }

protected:
    virtual void BeginPlay() override;

private:
    enum class ESurveyState : uint8 { Pending, Ready, Failed };
    ESurveyState SurveyState = ESurveyState::Pending;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> SurveyGround;
    UPROPERTY() TObjectPtr<USkyLightComponent> Daylight;
    UPROPERTY() TObjectPtr<UMaterialInterface> SurveyMaterial;
    UPROPERTY() TObjectPtr<UStaticMesh> TreeCrown;
    UPROPERTY() TObjectPtr<UStaticMesh> TreeStem;
    UPROPERTY() TObjectPtr<UStaticMesh> Evergreen;
};
