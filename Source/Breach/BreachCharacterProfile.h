#pragma once

#include "BreachMatchSetup.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BreachCharacterProfile.generated.h"

UCLASS()
class UBreachCharacterSave : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame) TMap<FName,int32> Progress;
    UPROPERTY(SaveGame) TSet<FName> Unlocked;
};

UCLASS()
class UBreachCharacterProfile : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    void Initialize(FSubsystemCollectionBase& Collection) override;
    bool CanSelect(int32 Character) const;
    int32 Value(BreachMatch::ECharacterMetric Metric) const;
    void Record(BreachMatch::ECharacterMetric Metric,int32 Amount,bool bBest=false);
    void Save();
    bool IsPreviewEnabled() const;
    void SetPreviewEnabled(bool bEnabled);

private:
    UPROPERTY() TObjectPtr<UBreachCharacterSave> Data;
    bool bDirty=false;
    bool bPreview=false;
};
