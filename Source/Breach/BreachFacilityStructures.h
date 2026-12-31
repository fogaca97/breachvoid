#pragma once

#include "BreachArchitectureKit.h"

namespace BreachFacilityStructures
{
    enum class EStructure : uint8 { None, ServiceMezzanine, TechnicalRoom, ClinicalRoom, WetRoom };
    EStructure Select(int32 Room,int32 Variant,int32 Ceiling);
    void Build(EStructure Kind,const FVector2D& Center,double Yaw,bool bRender,
        BreachArchitectureKit::FPlaceOriented Draw,BreachArchitectureKit::FCollision Collide);
}
