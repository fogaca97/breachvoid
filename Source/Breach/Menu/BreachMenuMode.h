#pragma once

#include "CoreMinimal.h"
#include "../BreachMatchSetup.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "BreachMenuMode.generated.h"

class UBreachMenuWidget;
struct FBreachMapDescriptor;

UCLASS(Config=GameUserSettings)
class UBreachUserSettings : public UGameUserSettings
{
    GENERATED_BODY()

public:
    float GetMasterVolume() const { return MasterVolume; }
    void SetMasterVolume(float Value);
    void ApplyNonResolutionSettings() override;
    void ApplyMasterVolume(UWorld* World, float Value) const;

private:
    UPROPERTY(Config)
    float MasterVolume = 1.0f;
};

UCLASS()
class ABreachMenuController : public APlayerController
{
    GENERATED_BODY()

public:
    void StartCombat(const FBreachMapDescriptor& Manifest);
    UFUNCTION(Exec) void BreachSimularSeeds(int32 Count, FString FirstSeed);
    UFUNCTION(Exec) void BreachSimularParametro(int32 Parameter, int32 Count, FString FirstSeed);
    BreachMatch::FSetup& GetMatchSetup() { return MatchSetup; }
    bool ValidateMatch() const;
    bool CanSelectCharacter(int32 Index) const;
    UFUNCTION(Exec) void BreachPersonagensDev(bool bEnabled);
    void ExitGame();
    void FocusMenu();

protected:
    void BeginPlay() override;

private:
    BreachMatch::FSetup MatchSetup;
    bool bCombatRequested = false;
    UPROPERTY()
    TObjectPtr<UBreachMenuWidget> Menu;
};

UCLASS()
class ABreachMenuMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ABreachMenuMode();
};
