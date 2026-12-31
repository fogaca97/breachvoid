#pragma once

#include "BreachMapV2.h"
#include "Engine/DeveloperSettings.h"
#include "BreachMapV6.generated.h"

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="BREACH - Geração arquitetônica V6"))
class UBreachMapV6Settings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere, Category="Desenvolvimento") bool bUseLegacyV5 = false;
    UPROPERTY(Config, EditAnywhere, Category="Planejamento", meta=(ClampMin="3", ClampMax="5")) int32 Candidates = 4;
    UPROPERTY(Config, EditAnywhere, Category="Planejamento") TArray<FIntPoint> Budgets = {{6,10},{11,13},{14,19},{20,30},{46,65}};
    UPROPERTY(Config, EditAnywhere, Category="Planejamento") TArray<double> RoomScale = {1.,.72,.80,.90,1.};
    UPROPERTY(Config, EditAnywhere, Category="Planejamento") TArray<double> HallScale = {1.,.76,.82,.89,1.};
    UPROPERTY(Config, EditAnywhere, Category="Planejamento") TArray<int32> OrganizationWeights = {25,25,25,25};
    // Catalog order S01–S25. Long and short net footprint targets, in centimeters.
    UPROPERTY(Config, EditAnywhere, Category="Dimensões") TArray<FIntPoint> FunctionalRoomMinimums = {
        {600,500},{700,600},{700,600},{800,700},{700,600},{600,500},{1000,800},{600,600},
        {700,600},{600,500},{700,600},{800,600},{1000,800},{600,500},{500,400},{1000,800},
        {600,500},{800,600},{1200,1000},{1200,1000},{1600,1200},{800,700},{800,600},{700,600},{800,600}};
    UPROPERTY(Config, EditAnywhere, Category="Dimensões") int32 CorridorClearWidth = 300;
    UPROPERTY(Config, EditAnywhere, Category="Dimensões") int32 CorridorClearHeight = 300;
    UPROPERTY(Config, EditAnywhere, Category="Planejamento", meta=(ClampMin="0", ClampMax="100")) int32 ExitDistancePercent = 25;
};

namespace BreachMapV6
{
    inline constexpr int32 Version = 9;
    enum EExtra : int32 { RoomDensity, HallLength, HallVariation, Chamfers, ExtraCount };
    enum EOrganization : int32 { Random, Linear, Branched, Radial, Hybrid };
    enum EPreset : int32 { Mixed, Compact, LongHalls, Seeded, Custom };
    const TCHAR* OrganizationLabel(int32 Value);
    const TCHAR* PresetLabel(int32 Value);
    const TCHAR* ExtraLabel(int32 Value);
    int32 DefaultExtra(int32 Extra, int32 Preset);
    bool Generate(const BreachMapV2::FRequest& Request, FBreachMapDescriptor& Out, FString& Error,
        const TAtomic<bool>* Cancel = nullptr);
}
