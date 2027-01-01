#pragma once

#include "CoreMinimal.h"

namespace BreachSkills
{
    struct FSkill
    {
        const TCHAR* Id;
        const TCHAR* Name;
        const TCHAR* Description;
        const TCHAR* Category;
        uint8 BalanceRating;
        bool bActive;
        bool bAvailable;
        // The stable Id also keys the future gameplay effect.
    };

    inline constexpr FSkill Catalog[] = {
        {TEXT("HAB-01"),TEXT("Reflexos rápidos"),TEXT("Reação em combate"),TEXT("Mobilidade"),3,false,true},
        {TEXT("HAB-02"),TEXT("Prontidão de combate"),TEXT("Preparação para confrontos"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-03"),TEXT("Golpes rápidos"),TEXT("Cadência de golpes corpo a corpo"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-04"),TEXT("Gatilho rápido"),TEXT("Cadência de disparo"),TEXT("Combate"),2,false,true},
        {TEXT("HAB-05"),TEXT("Fôlego extra"),TEXT("Reserva de fôlego"),TEXT("Mobilidade"),3,false,true},
        {TEXT("HAB-06"),TEXT("Pesquisa rápida"),TEXT("Tempo de pesquisa"),TEXT("Suporte"),2,false,true},
        {TEXT("HAB-07"),TEXT("Operador técnico"),TEXT("Interação com dispositivos técnicos"),TEXT("Suporte"),2,false,true},
        {TEXT("HAB-08"),TEXT("Experiência de combate"),TEXT("Eficiência em combate prolongado"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-09"),TEXT("Brutalidade"),TEXT("Força dos golpes"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-10"),TEXT("Balística avançada"),TEXT("Desempenho balístico"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-11"),TEXT("Controle de combate"),TEXT("Controle da arma em combate"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-12"),TEXT("Golpe preciso"),TEXT("Precisão de golpes"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-13"),TEXT("Mãos firmes"),TEXT("Estabilidade ao mirar"),TEXT("Combate"),2,false,true},
        {TEXT("HAB-14"),TEXT("Sortudo"),TEXT("Resultados de sorte em missão"),TEXT("Sobrevivência"),3,false,true},
        {TEXT("HAB-15"),TEXT("Franco-atirador"),TEXT("Precisão a longa distância"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-16"),TEXT("À queima-roupa"),TEXT("Combate a curta distância"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-17"),TEXT("Escalada"),TEXT("Escalada ofensiva durante confrontos"),TEXT("Combate"),5,false,true},
        {TEXT("HAB-18"),TEXT("Perfuração"),TEXT("Penetração em alvos"),TEXT("Combate"),5,false,true},
        {TEXT("HAB-19"),TEXT("Reflexos de combate"),TEXT("Recuperação após ações de combate"),TEXT("Mobilidade"),2,false,true},
        {TEXT("HAB-20"),TEXT("Sede de sangue"),TEXT("Estado temporário de combate corpo a corpo"),TEXT("Combate"),4,true,true},
        {TEXT("HAB-21"),TEXT("Investida"),TEXT("Avanço ofensivo"),TEXT("Mobilidade"),3,true,true},
        {TEXT("HAB-22"),TEXT("Empurrão"),TEXT("Empurrão de ameaças próximas"),TEXT("Suporte"),4,true,true},
        {TEXT("HAB-23"),TEXT("Provocação"),TEXT("Atração da atenção de infectados"),TEXT("Suporte"),4,true,true},
        {TEXT("HAB-24"),TEXT("Disparada"),TEXT("Pico temporário de velocidade"),TEXT("Mobilidade"),3,true,true},
        {TEXT("HAB-25"),TEXT("Imparável"),TEXT("Continuidade do movimento sob pressão"),TEXT("Mobilidade"),4,false,true},
        {TEXT("HAB-26"),TEXT("Atacar e correr"),TEXT("Transição entre ataque e corrida"),TEXT("Mobilidade"),5,false,true},
        {TEXT("HAB-27"),TEXT("Transposição"),TEXT("Travessia de obstáculos"),TEXT("Mobilidade"),1,false,true},
        {TEXT("HAB-28"),TEXT("Blindagem reforçada"),TEXT("Proteção física"),TEXT("Sobrevivência"),3,false,true},
        {TEXT("HAB-29"),TEXT("Manutenção preventiva"),TEXT("Conservação de equipamentos"),TEXT("Suporte"),4,false,true},
        {TEXT("HAB-30"),TEXT("Durão"),TEXT("Resistência sob pressão"),TEXT("Sobrevivência"),5,false,true},
        {TEXT("HAB-31"),TEXT("Resistência adaptativa"),TEXT("Adaptação a ameaças recorrentes"),TEXT("Sobrevivência"),3,false,true},
        {TEXT("HAB-32"),TEXT("Médico de campo"),TEXT("Tratamento em campo"),TEXT("Suporte"),4,false,true},
        {TEXT("HAB-33"),TEXT("Líder nato"),TEXT("Coordenação da equipe"),TEXT("Suporte"),4,false,true},
        {TEXT("HAB-34"),TEXT("Sentidos aprimorados"),TEXT("Percepção de ameaças"),TEXT("Sobrevivência"),2,false,true},
        {TEXT("HAB-35"),TEXT("Pesquisa dupla"),TEXT("Recursos extras ao pesquisar"),TEXT("Suporte"),5,false,true},
        {TEXT("HAB-36"),TEXT("Especialista em robótica"),TEXT("Suporte a dispositivos robóticos"),TEXT("Suporte"),3,false,false},
        {TEXT("HAB-37"),TEXT("Especialista em defesa"),TEXT("Operação de estruturas defensivas"),TEXT("Suporte"),4,false,false},
        {TEXT("HAB-38"),TEXT("Engenheiro militar"),TEXT("Emprego de engenharia militar"),TEXT("Suporte"),5,false,false},
        {TEXT("HAB-39"),TEXT("Ambidestro"),TEXT("Manuseio com ambas as mãos"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-40"),TEXT("Mestre das lâminas"),TEXT("Domínio de armas brancas"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-41"),TEXT("Especialista em armas duplas"),TEXT("Controle de armamento duplo"),TEXT("Combate"),3,false,false},
        {TEXT("HAB-42"),TEXT("Camuflagem"),TEXT("Ocultação contra infectados"),TEXT("Sobrevivência"),4,false,true},
        {TEXT("HAB-43"),TEXT("Irmão de armas"),TEXT("Apoio ofensivo em equipe"),TEXT("Suporte"),3,false,true},
        {TEXT("HAB-44"),TEXT("Fogo concentrado"),TEXT("Concentração de fogo"),TEXT("Combate"),5,false,true},
        {TEXT("HAB-45"),TEXT("Predador"),TEXT("Agressão contra alvos vulneráveis"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-46"),TEXT("Ceifador"),TEXT("Finalização em combate próximo"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-47"),TEXT("Força bruta"),TEXT("Potência física"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-48"),TEXT("Perfil discreto"),TEXT("Redução de exposição"),TEXT("Sobrevivência"),3,false,true},
        {TEXT("HAB-49"),TEXT("Salva-vidas"),TEXT("Resgate de companheiros"),TEXT("Suporte"),2,false,true},
        {TEXT("HAB-50"),TEXT("Sucateiro"),TEXT("Aproveitamento de sucata"),TEXT("Suporte"),3,false,true},
        {TEXT("HAB-51"),TEXT("Estrategista"),TEXT("Preparação estratégica"),TEXT("Suporte"),2,false,true},
        {TEXT("HAB-52"),TEXT("Sacrifício"),TEXT("Proteção em situações críticas"),TEXT("Suporte"),5,false,true},
        {TEXT("HAB-53"),TEXT("Instinto de sobrevivência"),TEXT("Resposta a riscos de sobrevivência"),TEXT("Sobrevivência"),3,false,true},
        {TEXT("HAB-54"),TEXT("Alcance ampliado"),TEXT("Alcance ofensivo"),TEXT("Combate"),2,false,true},
        {TEXT("HAB-55"),TEXT("Marcha forçada"),TEXT("Deslocamento prolongado"),TEXT("Mobilidade"),3,false,true},
        {TEXT("HAB-56"),TEXT("Especialização ofensiva"),TEXT("Especialização em dano"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-57"),TEXT("Especialista em armamento"),TEXT("Manuseio de armamentos"),TEXT("Combate"),2,false,true},
        {TEXT("HAB-58"),TEXT("Preparação tática"),TEXT("Preparação antes do confronto"),TEXT("Suporte"),1,false,true},
        {TEXT("HAB-59"),TEXT("Último carregador"),TEXT("Desempenho com pouca munição"),TEXT("Combate"),3,false,true},
        {TEXT("HAB-60"),TEXT("Recarga tática"),TEXT("Controle de recarga"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-61"),TEXT("Mochileiro"),TEXT("Capacidade de transporte"),TEXT("Sobrevivência"),4,false,true},
        {TEXT("HAB-62"),TEXT("Carregador de munição"),TEXT("Reserva de munição"),TEXT("Sobrevivência"),3,false,true},
        {TEXT("HAB-63"),TEXT("Arrombador"),TEXT("Abertura forçada de acessos"),TEXT("Suporte"),2,false,true},
        {TEXT("HAB-64"),TEXT("Fortificador"),TEXT("Construção defensiva"),TEXT("Suporte"),3,false,true},
        {TEXT("HAB-65"),TEXT("Engenharia improvisada"),TEXT("Reparo com recursos disponíveis"),TEXT("Suporte"),2,false,true},
        {TEXT("HAB-66"),TEXT("Sangue frio"),TEXT("Controle sob pressão"),TEXT("Sobrevivência"),2,false,true},
        {TEXT("HAB-67"),TEXT("Último sobrevivente"),TEXT("Resposta quando isolado"),TEXT("Sobrevivência"),4,false,true},
        {TEXT("HAB-68"),TEXT("Adrenalina"),TEXT("Resposta em situação crítica"),TEXT("Sobrevivência"),4,false,true},
        {TEXT("HAB-69"),TEXT("Execução"),TEXT("Finalização de alvos vulneráveis"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-70"),TEXT("Caçador de aberrações"),TEXT("Combate contra aberrações"),TEXT("Combate"),4,false,true},
        {TEXT("HAB-71"),TEXT("Discrição tática"),TEXT("Movimentação discreta"),TEXT("Sobrevivência"),2,false,true},
        {TEXT("HAB-72"),TEXT("Especialista em contenção"),TEXT("Contenção de ameaças"),TEXT("Suporte"),3,false,true},
        {TEXT("HAB-73"),TEXT("Paramédico"),TEXT("Atendimento de emergência"),TEXT("Suporte"),4,false,true},
        {TEXT("HAB-74"),TEXT("Reserva de emergência"),TEXT("Reserva para situações críticas"),TEXT("Sobrevivência"),3,false,true},
        {TEXT("HAB-75"),TEXT("Veterano"),TEXT("Eficiência de veterano"),TEXT("Combate"),3,false,true},
    };

    struct FTree
    {
        uint8 Initial;
        uint8 Rows[5][3];
    };

    inline constexpr FTree Trees[] = {
        {1,{{8,24,31},{10,25,52},{11,27,50},{60,21,68},{4,55,59}}},
        {15,{{13,70,48},{18,44,24},{54,31,6},{10,69,34},{71,56,51}}},
        {22,{{16,30,23},{63,47,51},{39,25,33},{2,5,19},{60,31,67}}},
        {28,{{30,65,18},{47,7,62},{23,72,10},{29,63,11},{75,51,53}}},
        {32,{{49,24,68},{61,25,52},{6,27,66},{73,21,30},{74,55,14}}},
        {35,{{61,29,24},{58,7,71},{62,72,48},{14,65,34},{75,63,55}}},
        {17,{{18,10,33},{62,13,51},{26,60,23},{72,57,43},{59,11,53}}},
        {20,{{45,16,26},{40,63,27},{46,19,21},{12,4,55},{3,9,25}}},
        {42,{{48,44,52},{71,12,14},{34,70,30},{6,57,50},{24,69,68}}},
        {64,{{72,73,33},{7,6,51},{29,61,23},{65,49,43},{63,74,53}}},
    };

    inline constexpr const FSkill* At(int32 Id)
    {
        return Id>0 && Id<=UE_ARRAY_COUNT(Catalog) ? &Catalog[Id-1] : nullptr;
    }

    struct FStep
    {
        int32 Cycle;
        int32 Level;
    };

    inline constexpr FStep Step(int32 Opportunity) { return {1+Opportunity/5,2+Opportunity%5}; }
    int32 Threshold(int32 Cycle,int32 Level);
    int32 CycleStart(int32 Cycle);
    bool ValidateTrees();
}
