#pragma once

#include "CoreMinimal.h"

struct FBreachInventoryLayout
{
    explicit FBreachInventoryLayout(FVector2D Viewport)
        : Scale(FMath::Min(Viewport.X / 1280.0, Viewport.Y / 720.0))
        , Left((Viewport.X / Scale - Width) * .5)
        , Top(Viewport.Y / Scale * .5 - Height * .5)
    {
    }

    FBox2D SlotBounds(int32 Slot) const
    {
        const bool bWeapon = Slot < 3;
        const int32 Index = bWeapon ? Slot : Slot - 3;
        const FVector2D Start(Left + 16 + (Index % 3) * (CardWidth + Gap),
            Top + (bWeapon ? 64 : 240 + (Index / 3) * 68));
        return FBox2D(Start, Start + FVector2D(CardWidth, bWeapon ? 63 : 60));
    }

    static constexpr float Width = 690;
    static constexpr float Height = 490;
    static constexpr float Gap = 8;
    static constexpr float CardWidth = (Width - 32 - 2 * Gap) / 3;
    float Scale;
    float Left;
    float Top;
};
