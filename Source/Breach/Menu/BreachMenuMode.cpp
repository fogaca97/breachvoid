#include "BreachMenuMode.h"
#include "../BreachCharacterProfile.h"
#include "../BreachOperations.h"
#include "../BreachVisuals.h"
#include "Engine/StaticMesh.h"
#include "../BreachPrototype.h"

#include "AudioDevice.h"
#include "BreachMenuScene.h"
#include "BreachMenuWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"

void UBreachUserSettings::SetMasterVolume(float Value)
{
    MasterVolume = FMath::Clamp(Value, 0.0f, 1.0f);
}

void UBreachUserSettings::ApplyNonResolutionSettings()
{
    Super::ApplyNonResolutionSettings();

    if (GEngine)
    {
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (UWorld* World = Context.World(); World && World->IsGameWorld())
            {
                ApplyMasterVolume(World, MasterVolume);
            }
        }
    }
}

void UBreachUserSettings::ApplyMasterVolume(UWorld* World, float Value) const
{
    if (World)
    {
        if (FAudioDeviceHandle Audio = World->GetAudioDevice(); Audio.IsValid())
        {
            Audio->SetTransientPrimaryVolume(FMath::Clamp(Value, 0.0f, 1.0f));
        }
    }
}

ABreachMenuMode::ABreachMenuMode()
{
    DefaultPawnClass = nullptr;
    HUDClass = nullptr;
    PlayerControllerClass = ABreachMenuController::StaticClass();
}

void ABreachMenuController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController())
    {
        return;
    }

    for (TActorIterator<ABreachMenuScene> Scene(GetWorld()); Scene; ++Scene)
    {
        SetViewTarget(*Scene);
        break;
    }

    if (const UBreachUserSettings* Settings = Cast<UBreachUserSettings>(UGameUserSettings::GetGameUserSettings()))
    {
        Settings->ApplyMasterVolume(GetWorld(), Settings->GetMasterVolume());
    }

    Menu = CreateWidget<UBreachMenuWidget>(this, UBreachMenuWidget::StaticClass());
    if (Menu)
    {
        Menu->AddToViewport();
        FocusMenu();
    }
}

void ABreachMenuController::FocusMenu()
{
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Menu->TakeWidget());
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
    bShowMouseCursor = true;
}

bool ABreachMenuController::CanSelectCharacter(int32 Index) const
{
    const auto* Profile=GetGameInstance()->GetSubsystem<UBreachCharacterProfile>();
    return Profile && Profile->CanSelect(Index);
}

void ABreachMenuController::BreachPersonagensDev(bool bEnabled)
{
    GetGameInstance()->GetSubsystem<UBreachCharacterProfile>()->SetPreviewEnabled(bEnabled);
}

bool ABreachMenuController::ValidateMatch() const
{
    const auto& Map = BreachMatch::Maps[MatchSetup.Map];
    const auto& Weapon = BreachMatch::Weapons[MatchSetup.Weapon];
    const bool bValid = FPackageName::DoesPackageExist(Map.Level) &&
        CanSelectCharacter(MatchSetup.Character) && !Weapon.bPreviewOnly &&
        LoadObject<UStaticMesh>(nullptr, *BreachVisuals::WeaponPath(MatchSetup.Weapon));
    if (!bValid)
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot start %s?%s"), Map.Level, *MatchSetup.Options());
    }
    return bValid;
}

void ABreachMenuController::StartCombat(const FBreachMapDescriptor& Manifest)
{
    UBreachMapTravel* Travel = GetGameInstance()->GetSubsystem<UBreachMapTravel>();
    BreachMapV2::FRequest Request;
    if (bCombatRequested || !HasAuthority() || !ValidateMatch() || !Travel || Manifest.Profile != MatchSetup.Map ||
        !BreachMap::MatchesHash(Manifest) || !BreachMapV2::ReadSeed(Manifest.MasterSeed, Request.Seed)) { return; }
    Request.Profile = Manifest.Profile;
    Request.Size = Manifest.RequestedSize;
    Request.Overrides = Manifest.Overrides;
    Request.Version = Manifest.GeneratorVersion >= 8 ? 6 : 5;
    Request.Organization = Manifest.RequestedArchitecture;
    Request.Preset = Manifest.GenerationPreset;
    Request.InsertionRoll = Manifest.InsertionRoll;
    if (Request.InsertionRoll != 0) { Request.PreferredAttempt = Manifest.AttemptIndex; }
    Request.Architectural = Manifest.ArchitectureOverrides;
    FBreachOpPlan Plan;
    FString Error;
    if (!BreachOperations::Plan(Manifest,MatchSetup.Operation,MatchSetup.HydraulicPolicy,Plan,Error)) { return; }
    Travel->Approve(Manifest);
    bCombatRequested = true;
    MatchSetup.Level = BreachMatch::Maps[MatchSetup.Map].Level;
    UE_LOG(LogTemp, Log, TEXT("Starting %s?%s"), *MatchSetup.Level, *MatchSetup.Options());
    SetInputMode(FInputModeGameOnly());
    bShowMouseCursor = false;
    const FString Options = MatchSetup.Options() + TEXT("?") + BreachMapV2::Options(Request) +
        TEXT("?MapHash=") + Manifest.LayoutHash + TEXT("?OperationHash=") + Plan.Hash;
    UGameplayStatics::OpenLevel(this, FName(*MatchSetup.Level), true, Options);
}

void ABreachMenuController::ExitGame()
{
    UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}
