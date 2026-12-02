#pragma once

class AActor;
class UMaterialInterface;
class UStaticMesh;

namespace BWCampusFixtures
{
    void AddStreetLights(AActor& Campus, UStaticMesh* Cylinder, UStaticMesh* Sphere,
        UMaterialInterface* Iron, UMaterialInterface* Aluminum, UMaterialInterface* Glass);
}
