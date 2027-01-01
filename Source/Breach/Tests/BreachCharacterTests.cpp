#if WITH_DEV_AUTOMATION_TESTS

#include "../BreachCharacterProfile.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBreachCharacterCatalogTest,"Breach.Characters.CatalogAndSave",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBreachCharacterCatalogTest::RunTest(const FString&)
{
    using namespace BreachMatch;
    TestEqual(TEXT("Official builds"),int32(UE_ARRAY_COUNT(Builds)),14);
    TestEqual(TEXT("Official characters"),int32(UE_ARRAY_COUNT(Characters)),10);
    int32 Starters=0;
    TSet<FName> CharacterIds;
    TSet<FName> SkillIds;
    for (const auto& Character : Characters)
    {
        Starters+=Character.IsStarter();
        CharacterIds.Add(FName(Character.Id));
        SkillIds.Add(FName(Character.SkillId));
        TSet<int32> Affinities;
        for (int32 Build : Character.Affinities)
        {
            TestTrue(TEXT("Valid build reference"),Build>=1 && Build<=UE_ARRAY_COUNT(Builds));
            Affinities.Add(Build);
        }
        TestEqual(TEXT("Three different affinities"),Affinities.Num(),3);
        if (!Character.IsStarter())
        {
            for (const auto& Requirement : Character.Requirements)
            {
                TestTrue(TEXT("Unlock has a requirement"),Requirement.Minimum>0);
            }
        }
    }
    TestEqual(TEXT("Initial availability"),Starters,6);
    TestEqual(TEXT("Unique character IDs"),CharacterIds.Num(),10);
    TestEqual(TEXT("Unique initial skill IDs"),SkillIds.Num(),10);

    auto* NewProfile=NewObject<UBreachCharacterProfile>(NewObject<UGameInstance>());
    for (int32 I=0; I<UE_ARRAY_COUNT(Characters); ++I)
    {
        TestEqual(TEXT("New profile selection"),NewProfile->CanSelect(I),I<6);
    }
#if !UE_BUILD_SHIPPING && !UE_BUILD_TEST
    NewProfile->SetPreviewEnabled(true);
    TestTrue(TEXT("Development preview grants temporary selection"),NewProfile->CanSelect(9));
    NewProfile->SetPreviewEnabled(false);
    TestFalse(TEXT("Development preview leaves no unlock"),NewProfile->CanSelect(9));
#endif

    FSetup Setup;
    Setup.Character=3;
    Setup.Weapon=1;
    const FString Travel=TEXT("?")+Setup.Options();
    TestEqual(TEXT("Character carried in travel"),UGameplayStatics::ParseOption(Travel,TEXT("BreachCharacter")),FString(TEXT("CHR-04")));
    TestEqual(TEXT("Starting weapon carried independently"),UGameplayStatics::ParseOption(Travel,TEXT("BreachWeapon")),FString(Weapons[1].Id));
    auto* Save=NewObject<UBreachCharacterSave>();
    Save->Progress.Add(TEXT("Kills"),1000);
    Save->Unlocked.Add(TEXT("CHR-07"));
    TArray<uint8> Bytes;
    TestTrue(TEXT("Serialize profile"),UGameplayStatics::SaveGameToMemory(Save,Bytes));
    const auto* Reloaded=Cast<UBreachCharacterSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
    if (TestNotNull(TEXT("Restore profile"),Reloaded))
    {
        TestEqual(TEXT("Restore progress"),Reloaded->Progress.FindRef(TEXT("Kills")),1000);
        TestTrue(TEXT("Restore unlock"),Reloaded->Unlocked.Contains(TEXT("CHR-07")));
    }
    return true;
}
#endif
