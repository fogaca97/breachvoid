#pragma once

#include "BreachMap.h"
#include "Engine/DeveloperSettings.h"
#include "BreachLootBoxes.generated.h"

USTRUCT()
struct FBreachLootBoxWeights
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category="Loot") FName Room;
    UPROPERTY(EditAnywhere, Category="Loot") bool bEnabled = true;
    UPROPERTY(EditAnywhere, Category="Loot", meta=(ClampMin="0", ClampMax="100")) int32 Miscellaneous = 0;
    UPROPERTY(EditAnywhere, Category="Loot", meta=(ClampMin="0", ClampMax="100")) int32 Weapon = 0;
    UPROPERTY(EditAnywhere, Category="Loot", meta=(ClampMin="0", ClampMax="100")) int32 Item = 0;
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="BREACH - Caixas de loot"))
class UBreachLootBoxSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UPROPERTY(Config, EditAnywhere, Category="Distribuição") TArray<FBreachLootBoxWeights> Rooms;
};

namespace BreachLootBoxes
{
    FText Name(EBreachLootBox Type);
    const TCHAR* Icon(EBreachLootBox Type);
}
