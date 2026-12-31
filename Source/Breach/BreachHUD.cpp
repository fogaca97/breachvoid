#include "BreachPrototype.h"
#include "BreachOperations.h"
#include "BreachSurvival.h"

#include "BreachBrand.h"
#include "BreachLootBoxes.h"
#include "BreachMapV2.h"
#include "BreachVisuals.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerInput.h"
#include "BreachInventoryLayout.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

void ABreachHUD::DrawHUD()
{
    Super::DrawHUD();
    const ABreachGameState* State = GetWorld()->GetGameState<ABreachGameState>();
    if (!State || !Canvas || Canvas->ClipX <= 0 || Canvas->ClipY <= 0) { return; }

    using namespace BreachBrand;
    const float Scale = FMath::Min(Canvas->ClipX / 1280.0f, Canvas->ClipY / 720.0f);
    const float Width = Canvas->ClipX / Scale;
    const float Height = Canvas->ClipY / Scale;
    const float CenterX = Width * 0.5f;
    const float CenterY = Height * 0.5f;
    constexpr float Inset = 28;
    const FLinearColor Surface = CarbonBlack.CopyWithNewOpacity(0.92f);
    UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
    if (!Font) { return; }
    const float FontHeight = FMath::Max(1.0f, Font->GetMaxCharHeight());

    const auto Rect = [this, Scale](float X, float Y, float W, float H, const FLinearColor& Color)
    {
        DrawRect(Color, X * Scale, Y * Scale, W * Scale, H * Scale);
    };
    const auto Measure = [this, Font, FontHeight](const FString& Value, float Size)
    {
        float W = 0;
        float H = 0;
        GetTextSize(Value, W, H, Font, Size / FontHeight);
        return W;
    };
    const auto Label = [this, Scale, Font, FontHeight](const FString& Value, float X, float Y, float Size, const FLinearColor& Color)
    {
        DrawText(Value, Color, X * Scale, Y * Scale, Font, Size * Scale / FontHeight);
    };
    const auto DrawIcon = [this,Scale](const TCHAR* Name, float X, float Y, float Size, const FLinearColor& Tint)
    {
        if (auto* Texture = BreachVisuals::Icon(Name))
        {
            DrawTexture(Texture, X*Scale, Y*Scale, Size*Scale, Size*Scale, 0, 0, 1, 1, Tint);
        }
    };
    const auto Banner = [&](const FString& Value, float Y, const FLinearColor& Accent, const TCHAR* Symbol = nullptr)
    {
        if (Value.IsEmpty()) { return; }
        const float Measured = FMath::Max(1.0f, Measure(Value, 17));
        const float IconWidth = Symbol ? 28 : 0;
        const float MaxTextWidth = Width - 2 * Inset - 28 - IconWidth;
        const float TextWidth = FMath::Min(Measured, MaxTextWidth);
        const float X = CenterX - (TextWidth + 28 + IconWidth) * 0.5f;
        Rect(X, Y, TextWidth + 28 + IconWidth, 36, Surface);
        Rect(X, Y, 3, 36, Accent);
        if (Symbol) { DrawIcon(Symbol, X+10, Y+6, 24, Accent); }
        Label(Value, X + 14 + IconWidth, Y + 9, 17 * TextWidth / Measured, SteelWhite);
    };

    if (!State->Failure.IsEmpty())
    {
        Banner(State->Failure, Inset, CriticalRed);
        return;
    }
    const ABreachPlayer* Player = Cast<ABreachPlayer>(GetOwningPawn());
    if (!State->bMapReady || !Player)
    {
        Banner(TEXT("Preparando a instalação…"), Inset, HazardGold);
        return;
    }

    if (const float BiteTint = Player->GetBiteTint(); BiteTint > 0)
    {
        Rect(0, 0, Width, Height, FLinearColor(.55f, .025f, .025f, BiteTint));
    }
    const bool bComplete = State->Mission == EBreachMission::Complete;
    const TCHAR* Objectives[] = {TEXT("Restaure a energia"), TEXT("Ative o terminal de contenção"),
        TEXT("Ative o terminal de extração"), TEXT("Extração concluída")};
    const int32 Stage = static_cast<int32>(State->Mission);
    const ABreachOperation* Op = State->Operation;
    const FString ObjectiveText = Op ? Op->Objective : FString(Objectives[Stage]);
    const bool bWon = Op ? Op->bWon : bComplete;
    if (Player->IsMapOpen())
    {
        const float Left = Inset + 24;
        const float Top = Inset;
        const float Right = Width - Left;
        const float Bottom = Height - Inset;
        Rect(Left, Top, Right - Left, Bottom - Top, Surface);
        Rect(Left, Top, Right - Left, 2, HazardGold);
        Label(TEXT("MAPA TÁTICO"), Left + 20, Top + 14, 22, SteelWhite);
        Label(TEXT("M / Caps Lock  Fechar"), Right - 192, Top + 17, 15, SteelWhite);

        const FVector Here = Player->GetActorLocation();
        const int32 MarkerId = State->ObjectiveMarkers.IsValidIndex(Stage) && !bComplete ?
            State->ObjectiveMarkers[Stage] : INDEX_NONE;
        const auto* Target = State->Layout.Markers.IsValidIndex(MarkerId) ? &State->Layout.Markers[MarkerId] : nullptr;
        const bool bHasTarget = Op ? Op->bHasPin : Target != nullptr;
        const FVector TargetPosition = Op ? Op->Pin : Target ? Target->Position : FVector::ZeroVector;
        const FString ObjectiveLine = bHasTarget ? FString::Printf(TEXT("%s  ·  %.0f m"), *ObjectiveText,
            FVector::Dist2D(Here, TargetPosition) / 100.0) : ObjectiveText;
        const float ObjectiveSize = FMath::Min(18.f, 18.f*(Right-Left-40)/FMath::Max(1.f,Measure(ObjectiveLine,18)));
        Label(ObjectiveLine, Left + 20, Top + 46, ObjectiveSize, bWon ? OperationalGreen : HazardGold);
        Rect(Left+20,Top+78,Right-Left-40,Bottom-Top-124,FLinearColor(.018f,.025f,.030f));

        struct FMapRoom
        {
            const FBreachChunk* Chunk;
            TArray<FVector2D> Outline;
        };
        TArray<FMapRoom> Rooms;
        FBox2D Bounds(ForceInit);
        Bounds += FVector2D(Here);
        if (bHasTarget) { Bounds += FVector2D(TargetPosition); }
        for (const FBreachChunk& Chunk : State->Layout.Chunks)
        {
            if (!State->Zones.IsValidIndex(Chunk.Zone) || !State->Zones[Chunk.Zone].bAccessible) { continue; }
            auto& Outline = Rooms.Add_GetRef({&Chunk,{}}).Outline;
            if (State->Layout.IsPolygonal()) { Outline.Append(Chunk.Outline); }
            else
            {
                const FVector2D C(State->Layout.CellCenter(Chunk.Cell));
                const double Half = State->Layout.ChunkSize * .5;
                Outline.Append({C + FVector2D(-Half, -Half), C + FVector2D(Half, -Half),
                    C + FVector2D(Half, Half), C + FVector2D(-Half, Half)});
            }
            for (const auto& P : Outline) { Bounds += P; }
        }
        const FVector2D Extent = Bounds.GetSize();
        const double Zoom = FMath::Min((Right - Left - 88) / FMath::Max(Extent.X, 1.0),
            (Bottom - Top - 160) / FMath::Max(Extent.Y, 1.0));
        const FVector2D Center(CenterX, (Top + 100 + Bottom - 52) * .5);
        const auto Plot = [&](const FVector2D& P)
        {
            const FVector2D Delta = P - Bounds.GetCenter();
            return Center + FVector2D(Delta.X, -Delta.Y) * Zoom;
        };
        const auto Line = [&](const FVector2D& A,const FVector2D& B,const FLinearColor& Color,float Thickness=1.f)
        {
            DrawLine(A.X*Scale,A.Y*Scale,B.X*Scale,B.Y*Scale,Color,Thickness*Scale);
        };
        const FVector2D North(Right-43,Top+110);
        Label(TEXT("N"),North.X-4,North.Y-23,13,SteelWhite);
        Line(North+FVector2D(0,9),North-FVector2D(0,7),SteelWhite);
        Line(North-FVector2D(0,7),North+FVector2D(-4,-2),SteelWhite);
        Line(North-FVector2D(0,7),North+FVector2D(4,-2),SteelWhite);
        const auto Triangle = [&](TArray<FCanvasUVTri>& List,const FVector2D& A,const FVector2D& B,
            const FVector2D& C,const FLinearColor& Color)
        {
            auto& Tri = List.AddDefaulted_GetRef();
            Tri.V0_Pos=A*Scale; Tri.V1_Pos=B*Scale; Tri.V2_Pos=C*Scale;
            Tri.V0_UV=Tri.V1_UV=Tri.V2_UV=FVector2D::ZeroVector;
            Tri.V0_Color=Tri.V1_Color=Tri.V2_Color=Color;
        };
        const FLinearColor PlayerColor(.46f,.92f,.73f);
        const FLinearColor TeamColor(.36f,.72f,.94f);
        const FLinearColor LockedColor(.78f,.35f,.27f);
        TArray<FCanvasUVTri> Floors;
        TArray<int32> Indices;
        for (const FMapRoom& Room : Rooms)
        {
            Indices.Reset();
            if (!BreachMapV2::Triangulate(Room.Outline,Indices)) { continue; }
            const auto& Status=State->Zones[Room.Chunk->Zone];
            const FVector2D P(Here);
            bool bHere=false;
            for (int32 I=0; I<Indices.Num() && !bHere; I+=3)
            {
                const auto& A=Room.Outline[Indices[I]];
                const auto& B=Room.Outline[Indices[I+1]];
                const auto& C=Room.Outline[Indices[I+2]];
                const double X=FVector2D::CrossProduct(B-A,P-A), Y=FVector2D::CrossProduct(C-B,P-B),
                    Z=FVector2D::CrossProduct(A-C,P-C);
                bHere=(X>=0 && Y>=0 && Z>=0) || (X<=0 && Y<=0 && Z<=0);
            }
            const FLinearColor Fill = bHere ? FLinearColor(.080f,.202f,.167f) :
                Status.Discovery!=EBreachDiscovery::Discovered ? FLinearColor(.039f,.052f,.060f) :
                Room.Chunk->Corridor.IsEmpty() ? FLinearColor(.074f,.119f,.147f) : FLinearColor(.052f,.084f,.105f);
            for (int32 I=0; I<Indices.Num(); I+=3)
            {
                Triangle(Floors,Plot(Room.Outline[Indices[I]]),Plot(Room.Outline[Indices[I+1]]),
                    Plot(Room.Outline[Indices[I+2]]),Fill);
            }
        }
        Canvas->K2_DrawTriangle(nullptr,MoveTemp(Floors));
        for (const FMapRoom& Room : Rooms)
        {
            const auto& Outline = Room.Outline;
            for (int32 I = 0; I < Outline.Num(); ++I)
            {
                const auto A = Plot(Outline[I]);
                const auto B = Plot(Outline[(I + 1) % Outline.Num()]);
                Line(A,B,FLinearColor(.24f,.34f,.38f));
            }
        }
        if (State->Layout.IsPolygonal())
        {
            for (int32 Index=0; Index<State->Layout.Connections.Num(); ++Index)
            {
                if (!State->Doors.IsValidIndex(Index)) { continue; }
                const auto& Door=State->Layout.Connections[Index];
                const bool bVisible= (State->Zones.IsValidIndex(Door.A) && State->Zones[Door.A].bAccessible) ||
                    (State->Zones.IsValidIndex(Door.B) && State->Zones[Door.B].bAccessible);
                if (!bVisible || Door.Tangent.IsNearlyZero()) { continue; }
                const FVector2D Mark=Plot(Door.Opening);
                const FVector2D Tangent(Door.Tangent.X,-Door.Tangent.Y);
                const FVector2D Half=Tangent.GetSafeNormal()*FMath::Clamp(Door.Size.X*Zoom*.5,2.,7.);
                const auto DoorState=State->Doors[Index];
                const FLinearColor Color=DoorState==EBreachDoorState::Open ? PlayerColor :
                    DoorState==EBreachDoorState::Locked ? LockedColor : HazardGold;
                Line(Mark-Half,Mark+Half,CarbonBlack,5);
                Line(Mark-Half,Mark+Half,Color,2.5f);
            }
        }
        for (const APlayerState* Teammate : State->PlayerArray)
        {
            const auto* Ally=Teammate ? Cast<ABreachPlayer>(Teammate->GetPawn()) : nullptr;
            if (!Ally || Ally==Player || Ally->GetHealth()<=0) { continue; }
            const FVector2D Dot=Plot(FVector2D(Ally->GetActorLocation()));
            if (Dot.X<Left+24 || Dot.X>Right-24 || Dot.Y<Top+82 || Dot.Y>Bottom-50) { continue; }
            Rect(Dot.X-4,Dot.Y-4,8,8,CarbonBlack);
            Rect(Dot.X-2,Dot.Y-2,4,4,TeamColor);
        }
        if (bHasTarget)
        {
            const auto Pin = Plot(FVector2D(TargetPosition));
            Rect(Pin.X - 4, Pin.Y - 4, 8, 8, HazardGold);
            DrawIcon(TEXT("flag"), Pin.X - 9, Pin.Y - 24, 18, HazardGold);
        }
        const auto Me = Plot(FVector2D(Here));
        const FVector Facing = Player->GetViewRotation().Vector();
        const FVector2D Direction = FVector2D(Facing.X, -Facing.Y).GetSafeNormal();
        const FVector2D Side(-Direction.Y,Direction.X);
        const FVector2D Tip=Me+Direction*13, Tail=Me-Direction*7;
        TArray<FCanvasUVTri> Arrow;
        Triangle(Arrow,Tip,Tail+Side*7,Tail-Side*7,PlayerColor);
        Canvas->K2_DrawTriangle(nullptr,MoveTemp(Arrow));
        Line(Tip,Tail+Side*7,CarbonBlack,1.4f);
        Line(Tail+Side*7,Tail-Side*7,CarbonBlack,1.4f);
        Line(Tail-Side*7,Tip,CarbonBlack,1.4f);
        Label(TEXT("Você"), Left+22, Bottom-29, 15, PlayerColor);
        Label(TEXT("Equipe"), Left+82, Bottom-29, 15, TeamColor);
        Label(TEXT("Objetivo"), Left+155, Bottom-29, 15, HazardGold);
        Label(TEXT("Porta trancada"), Left+244, Bottom-29, 15, LockedColor);
        int32 Meters=1;
        for (const int32 Step : {2,5,10,25,50,100,250})
        {
            if (Step*100.*Zoom>90.) { break; }
            Meters=Step;
        }
        const float BarLength=static_cast<float>(Meters*100.*Zoom);
        const float BarEnd=Right-88;
        Rect(BarEnd-BarLength,Bottom-22,BarLength,2,SteelWhite);
        Rect(BarEnd-BarLength,Bottom-25,2,8,SteelWhite);
        Rect(BarEnd-2,Bottom-25,2,8,SteelWhite);
        Label(FString::Printf(TEXT("%d m"),Meters),BarEnd+8,Bottom-29,14,SteelWhite);
        return;
    }
    const float ObjectiveWidth = Op ? 375 : 294;
    const FLinearColor ObjectiveAccent = bWon ? OperationalGreen : bComplete ? CriticalRed : HazardGold;
    Rect(Inset, Inset, ObjectiveWidth, 64, Surface);
    Rect(Inset, Inset, 3, 64, ObjectiveAccent);
    Label(TEXT("OBJETIVO"), Inset + 14, Inset + 9, 14, ObjectiveAccent);
    const float ObjectiveSize = FMath::Min(21.f, 21.f * (ObjectiveWidth-29) / FMath::Max(1.f,Measure(ObjectiveText,21)));
    Label(ObjectiveText, Inset + 14, Inset + 31, ObjectiveSize, SteelWhite);
    if (Op && !bComplete)
    {
        if (Op->PublicDeadline>0)
        {
            const int32 Seconds=FMath::Max(0,FMath::CeilToInt(Op->PublicDeadline-State->GetServerWorldTimeSeconds()));
            Label(FString::Printf(TEXT("%02d:%02d"),Seconds/60,Seconds%60),Inset+ObjectiveWidth-70,Inset+9,14,HazardGold);
        }
        if (!Op->Alert.IsEmpty()) { Banner(Op->Alert, Height*.24f, HazardGold); }
    }

    if (!bComplete)
    {
        FString HordeStatus;
        switch (State->RoundState)
        {
            case EBreachRoundState::Disabled: HordeStatus = TEXT("Hordas desativadas"); break;
            case EBreachRoundState::Ready:
            case EBreachRoundState::Complete:
                HordeStatus = FString::Printf(TEXT("Horda %02d em %d s"), State->Round + 1,
                    FMath::Max(0, FMath::CeilToInt32(State->NextHordeAt - State->GetServerWorldTimeSeconds())));
                break;
            case EBreachRoundState::Planning: HordeStatus = TEXT("Aguardando rota"); break;
            case EBreachRoundState::Spawning:
                HordeStatus = State->ActiveEnemies == 0 ? TEXT("Aguardando spawn seguro") :
                    FString::Printf(TEXT("Horda %02d em andamento"), State->Round);
                break;
            default: HordeStatus = FString::Printf(TEXT("Horda %02d em andamento"), State->Round); break;
        }
        constexpr float HordeWidth = 214;
        const float X = Width - Inset - HordeWidth;
        const bool bEconomy = !State->bSurvival && State->DoorPrice > 0;
        Rect(X, Inset, HordeWidth, bEconomy ? 64 : 36, Surface);
        Rect(X, Inset, HordeWidth, 2, Gunmetal);
        Label(HordeStatus, X + 13, Inset + 9, 17, SteelWhite);
        DrawIcon(TEXT("timer"), X + HordeWidth - 29, Inset + 7, 22, HazardGold);
        if (bEconomy)
        {
            Label(FString::Printf(TEXT("%d  MOEDAS DA EQUIPE"), State->Coins), X + 13, Inset + 34, 16, SteelWhite);
        }
    }

    constexpr float PanelWidth = 198;
    constexpr float PanelHeight = 91;
    const float Bottom = Height - Inset - PanelHeight;
    const FBreachItem* Vest = Player->GetInventory().FindByPredicate([](const FBreachItem& Item)
    {
        return Item.Kind == EBreachItemKind::Vest && Item.bEquipped && Item.Charges > 0;
    });
    const float ProtectionHeight = Vest ? 28.0f : 0.0f;
    const ABreachRunPlayerState* Progress = Player->GetPlayerState<ABreachRunPlayerState>();
    if (Progress)
    {
        const int32 XP = Progress->GetXP();
        const int32 Level = Progress->GetLevel();
        const int32 Cycle = Progress->GetCycle();
        const int32 NextXP = Progress->GetNextLevelXP();
        const int32 LevelStart = Progress->GetLevelStartXP();
        const float Top = Bottom - ProtectionHeight - 51;
        const float Fraction = NextXP > LevelStart ?
            FMath::Clamp(static_cast<float>(Progress->GetCycleXP() - LevelStart) / (NextXP - LevelStart), 0.0f, 1.0f) : 1.0f;
        Rect(Inset, Top, PanelWidth, 44, Surface);
        DrawIcon(TEXT("chevrons-up"), Inset + 10, Top + 3, 17, HazardGold);
        Label(FString::Printf(TEXT("NÍVEL %d / 6  ·  CICLO %d"), Level, Cycle), Inset + 31, Top + 5, 15, SteelWhite);
        Label(NextXP == LevelStart ? TEXT("CICLO CONCLUÍDO") :
            FString::Printf(TEXT("%d / %d XP NO CICLO"), Progress->GetCycleXP(), NextXP),
            Inset + 12, Top + 21, 13, SteelWhite);
        Rect(Inset + 12, Top + 38, PanelWidth - 24, 2, Gunmetal);
        Rect(Inset + 12, Top + 38, (PanelWidth - 24) * Fraction, 2, HazardGold);

        const double Now = GetWorld()->GetTimeSeconds();
        if (ObservedProgress.Get() != Progress)
        {
            ObservedProgress = Progress;
            XPNoticeUntil = 0;
        }
        else if (XP > ObservedXP)
        {
            XPNotice = Level != ObservedLevel || Cycle != ObservedCycle ?
                FString::Printf(TEXT("+%d XP   ·   Nível %d / Ciclo %d"), XP - ObservedXP, Level, Cycle) :
                FString::Printf(TEXT("+%d XP"), XP - ObservedXP);
            XPNoticeUntil = Now + 2.0;
        }
        ObservedXP = XP;
        ObservedLevel = Level;
        ObservedCycle = Cycle;
        if (Now < XPNoticeUntil) { Banner(XPNotice, Inset + 72, HazardGold, TEXT("sparkles")); }
    }
    const bool bCritical = Player->GetHealth() <= 1;
    const FLinearColor LifeAccent = bCritical ? CriticalRed : OperationalGreen;
    Rect(Inset, Bottom, PanelWidth, PanelHeight, Surface);
    Rect(Inset, Bottom, 3, PanelHeight, LifeAccent);
    if (Vest)
    {
        Rect(Inset, Bottom - ProtectionHeight, PanelWidth, ProtectionHeight, Surface);
        Rect(Inset, Bottom - ProtectionHeight, 3, ProtectionHeight, SteelWhite);
        Label(FString::Printf(TEXT("COLETE  ·  %d %s"), Vest->Charges,
            Vest->Charges == 1 ? TEXT("IMPACTO") : TEXT("IMPACTOS")),
            Inset + 36, Bottom - ProtectionHeight + 7, 14, SteelWhite);
        DrawIcon(TEXT("vest"), Inset + 10, Bottom - ProtectionHeight + 4, 21, SteelWhite);
    }
    DrawIcon(TEXT("heart"), Inset + 11, Bottom + 6, 22, LifeAccent);
    Label(TEXT("VIDA"), Inset + 37, Bottom + 9, 14, SteelWhite);
    Label(FString::Printf(TEXT("%02d / %02d"), Player->GetHealth(), Player->MaxHealth),
        Inset + 14, Bottom + 27, 28, SteelWhite);
    constexpr float SegmentWidth = (PanelWidth - 28 - (ABreachPlayer::MaxHealth - 1) * 4) / ABreachPlayer::MaxHealth;
    for (int32 Index = 0; Index < ABreachPlayer::MaxHealth; ++Index)
    {
        Rect(Inset + 14 + Index * (SegmentWidth + 4), Bottom + 73, SegmentWidth, 4,
            Index < Player->GetHealth() ? LifeAccent : Gunmetal);
    }
    if (const ABreachGameMode* Mode = GetWorld()->GetAuthGameMode<ABreachGameMode>())
    {
        if (Mode->GetMatchSetup().Difficulty.bGodMode)
        {
            Label(TEXT("GOD MODE"), Inset + 104, Bottom + 10, 13, HazardGold);
        }
    }

    const bool bReloading = Player->IsReloading();
    const bool bUsesAmmo = Player->GetMagazineSize() > 0;
    const bool bInfiniteReserve = Player->HasInfiniteReserve(Player->GetAmmoKind());
    const bool bLowAmmo = bUsesAmmo && Player->GetAmmo() <= Player->GetMagazineSize() / 4;
    const FLinearColor AmmoAccent = bUsesAmmo && Player->GetAmmo() == 0 ? CriticalRed :
        bLowAmmo || bReloading ? HazardGold : SteelWhite;
    const float AmmoX = Width - Inset - PanelWidth;
    const float AmmoTop = Bottom - (State->bSurvival ? 18 : 0);
    Rect(AmmoX, AmmoTop, PanelWidth, PanelHeight + Bottom - AmmoTop, Surface);
    Rect(AmmoX + PanelWidth - 3, AmmoTop, 3, PanelHeight + Bottom - AmmoTop, AmmoAccent);
    Label(Player->GetWeaponName(), AmmoX + 14, Bottom + 9, 16, SteelWhite);
    const FString Ammo = FString::Printf(TEXT("%02d"), Player->GetAmmo());
    if (bUsesAmmo)
    {
        DrawIcon(Player->GetAmmo() == 0 ? TEXT("circle-alert") : TEXT("ammo-box"),
            AmmoX + 12, Bottom + 32, 23, AmmoAccent);
        Label(Ammo, AmmoX + 42, Bottom + 26, 34, AmmoAccent);
        Label(bInfiniteReserve ? FString(TEXT("/ ∞")) : FString::Printf(TEXT("/ %02d"), Player->GetMagazineSize()),
            AmmoX + 50 + Measure(Ammo, 34), Bottom + 37, 20, SteelWhite);
    }
    const int32 Reserve = Player->GetAmmoReserve(Player->GetAmmoKind());
    const FString ReloadStatus = bReloading ? FString(TEXT("RECARREGANDO")) :
        bInfiniteReserve ? FString(TEXT("RESERVA INFINITA")) :
        FString::Printf(TEXT("%d NA RESERVA%s"), Reserve, bLowAmmo && Reserve > 0 ? TEXT(" · R") : TEXT(""));
    if (bUsesAmmo)
    {
        DrawIcon(bReloading ? TEXT("rotate-cw") : TEXT("boxes"), AmmoX + 12, Bottom + 61, 17, AmmoAccent);
        Label(ReloadStatus, AmmoX + 32, Bottom + 64, 13, SteelWhite);
    }
    if (bReloading)
    {
        Rect(AmmoX + 14, Bottom + 82, PanelWidth - 28, 2, Gunmetal);
        Rect(AmmoX + 14, Bottom + 82, (PanelWidth - 28) * Player->GetReloadProgress(), 2, HazardGold);
    }
    if (State->bSurvival)
    {
        if (const FBreachItem* Item = Player->GetActiveWeaponItem())
        {
            const FString Status = Item->ConditionText() + (Item->bOverheated ? FString(TEXT(" · Superaquecida")) :
                Item->Heat > 0 ? FString::Printf(TEXT(" · Calor %d%%"), FMath::RoundToInt(Item->Heat)) : FString());
            if (!Status.IsEmpty())
            {
                Label(Status, AmmoX + 14, AmmoTop + 2, 13,
                    Item->Durability == 0 || Item->bOverheated ? CriticalRed : SteelWhite);
            }
        }
    }

    if (Player->GetHealth() <= 0 || bComplete)
    {
        Banner(bComplete ? (Op ? Op->Objective+TEXT(" · Enter para reiniciar") :
            FString(TEXT("Extração concluída · Enter para reiniciar"))) :
            TEXT("Você caiu · Enter reinicia quando toda a equipe cair"), CenterY + 34,
            bWon ? OperationalGreen : CriticalRed);
        return;
    }

    if (Player->IsInventoryOpen())
    {
        const FBreachInventoryLayout Grid{FVector2D(Canvas->ClipX, Canvas->ClipY)};
        const float GridWidth = Grid.Width;
        const float CardWidth = Grid.CardWidth;
        const float Left = Grid.Left;
        const float Top = Grid.Top;
        const int32 Selection = Player->GetInventorySelection();
        Rect(Left, Top, GridWidth, 430, Surface);
        Rect(Left, Top, GridWidth, 2, HazardGold);
        Label(TEXT("INVENTÁRIO"), Left + 16, Top + 12, 19, SteelWhite);
        Label(TEXT("ARMAS EQUIPADAS · CARREGADA + RESERVA"), Left + 16, Top + 44, 14, HazardGold);

        const TCHAR* Titles[] = {TEXT("PRINCIPAL"), TEXT("SECUNDÁRIA"), TEXT("CORPO A CORPO")};
        const auto& Weapons = Player->GetWeaponSlots();
        for (int32 Index = 0; Index < ABreachPlayer::WeaponSlotCount; ++Index)
        {
            const FBreachItem Item = Weapons.IsValidIndex(Index) ? Weapons[Index] : FBreachItem();
            const auto Bounds = Grid.SlotBounds(Index);
            const float X = Bounds.Min.X, Y = Bounds.Min.Y;
            const bool bActive = Index == Player->GetActiveWeaponSlot();
            Rect(X, Y, CardWidth, 63, Gunmetal);
            if (Index == Selection || bActive)
            {
                Rect(X, Y, CardWidth, 2, Index == Selection ? HazardGold : OperationalGreen);
            }
            Label(FString::Printf(TEXT("%d  %s"), Index + 1, Titles[Index]), X + 10, Y + 8, 13, HazardGold);
            DrawIcon(BreachVisuals::IconForItem(Item), X + CardWidth - 62, Y + 18, 48, SteelWhite);
            Label(Item.IsEmpty() ? TEXT("Vazio") : Item.Name(), X + 10, Y + 25, 17, SteelWhite);
            if (!Item.IsEmpty())
            {
                const EBreachItemKind Kind = BreachItems::AmmoForWeapon(Item.Weapon);
                const TCHAR* Class = BreachItems::AmmoClassName(Item.Weapon);
                const FString ReserveText = Player->HasInfiniteReserve(Kind) ? FString(TEXT("∞")) :
                    FString::FromInt(Player->GetAmmoReserve(Kind));
                FString Supply = Kind == EBreachItemKind::Empty ? FString(Class) :
                    FString::Printf(TEXT("%s · %d + %s"), Class, bActive ? Player->GetAmmo() : Item.LoadedAmmo, *ReserveText);
                if (State->bSurvival) { Supply += TEXT(" · ") + Item.ConditionText(); }
                Label(Supply, X + 10, Y + 46, 12, bActive ? OperationalGreen : SteelWhite);
            }
        }

        Label(TEXT("RESERVA DE MUNIÇÃO"), Left + 16, Top + 140, 14, HazardGold);
        const auto Classes = BreachItems::AmmoClasses();
        const float ReserveWidth = (GridWidth - 32) / 4;
        for (int32 Index = 0; Index < Classes.Num(); ++Index)
        {
            const auto& Class = Classes[Index];
            const FString Count = FString::Printf(TEXT("%s  %s"), Class.Name, Player->HasInfiniteReserve(Class.Kind) ?
                TEXT("∞") : *FString::FromInt(Player->GetAmmoReserve(Class.Kind)));
            Label(Count, Left + 16 + (Index % 4) * ReserveWidth, Top + 164 + (Index / 4) * 22, 15,
                Class.Kind == Player->GetAmmoKind() ? HazardGold : SteelWhite);
        }

        Label(TEXT("MOCHILA"), Left + 16, Top + 218, 14, SteelWhite);
        const auto& Inventory = Player->GetInventory();
        for (int32 Index = 0; Index < ABreachPlayer::InventoryCapacity; ++Index)
        {
            const FBreachItem Item = Inventory.IsValidIndex(Index) ? Inventory[Index] : FBreachItem();
            const int32 Key = Index + ABreachPlayer::WeaponSlotCount;
            const auto Bounds = Grid.SlotBounds(Key);
            const float X = Bounds.Min.X, Y = Bounds.Min.Y;
            const bool bWeapon = Item.Kind == EBreachItemKind::Weapon;
            Rect(X, Y, CardWidth, 60, Gunmetal);
            if (Key == Selection) { Rect(X, Y, CardWidth, 2, HazardGold); }
            const TCHAR* Type = Item.IsEmpty() ? TEXT("LIVRE") : bWeapon ? TEXT("ARMA RESERVA") : TEXT("ITEM");
            Label(FString::Printf(TEXT("%d  %s"), Key + 1, Type), X + 10, Y + 8, 13,
                bWeapon ? HazardGold : SteelWhite);
            DrawIcon(BreachVisuals::IconForItem(Item), X + CardWidth - 49, Y + 13, 36, BreachVisuals::ItemTint(Item.Kind));
            Label(Item.Name(), X + 10, Y + 25, 17, SteelWhite);
            if (bWeapon)
            {
                const FString AmmoClass = BreachItems::AmmoClassName(Item.Weapon);
                Label(State->bSurvival ? AmmoClass + TEXT(" · ") + Item.ConditionText() : AmmoClass,
                    X + 10, Y + 43, 12, SteelWhite);
            }
            else if (Item.Kind == EBreachItemKind::RepairKit)
            {
                Label(FString::Printf(TEXT("F · Repara %d%% da arma equipada"),
                    FMath::Clamp(GetDefault<UBreachSurvivalSettings>()->RepairPercent, 1, 100)),
                    X + 10, Y + 43, 12, SteelWhite);
            }
            else if (Item.Kind == EBreachItemKind::Spotlight)
            {
                Label(Item.bEquipped ? TEXT("EQUIPADO · 2 ITENS") : TEXT("F · EQUIPAR"),
                    X + 10, Y + 43, 12, Item.bEquipped ? OperationalGreen : SteelWhite);
            }
            else if (Item.Charges > 0)
            {
                Label(FString::Printf(TEXT("%d cargas%s"), Item.Charges, Item.bEquipped ? TEXT(" · Em uso") : TEXT("")),
                    X + 10, Y + 43, 12, SteelWhite);
            }
        }
        Label(TEXT("Arraste para mover    1–9  Selecionar    F  Usar    G  Descartar    Tab  Fechar"),
            Left + 16, Top + 394, 14, SteelWhite);
        const int32 Dragged = Player->GetDraggedInventorySlot();
        const int32 BagIndex = Dragged - ABreachPlayer::WeaponSlotCount;
        const FBreachItem* Moving = Weapons.IsValidIndex(Dragged) ? &Weapons[Dragged] :
            Inventory.IsValidIndex(BagIndex) ? &Inventory[BagIndex] : nullptr;
        float MouseX, MouseY;
        if (Moving && !Moving->IsEmpty() && PlayerOwner && PlayerOwner->GetMousePosition(MouseX, MouseY))
        {
            const float X = FMath::Clamp(MouseX / Scale + 13, 0.0f, Width - 194);
            const float Y = FMath::Clamp(MouseY / Scale + 14, 0.0f, Height - 31);
            Rect(X, Y, 194, 31, Gunmetal);
            Rect(X, Y, 3, 31, HazardGold);
            Label(Moving->Name(), X + 9, Y + 7, 15, SteelWhite);
        }
        Banner(Player->GetFeedback(), Top + 438, Gunmetal);
        return;
    }

    Banner(TEXT("Tab  Inventário"), Height - Inset - 36, Gunmetal);
    if (Player->IsDevArsenalAvailable())
    {
        Banner(Player->IsDevArsenalOpen() ? TEXT("Arsenal Dev   K Anterior   L Próxima   J Fechar") :
            TEXT("J  Arsenal Dev"), Height - Inset - 80, HazardGold);
    }

    Rect(CenterX - 9, CenterY - 0.5f, 5, 1, SteelWhite);
    Rect(CenterX + 4, CenterY - 0.5f, 5, 1, SteelWhite);
    Rect(CenterX - 0.5f, CenterY - 9, 1, 5, SteelWhite);
    Rect(CenterX - 0.5f, CenterY + 4, 1, 5, SteelWhite);

    if (Player->HasLuckyNecklace())
    {
        DrawIcon(TEXT("clover"), Width - Inset - 50, Inset + 70, 22, OperationalGreen);
        Label(TEXT("×2"), Width - Inset - 26, Inset + 74, 15, OperationalGreen);
    }
    FString InteractKey(TEXT("E"));
    if (PlayerOwner && PlayerOwner->PlayerInput)
    {
        const auto& Keys = PlayerOwner->PlayerInput->GetKeysForAction(TEXT("Interact"));
        if (!Keys.IsEmpty()) { InteractKey = Keys[0].Key.GetDisplayName().ToString(); }
    }
    const TCHAR* Symbol = nullptr;
    FString Prompt;
    int32 Door, Marker;
    ABreachPickup* Pickup = nullptr;
    ABreachOperationTarget* OperationTarget = nullptr;
    if (State->FindInteraction(*Player, Door, Marker, Pickup, &OperationTarget))
    {
        if (OperationTarget)
        {
            Symbol=TEXT("cog");
            Prompt=OperationTarget->Prompt();
        }
        else if (IsValid(Pickup))
        {
            Symbol = TEXT("hand");
            if (Pickup->GetItem().Kind == EBreachItemKind::AmmoCrate)
            {
                const int32 Price = Player->GetAmmoCratePrice();
                const int32 Refill = Player->GetAmmoCrateRefill();
                Symbol = Price == INDEX_NONE ? TEXT("ban") : TEXT("ammo-box");
                if (Price == INDEX_NONE) { Prompt = TEXT("Caixa de munição · equipe uma arma compatível"); }
                else if (Refill == 0) { Prompt = TEXT("Munição cheia"); }
                else if (Price == 0) { Prompt = FString::Printf(TEXT("E  Repor estoque · +%d"), Refill); }
                else
                {
                    Prompt = FString::Printf(TEXT("%s · +%d · %d moedas"),
                        State->Coins >= Price ? TEXT("E  Repor estoque") : TEXT("Saldo insuficiente"), Refill, Price);
                }
            }
            else
            {
                const FBreachItem& Item = Pickup->GetItem();
                Prompt = FString::Printf(TEXT("E  Recolher %s"), Item.Name());
                if (State->bSurvival && Item.AccessDoor >= 0) { Prompt += FString::Printf(TEXT(" · Porta %02d"), Item.AccessDoor + 1); }
                if (State->bSurvival && Item.Kind == EBreachItemKind::Weapon)
                {
                    Prompt += TEXT(" · ") + Item.ConditionText();
                    if (const FBreachItem* Active = Player->GetActiveWeaponItem())
                    {
                        Prompt += TEXT(" / Em uso: ") + Active->ConditionText();
                    }
                }
            }
        }
        else if (State->Doors.IsValidIndex(Door))
        {
            const EBreachDoorState DoorState = State->Doors[Door];
            Symbol = DoorState == EBreachDoorState::Locked ? TEXT("lock") : TEXT("door-open");
            if (DoorState == EBreachDoorState::Opening) { Prompt = TEXT("Abrindo…"); }
            else if (DoorState == EBreachDoorState::Closing) { Prompt = TEXT("Fechando…"); }
            else if (DoorState == EBreachDoorState::Locked) { Prompt = TEXT("Porta bloqueada"); }
            else if (State->bSurvival && State->DoorMethods.IsValidIndex(Door))
            {
                const auto Method = static_cast<EBreachDoorMethod>(State->DoorMethods[Door]);
                if (DoorState == EBreachDoorState::Open) { Prompt = TEXT("E  Fechar porta"); }
                else if (Method == EBreachDoorMethod::Forced)
                {
                    Prompt = FString::Printf(TEXT("Segure %s  Forçar porta · %d%%"), *InteractKey,
                        FMath::RoundToInt(Player->GetDoorForceProgress() * 100));
                }
                else if (Method == EBreachDoorMethod::Card && !State->AccessCards.Contains(Door))
                {
                    Prompt = FString::Printf(TEXT("Cartão %02d necessário"), Door + 1);
                }
                else { Prompt = TEXT("E  Abrir porta"); }
            }
            else if (State->DoorPrice == 0) { Prompt = TEXT("E  Abrir porta"); }
            else
            {
                Prompt = FString::Printf(TEXT("%s · %d moedas"),
                    State->Coins >= State->DoorPrice ? TEXT("E  Comprar porta") : TEXT("Saldo insuficiente"),
                    State->DoorPrice);
            }
        }
        else if (State->Layout.Markers.IsValidIndex(Marker))
        {
            const auto& Target = State->Layout.Markers[Marker];
            if (Target.Role == EBreachMarker::Search)
            {
                const bool bAlreadySearched = Progress && Progress->HasSearched(FMath::Max(1, State->Round));
                Symbol = BreachLootBoxes::Icon(Target.LootBox);
                const FString Name = BreachLootBoxes::Name(Target.LootBox).ToString();
                Prompt = bAlreadySearched ? Name + TEXT(" · Sua pesquisa já foi usada nesta rodada") :
                    FString::Printf(TEXT("E  Pesquisar · %s%s"), *Name,
                        Player->HasLuckyNecklace() ? TEXT(" · Cordão da Sorte ×2") : TEXT(""));
            }
            else
            {
                Symbol = TEXT("cog");
                Prompt = TEXT("E  Usar terminal");
            }
        }
    }
    if (Prompt.StartsWith(TEXT("E  "))) { Prompt = InteractKey + Prompt.Mid(1); }
    Banner(Prompt, CenterY + 42, HazardGold, Symbol);
    const FString Feedback = Player->GetFeedback();
    const TCHAR* FeedbackIcon = Feedback == TEXT("Acerto eficaz") || Feedback.StartsWith(TEXT("Perfuração")) ? TEXT("crosshair") :
        Feedback == TEXT("Acerto ineficaz") ? TEXT("shield-minus") :
        Feedback == TEXT("Acerto crítico") ? TEXT("target") :
        Feedback.StartsWith(TEXT("Inventário cheio")) ? TEXT("circle-alert") :
        Feedback.StartsWith(TEXT("Sem munição compatível")) ? TEXT("ban") : nullptr;
    Banner(Feedback == TEXT("Disparo") ? FString() : Feedback, CenterY + (Prompt.IsEmpty() ? 42 : 84),
        FeedbackIcon ? SteelWhite : Gunmetal, FeedbackIcon);
}
