#include "BreachMenuMode.h"

#include "BreachMenuWidget.h"
#include "../BreachMapV2.h"
#include "../BreachMapV6.h"
#include "../BreachOperations.h"
#include "../BreachSurvival.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace
{
#if !UE_BUILD_SHIPPING
void RunSeedBatch(BreachMapV2::FRequest Request, int32 Count, const FString& FirstSeed, int32 Parameter)
{
    if (Count < 1 || Count > 10000) { return; }
    uint64 InitialSeed;
    if (!BreachMapV2::ReadSeed(FirstSeed, InitialSeed))
    {
        UE_LOG(LogTemp, Warning, TEXT("Informe uma seed decimal e uma quantidade de 1 a 10000."));
        return;
    }
    const FString File = FPaths::ProjectSavedDir() /
        FString::Printf(TEXT("Breach-Seeds-%s-%s"), *FirstSeed, *FGuid::NewGuid().ToString());
    Async(EAsyncExecution::ThreadPool, [Request, InitialSeed, Count, File, Parameter]() mutable
    {
        FString Lines(TEXT("["));
        FString CSV(TEXT("seed,parameter,value,valid,ms,version,chunks,corridors,wings,cycles,score,occupancy,route_m,hash,error\n"));
        for (int32 Percent = 0; Percent <= (Parameter == INDEX_NONE ? 0 : 100); Percent += 25)
        {
        if (Parameter >= 0 && Parameter < BreachMapV2::ParameterCount)
        {
            if (Request.Overrides.IsEmpty()) { Request.Overrides.Init(INDEX_NONE, BreachMapV2::ParameterCount); }
            Request.Overrides[Parameter] = Request.Version == 5 || Parameter == BreachMapV2::Outdoor ?
                FMath::Min(Percent, BreachMapV2::ParameterMax(Request.Profile, Parameter)) : Percent;
        }
        else if (Parameter >= BreachMapV2::ParameterCount)
        {
            if (Request.Architectural.IsEmpty()) { Request.Architectural.Init(INDEX_NONE, BreachMapV6::ExtraCount); }
            Request.Architectural[Parameter-BreachMapV2::ParameterCount] = Percent;
        }
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Request.Seed = InitialSeed + Index;
            FBreachMapDescriptor Map;
            FString Error;
            const double Start = FPlatformTime::Seconds();
            FBreachOpPlan Operation;
            const bool bValid = BreachMapV2::GenerateSelected(Request, Map, Error) &&
                BreachOperations::Plan(Map, Request.Operation, Request.Hydraulic, Operation, Error);
            const double Elapsed = (FPlatformTime::Seconds()-Start)*1000;
            const auto Row = MakeShared<FJsonObject>();
            Row->SetStringField(TEXT("seed"), FString::Printf(TEXT("%llu"), Request.Seed));
            Row->SetNumberField(TEXT("profile"), Request.Profile+1);
            Row->SetBoolField(TEXT("valid"), bValid);
            Row->SetNumberField(TEXT("ms"), Elapsed);
            if (Parameter != INDEX_NONE)
            {
                Row->SetNumberField(TEXT("parameter"), Parameter);
                Row->SetNumberField(TEXT("percent"), Percent);
            }
            if (bValid)
            {
                Row->SetStringField(TEXT("hash"), Map.LayoutHash);
                Row->SetNumberField(TEXT("attempt"), Map.AttemptIndex);
                Row->SetNumberField(TEXT("size"), Map.SizeCategory);
                Row->SetNumberField(TEXT("chunks"), Map.Chunks.Num());
                Row->SetNumberField(TEXT("wings"), Map.Wings.Num());
                Row->SetNumberField(TEXT("areaM2"), Map.AreaM2);
                Row->SetNumberField(TEXT("loops"), Map.Connections.Num()-Map.Chunks.Num()+1);
                Row->SetNumberField(TEXT("generatorVersion"), Map.GeneratorVersion >= BreachMapV6::Version ? 6 : 5);
                Row->SetNumberField(TEXT("architecture"), Map.Architecture);
                Row->SetNumberField(TEXT("corridors"), Map.CorridorCount);
                Row->SetNumberField(TEXT("score"), Map.ArchitectureScore);
                Row->SetNumberField(TEXT("occupancy"), Map.Occupancy);
                Row->SetNumberField(TEXT("routeMeters"), Map.InsertionRouteMeters);
                Row->SetNumberField(TEXT("longestCorridorMeters"), Map.LongestCorridorMeters);
                TArray<TSharedPtr<FJsonValue>> Rejections;
                for (const FString& Reason : Map.RejectedCandidates) { Rejections.Add(MakeShared<FJsonValueString>(Reason)); }
                Row->SetArrayField(TEXT("rejected"), Rejections);
                TMap<FString, int32> Counts;
                for (const auto& Chunk : Map.Chunks) { ++Counts.FindOrAdd(Chunk.Room.IsEmpty() ? TEXT("semSala") : Chunk.Room); }
                Counts.KeySort([](const FString& A, const FString& B) { return A < B; });
                auto Rooms = MakeShared<FJsonObject>();
                for (const auto& Entry : Counts) { Rooms->SetNumberField(Entry.Key, Entry.Value); }
                Row->SetObjectField(TEXT("rooms"), Rooms);
            }
            else { Row->SetStringField(TEXT("error"), Error); }
            FString Line;
            auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);
            FJsonSerializer::Serialize(Row, Writer);
            if (Lines.Len() > 1) { Lines.AppendChar(TEXT(',')); }
            Lines.AppendChar(TEXT('\n')).Append(Line);
            Error.ReplaceInline(TEXT("\""), TEXT("\"\""));
            CSV += FString::Printf(TEXT("%llu,%d,%d,%d,%.3f,%d,%d,%d,%d,%d,%.3f,%.4f,%.2f,%s,\"%s\"\n"),
                Request.Seed, Parameter, Percent, bValid ? 1 : 0, Elapsed,
                bValid ? (Map.GeneratorVersion >= BreachMapV6::Version ? 6 : 5) : 0, Map.Chunks.Num(),
                Map.CorridorCount, Map.Wings.Num(), bValid ? Map.Connections.Num()-Map.Chunks.Num()+1 : 0,
                Map.ArchitectureScore, Map.Occupancy, Map.InsertionRouteMeters, *Map.LayoutHash, *Error);
        }
        }
        Lines += TEXT("\n]\n");
        const bool bJson = FFileHelper::SaveStringToFile(Lines, *(File + TEXT(".json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        const bool bCsv = FFileHelper::SaveStringToFile(CSV, *(File + TEXT(".csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        UE_LOG(LogTemp, Log, TEXT("Simulador BREACH · JSON %d · CSV %d · %s"), bJson, bCsv, *File);
    });
}
#endif
}

void ABreachMenuController::BreachSimularSeeds(int32 Count, FString FirstSeed)
{
#if !UE_BUILD_SHIPPING
    if (!HasAuthority()) { return; }
    auto Request = Menu ? Menu->GetMapRequest() : BreachMapV2::FRequest();
    Request.Profile = MatchSetup.Map;
    Request.Operation = MatchSetup.Operation;
    Request.Hydraulic = MatchSetup.HydraulicPolicy;
    Request.bSurvival = MatchSetup.Mode == BreachSurvival::Mode;
    Request.PreferredAttempt = INDEX_NONE;
    RunSeedBatch(MoveTemp(Request), Count, FirstSeed, INDEX_NONE);
#endif
}

void ABreachMenuController::BreachSimularParametro(int32 Parameter, int32 Count, FString FirstSeed)
{
#if !UE_BUILD_SHIPPING
    if (!HasAuthority() || Parameter < 0 || Parameter >= int32(BreachMapV2::ParameterCount) + int32(BreachMapV6::ExtraCount)) { return; }
    auto Request = Menu ? Menu->GetMapRequest() : BreachMapV2::FRequest();
    Request.Profile = MatchSetup.Map;
    Request.Operation = MatchSetup.Operation;
    Request.Hydraulic = MatchSetup.HydraulicPolicy;
    Request.bSurvival = MatchSetup.Mode == BreachSurvival::Mode;
    Request.PreferredAttempt = INDEX_NONE;
    RunSeedBatch(MoveTemp(Request), Count, FirstSeed, Parameter);
#endif
}
