#pragma once

#include "CoreMinimal.h"

class UTexture2D;
enum class EBreachItemKind : uint8;
struct FBreachItem;

namespace BreachVisuals
{
    const TCHAR* ItemId(EBreachItemKind Kind);
    const TCHAR* IconForItem(const FBreachItem& Item);
    FLinearColor ItemTint(EBreachItemKind Kind);
    UTexture2D* Icon(const TCHAR* Name);
    FString WeaponPath(int32 Index);
}
