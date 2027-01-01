#include "BreachPlayerController.h"

#include "BreachPrototype.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerInput.h"
#include "Kismet/GameplayStatics.h"
#include "Menu/BreachMenuWidget.h"

void ABreachPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAction(TEXT("Pause"), IE_Pressed, this, &ABreachPlayerController::OpenPauseMenu);
}

void ABreachPlayerController::OpenPauseMenu()
{
    if (!IsLocalController() || PauseMenu)
    {
        return;
    }
    if (auto* CombatPawn=GetPawn<ABreachPlayer>(); CombatPawn && CombatPawn->CloseSkills()) { return; }

    PauseMenu = CreateWidget<UBreachMenuWidget>(this, UBreachMenuWidget::StaticClass());
    if (!PauseMenu)
    {
        return;
    }

    if (ABreachPlayer* CombatPawn = GetPawn<ABreachPlayer>())
    {
        CombatPawn->CloseInventory();
        CombatPawn->ReleaseHeldActions();
    }
    if (PlayerInput)
    {
        PlayerInput->FlushPressedKeys();
    }

    PauseMenu->AddToPlayerScreen(10);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(PauseMenu->TakeWidget());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
    bShowMouseCursor = true;

    if (GetNetMode() == NM_Standalone && !UGameplayStatics::IsGamePaused(this))
    {
        bPausedLocalWorld = SetPause(true);
    }
}

void ABreachPlayerController::ResumeCombat()
{
    if (!PauseMenu)
    {
        return;
    }
    PauseMenu->RemoveFromParent();
    PauseMenu = nullptr;
    bShowMouseCursor = false;
    if (PlayerInput)
    {
        PlayerInput->FlushPressedKeys();
    }
    SetInputMode(FInputModeGameOnly());
    if (bPausedLocalWorld)
    {
        SetPause(false);
        bPausedLocalWorld = false;
    }
}

void ABreachPlayerController::ReturnToMainMenu()
{
    ResumeCombat();
    UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/MainMenu"), true);
}
