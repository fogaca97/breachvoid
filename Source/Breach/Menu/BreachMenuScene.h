#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BreachMenuScene.generated.h"

class UCameraComponent;
class UExponentialHeightFogComponent;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class ABreachMenuScene : public AActor
{
    GENERATED_BODY()

public:
    ABreachMenuScene();
    void OnConstruction(const FTransform& Transform) override;
    void Tick(float DeltaSeconds) override;
    bool SetWeaponPreview(const TCHAR* Package);


protected:
    void BeginPlay() override;

private:
    void AddPanel(FName Name, FVector Center, FVector Dimensions, FName Finish,
        FRotator Rotation = FRotator::ZeroRotator, bool bCylinder = false);
    void AddPoint(FName Name, FVector Center, const FLinearColor& Color,
        float Intensity, float Radius, bool bEmergency = false);
    void FinishSurfaces();

    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> PreviewWeapon;

    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> EmergencyLights;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> AlarmPanels;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Panels;
    float Elapsed = 0.0f;
};
