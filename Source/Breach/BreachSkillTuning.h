#pragma once

#include "CoreMinimal.h"

namespace BreachSkillTuning
{
    float Value(const TCHAR* Key,float Default);
    TConstArrayView<FString> WeaponCategories();
}
