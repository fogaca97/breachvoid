#include "BreachOperations.h"
#include "BreachMapV2.h"
#include "Misc/SecureHash.h"
#include "Algo/Reverse.h"

bool BreachOperations::Route(const FBreachMapDescriptor& Map, int32 From, int32 To, double Width,
    const TSet<int32>& Excluded, TArray<int32>& Doors)
{
    Doors.Reset();
    if (!Map.Chunks.IsValidIndex(From)||!Map.Chunks.IsValidIndex(To)) { return false; }
    TArray<int32> Queue{From};
    TArray<int32> Previous;
    Previous.Init(INDEX_NONE,Map.Chunks.Num());
    Previous[From]=-2;
    for (int32 I=0;I<Queue.Num() && Previous[To]==INDEX_NONE;++I)
    {
        for(int32 Door=0;Door<Map.Connections.Num();++Door)
        {
            const auto& Edge=Map.Connections[Door];
            if (Excluded.Contains(Door)||Edge.Size.X<Width) { continue; }
            const int32 Other=Edge.A==Queue[I]?Edge.B:Edge.B==Queue[I]?Edge.A:INDEX_NONE;
            if (Previous.IsValidIndex(Other)&&Previous[Other]==INDEX_NONE)
            {
                Previous[Other]=Door;
                Queue.Add(Other);
            }
        }
    }
    if (Previous[To]==INDEX_NONE) { return false; }
    for (int32 Node=To;Node!=From;)
    {
        const int32 Door=Previous[Node];
        Doors.Add(Door);
        const auto& Edge=Map.Connections[Door];
        Node=Edge.A==Node?Edge.B:Edge.A;
    }
    Algo::Reverse(Doors);
    return true;
}

FString BreachOperations::Label(int32 Id, int32 Hydraulic)
{
    static const TCHAR* Names[] = { TEXT("Incursão legada"), TEXT("Recuperação de amostras"),
        TEXT("Escolta de robô"), TEXT("Extermínio"), TEXT("Sabotagem"), TEXT("Lockdown"),
        TEXT("Recuperação de dados"), TEXT("Sobrevivência até o resgate"), TEXT("Transporte de carga"),
        TEXT("Proteção de evacuação"), TEXT("Colapso da instalação"), TEXT("Teste de armamento experimental"),
        TEXT("Origem da invasão"), TEXT("Erradicação total"), TEXT("Restabelecimento de energia"),
        TEXT("Restabelecimento hidráulico") };
    if (Id < 1 || Id >= UE_ARRAY_COUNT(Names)) { return Names[0]; }
    const TCHAR* Policy = Hydraulic == 1 ? TEXT(" · vitória local") : Hydraulic == 2 ? TEXT(" · extração") : TEXT("");
    return FString::Printf(TEXT("MIS-%02d · %s%s"), Id, Names[Id], Id == 15 ? Policy : TEXT(""));
}

const TCHAR* BreachOperations::TargetLabel(EBreachOpTarget Kind)
{
    static const TCHAR* Names[] = {TEXT("Maleta de amostra"), TEXT("Robô"), TEXT("Alimentação do robô"),
        TEXT("Equipamento estratégico"), TEXT("Alarme"), TEXT("Servidor"), TEXT("Unidade de dados"),
        TEXT("Transmissor"), TEXT("Carrinho"), TEXT("Painel do túnel"), TEXT("Arma experimental"),
        TEXT("Ponto de entrada"), TEXT("Origem identificada"), TEXT("Controle do perímetro"),
        TEXT("Gerador"), TEXT("Bomba hidráulica"), TEXT("Ponto de extração"), TEXT("Perigo estrutural")};
    return Names[static_cast<int32>(Kind)];
}

const TCHAR* BreachOperations::Brief(int32 Id)
{
    static const TCHAR* Briefs[]={TEXT("Restaure energia, contenção e extraia."),
        TEXT("Recolha maletas suficientes e extraia."),
        TEXT("Energize o robô, inicie o retorno e acompanhe-o."),
        TEXT("Encontre o chefe, vença na arena e extraia."),
        TEXT("Destrua a tiros o equipamento estratégico."),
        TEXT("Reúna a equipe, sele as entradas e elimine os invasores."),
        TEXT("Defenda o servidor, recolha a unidade e extraia."),
        TEXT("Envie o sinal, sobreviva e aguarde o destino do resgate."),
        TEXT("Transporte a carga. O condutor usa apenas a secundária."),
        TEXT("Defenda a faixa crítica até o comboio passar."),
        TEXT("Retire-se antes do prazo. Evite os perigos estruturais."),
        TEXT("Registre eliminações com armas experimentais."),
        TEXT("Investigue os pontos de entrada e destrua a origem."),
        TEXT("Abra as portas, sele o perímetro e elimine os restantes."),
        TEXT("Religue geradores por setor e extraia."),
        TEXT("Religue as bombas hidráulicas.")};
    return Briefs[FMath::Clamp(Id,0,15)];
}

bool BreachOperations::Plan(const FBreachMapDescriptor& Map, int32 Id, int32 Hydraulic, FBreachOpPlan& Out, FString& Error)
{
    Out = {};
    if (Id == 0) { return true; }
    if (!Map.IsPolygonal() || Id < 1 || Id > 15 || (Id == 15 && !FMath::IsWithinInclusive(Hydraulic,1,2)))
    {
        Error = TEXT("Operação exige um mapa poligonal e uma política de conclusão explícita.");
        return false;
    }
    uint64 Seed = FCString::Strtoui64(*Map.MasterSeed, nullptr, 10);
    const int32 Fold = static_cast<int32>(Seed ^ (Seed >> 32));
    FRandomStream Random(BreachMap::DeriveSeed(Fold, "OperationV1", Id));
    TArray<int32> Rooms;
    for (const auto& Chunk : Map.Chunks)
    {
        if (Chunk.Id && Chunk.Coverage == 0 && Chunk.Corridor.IsEmpty()) { Rooms.Add(Chunk.Id); }
    }
    for (int32 I = Rooms.Num()-1; I > 0; --I) { Rooms.Swap(I, Random.RandRange(0,I)); }
    const auto Pick = [&](std::initializer_list<const TCHAR*> Functions, int32 Fallback)
    {
        for (const TCHAR* Function : Functions)
        {
            for (int32 Room : Rooms) { if (Map.Chunks[Room].Room == Function) { return Room; } }
        }
        return Fallback;
    };
    const auto Add = [&](EBreachOpTarget Kind, int32 Zone)
    {
        if (!Map.Chunks.IsValidIndex(Zone)) { return false; }
        const auto& Chunk = Map.Chunks[Zone];
        const bool bMobile = Kind == EBreachOpTarget::Cart || Kind == EBreachOpTarget::Robot;
        const double Margin = bMobile ? 125 : 72;
        const auto Fits = [&](const FVector2D& P)
        {
            bool bInside = false;
            for (int32 I=0; I<Chunk.Outline.Num(); ++I)
            {
                const auto A=Chunk.Outline[I], B=Chunk.Outline[(I+1)%Chunk.Outline.Num()], D=B-A;
                const double Along=FMath::Clamp(FVector2D::DotProduct(P-A,D)/FMath::Max(D.SizeSquared(),1.0),0.0,1.0);
                if (FVector2D::DistSquared(A+D*Along,P) < FMath::Square(Margin)) { return false; }
                if ((A.Y>P.Y)!=(B.Y>P.Y) && P.X < A.X+(B.X-A.X)*(P.Y-A.Y)/(B.Y-A.Y)) { bInside=!bInside; }
            }
            return bInside && !Map.Markers.ContainsByPredicate([&](const FBreachMapMarker& M)
            {
                return M.Zone == Zone && FVector2D::DistSquared(P,FVector2D(M.Position)) < FMath::Square(125.);
            }) && !Out.Points.ContainsByPredicate([&](const FBreachOpPoint& M)
            {
                return FVector2D::DistSquared(P,FVector2D(M.Position)) < FMath::Square(185.);
            }) && !Map.Connections.ContainsByPredicate([&](const FBreachConnection& E)
            {
                return (E.A==Zone || E.B==Zone) && FVector2D::DistSquared(P,E.Opening) < FMath::Square(250.);
            });
        };
        const int32 Offset = Random.RandRange(0,15);
        for (double Radius : {530., 690., 430., 820., 310., 200., 100.})
        {
            for (int32 I=0; I<16; ++I)
            {
                const double Angle=(I+Offset)*UE_PI/8;
                const auto P = Chunk.Interior + FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Radius;
                if (Fits(P)) { Out.Points.Add({Kind,Zone,FVector(P,45)}); return true; }
            }
        }
        return false;
    };
    using K=EBreachOpTarget;
    if (Rooms.IsEmpty()) { Error = TEXT("Operação sem salas internas elegíveis."); return false; }
    const int32 First=Rooms[0], Exit=Map.Chunks.Num()-1;
    const auto Spread = [&](K Kind, int32 Count, TArray<int32> Candidates)
    {
        int32 Placed=0;
        for (int32 Pass=0; Pass<6 && Placed<Count; ++Pass)
        {
            for (int32 Zone : Candidates)
            {
                if (Add(Kind,Zone) && ++Placed==Count) { break; }
            }
        }
        return Placed==Count;
    };
    bool bValid=true;
    switch(Id)
    {
        case 1:
        {
            const int32 Size=FMath::Clamp(Map.SizeCategory,0,4);
            const int32 Available[]={3,5,8,12,16}, Required[]={2,3,5,8,10};
            Out.Required=Required[Size];
            TMap<int32,double> Priority;
            for (int32 Zone : Rooms)
            {
                const FString& R=Map.Chunks[Zone].Room;
                const double Weight=R==TEXT("S13") || R==TEXT("S16") ? 9 :
                    R==TEXT("S12") || R==TEXT("S22") || R==TEXT("S23") ? 6 :
                    R==TEXT("S17") || R==TEXT("S04") ? 3 : 1;
                Priority.Add(Zone,-FMath::Loge(FMath::Max(.0001f,Random.FRand()))/Weight);
            }
            Rooms.Sort([&](int32 A,int32 B){ return Priority[A]<Priority[B]; });
            bValid=Spread(K::Sample,Available[Size],Rooms); break;
        }
        case 2:
        {
            TArray<int32> Candidates=Rooms;
            Candidates.Remove(Exit);
            bValid=false;
            while (!Candidates.IsEmpty())
            {
                const auto Weight=[&](int32 Zone)
                {
                    const FString& Room=Map.Chunks[Zone].Room;
                    return Room==TEXT("S13")||Room==TEXT("S11") ? 4 : 1;
                };
                int32 Total=0;
                for (int32 Candidate : Candidates) { Total+=Weight(Candidate); }
                int32 Roll=Random.RandRange(1,Total);
                int32 Chosen=0;
                while ((Roll-=Weight(Candidates[Chosen]))>0) { ++Chosen; }
                const int32 Zone=Candidates[Chosen];
                Candidates.RemoveAt(Chosen);
                if (Route(Map,Zone,Exit,115,{},Out.MobileDoors)&&Add(K::Robot,Zone))
                {
                    bValid=Add(K::Power,0);
                    break;
                }
            }
            break;
        }
        case 3: Out.Arena=Pick({TEXT("S16"),TEXT("S20"),TEXT("S21")},First);
            bValid=Add(K::Control,Out.Arena); break;
        case 4: Out.Required=3; bValid=Spread(K::Sabotage,Out.Required,Rooms); break;
        case 5:
            for(int32 Room : Rooms)
            {
                if(Map.Connections.FilterByPredicate([&](const FBreachConnection& E){return E.A==Room||E.B==Room;}).Num()>=2)
                { Out.Arena=Room; break; }
            }
            bValid=Add(K::Alarm,Out.Arena); break;
        case 6:
            Out.Arena=Pick({TEXT("S18"),TEXT("S14"),TEXT("S13")},First);
            bValid=Add(K::Server,Out.Arena)&&Add(K::Data,Out.Arena); break;
        case 7: bValid=Add(K::Signal,0); break;
        case 8: bValid=Add(K::Cart,Pick({TEXT("S04"),TEXT("S21"),TEXT("S19")},First)); break;
        case 9: Out.Arena=Pick({TEXT("S10"),TEXT("S21")},First); bValid=Add(K::Cover,Out.Arena); break;
        case 10: bValid=Spread(K::Hazard,3,Rooms); break;
        case 11: bValid=Add(K::Trial,0); break;
        case 12: Out.Required=3; bValid=Spread(K::Evidence,3,Rooms); Out.Secret=Random.RandRange(0,2); break;
        case 13: bValid=Add(K::Control,Pick({TEXT("S10"),TEXT("S18")},First)); break;
        case 14: Out.Required=3; bValid=Add(K::Generator,0)&&Spread(K::Generator,2,Rooms); break;
        case 15: Out.Required=3; bValid=Spread(K::Pump,3,Rooms); break;
        default: break;
    }
    if (Id!=5 && Id!=13 && (Id!=15 || Hydraulic==2)) { bValid=Add(K::Exit,Exit)&&bValid; }
    if (bValid && (Id==2||Id==8))
    {
        bValid=Route(Map,Out.Points[0].Zone,Exit,Id==8?138:115,{},Out.MobileDoors);
    }
    if (bValid && Id==13)
    {
        const auto Outside=[&](int32 Zone)
        { return Map.Chunks[Zone].Coverage==1 || Map.Chunks[Zone].Coverage==2; };
        TSet<int32> Closed;
        TArray<int32> Path;
        for (int32 Door=0;Door<Map.Connections.Num();++Door)
        {
            const auto& Edge=Map.Connections[Door];
            if (Outside(Edge.A)==Outside(Edge.B)) { continue; }
            Closed.Add(Door);
            if (Map.Chunks.ContainsByPredicate([&](const FBreachChunk& Chunk)
            {
                return !Outside(Chunk.Id)&&!Route(Map,0,Chunk.Id,0,Closed,Path);
            })) { Closed.Remove(Door); }
            else { Out.PerimeterDoors.Add(Door); }
        }
    }
    if (!bValid) { Error=TEXT("A seed não oferece posições ou passagem suficientes para esta missão. Gere outra prévia."); return false; }
    FString Payload=FString::Printf(TEXT("1|%s|%d|%d|%d|%d|%d"),*Map.LayoutHash,Id,Hydraulic,Out.Required,Out.Arena,Out.Secret);
    for (const auto& Point : Out.Points)
    {
        Payload+=FString::Printf(TEXT("|%d:%d:%.2f:%.2f"),int32(Point.Kind),Point.Zone,Point.Position.X,Point.Position.Y);
    }
    for (int32 Door : Out.MobileDoors) { Payload+=FString::Printf(TEXT("|M%d"),Door); }
    for (int32 Door : Out.PerimeterDoors) { Payload+=FString::Printf(TEXT("|P%d"),Door); }
    Out.Hash=FMD5::HashAnsiString(*Payload);
    return true;
}
