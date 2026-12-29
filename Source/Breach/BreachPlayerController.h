#pragma once

#include "GameFramework/PlayerController.h"
#include "BreachPlayerController.generated.h"

class UBreachMenuWidget;

UCLASS()
class ABreachPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    void ResumeCombat();
    void ReturnToMainMenu();

protected:
    void SetupInputComponent() override;

private:
    void OpenPauseMenu();

    UPROPERTY()
    TObjectPtr<UBreachMenuWidget> PauseMenu;

    bool bPausedLocalWorld = false;
};
