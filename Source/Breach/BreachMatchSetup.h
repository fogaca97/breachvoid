#pragma once

#include "CoreMinimal.h"

namespace BreachMatch
{
    inline constexpr TCHAR Arena[] = TEXT("/Game/Maps/CombatArena");
    inline constexpr TCHAR Solo[] = TEXT("Solo");

    struct FMap
    {
        const TCHAR* Id;
        const TCHAR* Name;
        const TCHAR* Scale;
        const TCHAR* Description;
        const TCHAR* Level = Arena;
    };

    inline constexpr FMap Maps[] = {
        {TEXT("MAP-01"), TEXT("Complexo de pesquisa subterrâneo"), TEXT("Médio"), TEXT("Corredores subterrâneos e áreas de pesquisa.")},
        {TEXT("MAP-02"), TEXT("Complexo militar"), TEXT("Grande"), TEXT("Instalação fortificada com áreas de serviço.")},
        {TEXT("MAP-03"), TEXT("Instalação industrial"), TEXT("Grande"), TEXT("Galpões, passarelas e áreas de operação.")},
        {TEXT("MAP-04"), TEXT("Hospital de isolamento"), TEXT("Médio"), TEXT("Alas de atendimento e circulação interna.")},
        {TEXT("MAP-05"), TEXT("Distrito urbano isolado"), TEXT("Muito grande"), TEXT("Ruas, edifícios e conexões abertas.")},
        {TEXT("MAP-06"), TEXT("Estação científica isolada"), TEXT("Médio"), TEXT("Áreas de pesquisa e infraestrutura de apoio.")},
    };

    struct FCharacter
    {
        const TCHAR* Id;
        const TCHAR* Name;
        const TCHAR* ClassPath;
    };

    inline constexpr FCharacter Characters[] = {
        {TEXT("prototype"), TEXT("Operador"), TEXT("/Script/Breach.BreachPlayer")},
    };

    enum class EAmmoFamily : uint8 { Light, Medium, Shell, Heavy, Fuel, Explosive, Energy, Melee };

    struct FPenetration
    {
        int32 MaxTargets = 1;
        float SpeedRetention = 0;
    };

    struct FWeapon
    {
        const TCHAR* Id;
        const TCHAR* Name;
        const TCHAR* Category;
        const TCHAR* Package;
        double DisplayLength;
        EAmmoFamily AmmoFamily;
        const TCHAR* Rarity;
        int32 RarityTier;
        const TCHAR* Mode;
        const TCHAR* Resource;
        int32 Damage;
        double AttacksPerSecond;
        int32 Capacity;
        int32 Reserve;
        double Range;
        double CriticalChance;
        double CriticalMultiplier;
        double PartialReload;
        double EmptyReload;
        int32 Cost;
        bool bAutomatic;
        int32 DamageTier;
        bool bPreviewOnly = false;
        FPenetration Penetration;
    };

    inline constexpr FWeapon Weapons[] = {
#include "BreachArsenal.inl"
    };

    inline const FWeapon* WeaponAt(int32 Index)
    {
        return Index >= 0 && Index < UE_ARRAY_COUNT(Weapons) ? &Weapons[Index] : nullptr;
    }

    inline bool CanStartWithWeapon(const FWeapon& Weapon)
    {
        return !Weapon.bPreviewOnly && Weapon.DamageTier < 3;
    }

    template <typename T, SIZE_T Count>
    int32 Find(const T (&Catalog)[Count], const FString& Id)
    {
        for (int32 Index = 0; Index < static_cast<int32>(Count); ++Index)
        {
            if (Id.Equals(Catalog[Index].Id, ESearchCase::IgnoreCase)) { return Index; }
        }
        return INDEX_NONE;
    }

    struct FDifficulty
    {
        static constexpr int32 Standard = 4;
        static constexpr int32 Maximum = 12;
        bool bGodMode = false;
        int32 Speed = Standard;
        int32 Population = Standard;

        float SpeedMultiplier() const { return static_cast<float>(Speed) / Standard; }
        float PopulationMultiplier() const { return static_cast<float>(Population) / Standard; }
        int32 ScaleCount(int32 Base) const { return FMath::RoundToInt(Base * PopulationMultiplier()); }
    };

    struct FSetup
    {
        int32 Map = 0;
        int32 Character = 0;
        int32 Weapon = 0;
        FString Level = Arena;
        FString Mode = Solo;
        FDifficulty Difficulty;
        int32 Operation = 0;
        int32 HydraulicPolicy = 0;

        FString Options() const
        {
            return FString::Printf(TEXT("BreachMap=%s?BreachCharacter=%s?BreachWeapon=%s?BreachMode=%s?BreachGod=%d?BreachSpeed=%d?BreachPopulation=%d?BreachOperation=%d?HydraulicPolicy=%d"),
                Maps[Map].Id, Characters[Character].Id, Weapons[Weapon].Id, *Mode,
                Difficulty.bGodMode ? 1 : 0, Difficulty.Speed, Difficulty.Population, Operation, HydraulicPolicy);
        }
    };
}
