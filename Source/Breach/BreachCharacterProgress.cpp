#include "BreachCharacterProfile.h"
#include "BreachOperations.h"
#include "BreachPrototype.h"

namespace
{
    UBreachCharacterProfile* LocalCharacterProfile(const ABreachRunPlayerState& State)
    {
        return State.HasAuthority() && State.GetNetMode()==NM_Standalone ?
            State.GetGameInstance()->GetSubsystem<UBreachCharacterProfile>() : nullptr;
    }

    bool InCharacterRoom(const FBreachMapDescriptor& Map,const FBreachChunk& Chunk,const FVector& P)
    {
        const double Ceiling=Chunk.CeilingHeight>0 ? Chunk.CeilingHeight : Map.FloorHeight;
        if (P.Z<0 || P.Z>Ceiling) { return false; }
        if (!Map.IsPolygonal())
        {
            const FVector Offset=P-Map.CellCenter(Chunk.Cell);
            return FMath::Abs(Offset.X)<Map.ChunkSize*.5 && FMath::Abs(Offset.Y)<Map.ChunkSize*.5;
        }
        bool bInside=false;
        for (int32 I=0; I<Chunk.Outline.Num(); ++I)
        {
            const auto& A=Chunk.Outline[I];
            const auto& B=Chunk.Outline[(I+1)%Chunk.Outline.Num()];
            if ((A.Y>P.Y)!=(B.Y>P.Y) && P.X<A.X+(B.X-A.X)*(P.Y-A.Y)/(B.Y-A.Y)) { bInside=!bInside; }
        }
        return bInside;
    }
}

void ABreachRunPlayerState::AssignCharacter(int32 Index)
{
    if (!HasAuthority() || CharacterIndex!=INDEX_NONE || !BreachMatch::CharacterAt(Index)) { return; }
    CharacterIndex=Index;
    ResetSkillProgression();
    ForceNetUpdate();
}

void ABreachRunPlayerState::RecordCharacterKill(int32 HordeRound,bool bMelee,bool bUndetected)
{
    auto* Profile=LocalCharacterProfile(*this);
    if (!Profile || Profile->IsPreviewEnabled()) { return; }
    using Metric=BreachMatch::ECharacterMetric;
    Profile->Record(Metric::Kills,1);
    if (HordeRound!=INDEX_NONE)
    {
        if (LastKillRound!=HordeRound) { LastKillRound=HordeRound; KillsInRound=0; }
        Profile->Record(Metric::HordeKills,++KillsInRound,true);
    }
    if (bMelee)
    {
        Profile->Record(Metric::MeleeKills,1);
        Profile->Record(Metric::RunMeleeKills,++RunMeleeKills,true);
    }
    if (bUndetected) { Profile->Record(Metric::UndetectedKills,1); }
    Profile->Save();
}

void ABreachRunPlayerState::RecordMissionDevice(int32 Device)
{
    auto* Profile=LocalCharacterProfile(*this);
    if (!Profile || Profile->IsPreviewEnabled() || CompletedDevices.Contains(Device)) { return; }
    CompletedDevices.Add(Device);
    Profile->Record(BreachMatch::ECharacterMetric::MissionDevices,1);
    Profile->Save();
}

void ABreachRunPlayerState::RecordBarricadeWork(int32 Round)
{
    auto* Profile=LocalCharacterProfile(*this);
    if (!Profile || Profile->IsPreviewEnabled()) { return; }
    LastDefenseWork=Round;
    Profile->Record(BreachMatch::ECharacterMetric::Barricades,1);
    Profile->Save();
}

void ABreachRunPlayerState::UpdateCharacterProgress(const ABreachGameState& State,const ABreachPlayer& Pawn,double Now)
{
    auto* Profile=LocalCharacterProfile(*this);
    if (!Profile || Profile->IsPreviewEnabled() || Pawn.GetHealth()<=0 || !State.bMapReady) { return; }
    using Metric=BreachMatch::ECharacterMetric;
    if (State.RoundState==EBreachRoundState::Complete && State.Round>0 && LastCompletedRound!=State.Round)
    {
        const bool bConsecutive=LastCompletedRound==State.Round-1;
        SurvivedRounds=bConsecutive ? SurvivedRounds+1 : 1;
        DefenseRounds=LastDefenseWork==State.Round ? (bConsecutive ? DefenseRounds+1 : 1) : 0;
        LastCompletedRound=State.Round;
        Profile->Record(Metric::HordesSurvived,SurvivedRounds,true);
        Profile->Record(Metric::DefenseHordes,DefenseRounds,true);
        Profile->Save();
    }
    const bool bMissionEnded=State.Mission==EBreachMission::Complete;
    const bool bSuccessful=bMissionEnded && (!State.Operation || State.Operation->bWon);
    if (bCreditedMission || (!bMissionEnded && Now<NextRoomSample)) { return; }
    if (bMissionEnded && !bSuccessful) { bCreditedMission=true; return; }
    NextRoomSample=Now+.25;

    int32 TotalRooms=0;
    for (const auto& Chunk : State.Layout.Chunks)
    {
        if (!Chunk.Corridor.IsEmpty() || Chunk.Coverage>=1) { continue; }
        ++TotalRooms;
        if (!VisitedRooms.Contains(Chunk.Id) && InCharacterRoom(State.Layout,Chunk,Pawn.GetActorLocation()))
        {
            VisitedRooms.Add(Chunk.Id);
            Profile->Record(Metric::RoomsExplored,1);
        }
    }
    if (bSuccessful)
    {
        bCreditedMission=true;
        Profile->Record(Metric::MissionMeleeKills,RunMeleeKills,true);
        if (!bIncapacitated && TotalRooms>0)
        {
            Profile->Record(Metric::MissionExploration,100*VisitedRooms.Num()/TotalRooms,true);
        }
    }
    Profile->Save();
}
