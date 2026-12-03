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
            // Added 2026-11-29 for the community_ui_overhaul beta (Steam build 26966570): the union of
            // this list and the one in the beta's UE4SS UHT dump. CommonGame, CommonUser and
            // ModularGameplayActors are Lyra plugins the engine does not ship; they live in
            // Plugins/ at the project root as stub plugins generated from the same dump.
            "AdvancedSessions",
            "AnimationBudgetAllocator",
            "CommonGame",
            "CommonInput",
            "CommonUI",
            "CommonUser",
            "DeveloperSettings",
            "InputCore",
            "RamaSaveSystem",
            "Slate",
        });
        PrivateDependencyModuleNames.AddRange(new string[] {
            "ApplicationCore",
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
