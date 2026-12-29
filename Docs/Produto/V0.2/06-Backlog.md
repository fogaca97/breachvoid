# 6. Backlog de desenvolvimento e validação

## 6.1 Estratégia de entrega

O backlog é planejado, não auditado. Nenhuma tarefa está marcada como implementada. A primeira tarefa obrigatória é inventariar a base existente e reconciliar com esta revisão, inclusive os assets já trabalhados. não substituir trabalho válido. Prioridades P0 (fundação), P1 (vertical slice), P2 (conteúdo/Alpha), P3 (qualidade/publicação), FUT (dependência de decisões ou validação).

| Marco | Entrega funcional | Exit criteria |
|---|---|---|
| M0 — Diagnóstico | Projeto compilável, inventário e documentação versionada | Identificar versão UE5, plugins, sistemas, assets, branch e lacunas; congelar baseline. |
| M1 — Combate | Sala teste, FPS, arma, dano R/D, IA comum, vida | Loop de combate e recarga funciona; matriz D/R testada. |
| M2 — Horda/loot | Diretor V2.1, infectados variados, pesquisa, inventário | Rodadas imprevisíveis, invariantes, ações transacionais e chance de loot raro. |
| M3 — Mapa | Módulos, setores, gates, spawns, barricadas, energia | Geração validada por múltiplas seeds, exploração abre encontros; sem história. |
| M4 — Coop/progressão | Seis níveis, escolhas, curas, incapacitação, 1–6 jogadores | Coop funcional, entrada tardia, reconexão e prova de migração. |
| M5 — Vertical slice | Um mapa, personagens/armas/inimigos selecionados, UI e áudio representativos | Qualidade visual e 60 FPS de referência medidos em hardware definido; função completa de horda. |
| M6 — Alpha | Conteúdo em escala, perfil, conquistas, modos genéricos | Catálogos integrados; campanha/missões dependem de futura narrativa. |
| M7 — Beta | Estabilidade, acessibilidade, rede, balanceamento, distribuição | Testes em escala, direitos de assets, regressões críticas tratadas. |
| M8 — Demo | Steam, solo e coop, mapa horda e personagens selecionados | Build própria, tutorial, experiência polida, coleta de feedback permitida. |
| M9 — 1.0 | Escopo comercial, publicação Steam | Conteúdo planejado e critérios cumpridos; história/campanha resolvidas em etapa posterior; preço/hardware aprovados. |

Evitar cronograma baseado apenas em quantidade de prompts ou arquivos; estimar por tarefa após diagnóstico. V0 é prova da diversão, não arte final. Usuário decide direção visual/experiência; ChatGPT detalha requisitos; Codex implementa e registra evidências; idealizador aprova marcos.

## 6.2 Backlog rastreável

A coluna Dependência indica pré-requisito técnico; referências ao GDD/TDD dão a origem. Cada entrega é passível de divisão em pequenas tarefas.

| ID / marco | Entrega e referência | Dependência | Critério de aceite |
|---|---|---|---|
| DEV-001 M0 P0 | Inventariar projeto, assets, versão, código e decisões | Nenhuma | Relatório com implementado/parcial/ausente, caminhos e evidências; não modificar sem necessidade. |
| DEV-002 M0 P0 | Git/LFS, docs e política de versão | 001 | Branch e histórico preservados, binários controlados, exclusões, build reproduzível documentado. |
| DEV-003 M0 P0 | Modelos de dados, IDs, eventos e estados de sessão | 001 | Validador detecta IDs e referências inválidas; teste de sessão de ponta a ponta. |
| DEV-004 M1 P0 | Pawn FPS, input e movimento (MOV) | 003 | Controle e interação básicos; FPS estável na sala-teste, remapeamento preparado. |
| DEV-005 M1 P0 | Combate D/R (CBT) | 004 | Matriz completa 3x3, acerto válido, dano insuficiente não acumula. |
| DEV-006 M1 P0 | Instâncias de arma/munição/recarga | 005 | Munição por categoria, descartada no marco, cancelamento não duplica. |
| DEV-007 M1 P0 | IA básica, detecção e navegação | 004,005 | Persegue/investiga, ataca, morre, não ataca infectado aliado. |
| DEV-008 M1 P0 | HP, dano e medicamento (SRV) | 005 | HP discreto, ausência de regeneração, consumo atômico. |
| DEV-009 M1 P0 | Feedback de combate/UI provisória | 005,006,007 | Visual/sonoro distingue dano eficaz/ineficaz, munição exata. |
| DEV-010 M2 P0 | Inventário 6+1, equipar, drop/pickup (INV) | 003,006 | Slot único por item, sem stack, concorrência e morte preservam IDs. |
| DEV-011 M2 P0 | Pesquisa/economia (ECO) | 010,007 | Gratuita por rodada individual, custo crescente, global, sala limpa, interrupção sem débito. |
| DEV-012 M2 P0 | Baralho de ameaça V2.1 e RNG | 003 | Mesma carta e tipos nos seis níveis, quantidade variável; rodada irrelevante. |
| DEV-013 M2 P0 | Scheduler/spawns/tickets | 007,012 | Tickets de todos os sorteios iniciais são executados ou preservados em fila. |
| DEV-014 M2 P0 | Máquina de rodadas e silêncio | 012,013 | Todos vivos/pendentes zero; intervalo automático; rodada sem inimigos conclui corretamente. |
| DEV-015 M2 P0 | Último inimigo, mutação e vulnerabilidade | 005,014 | Estágios quando último, pausa útil, sem ameaça persistente na próxima rodada. |
| DEV-016 M2 P0 | Infectados básicos, corredor e resistente iniciais | 007,005 | Três comportamentos distintos e resistência testável. |
| DEV-017 M2 P0 | Chefes experimentais e solução alternativa | 005,012 | Fase e pontos vulneráveis; D3 não obrigatório em toda situação. |
| DEV-018 M2 P0 | Recompensas de XP/pontos e item de XP | 005,011 | Atribuição ao eliminador; sem XP compartilhado; idempotência. |
| DEV-019 M3 P0 | Definição módulos/conectores e grafo | 003 | Prova de módulos em graybox com conexões compatíveis, sem sobreposição. |
| DEV-020 M3 P0 | Geração por seed e validação | 019 | Hash/layout reproduzível para mesma build/config; não iniciar mapa inválido. |
| DEV-021 M3 P0 | Descoberta de setores/gates | 020,014 | Primeira abertura sorteia encontro uma vez, soma à horda; reabrir não rerola. |
| DEV-022 M3 P0 | Registro/ativação de spawns por setor/equipe | 013,021 | Selecionar pontos legais; mudanças não reescrevem sorteio atual. |
| DEV-023 M3 P0 | Energia, portas, barricadas e destruição | 019,021 | Estados funcionais, reparo, dano por tipos elegíveis, desbloqueio permanece. |
| DEV-024 M3 P1 | Mapa progressivo e descoberta | 020,021 | Revela áreas visitadas, sem minimapa permanente; navegação clara. |
| DEV-025 M4 P0 | Personagem data-driven e GAS | 003,018 | Personagens únicos com item/skill iniciais e validação de disponibilidade. |
| DEV-026 M4 P0 | Seis níveis, árvore e ciclos | 025,018 | Escolhas fixas, ciclo sem reset de ameaça (proposta), habilidades sem duplicação. |
| DEV-027 M4 P0 | Queda, rastejo, arraste, revive e espectador | 008,010 | Medicamento obrigatório, morte definitiva e itens no mundo. |
| DEV-028 M4 P0 | Listen server, replicação e autoridade | 003–027 | Testes solo e duas instâncias, depois seis; ações validadas e estado consistente. |
| DEV-029 M4 P0 | Lobby/lista/convites/prontidão | 028 | Tipos de lobby, exclusividade personagem, readiness e entrada/saída. |
| DEV-030 M4 P0 | Entrada tardia e reconexão | 028,029 | Estado completo sincronizado; morto não volta; sem duplicação de carga/XP. |
| DEV-031 M4 P0 | Migração de anfitrião (spike) | 030 | Snapshot, epoch, troca de autoridade e recuperação; medir perda e falhas. |
| DEV-032 M4 P1 | Voz/radio/texto/ping e expulsão | 029 | Comunicação contextual; expulsão anfitrião/votação conforme lobby. |
| DEV-033 M4 P1 | Colisão anti-bloqueio e fogo amigo | 028 | Sem travar aliados em passagem; toggle validado antes da sessão. |
| DEV-034 M5 P1 | Acessórios, proteção e dispositivos | 010,025,028 | Compatibilidade, instalação sala limpa, consumo/ativação e efeitos validados. |
| DEV-035 M5 P1 | Menu, HUD, inventário, habilidade, mapa | 024,026,029 | Layout industrial original, HUD personalizável, nenhuma informação proibida pelo design. |
| DEV-036 M5 P1 | Pipeline artístico e manifesto | 002 | Asset provisório/final, pivôs, materiais, licenças e validação. |
| DEV-037 M5 P1 | Armas/anim. selecionadas para slice | 036,006 | Conceito aprovado, rig/recarga própria, LOD/otimização e inspeção. |
| DEV-038 M5 P1 | Personagens e criaturas selecionados | 036,016,025 | Silhuetas reconhecíveis, corpo FPS, animação e impacto localizado. |
| DEV-039 M5 P1 | Uma instalação visual representativa | 020,036 | Módulos com PBR, luz/clima, layout validado e coerência arquitetônica. |
| DEV-040 M5 P1 | Áudio espacial e trilha original | 009,039 | Oclusão/reverb, som por arma/tipo, música não revela sorteios. |
| DEV-041 M5 P1 | Escalabilidade de hordas e gráficos | 013,028,039 | Mede CPU/GPU/rede, fila não descarta; define hardware-alvo. |
| DEV-042 M6 P2 | Catálogo 10 personagens | 025,026,038 | 6 básicos/4 unlock, item único inicial, conjunto individual validado. |
| DEV-043 M6 P2 | Catálogo 30+ armas | 034,037 | Múltiplos modelos, D1–D3, sem deterioração/crafting, cada asset integrado. |
| DEV-044 M6 P2 | Catálogo 15+ infectados | 016,038 | Tipos individualizados, aparência fixa e R natural. |
| DEV-045 M6 P2 | Catálogo 8+ chefes | 017,044 | Mecânicas/fases, recompensas, múltiplos coexistentes. |
| DEV-046 M6 P2 | Coleção 6+ mapas | 039,020 | Temas, interiores/exteriores, verticalidade, seeds e spawns válidos. |
| DEV-047 M6 P2 | Perfil offline e sincronização | 003,028 | Save versionado, sem XP/moeda permanente, mescla idempotente. |
| DEV-048 M6 P2 | Conquistas e desbloqueios | 047 | Condições, Steam keys, cosméticos, personagem/mapa unlock; sete narrativas pendentes. |
| DEV-049 M6 P2 | Bestiário, arsenal, histórico, perfil | 047,035 | Descobertas e estatísticas persistem sem poder de combate. |
| DEV-050 M6 P2 | Rankings e validação de integridade | 047,028 | Categorias equivalentes, custom separado; não apresentar dados não verificáveis como certificados. |
| DEV-051 M6 P2 | Framework de objetivos/modos/capítulos | 021,029 | Contrato genérico, sem história ou missão específica; conteúdo aguarda design. |
| DEV-052 FUT | História, narrativa, operações e campanha | Decisão futura | Fora da baseline; somente iniciar após aprovação de universo e missões. |
| DEV-053 M7 P3 | Tutorial interativo e instruções opcionais | 035 | Ensina loop e controles sem campo de treinamento. |
| DEV-054 M7 P3 | Localização e acessibilidade | 035,040 | PT-BR/EN, legendas, daltonismo, FOV, controles e efeitos ajustáveis. |
| DEV-055 M7 P3 | Integração Steam progressiva | 029,047 | Lobby, convites, conquistas/cloud; validar recursos e direitos aplicáveis. |
| DEV-056 M7 P3 | Certificação de assets/licenças | 036,042–046 | Manifesto completo, sem conteúdo protegido sem autorização. |
| DEV-057 M7 P3 | Regressão/stress/security | 028,041,047 | Testes de fronteiras, maior carga, integridade, erros e estabilidade. |
| DEV-058 M8 P3 | Build demo, Steam e tutorial | 053–057 | Um mapa horda, personagens selecionados sem colisão de elenco, solo/coop. |
| DEV-059 M9 P3 | Checklist 1.0 | Todos necessários | Todo conteúdo aprovado, história/missões quando definidas, performance e preço/hardware validados. |
| DEV-060 FUT | Expansões, mods e editor | 059 | Planejamento posterior, compatibilidade com jogo base e propriedade. |

A dependência 003–027 em DEV-028 indica integração completa ao longo do marco; a preparação da autoridade começa em DEV-003 e testes de replicação mínimos devem ocorrer antes de M4, não apenas ao final. DEV-031 é prova de risco prioritária; se inviável, reportar decisão necessária, não prometer migração silenciosamente. Os marcos podem ser subdivididos sem alterar a ordem de validação fundamental.

## 6.3 Matriz de testes críticos

| Caso | Esperado |
|---|---|
| T-01 D1 x R2 repetido | Nenhum dano funcional ou stagger; efeito audiovisual apenas. |
| T-02 D2 x R2 comum | Neutralização em acerto eficaz. |
| T-03 Cancela recarga após descarte | Munição antiga permanece perdida, sem nova carga indevida. |
| T-04 Seis slots cheios e arma ativa | Pesquisa permitida, resultado mantido no ambiente, sem stack/duplicação. |
| T-05 Dois jogadores pegam item | Apenas uma transação aceita; item não duplica. |
| T-06 Pesquisar durante entrada de inimigo | Cancelamento sem custo/gratuidade consumida se não commitou. |
| T-07 Alterar tipo de sala | Mesmo conjunto global de loot, nenhuma categoria garantida. |
| T-08 Mesma carta, XP diferente | Tipo/resistência invariantes, quantidade pela coluna. |
| T-09 Rodada diferente, mesmo contexto | Nenhuma variável de ameaça depende do número da rodada. |
| T-10 Zero sorteios com inimigos | Intervalo e nova rodada sem spawn artificial. |
| T-11 Último vivo com fila | Não conclui rodada; mutação só quando realmente último. |
| T-12 Setor aberto e reaberto | Um encontro inicial, contagem atual incrementada uma vez. |
| T-13 Vários chefes e limite técnico | Fila preservada, todos necessários à transição. |
| T-14 Equipe de 1 versus 6 | Spawns legais ajustados; tipos e R não escalam pelo tamanho. |
| T-15 Reconectar jogador morto | Espectador, sem nova carga/XP. |
| T-16 Migração com pesquisa em andamento | Estado confirmado preservado, sem débito/item duplo. |
| T-17 Perfil offline sincronizado duas vezes | Sem duplicação de stats/conquistas; incursão não retomável. |
| T-18 Desbloqueio e party de seis iniciantes | Seis personagens básicos disponíveis, sem duplicar. |
| T-19 Revive sem medicamento | Rejeitado; com recurso, uma unidade consumida. |
| T-20 Ambiente/clima | Nenhum dano direto ao jogador e nenhuma IA de criatura lesa outro infectado. |
| T-21 Seeds variadas | Caminhos obrigatórios acessíveis; sem sobreposição ou dependência circular. |
| T-22 HUD | Munição e rodada, sem quantidade de inimigos; PT-BR/EN e ajustes verificados. |
| T-23 Partida com host sob estresse | Meta de desempenho medida; capacidade técnica mantém fila. |
| T-24 Áudio de chefe sorteado mas não surgido | Não revela evento antecipadamente. |
| T-25 Dificuldade | Baralho/recursos iniciais distintos, resistência natural inalterada. |

## 6.4 Definition of Done por tarefa

- ID de requisito, objetivo, escopo e dependências identificados; mudança pequena, reversível e compatível com baseline.
- Código/dados/asset presentes e versionados; sem credenciais, referências quebradas ou dependências sem licença.
- Critérios de aceite executados ou explicitamente não executados com justificativa. Relatar falhas honestamente, não afirmar aprovação ausente.
- Regressões nos sistemas envolvidos e comportamento solo/coop avaliados conforme escopo.
- Atualizar GDD/TDD/backlog apenas quando decisão formal muda; parâmetros ficam no registro de tuning. Manter changelog e evidências.
- Idealizador aprova os marcos criativos/qualidade. Não incluir história por iniciativa da implementação.

## 6.5 Riscos e gates

| Risco | Mitigação / decisão necessária |
|---|---|
| Escopo AAA com produção assistida por IA | Vertical slice, catálogo incremental, aceitar orçamento por asset após benchmark, evitar produção massiva antes de validar gameplay. |
| Hordas caóticas e derrota por azar | Preservar risco aprovado; impedir travamento técnico, fornecer alternativas de vulnerabilidade sem reroll protetor. Medir experiência. |
| Migração/listen server | Spike cedo, snapshots/epoch, validação de integridade, informar limitações. |
| Rankings manipuláveis | Separar resultados não verificáveis, validar estratégia confiável e custos; não prometer anticheat completo com host. |
| Mapa procedural inacessível | Validação de grafo/geometria, fallback e telemetria de seeds. |
| Conflitos de licença de assets/IA | Manifesto e revisão antes de qualquer publicação. |
| Desempenho horda/clima/física | Profiling e escala de qualidade, filas sem descartar inimigos; hardware alvo TBD. |
| Custos publicação e serviços | Meta de protótipo sem gasto adicional; confirmar taxas, licenças, ferramentas, armazenamento e serviços antes de contratar/publicar. |
| Conteúdo narrativo inexistente | Missões/campanha e 7 conquistas reservadas não são prontas; aguardar decisões sem bloquear protótipo Horda. |
| Demo com 6 jogadores e elenco reduzido | Proposta de 6 personagens básicos ou limite menor aprovado; não violar unicidade. |

## 6.6 Prompt de handoff recomendado

Leia README e os sete documentos, faça DEV-001 e informe: estado real de cada sistema, versão/estrutura/repositório, assets aprovados e suas revisões, divergências com a baseline, testes existentes e proposta de próximos tickets. Não recomece o projeto. Não implemente história ou missões específicas. Mantenha o diretor V2.1: rodada apenas registro; XP altera quantidade da carta, não tipo/resistência; sorteios iniciais e eventos de descoberta/pesquisa/mutação; nenhuma proteção artificial de balanceamento; todos os inimigos devem morrer. Use tarefas pequenas com critérios de aceite. Nenhum parâmetro experimental é imutável.
