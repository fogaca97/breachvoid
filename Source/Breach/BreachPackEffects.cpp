#include "BreachPackEffects.h"
#include "Particles/ParticleSystem.h"

UParticleSystem* BreachPackEffects::Load(EEffect Effect)
{
    static const TCHAR* Paths[] = {
        TEXT("Smoke/P_Steam_A"), TEXT("Sparks/P_Sparks_A"), TEXT("Water/P_Water_Dripping_A"),
        TEXT("Hit/P_Default"), TEXT("Hit/P_Concrete"), TEXT("Blood/P_Blood_Splat_Cone"), TEXT("Explosion/P_Explosion_Smoke")
    };
    struct FCachedEffect
    {
        TWeakObjectPtr<UParticleSystem> Asset;
        bool bMissing=false;
    };
    static FCachedEffect Cache[UE_ARRAY_COUNT(Paths)];
    const int32 Index=static_cast<int32>(Effect);
    if (Index<0 || Index>=UE_ARRAY_COUNT(Paths)) { return nullptr; }
    auto& Entry=Cache[Index];
    if (Entry.Asset.IsValid() || Entry.bMissing) { return Entry.Asset.Get(); }
    const FString Relative=Paths[Index];
    const FString Path=TEXT("/Game/Realistic_Starter_VFX_Pack_Vol2/Particles/")+Relative+
        TEXT(".")+FPaths::GetCleanFilename(Relative);
    auto* Asset=LoadObject<UParticleSystem>(nullptr,*Path,nullptr,LOAD_NoWarn);
    Entry.Asset=Asset;
    Entry.bMissing=Asset==nullptr;
    return Asset;
}
