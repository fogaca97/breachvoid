#include "BreachMapV2Catalog.h"
#include "BreachMapV6.h"

#include "Dom/JsonObject.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    const TCHAR* SizeIds[] = {TEXT("VerySmall"), TEXT("Small"), TEXT("Medium"), TEXT("Large"), TEXT("VeryLarge")};
    const TCHAR* SizeNames[] = {TEXT("Muito pequeno"), TEXT("Pequeno"), TEXT("Médio"), TEXT("Grande"), TEXT("Muito grande")};
    const TCHAR* MapParameterKeys[] = {TEXT("coherence"), TEXT("geometry"), TEXT("angular"), TEXT("offset"), TEXT("compactness"),
        TEXT("external"), TEXT("corridor"), TEXT("loops"), TEXT("identity"), TEXT("diversity"), TEXT("degradation")};
    const TCHAR* ParameterNames[] = {TEXT("Coerência arquitetônica"), TEXT("Complexidade geométrica"), TEXT("Liberdade angular"),
        TEXT("Deslocamento dos encaixes"), TEXT("Compactação"), TEXT("Áreas externas"), TEXT("Corredores"),
        TEXT("Conexões alternativas"), TEXT("Identidade temática"), TEXT("Diversidade de salas"), TEXT("Degradação"),
        TEXT("Chance de salas com pé-direito alto")};

    BreachMapV2::FCatalog Load()
    {
        using namespace BreachMapV2;
        FString Text;
        TSharedPtr<FJsonObject> Root;
        if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("BreachMapV2/catalog.json"))) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
        {
            return {};
        }
        const TSharedPtr<FJsonObject>* SizeTable = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Profiles = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Geometries = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Rooms = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Affinity = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Corridors = nullptr;
        if (Root->GetStringField(TEXT("version")) != TEXT("2.0-draft") ||
            !Root->TryGetObjectField(TEXT("sizes"), SizeTable) ||
            !Root->TryGetArrayField(TEXT("profiles"), Profiles) || Profiles->Num() != 6 ||
            !Root->TryGetArrayField(TEXT("geometries"), Geometries) || Geometries->Num() != 24 ||
            !Root->TryGetArrayField(TEXT("rooms"), Rooms) || Rooms->Num() != 25 ||
            !Root->TryGetArrayField(TEXT("affinity"), Affinity) || Affinity->Num() != 25 ||
            !Root->TryGetArrayField(TEXT("corridors"), Corridors) || Corridors->Num() != 8)
        {
            return {};
        }
        FCatalog Catalog;
        for (const TCHAR* Id : SizeIds)
        {
            const TArray<TSharedPtr<FJsonValue>>* Range = nullptr;
            if (!(*SizeTable)->TryGetArrayField(Id, Range) || Range->Num() != 2) { return {}; }
            const FIntPoint Bounds((*Range)[0]->AsNumber(), (*Range)[1]->AsNumber());
            if (Bounds.X < 6 || Bounds.Y < Bounds.X || Bounds.Y > 65) { return {}; }
            Catalog.Sizes.Add(Bounds);
        }
        for (const auto& Value : *Profiles)
        {
            const auto Object = Value->AsObject();
            if (!Object) { return {}; }
            FProfile& Profile = Catalog.Profiles.AddDefaulted_GetRef();
            Profile.Id = Object->GetStringField(TEXT("id"));
            Profile.Name = Object->GetStringField(TEXT("name"));
            const FString Size = Object->GetStringField(TEXT("defaultSize"));
            Profile.Size = INDEX_NONE;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(SizeIds); ++Index)
            {
                if (Size == SizeIds[Index]) { Profile.Size = Index; break; }
            }
            const TSharedPtr<FJsonObject>* Parameters = nullptr;
            if (!Catalog.Sizes.IsValidIndex(Profile.Size) || !Object->TryGetObjectField(TEXT("parameters"), Parameters)) { return {}; }
            for (const TCHAR* Key : MapParameterKeys)
            {
                int32 Number = 0;
                if (!(*Parameters)->TryGetNumberField(Key, Number)) { return {}; }
                Profile.Defaults.Add(Number);
            }
            Profile.Defaults.Add(25);
        }
        for (const auto& Value : *Geometries)
        {
            const auto Object = Value->AsObject();
            if (!Object) { return {}; }
            FRoomGeometry& Geometry = Catalog.Geometries.AddDefaulted_GetRef();
            Geometry.Id = Object->GetStringField(TEXT("id"));
            for (const auto& Vertex : Object->GetArrayField(TEXT("vertices")))
            {
                const auto& Point = Vertex->AsArray();
                if (Point.Num() != 2) { return {}; }
                Geometry.Outline.Emplace(Point[0]->AsNumber(), Point[1]->AsNumber());
            }
            if (Geometry.Outline.Num() < 3) { return {}; }
        }
        for (const auto& Value : *Rooms)
        {
            const auto Object = Value->AsObject();
            if (!Object) { return {}; }
            FRoom& Room = Catalog.Rooms.AddDefaulted_GetRef();
            Room.Id = Object->GetStringField(TEXT("id"));
            Room.Kit = Object->GetStringField(TEXT("kit"));
            Room.Window = Object->GetStringField(TEXT("windowPolicy"));
            Room.MinArea = Object->GetNumberField(TEXT("minAreaM2"));
            Room.MinWidth = Object->GetNumberField(TEXT("minClearWidthM")) * 100;
            for (const auto& Weight : Object->GetArrayField(TEXT("weights"))) { Room.Weights.Add(Weight->AsNumber()); }
            for (const auto& Geometry : Object->GetArrayField(TEXT("preferredGeometries"))) { Room.Preferred.Add(Geometry->AsString()); }
            if (Room.Weights.Num() != 6) { return {}; }
        }
        for (const auto& Value : *Affinity)
        {
            const auto& Values = Value->AsArray();
            if (Values.Num() != 25) { return {}; }
            auto& Row = Catalog.Affinity.AddDefaulted_GetRef();
            for (const auto& Factor : Values)
            {
                if (Factor->AsNumber() <= 0) { return {}; }
                Row.Add(Factor->AsNumber());
            }
        }
        for (const auto& Value : *Corridors) { Catalog.Corridors.Add(Value->AsString()); }
        const FTCHARToUTF8 Utf8(*Text);
        Catalog.Hash = FSHA1::HashBuffer(Utf8.Get(), Utf8.Length()).ToString();
        return Catalog;
    }
}

const BreachMapV2::FCatalog* BreachMapV2::GetCatalog(FString& Error)
{
    static const FCatalog Catalog = Load();
    if (!Catalog.Hash.IsEmpty()) { return &Catalog; }
    Error = TEXT("Catálogo BREACH V2 ausente ou incompatível.");
    return nullptr;
}

bool BreachMapV2::GetProfile(int32 Index, FProfile& Profile, FString& Error)
{
    const FCatalog* Catalog = GetCatalog(Error);
    if (!Catalog) { return false; }
    if (!Catalog->Profiles.IsValidIndex(Index)) { Error = TEXT("Perfil inválido."); return false; }
    Profile = Catalog->Profiles[Index];
    return true;
}

const TCHAR* BreachMapV2::SizeLabel(int32 Index) { return SizeNames[FMath::Clamp(Index, 0, 4)]; }
const TCHAR* BreachMapV2::ParameterLabel(int32 Index) { return ParameterNames[Index]; }
int32 BreachMapV2::ParameterMax(int32 Profile, int32 Index)
{
    if (Index == Outdoor) { return Profile == 0 ? 0 : 50; }
    return Index == Corridor ? 40 : 100;
}

uint64 BreachMapV2::NewSeed()
{
    const FGuid Guid = FGuid::NewGuid();
    return (static_cast<uint64>(Guid.A ^ Guid.C) << 32) | (Guid.B ^ Guid.D);
}

bool BreachMapV2::ReadSeed(const FString& Text, uint64& Seed)
{
    if (Text.IsEmpty()) { return false; }
    uint64 Value = 0;
    for (const TCHAR Char : Text)
    {
        if (Char < TEXT('0') || Char > TEXT('9')) { return false; }
        const uint64 Digit = Char - TEXT('0');
        if (Value > (MAX_uint64 - Digit) / 10) { return false; }
        Value = Value * 10 + Digit;
    }
    Seed = Value;
    return true;
}

FString BreachMapV2::Options(const FRequest& Request)
{
    FString Result = FString::Printf(TEXT("MapSeed=%llu?MapSize=%d"), Request.Seed, Request.Size);
    if (Request.Version != 0) { Result += FString::Printf(TEXT("?MapGenerator=%d"), Request.Version); }
    if (Request.Version != 5)
    {
        Result += FString::Printf(TEXT("?MapOrganization=%d?MapPreset=%d?MapInsertion=%d"),
            Request.Organization, Request.Preset, Request.InsertionRoll);
        if (Request.PreferredAttempt != INDEX_NONE)
        {
            Result += FString::Printf(TEXT("?MapCandidate=%d"), Request.PreferredAttempt);
        }
        if (!Request.Architectural.IsEmpty())
        {
            TArray<FString> Extra;
            for (int32 Value : Request.Architectural) { Extra.Add(FString::FromInt(Value)); }
            Result += TEXT("?MapArchitecture=") + FString::Join(Extra, TEXT(","));
        }
    }
    if (!Request.Overrides.IsEmpty())
    {
        FString Values;
        for (const int32 Number : Request.Overrides)
        {
            if (!Values.IsEmpty()) { Values += TEXT(","); }
            Values += FString::FromInt(Number);
        }
        Result += TEXT("?MapParams=") + Values;
    }
    return Result;
}

bool BreachMapV2::ReadOptions(int32 Profile, const FString& OptionsText, FRequest& Request, FString& Error)
{
    Request = FRequest();
    Request.Profile = Profile;
    Request.Seed = NewSeed();
    const FString Seed = UGameplayStatics::ParseOption(OptionsText, TEXT("MapSeed"));
    const FString Size = UGameplayStatics::ParseOption(OptionsText, TEXT("MapSize"));
    if ((!Seed.IsEmpty() && !ReadSeed(Seed, Request.Seed)) ||
        (!Size.IsEmpty() && !LexTryParseString(Request.Size, *Size)))
    {
        Error = TEXT("Seed ou tamanho inválido.");
        return false;
    }
    const auto Read = [&](const TCHAR* Name, int32& Target)
    {
        const FString Value = UGameplayStatics::ParseOption(OptionsText, Name);
        return Value.IsEmpty() || LexTryParseString(Target, *Value);
    };
    if (!Read(TEXT("MapGenerator"), Request.Version) || !Read(TEXT("MapOrganization"), Request.Organization) ||
        !Read(TEXT("MapPreset"), Request.Preset) || !Read(TEXT("MapInsertion"), Request.InsertionRoll) ||
        !Read(TEXT("MapCandidate"), Request.PreferredAttempt) ||
        (Request.Version != 0 && Request.Version != 5 && Request.Version != 6))
    {
        Error = TEXT("Configuração da versão do gerador inválida.");
        return false;
    }
    TArray<FString> Extra;
    UGameplayStatics::ParseOption(OptionsText, TEXT("MapArchitecture")).ParseIntoArray(Extra,TEXT(","));
    for (const FString& Value : Extra)
    {
        int32 Number;
        if (!LexTryParseString(Number,*Value)) { Error=TEXT("Parâmetro arquitetônico inválido."); return false; }
        Request.Architectural.Add(Number);
    }
    TArray<FString> Values;
    UGameplayStatics::ParseOption(OptionsText, TEXT("MapParams")).ParseIntoArray(Values, TEXT(","));
    for (const FString& Value : Values)
    {
        int32 Number;
        if (!LexTryParseString(Number, *Value)) { Error = TEXT("Percentual inválido."); return false; }
        Request.Overrides.Add(Number);
    }
    return true;
}

bool BreachMapV2::GenerateSelected(const FRequest& Request, FBreachMapDescriptor& Out, FString& Error,
    const TAtomic<bool>* Cancel)
{
    const bool bLegacy = Request.Version == 5 || (Request.Version == 0 && GetDefault<UBreachMapV6Settings>()->bUseLegacyV5);
    return bLegacy ? Generate(Request, Out, Error, Cancel) : BreachMapV6::Generate(Request, Out, Error, Cancel);
}

bool UBreachMapTravel::Consume(const FString& Hash, int32 Profile, FBreachMapDescriptor& Out)
{
    const bool bMatches = !Hash.IsEmpty() && Approved.LayoutHash == Hash && Approved.Profile == Profile &&
        BreachMap::MatchesHash(Approved);
    if (bMatches) { Out = MoveTemp(Approved); }
    Approved = FBreachMapDescriptor();
    return bMatches;
}
