#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "../BreachMapV2.h"
#include "BreachMenuWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UButton;
class UTextBlock;
class UImage;
class UVerticalBox;
class USizeBox;
class UScrollBox;
class UEditableTextBox;
class UBreachMapPreview;

UCLASS()
class UBreachMenuRow : public UButton
{
    GENERATED_BODY()

public:
    TFunction<void()> OnPick;
    UFUNCTION() void Pick() { if (OnPick) { OnPick(); } }
};

UCLASS()
class UBreachMapSlider : public USlider
{
    GENERATED_BODY()

public:
    TFunction<void(float)> OnAdjust;
    UFUNCTION() void Adjust(float NewValue) { if (OnAdjust) { OnAdjust(NewValue); } }
};

UCLASS()
class UBreachMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    BreachMapV2::FRequest GetMapRequest() const { return MapRequest; }

protected:
    void NativeOnInitialized() override;
    void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
    FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    enum class EPage : uint8 { Home, Options, Exit, VideoConfirm, Lobby, Maps, Characters, Weapons, Difficulty, Launch, Bestiary, Items, MapSetup };
    struct FPreferences
    {
        FIntPoint Resolution = FIntPoint(1280, 720);
        EWindowMode::Type Mode = EWindowMode::Windowed;
        int32 Quality = 2;
        float Volume = 1.0f;
    };

    void BuildPage(EPage Page);
    UTextBlock* AddText(const FString& Text, int32 Size, FName Typeface, const FLinearColor& Color);
    UFUNCTION() void PlayRowSound();
    void AddRow(const FString& Text, FName Callback, int32 Choice = INDEX_NONE,
        const FString& Detail = FString(), const FString& Trailing = FString());
    void DrawMapSchematic(int32 Index);
    void BuildLobby(EPage Page);
    void BuildMapSetup();
    void AdjustMapControl(int32 Index, int32 Direction);
    void SetMapParameter(int32 Index, int32 Value);
    void RefreshMapSetup();
    void InvalidatePreview();
    void BuildLibrary(EPage Page);
    void SelectLibraryEntry(int32 Index);
    bool IsLibraryPage(EPage Page) const { return Page == EPage::Bestiary || Page == EPage::Items; }
    bool IsLobbyPage(EPage Page) const;
    bool IsCatalogPage(EPage Page) const;
    int32& ConfirmedChoice(EPage Page) const;
    void OpenCatalog(EPage Page);
    void PreviewChoice(int32 Index);
    void AdjustDifficulty(int32 Index, int32 Direction);
    void RefreshDifficulty();
    void SetFocusIndex(int32 Index);
    void TransitionTo(EPage Page);
    void ReadPreferences();
    void RefreshOptions();
    void AdjustOption(int32 Index, int32 Direction);
    void ApplyPreferences();

    UFUNCTION() void Play();
    UFUNCTION() void ShowBestiary();
    UFUNCTION() void ShowItems();
    UFUNCTION() void ChooseMap();
    UFUNCTION() void ChooseCharacter();
    UFUNCTION() void ToggleCharacterPreview();
    UFUNCTION() void ChooseWeapon();
    UFUNCTION() void ShowDifficulty();
    UFUNCTION() void ToggleRulesMode();
    UFUNCTION() void ConfirmChoice();
    UFUNCTION() void LaunchMatch();
    UFUNCTION() void CycleOperation();
    UFUNCTION() void GenerateMapPreview();
    UFUNCTION() void ConfirmMap();
    UFUNCTION() void RestoreMapDefaults();
    UFUNCTION() void ToggleGenerationAdvanced();
    UFUNCTION() void ToggleGeneratorVersion();
    UFUNCTION() void RerollInsertion();
    UFUNCTION() void PinMapPreview();
    UFUNCTION() void CompareMapPreview();
    UFUNCTION() void RollMapSeed();
    UFUNCTION() void FocusMapSeed();
    UFUNCTION() void ExportMapPreview();
    UFUNCTION() void CycleMapPreviewMode();
    UFUNCTION() void MapSeedChanged(const FText& Text);
    UFUNCTION() void Resume();
    UFUNCTION() void ReturnToMainMenu();
    UFUNCTION() void ShowOptions();
    UFUNCTION() void ShowExit();
    UFUNCTION() void Back();
    UFUNCTION() void Quit();
    UFUNCTION() void NextResolution();
    UFUNCTION() void NextMode();
    UFUNCTION() void NextQuality();
    UFUNCTION() void NextVolume();
    UFUNCTION() void Apply();
    UFUNCTION() void KeepVideo();
    UFUNCTION() void RevertVideo();

    UPROPERTY() TObjectPtr<UVerticalBox> Panel;
    UPROPERTY() TObjectPtr<UVerticalBox> RowsPanel;
    UPROPERTY() TObjectPtr<USizeBox> MenuWidth;
    UPROPERTY() TObjectPtr<UTextBlock> PreviewTitle;
    UPROPERTY() TObjectPtr<UTextBlock> PreviewDetails;
    UPROPERTY() TObjectPtr<UImage> LibraryIcon;
    UPROPERTY() TObjectPtr<UScrollBox> LibraryScroll;
    UPROPERTY() TObjectPtr<UEditableTextBox> MapSeedInput;
    UPROPERTY() TObjectPtr<UBreachMapPreview> MapPreview;
    UPROPERTY() TObjectPtr<UTextBlock> MapStatus;
    UPROPERTY() TArray<TObjectPtr<UBreachMapSlider>> MapSliders;
    UPROPERTY() FBreachMapDescriptor MapManifest;
    UPROPERTY() TObjectPtr<UTextBlock> PreviewPlaceholder;
    UPROPERTY() TObjectPtr<UTextBlock> PreviewStatus;
    UPROPERTY() TObjectPtr<UCanvasPanel> MapSchematic;
    UPROPERTY() TObjectPtr<UTextBlock> LobbyStatus;
    UPROPERTY() TObjectPtr<UTextBlock> Countdown;
    UPROPERTY() TArray<TObjectPtr<UButton>> Buttons;
    UPROPERTY() TArray<TObjectPtr<UBorder>> Markers;
    UPROPERTY() TArray<TObjectPtr<UTextBlock>> Labels;
    TArray<int32> RowChoices;
    struct FLibraryEntry
    {
        FString Name;
        FString Status;
        FString Details;
        FLinearColor Accent;
        const TCHAR* Icon = nullptr;
    };
    TArray<FLibraryEntry> LibraryEntries;
    int32 PendingChoice = 0;
    int32 PrimaryRow = INDEX_NONE;
    float LaunchDelay = 0.0f;

    TArray<FIntPoint> Resolutions;
    FPreferences Original;
    FPreferences Pending;
    EPage CurrentPage = EPage::Home;
    EPage NextPage = EPage::Home;
    int32 FocusIndex = 0;
    int32 LobbyFocusIndex = 0;
    int32 PendingMapProfile = INDEX_NONE;
    int32 PreviewRevision = 0;
    int32 ConfirmMapRow = INDEX_NONE;
    FString MapSeedText;
    BreachMapV2::FRequest MapRequest;
    BreachMapV2::FProfile MapDefaults;
    FBreachMapDescriptor PinnedManifest;
    bool bGenerationAdvanced = false;
    bool bShowingPinnedMap = false;
    TSharedPtr<TAtomic<bool>, ESPMode::ThreadSafe> PreviewCancel;
    bool bSyncingMapControls = false;
    float Opacity = 0.0f;
    float TimeToConfirm = 0.0f;
    bool bTransitioning = false;
    bool bInitialFocus = true;
    bool bKeyboardNavigation = false;
    bool bPauseContext = false;
};
