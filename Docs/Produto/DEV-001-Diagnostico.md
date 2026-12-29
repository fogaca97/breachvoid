# DEV-001 — Diagnóstico da base BREACH

Inventário inicial para o [Plano V0.2](Plano-Implementacao-V0.2.md). Os estados abaixo descrevem a base encontrada. A aderência aos critérios do [backlog V0.2](V0.2/06-Backlog.md) depende das validações de cada entrega.

## Ambiente e validação

- `Breach.uproject` declara Unreal Engine 5.9 e o módulo C++ `Breach`. A instalação local reportou UE 5.9.0, build 61469031, compatível com o identificador do binário existente. O descritor não lista plugins explícitos. `Breach.Build.cs` declara UMG/Slate, IA, navegação e JSON, entre as dependências da engine.
- Git local em `master`, sem primeiro commit e sem remoto configurado. `Source`, `Config`, `Content` e `Docs` aparecem como não rastreados. Git LFS 3.4.1 está instalado. Não há política LFS no projeto. `.gitignore` exclui binários e diretórios gerados.
- **Build atual inconclusivo.** O script `Build.bat` ficou aguardando seu lock. A chamada direta ao UnrealBuildTool chegou à preparação de ações, mas o Unreal Build Accelerator repetiu erros de acesso em `C:\ProgramData\Epic\UnrealBuildAccelerator\sessions`, inclusive com os argumentos para desativação. As tentativas foram interrompidas. Evidência local em `Saved/Logs/DEV-001-Build*.log`.
- **Fluxo atual inconclusivo.** O smoke test sem renderização identificou a engine, mas voltou a chamar o build e ficou preso no lock antes de confirmar a troca de mapa. A validação anterior em [Menu V0](../Menu-V0.md) documenta o clique em **Jogar**, e `Saved/Logs/BreachVectorPlay.log` registra carregamentos de `CombatArena` com `BreachGameMode`, planejamento e conclusão de rodadas. São evidências históricas.
- Não foram localizados testes automatizados próprios em `Source/`. A matriz T-01 a T-25 ainda precisa de execução conforme os pacotes. O build limpo, a passagem atual pelo botão **Jogar** e o teste em duas instâncias ficam sem confirmação.

## Inventário funcional

| Sistema | Estado encontrado | Evidência e lacuna para a V0.2 |
| --- | --- | --- |
| Menu e pausa | Implementados no protótipo | `Source/Breach/Menu/`, `BreachPlayerController.cpp` e `Config/DefaultEngine.ini`. Menu industrial, opções e pausa. **Jogar** abre a arena em listen server. Faltam lobby integrado e telas do produto. |
| Movimento FPS e IA | Parciais | `BreachPrototype.cpp`, `DefaultInput.ini`. Controle em primeira pessoa, corrida, agachar, pular e IA básica. Validar remapeamento, navegação e comportamentos aprovados. |
| Combate, munição e vida | Parciais | `BreachPrototype.cpp`. Disparo, munição e recarga presentes. `ReceiveImpact` subtrai impactos acumulados da resistência. A V0.2 exige regra discreta D/R e descarte transacional na recarga. |
| Inventário, pesquisa e XP | Pesquisa parcial. Demais sistemas ausentes no código inspecionado | `BreachGameMode.cpp` registra marcadores usados, com cura e reabastecimento diretos. Faltam slots 6+1, itens no mundo e pesquisa com loot, custo e interrupção transacionais, além da atribuição de XP. |
| Horda, encontros e spawns | Parciais | `BreachSession.*` já reserva spawns e rastreia entidades. `PlanRound` usa `ExtraPerRound`, divergindo do Diretor V2.1. Validar preservação de tickets, transição com vivos e pendentes, mutação e casos sem inimigos. |
| Mapa e exploração | Parciais | `BreachMap.*`, `BreachGameMode.cpp`, `BreachSession.*` contêm descritor, seed, módulos, portas, energia, setores e encontros. Energia, contenção e extração estão acopladas a objetivos do protótipo. Falta provar invariantes por seed e separar o fluxo de Horda dos objetivos específicos. |
| Coop e progressão | Replicação parcial | `BreachSession.cpp` replica descritor e estados do mapa. `BreachPrototype.cpp` replica vida e dados de munição. Personagens orientados por dados, GAS, progressão, revive, lobby, reconexão e migração não foram localizados na base. |
| HUD, áudio e arte | Parciais | `ABreachHUD::DrawHUD` mostra a contagem de inimigos, divergindo da V0.2. Há cenário de menu e armas de protótipo. Áudio espacial, trilha, acessibilidade e qualidade do slice requerem validação ou implementação. |
| Perfil, coleções, modos e Steam | Ausentes no código inspecionado | Sem evidência de perfil persistente, conquistas, rankings ou integração Steam. Há estado de objetivos da arena cuja reutilização depende do futuro framework genérico. |

## Conteúdo e reaproveitamento

- `Content/Maps/` contém `MainMenu.umap` e `CombatArena.umap`. Ambos constam em `Config/DefaultGame.ini`. São os pontos de partida para teste de regressão.
- `Content/Menu/` contém um material de contenção. `Content/Weapons/` reúne 39 arquivos, incluindo a pistola e o conjunto Vector. `Content/FPS_Weapon_Bundle/` reúne 220 arquivos de um pacote de armas, cuja procedência e autorização de distribuição ainda precisam ser confirmadas.
- Nenhuma revisão aprovada dos assets foi confirmada nesta auditoria. Preservar os arquivos existentes e registrar seus usos e aprovações no manifesto antes de selecionar o conjunto final.

## Próximos tickets

1. **DEV-002** — Reproduzir o build local, registrar a configuração do toolchain e repetir **Jogar → CombatArena**. Preparar a primeira versão rastreada e a política de binários e LFS considerando a origem dos assets.
2. **DEV-003** — Auditar os contratos já presentes em `BreachSession.*` e `BreachMap.*`. Completar IDs, validação, autoridade e teste inicial em duas instâncias.
3. **DEV-004–006** — Reaproveitar o pawn e a arena para fechar o loop mínimo. Priorizar a matriz D/R e a recarga, com T-01 a T-03. A troca do diretor atual entra no pacote P04.
