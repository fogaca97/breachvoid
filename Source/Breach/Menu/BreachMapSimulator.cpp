#include "BreachMenuMode.h"

#include "BreachMenuWidget.h"
#include "../BreachMapV2.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

void ABreachMenuController::BreachSimularSeeds(int32 Count, FString FirstSeed)
{
#if !UE_BUILD_SHIPPING
    if (!HasAuthority() || Count < 1 || Count > 100) { return; }
    uint64 InitialSeed;
    if (!BreachMapV2::ReadSeed(FirstSeed, InitialSeed))
    {
        UE_LOG(LogTemp, Warning, TEXT("BreachSimularSeeds <1 a 100> <seed decimal>"));
        return;
    }
    BreachMapV2::FRequest Request = Menu ? Menu->GetMapRequest() : BreachMapV2::FRequest();
    Request.Profile = MatchSetup.Map;
    Request.LootBoxes = GetDefault<UBreachLootBoxSettings>()->Rooms;
    const FString File = FPaths::ProjectSavedDir() /
        FString::Printf(TEXT("BreachMapV2-Seeds-%s-%s.jsonl"), *FirstSeed, *FGuid::NewGuid().ToString());
    Async(EAsyncExecution::ThreadPool, [Request, InitialSeed, Count, File]() mutable
    {
        FString Lines;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Request.Seed = InitialSeed + Index;
            FBreachMapDescriptor Map;
            FString Error;
            const double Start = FPlatformTime::Seconds();
            const bool bValid = BreachMapV2::Generate(Request, Map, Error);
            const auto Row = MakeShared<FJsonObject>();
            Row->SetStringField(TEXT("seed"), FString::Printf(TEXT("%llu"), Request.Seed));
            Row->SetNumberField(TEXT("profile"), Request.Profile+1);
            Row->SetBoolField(TEXT("valid"), bValid);
            Row->SetNumberField(TEXT("ms"), (FPlatformTime::Seconds()-Start)*1000);
            if (bValid)
            {
                Row->SetStringField(TEXT("hash"), Map.LayoutHash);
                Row->SetNumberField(TEXT("attempt"), Map.AttemptIndex);
                Row->SetNumberField(TEXT("size"), Map.SizeCategory);
                Row->SetNumberField(TEXT("chunks"), Map.Chunks.Num());
                Row->SetNumberField(TEXT("wings"), Map.Wings.Num());
                Row->SetNumberField(TEXT("areaM2"), Map.AreaM2);
                Row->SetNumberField(TEXT("loops"), Map.Connections.Num()-Map.Chunks.Num()+1);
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
            Lines.Append(Line).AppendChar(TEXT('\n'));
        }
        FFileHelper::SaveStringToFile(Lines, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        UE_LOG(LogTemp, Log, TEXT("Breach V2 simulator: %s"), *File);
    });
#endif
}
