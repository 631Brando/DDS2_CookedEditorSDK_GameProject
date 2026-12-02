using UnrealBuildTool;

public class DrugDealerSimulator2 : ModuleRules {
    public DrugDealerSimulator2(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bLegacyPublicIncludePaths = false;
        ShadowVariableWarningLevel = WarningLevel.Warning;
        
        PublicDependencyModuleNames.AddRange(new string[] {
            "Core",
            "CoreUObject",
            "Engine",
            "EnhancedInput",
            "GameFeatures",
            "Json",
            "OnlineSubsystem",
            "OnlineSubsystemUtils",
            "SlateCore",
            "UMG",
        });
        PrivateDependencyModuleNames.AddRange(new string[] {
            "AssetRegistry",
            "NavigationSystem",
            "Projects",
            "RenderCore",
        });
        if (Target.bBuildEditor && Target.Platform == UnrealTargetPlatform.Win64) {
            PrivateDependencyModuleNames.Add("Steamworks");
            PrivateDefinitions.Add("DDS2_PIE_STEAM_PLATFORM=1");
        } else {
            PrivateDefinitions.Add("DDS2_PIE_STEAM_PLATFORM=0");
        }
    }
}
