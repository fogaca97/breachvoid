#include "BreachPrototype.h"
#include "BreachPackEffects.h"
#include "CascadeFunctionLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Particles/ParticleSystemComponent.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    constexpr float FlashLifetime = .048f;
    constexpr float SmokeLifetime = .42f;
    constexpr int32 MaxPuffs = 8;

    UMaterialBillboardComponent* CreateShotSprite(ABreachPlayer& Player, const TCHAR* Path, float HalfSize)
    {
        auto* Material = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn);
        if (!Material) { return nullptr; }
        auto* Sprite = NewObject<UMaterialBillboardComponent>(&Player);
        Sprite->SetupAttachment(Player.GetRootComponent());
        Sprite->SetAbsolute(true, true, true);
        Sprite->SetCollisionProfileName(TEXT("NoCollision"));
        Sprite->SetCanEverAffectNavigation(false);
        Sprite->SetCastShadow(false);
        Sprite->SetVisibility(false);
        Sprite->AddElement(UMaterialInstanceDynamic::Create(Material, Sprite), nullptr, false,
            HalfSize, HalfSize, nullptr);
        Sprite->RegisterComponent();
        return Sprite;
    }
}

FVector ABreachPlayer::GetMuzzleLocation(int32 WeaponIndex, const FVector& Fallback) const
{
    const bool bFirstPerson = IsLocallyControlled();
    const UStaticMeshComponent* Gun = bFirstPerson ? WeaponMesh.Get() : WorldWeaponMesh.Get();
    if (!Gun || !Gun->GetStaticMesh() || WeaponIndex != DevWeaponIndex) { return Fallback; }
    static const FName MuzzleSocket(TEXT("Muzzle"));
    if (Gun->DoesSocketExist(MuzzleSocket)) { return Gun->GetSocketLocation(MuzzleSocket); }

    const FBoxSphereBounds Bounds = Gun->GetStaticMesh()->GetBounds();
    const FVector Forward = WeaponAssetRotation.UnrotateVector(FVector::ForwardVector);
    const double Distance = FVector::DotProduct(Bounds.BoxExtent, Forward.GetAbs());
    return Gun->GetComponentTransform().TransformPosition(
        Bounds.Origin + Forward * Distance + FVector(0, 0, Bounds.BoxExtent.Z * .22));
}

void ABreachPlayer::StartShotEffects(int32 WeaponIndex, const FVector& Location, const FVector& Direction, float Weight)
{
    const FVector Muzzle = GetMuzzleLocation(WeaponIndex, Location) + Direction * 4;
    const float Intensity = FMath::Clamp(ShotFlashStrength, 0.f, 1.f);
    if (Intensity > 0)
    {
        if (!MuzzleFlash)
        {
            MuzzleFlash = CreateShotSprite(*this, TEXT("/Game/Breach/Effects/M_MuzzleFlash.M_MuzzleFlash"), 11.f);
        }
        if (!MuzzleLight)
        {
            MuzzleLight = NewObject<UPointLightComponent>(this);
            MuzzleLight->SetupAttachment(GetRootComponent());
            MuzzleLight->SetAbsolute(true, true, true);
            MuzzleLight->SetMobility(EComponentMobility::Movable);
            MuzzleLight->SetLightColor(FLinearColor(1.f, .63f, .3f));
            MuzzleLight->SetIntensityUnits(ELightUnits::Lumens);
            MuzzleLight->SetAttenuationRadius(235.f);
            MuzzleLight->SetCastShadows(false);
            MuzzleLight->RegisterComponent();
        }
        FlashWeight = Intensity * Weight;
        FlashRemaining = FlashLifetime;
        MuzzleLight->SetWorldLocation(Muzzle);
        MuzzleLight->SetIntensity(1450.f * FlashWeight);
        MuzzleLight->SetVisibility(true);
        if (MuzzleFlash)
        {
            MuzzleFlash->SetWorldLocation(Muzzle);
            auto* Material = CastChecked<UMaterialInstanceDynamic>(MuzzleFlash->GetMaterial(0));
            Material->SetScalarParameterValue(TEXT("Spread"), FMath::Min(1.f, Weight));
            Material->SetScalarParameterValue(TEXT("Strength"), FlashWeight);
            MuzzleFlash->SetVisibility(true);
        }
    }

    FShotSmoke* Puff = nullptr;
    for (FShotSmoke& Entry : ShotSmoke)
    {
        if (!Puff || Entry.Age > Puff->Age) { Puff = &Entry; }
    }
    if (!Puff || (Puff->Age < SmokeLifetime && ShotSmoke.Num() < MaxPuffs))
    {
        Puff = &ShotSmoke.AddDefaulted_GetRef();
    }
    if (!Puff->Sprite.IsValid())
    {
        Puff->Sprite = CreateShotSprite(*this, TEXT("/Game/Breach/Effects/M_MuzzleSmoke.M_MuzzleSmoke"), 18.f);
    }
    if (auto* Sprite = Puff->Sprite.Get())
    {
        Puff->Origin = Muzzle + Direction * 4;
        Puff->Velocity = Direction * 32 + FVector(0, 0, 23);
        Puff->Strength = FMath::Min(1.f, Weight);
        Puff->Age = 0.f;
        Sprite->SetWorldLocation(Puff->Origin);
        auto* Material = CastChecked<UMaterialInstanceDynamic>(Sprite->GetMaterial(0));
        Material->SetScalarParameterValue(TEXT("Strength"), .46f * Puff->Strength);
        Material->SetScalarParameterValue(TEXT("Spread"), .30f);
        Sprite->SetVisibility(true);
    }
}

void ABreachPlayer::MulticastSurfaceEffect_Implementation(uint8 Effect,FVector_NetQuantize Location,
    FVector_NetQuantizeNormal Normal)
{
    if (GetNetMode()==NM_DedicatedServer) { return; }
    const auto* Viewer=GetWorld()->GetFirstPlayerController();
    if (!Viewer || !Viewer->GetViewTarget()) { return; }
    const double Range=Effect==static_cast<uint8>(BreachPackEffects::EEffect::Grenade) ? 6500. : 3250.;
    if (FVector::DistSquared(Viewer->GetViewTarget()->GetActorLocation(),Location)>FMath::Square(Range)) { return; }
    using BreachPackEffects::EEffect;
    const auto Kind=static_cast<EEffect>(Effect);
    if (Kind!=EEffect::Hit && Kind!=EEffect::Concrete && Kind!=EEffect::Blood && Kind!=EEffect::Grenade) { return; }
    if (auto* Template=BreachPackEffects::Load(Kind))
    {
        const float Scale=Kind==EEffect::Grenade ? .53f : Kind==EEffect::Blood ? .30f : .58f;
        UCascadeFunctionLibrary::SpawnEmitterAtLocation(this,Template,Location+Normal*2,Normal.Rotation(),
            FVector(Scale),true,EPSCPoolMethod::AutoRelease);
    }
}

void ABreachPlayer::UpdateShotEffects(float DeltaSeconds)
{
    if (FlashRemaining > 0.f)
    {
        FlashRemaining = FMath::Max(0.f, FlashRemaining - DeltaSeconds);
        const float Strength = FlashWeight * FlashRemaining / FlashLifetime;
        MuzzleLight->SetIntensity(1450.f * Strength);
        MuzzleLight->SetVisibility(Strength > 0.f);
        if (MuzzleFlash)
        {
            CastChecked<UMaterialInstanceDynamic>(MuzzleFlash->GetMaterial(0))->SetScalarParameterValue(TEXT("Strength"), Strength);
            MuzzleFlash->SetVisibility(Strength > 0.f);
        }
    }
    for (FShotSmoke& Puff : ShotSmoke)
    {
        if (Puff.Age >= SmokeLifetime) { continue; }
        Puff.Age += DeltaSeconds;
        if (auto* Sprite = Puff.Sprite.Get())
        {
            const float T = FMath::Min(1.f, Puff.Age / SmokeLifetime);
            Sprite->SetWorldLocation(Puff.Origin + Puff.Velocity * Puff.Age);
            auto* Material = CastChecked<UMaterialInstanceDynamic>(Sprite->GetMaterial(0));
            Material->SetScalarParameterValue(TEXT("Spread"), FMath::Lerp(.30f, 1.f, T));
            Material->SetScalarParameterValue(TEXT("Strength"), .46f * Puff.Strength * FMath::Square(1.f - T));
            if (T >= 1.f) { Sprite->SetVisibility(false); }
        }
    }
}
