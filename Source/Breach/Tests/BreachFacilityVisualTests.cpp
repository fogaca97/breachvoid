#if WITH_DEV_AUTOMATION_TESTS

#include "AssetCompilingManager.h"
#include "../BreachArchitectureKit.h"
#include "../BreachDamageSector.h"
#include "../BreachMapV2.h"
#include "../BreachOrbitalVista.h"
#include "Materials/Material.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreachFacilityMaterialShaders, "Breach.Visuals.FacilityMaterialShaders",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBreachFacilityMaterialShaders::RunTest(const FString&)
{
    if (!TestTrue(TEXT("Run shader verification with a rendering device"),FApp::CanEverRender())) { return false; }
    const TCHAR* Required[] = {
        BreachArchitectureKit::Concrete, BreachArchitectureKit::GlassMaterial, BreachArchitectureKit::Alloy,
        BreachArchitectureKit::PaintMaterial, BreachDamage::ClawMaterial, BreachDamage::FieldMaterial,
        TEXT("/Game/Breach/Environment/Architecture/Modular/M_RetroComputersInstanced.M_RetroComputersInstanced"),
        TEXT("/Game/Breach/Environment/Architecture/Modular/M_OrbitalSky.M_OrbitalSky"),
        TEXT("/Game/Breach/Environment/Architecture/Modular/M_OrbitalPlanet.M_OrbitalPlanet"),
    };
    TArray<UMaterial*> Materials;
    for (const TCHAR* Path : Required)
    {
        UMaterial* Material=LoadObject<UMaterial>(nullptr,Path);
        if (TestNotNull(Path,Material))
        {
            Material->ForceRecompileForRendering();
            Materials.Add(Material);
        }
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (const UMaterial* Material : Materials)
    {
        TestTrue(FString::Printf(TEXT("%s supports instancing"),*Material->GetName()),
            Material->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));
        TestTrue(FString::Printf(TEXT("%s has a complete shader map"),*Material->GetName()),Material->IsComplete());
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreachFacilitySeedSmoke, "Breach.Visuals.FacilitySeedSmoke",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FBreachFacilitySeedSmoke::RunTest(const FString&)
{
    struct FScenario { int32 Profile; const TCHAR* Label; const TCHAR* Options; };
    const FScenario Scenarios[] = {
        {5,TEXT("MAP-06"),TEXT("?MapGenerator=6?MapSeed=15411813106926182895?MapSize=-1")},
        {0,TEXT("MAP-01"),TEXT("?MapGenerator=6?MapSeed=43219?MapSize=1")},
    };
    for (const auto& Scenario : Scenarios)
    {
        FString Error;
        BreachMapV2::FRequest Request;
        if (!BreachMapV2::ReadOptions(Scenario.Profile,Scenario.Options,Request,Error))
        {
            AddError(Error);
            continue;
        }
        FBreachMapDescriptor First, Second;
        if (!BreachMapV2::GenerateSelected(Request,First,Error) ||
            !BreachMapV2::GenerateSelected(Request,Second,Error))
        {
            AddError(Error);
            continue;
        }
        TestTrue(FString::Printf(TEXT("%s produces a valid layout"),Scenario.Label),BreachMapV2::Validate(First,Error));
        TestEqual(FString::Printf(TEXT("%s reproduces the same manifest"),Scenario.Label),First.LayoutHash,Second.LayoutHash);
        if (First.Profile!=5)
        {
            TestTrue(TEXT("Subterranean profile excludes orbital openings"),
                BreachOrbital::Plan(First,BreachOrbital::Distribution(First.Profile)).IsEmpty());
        }
    }
    return !HasAnyErrors();
}

#endif
