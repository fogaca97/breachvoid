# BREACH — Plano de implementação em pacotes

Plano de execução da [baseline V0.2](V0.2/README.md). Cada pacote pode ser entregue em mudanças menores pelos IDs do [backlog](V0.2/06-Backlog.md), que também contém a matriz T-01 a T-25 e o Definition of Done. A ordem abaixo é uma proposta de execução. Prazos e estimativas ficam para depois do diagnóstico.

## Ponto de partida

- `Breach.uproject` declara UE 5.9. O [Menu V0](../Menu-V0.md) registra validações anteriores e o fluxo de `MainMenu` para `CombatArena`. A verificação atual foi estática.
- `BreachPrototype.cpp` já contém movimento FPS, disparo, recarga, vida, IA básica e HUD. O HUD exibe a contagem de inimigos, que deve sair da interface de jogador conforme o GDD.
- `BreachMap.*`, `BreachGameMode.cpp` e `BreachSession.*` já têm módulos, descritor de layout, portas, encontros, filas de spawn e replicação parcial. O diretor atual aumenta a quantidade pela rodada. O pacote de Horda deve reconciliar essa lógica com o Diretor V2.1.
- Há mapas e assets de armas em `Content/`. O diagnóstico deve verificar uso, revisão, aprovação e procedência antes de decidir reaproveitamento. O Git local aponta para `master` sem commits. O primeiro pacote deve confirmar e registrar a situação antes de estabelecer a versão de referência.

## Pacotes e ordem de entrega

As dependências da tabela indicam quais entregas habilitam o aceite integrado. Para abrir cada ticket, consultar as dependências específicas no backlog.

| Pacote | Depende de | Trabalho e IDs | Entrega e aceite |
| --- | --- | --- | --- |
| **P01 — Diagnóstico e base técnica (M0)** | Base atual | **DEV-001–003.** Inventariar código, configs, mapas, assets, licenças, testes e divergências. Validar build e fluxo do menu à arena. Definir Git/LFS e build reproduzível. Reaproveitar contratos de sessão, IDs e eventos onde aderentes. | Relatório por sistema com arquivos, status, evidência e próximos tickets. Build e fluxo registrados, validação de referências inválidas e sessão de ponta a ponta. |
| **P02 — Combate jogável (M1)** | P01 | **DEV-004–009.** Reconciliar pawn, input e movimento. Entregar matriz D/R e acerto, instância de arma e recarga, IA comum, HP, medicamento e feedback. Reusar a arena como ambiente de teste. | Loop FPS completo na arena. Matriz 3×3, dano ineficaz sem acúmulo, descarte no marco de recarga e feedback coerente. T-01–03. |
| **P03 — Inventário e pesquisa (M2)** | P02 | **DEV-010–011, DEV-018.** Implementar slots 6+1, equipar, soltar e pegar. Em seguida, pesquisa em sala limpa, transação de gasto, loot, pontos e XP atribuídos ao eliminador. Integrar a gratuidade à rodada em P04. | Concorrência não duplica itens, pesquisa interrompida não debita e o loot continua acessível com inventário cheio. T-04–07. |
| **P04 — Diretor V2.1 e ameaças (M2)** | P02. P03 para o aceite integrado | **DEV-012–017.** Separar baralho e RNG, fila de tickets, máquina de rodadas, último inimigo e mutação. Integrar os três infectados iniciais e chefes experimentais com alternativas de vulnerabilidade. | XP altera a quantidade da carta. Tipos e resistências permanecem estáveis. O número da rodada não determina ameaça. Rodada vazia progride, fila preserva inimigos e transição exige ausência de vivos e pendentes. T-08–11, T-13 e T-25. |
| **P05 — Mapa e exploração (M3)** | P01 para módulos. P04 para encontros e spawns | **DEV-019–024.** Validar módulos, conectores e geração por seed. Integrar setores, gates, encontros de descoberta, spawns legais, energia, portas, barricadas e mapa progressivo. | Mesma build, configuração e seed reproduzem o layout. Caminhos obrigatórios são acessíveis. Abrir setor incrementa o encontro uma vez. Escala da equipe muda pontos legais de spawn. T-12, T-14, T-20–21. |
| **P06 — Personagens e sobrevivência cooperativa (M4)** | P02–03 | **DEV-025–027.** Personagens orientados por dados e GAS, progressão de seis níveis, escolhas e ciclos. Entregar queda, rastejo, arraste, revive, espectador e soltura de itens na morte. | Identidade e item iniciais validados, habilidades sem duplicação e revive consome exatamente um medicamento. T-19. |
| **P07 — Sessão cooperativa (M4)** | P05–06 para integração. Autoridade começa em P01 | **DEV-028–033.** Integrar listen server, lobby, convites, prontidão, entrada tardia e reconexão. Provar migração do anfitrião em spike após reconexão. Completar comunicação, expulsão, colisão e fogo amigo. | Testar solo, duas instâncias e até seis jogadores. Reconexão preserva estado, inclusive espectador após morte. Spike mede recuperação e registra limitações ou decisão pendente. T-15–16. |
| **P08 — Vertical slice de Horda (M5)** | P03–07. Manifesto pode começar após P01 | **DEV-034–041.** Acessórios, proteção e dispositivos. Evoluir menu/HUD existentes, inventário, habilidades e mapa. Produzir uma instalação e um conjunto selecionado de armas, personagens e criaturas, com animação, áudio espacial e trilha original. Medir escalabilidade. | Incursão de Horda completa, interface sem contagem de inimigos, áudio sem revelar sorteios, manifesto de assets e meta de 60 FPS medida em hardware de referência definido. T-22 para HUD, T-23–24. |
| **P09 — Catálogos e conteúdo Alpha (M6)** | P08 | **DEV-042–046.** Expandir em lotes jogáveis os personagens, armas, infectados, chefes e mapas do catálogo. Usar os pipelines validados no slice. | Cada lote tem assets integrados, revisão de licenças e teste no jogo. Consolidar 10 personagens, 30+ armas, 15+ infectados, 8+ chefes e 6+ mapas conforme aceite do backlog. T-18. |
| **P10 — Perfil, coleções e infraestrutura de modos (M6)** | P05, P07 e P08 | **DEV-047–051.** Save de perfil, sincronização, conquistas, desbloqueios, coleções, histórico e rankings. Criar contratos genéricos de objetivos, modos e capítulos. | Mescla idempotente, perfil sem poder permanente, desbloqueios persistentes e resultados de ranking identificados conforme verificabilidade. Contratos de modos testáveis com dados de teste. T-17–18. |
| **P11 — Beta e preparação Steam (M7)** | P08, P09 e P10 | **DEV-053–057.** Tutorial, PT-BR/EN, acessibilidade, serviços Steam, revisão de licenças, regressão, stress e validação defensiva da sessão e do save. | Build candidata aprovada na matriz crítica. Testes de legibilidade, controle e acessibilidade, carga medida, inventário de licenças e recursos Steam verificados. Completar T-22 e repetir T-23 na build candidata. |
| **P12 — Demo Steam (M8)** | P11 | **DEV-058.** Build própria da demo, com tutorial, um mapa de Horda e elenco selecionado para solo e coop. | Validar fluxo de distribuição e partida completa. Se a demo admitir seis jogadores, o elenco precisa permitir seis escolhas únicas. Uma capacidade menor exige aprovação. |
| **P13 — Versão 1.0 (M9)** | P12 e decisões de lançamento | **DEV-059.** Executar checklist de lançamento, consolidar escopo comercial, conteúdo, desempenho e distribuição. | Escopo e conteúdo aprovados, desempenho medido, hardware e preço definidos, e pendências de história e missões resolvidas conforme o escopo aprovado. |

## Como executar aos poucos

1. **Abrir DEV-001 sozinho.** Registrar no relatório a evidência de cada sistema, mapear o que pode ser preservado e apontar o primeiro ticket que remove uma lacuna. Reproduzir a entrada pelo menu e a arena antes de alterar o fluxo.
2. **Fazer entregas por dependência.** Em P04, validar o baralho isolado antes do scheduler, o scheduler antes da transição de rodada e a transição antes da mutação. Em P05, modularidade e seeds podem progredir enquanto o diretor avança, com a integração de encontros depois. Em P08, aprovar o conjunto representativo antes de escalar a produção.
3. **Validar rede junto com a mecânica.** Definir autoridade em P01. A partir de P02, testar de forma incremental o fluxo afetado em duas instâncias quando envolver estado compartilhado. P07 consolida os testes completos da sessão e o limite de jogadores.
4. **Fechar cada ticket com evidência.** Registrar ID, arquivos, critérios executados, resultados e limitações. Usar seeds e configurações reproduzíveis. Testar o caso normal e as falhas pertinentes, como cancelamento, concorrência ou reconexão. Submeter os marcos criativos e de qualidade ao idealizador.

## Decisões com dependência de aprovação ou prova

- Tratar tempos, pesos, quantidades, loot, XP e atributos marcados como `[P]` como hipóteses de playtest. Registrar ajustes em tuning e usar o [registro de decisões](V0.2/07-Registro-Decisoes.md) para os gates ainda abertos.
- Medir a viabilidade da migração em P07, fechar orçamento de assets e hardware de referência em P08 e validar serviços, direitos e custos antes da publicação. A liberação de rankings depende de como os resultados podem ser verificados.
- **DEV-052** é uma frente futura condicionada à aprovação de universo e missões. O framework pode sair em P10. Missões concretas, campanha e as sete conquistas reservadas entram após essa decisão.
- **DEV-060** é uma frente posterior à 1.0 para expansões, mods e editor.

## Referências de execução

- [GDD](V0.2/01-GDD.md) e [TDD](V0.2/02-TDD.md) para regras, contratos e arquitetura.
- [Art Bible](V0.2/03-Art-Bible.md), [Audio Design](V0.2/04-Audio-Design.md) e [Catálogos](V0.2/05-Catalogos.md) para os lotes, a direção criativa e os parâmetros.
