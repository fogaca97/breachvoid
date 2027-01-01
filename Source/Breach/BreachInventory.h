#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BreachInventory.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UBoxComponent;
class UMaterialInterface;
class ABreachPlayer;
enum class EBreachLootBox : uint8;

UENUM()
enum class EBreachItemKind : uint8
{
    Empty, Medical, Ammunition, Weapon, PistolAmmo, RifleAmmo, ShotgunAmmo, PrecisionAmmo, HeavyAmmo, SpecialAmmo,
    XPSupply, Vest, Helmet, Sight, Light, Grip, Suppressor, AlternateMagazine, Turret, Robot, Detector, Decoy,
    Defense, Keycard, AccessTool, Fuel, ExplosiveAmmo, Spotlight, AmmoCrate, RepairKit, Grenade, Count UMETA(Hidden)
};

namespace BreachItems
{
    struct FCatalogEntry
    {
        EBreachItemKind Kind;
        const TCHAR* Name;
        int32 Charges;
        bool bAvailable;
        bool bAmmo;
    };
    TArray<FCatalogEntry> GetCatalog();
    struct FAmmoClass
    {
        EBreachItemKind Kind;
        const TCHAR* Name;
    };
    TConstArrayView<FAmmoClass> AmmoClasses();
    EBreachItemKind CanonicalAmmo(EBreachItemKind Kind);
    EBreachItemKind AmmoForWeapon(int32 WeaponIndex);
    const TCHAR* AmmoClassName(int32 WeaponIndex);
    int32 AmmoPickupCount(EBreachItemKind Kind, int32 Charges);
    EBreachItemKind DrawSupply(FRandomStream& Random, bool bAllowEmpty, EBreachLootBox Box,
        EBreachItemKind Excluded, bool bSurvival = false);
}

USTRUCT()
struct FBreachItem
{
    GENERATED_BODY()

    UPROPERTY() FGuid Id;
    UPROPERTY() EBreachItemKind Kind = EBreachItemKind::Empty;
    UPROPERTY() int32 Weapon = INDEX_NONE;
    UPROPERTY() int32 LoadedAmmo = 0;
    UPROPERTY() int32 Charges = 0;
    UPROPERTY() float ArmorFraction=0;
    UPROPERTY() int32 Durability = INDEX_NONE;
    UPROPERTY() int32 AccessDoor = INDEX_NONE;
    UPROPERTY() float Heat = 0;
    UPROPERTY() double HeatTime = 0;
    UPROPERTY() bool bOverheated = false;
    UPROPERTY() bool bEquipped = false;

    bool IsEmpty() const { return Kind == EBreachItemKind::Empty; }
    FString ConditionText() const;
    const TCHAR* Name() const;
    static FBreachItem Make(EBreachItemKind Kind, int32 Weapon = INDEX_NONE, int32 LoadedAmmo = 0);
};

UCLASS(Config=Game)
class ABreachPickup : public AActor
{
    GENERATED_BODY()

public:
    ABreachPickup();
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    const FBreachItem& GetItem() const { return Item; }
    static ABreachPickup* Place(UWorld& World, const FBreachItem& Item, const FVector& Location,
        ABreachPlayer* Deployer = nullptr, float Duration = 0);

private:
    UFUNCTION() void ApplyAppearance();
    void PulseTurret();
    UPROPERTY(ReplicatedUsing=ApplyAppearance) FBreachItem Item;
    UPROPERTY(ReplicatedUsing=ApplyAppearance) bool bDeployed = false;
    UPROPERTY(Config) TMap<EBreachItemKind, TSoftObjectPtr<UStaticMesh>> LootMeshes;
    UPROPERTY() TObjectPtr<UBoxComponent> InteractionBounds;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UMaterialInterface> GenericMaterial;
    FTimerHandle PulseTimer;
};
