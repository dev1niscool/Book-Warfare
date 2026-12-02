using UnrealBuildTool;

public class BookWarfare : ModuleRules
{
    public BookWarfare(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "AIModule", "ProceduralMeshComponent" });
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "Sockets", "PhysicsCore", "ApplicationCore" });
    }
}
