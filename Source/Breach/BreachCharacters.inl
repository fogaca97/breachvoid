// Included in BreachMatch.
struct FBuild
{
    const TCHAR* Id;
    const TCHAR* Name;
};

inline constexpr FBuild Builds[] = {
    {TEXT("BLD-01"),TEXT("Assalto")}, {TEXT("BLD-02"),TEXT("Precisão")},
    {TEXT("BLD-03"),TEXT("Extermínio")}, {TEXT("BLD-04"),TEXT("Caçador")},
    {TEXT("BLD-05"),TEXT("Combate próximo")}, {TEXT("BLD-06"),TEXT("Berserker")},
    {TEXT("BLD-07"),TEXT("Mobilidade")}, {TEXT("BLD-08"),TEXT("Tanque")},
    {TEXT("BLD-09"),TEXT("Sobrevivencialista")}, {TEXT("BLD-10"),TEXT("Médico")},
    {TEXT("BLD-11"),TEXT("Comandante")}, {TEXT("BLD-12"),TEXT("Infiltrador")},
    {TEXT("BLD-13"),TEXT("Saqueador")}, {TEXT("BLD-14"),TEXT("Engenheiro")}
};

enum class ECharacterMetric : uint8
{
    Kills, HordeKills, HordesSurvived, MeleeKills, RunMeleeKills, MissionMeleeKills,
    RoomsExplored, UndetectedKills, MissionExploration, Barricades, MissionDevices, DefenseHordes
};

struct FCharacterRequirement
{
    ECharacterMetric Metric{};
    int32 Minimum = 0;
    const TCHAR* Label = TEXT("");
};

struct FCharacter
{
    const TCHAR* Id;
    const TCHAR* Name;
    const TCHAR* Difficulty;
    const TCHAR* Specialty;
    const TCHAR* Description;
    int32 Affinities[3];
    const TCHAR* SkillId;
    const TCHAR* SkillName;
    const TCHAR* SkillTreeId;
    FCharacterRequirement Requirements[3]{};
    const TCHAR* Visual = TEXT("Operador");

    constexpr bool IsStarter() const { return Requirements[0].Minimum==0; }
};

using EMetric = ECharacterMetric;
inline constexpr FCharacter Characters[] = {
    {TEXT("CHR-01"),TEXT("VANGUARD"),TEXT("Fácil"),TEXT("Combatente versátil"),
        TEXT("Adapta a estratégia ao equipamento encontrado e às condições da missão."),{1,7,9},
        TEXT("HAB-01"),TEXT("Reflexos rápidos"),TEXT("CHR-01")},
    {TEXT("CHR-02"),TEXT("SPECTER"),TEXT("Intermediária"),TEXT("Precisão e ameaças prioritárias"),
        TEXT("Elimina alvos prioritários com posicionamento estratégico e confrontos controlados."),{2,4,12},
        TEXT("HAB-15"),TEXT("Franco-atirador"),TEXT("CHR-02")},
    {TEXT("CHR-03"),TEXT("BREACHER"),TEXT("Intermediária"),TEXT("Invasão e combate em ambientes fechados"),
        TEXT("Atua na linha de frente, na abertura de acessos e no controle de infectados a curta distância."),{5,8,11},
        TEXT("HAB-22"),TEXT("Empurrão"),TEXT("CHR-03")},
    {TEXT("CHR-04"),TEXT("BASTION"),TEXT("Fácil"),TEXT("Resistência e defesa de posições"),
        TEXT("Protege acessos e sustenta posições defensivas durante confrontos prolongados."),{8,14,3},
        TEXT("HAB-28"),TEXT("Blindagem reforçada"),TEXT("CHR-04")},
    {TEXT("CHR-05"),TEXT("LIFELINE"),TEXT("Intermediária"),TEXT("Medicina e resgate"),
        TEXT("Especialista em tratamento, recuperação e retirada de companheiros incapacitados."),{10,7,9},
        TEXT("HAB-32"),TEXT("Médico de campo"),TEXT("CHR-05")},
    {TEXT("CHR-06"),TEXT("SCAVENGER"),TEXT("Fácil"),TEXT("Exploração e aquisição de recursos"),
        TEXT("Busca equipamentos e recursos nas instalações para preparar a equipe para futuros confrontos."),{13,14,12},
        TEXT("HAB-35"),TEXT("Pesquisa dupla"),TEXT("CHR-06")},
    {TEXT("CHR-07"),TEXT("HAVOC"),TEXT("Intermediária"),TEXT("Extermínio em massa"),
        TEXT("Enfrenta grandes grupos de infectados e sustenta a pressão ofensiva."),{3,1,11},
        TEXT("HAB-17"),TEXT("Escalada"),TEXT("CHR-07"),
        {{EMetric::Kills,1000,TEXT("Eliminações acumuladas")},{EMetric::HordeKills,50,TEXT("Eliminações em uma horda")},
         {EMetric::HordesSurvived,10,TEXT("Hordas consecutivas sobrevividas")}}},
    {TEXT("CHR-08"),TEXT("REAPER"),TEXT("Difícil"),TEXT("Combate corpo a corpo"),
        TEXT("Assume riscos em confrontos diretos para reduzir a dependência de munição."),{6,5,7},
        TEXT("HAB-20"),TEXT("Sede de sangue"),TEXT("CHR-08"),
        {{EMetric::MeleeKills,250,TEXT("Eliminações corpo a corpo acumuladas")},{EMetric::RunMeleeKills,30,TEXT("Eliminações corpo a corpo em uma partida")},
         {EMetric::MissionMeleeKills,15,TEXT("Eliminações corpo a corpo em uma missão concluída")}}},
    {TEXT("CHR-09"),TEXT("PHANTOM"),TEXT("Difícil"),TEXT("Infiltração e sobrevivência silenciosa"),
        TEXT("Usa reconhecimento, evasão e movimentação silenciosa para lidar com ameaças."),{12,4,9},
        TEXT("HAB-42"),TEXT("Camuflagem"),TEXT("CHR-09"),
        {{EMetric::RoomsExplored,100,TEXT("Cômodos explorados acumulados")},{EMetric::UndetectedKills,50,TEXT("Eliminações sem ser detectado")},
         {EMetric::MissionExploration,70,TEXT("Exploração em missão concluída sem incapacitação (%)")}}},
    {TEXT("CHR-10"),TEXT("ARCHITECT"),TEXT("Intermediária"),TEXT("Engenharia defensiva e suporte"),
        TEXT("Opera dispositivos, prepara estruturas defensivas e sustenta a equipe em situações críticas."),{14,10,11},
        TEXT("HAB-64"),TEXT("Fortificador"),TEXT("CHR-10"),
        {{EMetric::Barricades,100,TEXT("Barricadas construídas ou reparadas")},{EMetric::MissionDevices,30,TEXT("Interações concluídas com dispositivos")},
         {EMetric::DefenseHordes,5,TEXT("Hordas consecutivas com manutenção defensiva")}}}
};

inline const FCharacter* CharacterAt(int32 Index)
{
    return Index>=0 && Index<UE_ARRAY_COUNT(Characters) ? &Characters[Index] : nullptr;
}
