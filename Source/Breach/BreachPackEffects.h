#pragma once

#include "CoreMinimal.h"

class UParticleSystem;

namespace BreachPackEffects
{
    enum class EEffect : uint8 { Steam, Sparks, Drip, Hit, Concrete, Blood, Grenade };
    UParticleSystem* Load(EEffect Effect);
}
