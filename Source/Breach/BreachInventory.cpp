#include "BreachInventory.h"
#include "BreachSurvival.h"

#include "BreachBrand.h"
#include "BreachVisuals.h"
#include "BreachCombat.h"
#include "BreachMatchSetup.h"
#include "BreachPrototype.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    using EKind = EBreachItemKind;
    enum class EShape { Box, Cylinder, Sphere };

    constexpr BreachItems::FAmmoClass AmmoClassesByFamily[] = {
        {EKind::Ammunition, TEXT("Leve")}, {EKind::RifleAmmo, TEXT("Média")},
        {EKind::ShotgunAmmo, TEXT("Cartuchos")}, {EKind::HeavyAmmo, TEXT("Pesada")},
        {EKind::Fuel, TEXT("Combustível")}, {EKind::ExplosiveAmmo, TEXT("Explosiva")},
        {EKind::SpecialAmmo, TEXT("Energia")},
    };
    static_assert(UE_ARRAY_COUNT(AmmoClassesByFamily) == static_cast<int32>(BreachMatch::EAmmoFamily::Melee));

    struct FItemDefinition
    {
        EKind Kind;
        const TCHAR* Name;
        EShape Shape = EShape::Box;
        int32 LootWeight = 0;
        int32 Charges = 0;
    };

    // 05-Catalogos.md §5.3. Peso zero mantém a definição fora do sorteio do protótipo.
    constexpr FItemDefinition Definitions[] = {
        {EKind::Empty, TEXT("Vazio"), EShape::Box, 20},
        {EKind::Weapon, TEXT("Arma"), EShape::Box, 22},
        {EKind::Medical, TEXT("Medicamento"), EShape::Box, 18}, // ITM-01
        {EKind::PistolAmmo, TEXT("Munição de pistola"), EShape::Box, 0},
        {EKind::Ammunition, TEXT("Munição leve"), EShape::Box, 8, 30},
        {EKind::RifleAmmo, TEXT("Munição média"), EShape::Box, 8, 30},
        {EKind::ShotgunAmmo, TEXT("Cartuchos"), EShape::Box, 5, 8},
        {EKind::PrecisionAmmo, TEXT("Munição de precisão")},
        {EKind::HeavyAmmo, TEXT("Munição pesada"), EShape::Box, 5, 25},
        {EKind::SpecialAmmo, TEXT("Célula de energia"), EShape::Box, 4, 30}, // ITM-08
        {EKind::XPSupply, TEXT("Suprimento de XP"), EShape::Cylinder, 6, 10},
        {EKind::Vest, TEXT("Colete"), EShape::Box, 6, 2},
        {EKind::Helmet, TEXT("Capacete"), EShape::Sphere, 0, 1},
        {EKind::Sight, TEXT("Mira"), EShape::Cylinder},
        {EKind::Light, TEXT("Lanterna adicional"), EShape::Cylinder},
        {EKind::Grip, TEXT("Empunhadura")},
        {EKind::Suppressor, TEXT("Supressor"), EShape::Cylinder},
        {EKind::AlternateMagazine, TEXT("Carregador alternativo")},
        {EKind::Turret, TEXT("Torreta defensiva"), EShape::Cylinder, 3, 6},
        {EKind::Robot, TEXT("Robô auxiliar"), EShape::Sphere},
        {EKind::Detector, TEXT("Detector de movimento"), EShape::Box, 5, 3},
        {EKind::Decoy, TEXT("Dispositivo de distração"), EShape::Sphere, 5, 1},
        {EKind::Defense, TEXT("Suporte de defesa"), EShape::Cylinder, 5, 1},
        {EKind::Keycard, TEXT("Cartão de acesso")},
        {EKind::AccessTool, TEXT("Ferramenta de acesso")}, // ITM-23
        {EKind::Fuel, TEXT("Combustível"), EShape::Cylinder, 3, 35},
        {EKind::ExplosiveAmmo, TEXT("Munição explosiva"), EShape::Box, 3, 3},
        {EKind::Spotlight, TEXT("Cordão da Sorte"), EShape::Cylinder, 6},
        {EKind::AmmoCrate, TEXT("Caixa de munição")},
        {EKind::RepairKit, TEXT("Kit universal de reparo"), EShape::Box},
        {EKind::Grenade, TEXT("Granada"), EShape::Sphere, 0, 1},
    };

    const FItemDefinition& Definition(EKind Kind)
    {
        for (const FItemDefinition& Entry : Definitions)
        {
            if (Entry.Kind == Kind) { return Entry; }
        }
        return Definitions[0];
    }
}

TConstArrayView<BreachItems::FAmmoClass> BreachItems::AmmoClasses()
{
    return MakeArrayView(AmmoClassesByFamily);
}

EBreachItemKind BreachItems::CanonicalAmmo(EBreachItemKind Kind)
{
    if (Kind == EKind::PistolAmmo) { return EKind::Ammunition; }
    if (Kind == EKind::PrecisionAmmo) { return EKind::HeavyAmmo; }
    for (const FAmmoClass& Class : AmmoClassesByFamily)
    {
        if (Class.Kind == Kind) { return Kind; }
    }
    return EKind::Empty;
}

EBreachItemKind BreachItems::AmmoForWeapon(int32 WeaponIndex)
{
    const auto* Weapon = BreachMatch::WeaponAt(WeaponIndex);
    if (!Weapon || Weapon->bPreviewOnly || Weapon->AmmoFamily == BreachMatch::EAmmoFamily::Melee) { return EKind::Empty; }
    return AmmoClassesByFamily[static_cast<int32>(Weapon->AmmoFamily)].Kind;
}

const TCHAR* BreachItems::AmmoClassName(int32 WeaponIndex)
{
    const auto* Weapon = BreachMatch::WeaponAt(WeaponIndex);
    if (!Weapon) { return TEXT(""); }
    if (Weapon->AmmoFamily == BreachMatch::EAmmoFamily::Melee) { return TEXT("Corpo a corpo"); }
    return AmmoClassesByFamily[static_cast<int32>(Weapon->AmmoFamily)].Name;
}

int32 BreachItems::AmmoPickupCount(EBreachItemKind Kind, int32 Charges)
{
    const EKind Canonical = CanonicalAmmo(Kind);
    return Canonical == EKind::Empty ? 0 : Charges > 0 ? Charges : Definition(Canonical).Charges;
}

TArray<BreachItems::FCatalogEntry> BreachItems::GetCatalog()
{
    TArray<FCatalogEntry> Entries;
    for (const FItemDefinition& Item : Definitions)
    {
        if (Item.Kind != EKind::Empty && Item.Kind != EKind::Weapon && Item.Kind != EKind::AmmoCrate)
        {
            Entries.Add({Item.Kind, Item.Name, Item.Charges, Item.LootWeight > 0, CanonicalAmmo(Item.Kind) != EKind::Empty});
        }
    }
    return Entries;
}

EBreachItemKind BreachItems::DrawSupply(FRandomStream& Random, bool bAllowEmpty, EBreachLootBox Box,
    EBreachItemKind Excluded, bool bSurvival)
{
    const auto Weight = [bAllowEmpty, Box, Excluded, bSurvival](const FItemDefinition& Entry)
    {
        const bool bAmmo = CanonicalAmmo(Entry.Kind) != EKind::Empty;
        if ((Entry.Kind == EKind::Empty && (!bAllowEmpty || Box != EBreachLootBox::Miscellaneous)) ||
            (Excluded != EKind::Empty && Entry.Kind == Excluded) ||
            (Box == EBreachLootBox::Weapon && Entry.Kind != EKind::Weapon) ||
            (Box == EBreachLootBox::Item && (bAmmo || Entry.Kind == EKind::Weapon))) { return 0; }
        if (Entry.Kind==EKind::RepairKit)
        { return bSurvival ? FMath::Clamp(GetDefault<UBreachSurvivalSettings>()->RepairWeight,0,100)*2 : 0; }
        if (Entry.Kind==EKind::Grenade) { return bSurvival ? 6 : 0; }
        if (bSurvival && bAmmo) { return 0; }
        return Entry.LootWeight * (bAmmo ? 1 : 2);
    };
    int32 Total = 0;
    for (const FItemDefinition& Entry : Definitions)
    {
        Total += Weight(Entry);
    }
    if (Total <= 0) { return EKind::Empty; }
    int32 Roll = Random.RandRange(1, Total);
    for (const FItemDefinition& Entry : Definitions)
    {
        Roll -= Weight(Entry);
        if (Roll <= 0) { return Entry.Kind; }
    }
    return EKind::Empty;
}

FString FBreachItem::ConditionText() const
{
    const auto* Entry=BreachMatch::WeaponAt(Weapon);
    if (Kind!=EBreachItemKind::Weapon || !Entry) { return {}; }
    const int32 Max=BreachSurvival::MaxWear(*Entry);
    return Max<0 ? FString(TEXT("Indestrutível")) : Durability==0 ? FString(TEXT("Quebrada")) :
        FString::Printf(TEXT("%d%%"),FMath::CeilToInt32(100.0*(Durability<0 ? Max : Durability)/Max));
}

FBreachItem FBreachItem::Make(EBreachItemKind Kind, int32 Weapon, int32 LoadedAmmo)
{
    FBreachItem Item;
    Item.Id = FGuid::NewGuid();
    Item.Kind = Kind;
    Item.Weapon = Weapon;
    Item.LoadedAmmo = LoadedAmmo;
    Item.Charges = Definition(Kind).Charges;
    return Item;
}

const TCHAR* FBreachItem::Name() const
{
    return Kind == EKind::Weapon ? BreachMatch::Weapons[Weapon].Name : Definition(Kind).Name;
}

ABreachPickup::ABreachPickup()
{
    bReplicates = true;
    InteractionBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBounds"));
    SetRootComponent(InteractionBounds);
    InteractionBounds->SetBoxExtent(FVector(24, 17, 13));
    InteractionBounds->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionBounds->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionBounds->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    InteractionBounds->SetCanEverAffectNavigation(false);
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupBody"));
    Body->SetupAttachment(InteractionBounds);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = CubeAsset.Object;
    Cylinder = CylinderAsset.Object;
    Sphere = SphereAsset.Object;
    GenericMaterial = Material.Object;
}

void ABreachPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABreachPickup, Item, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABreachPickup, bDeployed, COND_InitialOnly);
}

ABreachPickup* ABreachPickup::Place(UWorld& World, const FBreachItem& Item, const FVector& Location,
    ABreachPlayer* Deployer, float Duration)
{
    if (Item.IsEmpty() || World.GetNetMode() == NM_Client) { return nullptr; }
    const FTransform Transform(Location);
    ABreachPickup* Pickup = World.SpawnActorDeferred<ABreachPickup>(StaticClass(), Transform, Deployer,
        nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Pickup) { return nullptr; }
    Pickup->Item = Item;
    Pickup->Item.bEquipped = false;
    Pickup->bDeployed = Deployer != nullptr;
    Pickup->FinishSpawning(Transform);
    Pickup->ApplyAppearance();
    if (Pickup->bDeployed)
    {
        Pickup->SetLifeSpan(Duration);
        if (Item.Kind == EKind::Turret)
        {
            World.GetTimerManager().SetTimer(Pickup->PulseTimer, Pickup, &ABreachPickup::PulseTurret, 0.75f, true);
        }
    }
    return Pickup;
}

void ABreachPickup::ApplyAppearance()
{
    if (bDeployed) { InteractionBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
    const bool bAmmoCrate = Item.Kind == EKind::AmmoCrate;
    if (bAmmoCrate) { InteractionBounds->SetBoxExtent(FVector(36, 26, 28)); }
    UStaticMesh* Mesh = nullptr;
    if (const TSoftObjectPtr<UStaticMesh>* Override = LootMeshes.Find(Item.Kind))
    {
        Mesh = Override->LoadSynchronous();
    }
    if (!Mesh && bAmmoCrate)
    {
        Mesh = LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/Breach/Environment/Interactive/Searchable/Prop_Crate_Large.Prop_Crate_Large"),nullptr,LOAD_NoWarn);
        if (Mesh)
        {
            const auto Bounds = Mesh->GetBounds();
            const FVector Scale = FVector(36,26,28)/Bounds.BoxExtent.ComponentMax(FVector(1));
            Body->EmptyOverrideMaterials();
            Body->SetStaticMesh(Mesh);
            Body->SetRelativeScale3D(Scale);
            Body->SetRelativeLocation(-Bounds.Origin*Scale);
            return;
        }
    }
    if (!Mesh)
    {
        if (const TCHAR* Id = BreachVisuals::ItemId(Item.Kind))
        {
            FString Sanitized(Id);
            Sanitized.ReplaceInline(TEXT("-"), TEXT("_"));
            const FString Package = FString::Printf(TEXT("/Game/Breach/Items/SM_%s.SM_%s"), *Sanitized, *Sanitized);
            if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Package)))
            {
                Mesh = LoadObject<UStaticMesh>(nullptr, *Package);
            }
        }
    }
    if (!Mesh && Item.Kind == EKind::Weapon && Item.Weapon >= 0 &&
        Item.Weapon < static_cast<int32>(UE_ARRAY_COUNT(BreachMatch::Weapons)))
    {
        Mesh = LoadObject<UStaticMesh>(nullptr, *BreachVisuals::WeaponPath(Item.Weapon));
    }
    Body->EmptyOverrideMaterials();
    if (Mesh)
    {
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Extents = Bounds.BoxExtent.ComponentMax(FVector(1));
        const double Scale = FMath::Min3(23.0 / Extents.X, 16.0 / Extents.Y, 12.0 / Extents.Z);
        Body->SetStaticMesh(Mesh);
        Body->SetRelativeScale3D(FVector(Scale));
        Body->SetRelativeLocation(-Bounds.Origin * Scale + FVector(0, 0, Bounds.BoxExtent.Z * Scale - 12));
        return;
    }
    const EShape Shape = Definition(Item.Kind).Shape;
    Body->SetStaticMesh(Shape == EShape::Cylinder && Cylinder ? Cylinder.Get() :
        Shape == EShape::Sphere && Sphere ? Sphere.Get() : Cube.Get());
    Body->SetRelativeLocation(FVector::ZeroVector);
    Body->SetRelativeScale3D(bAmmoCrate ? FVector(.72, .52, .56) : FVector(.30, .24, .22));
    if (GenericMaterial) { Body->SetMaterial(0, GenericMaterial); }
    const FLinearColor Tint = bAmmoCrate ? FLinearColor(.12f, .65f, .77f) :
        Item.Kind == EKind::Medical || Item.Kind == EKind::Defense ? BreachBrand::OperationalGreen :
        BreachVisuals::ItemTint(Item.Kind);
    if (UMaterialInstanceDynamic* Material = Body->CreateDynamicMaterialInstance(0))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Tint);
    }
}

void ABreachPickup::PulseTurret()
{
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    if (!IsValid(GetOwner()) || !State || State->Mission == EBreachMission::Complete || Item.Charges <= 0)
    {
        Destroy();
        return;
    }
    ABreachInfected* Target = nullptr;
    double Closest = FMath::Square(650.0);
    const FVector Origin = GetActorLocation() + FVector(0, 0, 30);
    for (TActorIterator<ABreachInfected> Enemy(GetWorld()); Enemy; ++Enemy)
    {
        const double Distance = FVector::DistSquared(Origin, Enemy->GetActorLocation());
        if (Distance >= Closest) { continue; }
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BreachTurret), false, this);
        Query.AddIgnoredActor(*Enemy);
        if (GetWorld()->LineTraceTestByChannel(Origin, Enemy->GetActorLocation(), ECC_Visibility, Query)) { continue; }
        Closest = Distance;
        Target = *Enemy;
    }
    if (!Target) { return; }
    Target->ReceiveImpact(BreachCombat::TurretDamage, Cast<ABreachPlayer>(GetOwner()));
    if (--Item.Charges == 0) { Destroy(); }
}
