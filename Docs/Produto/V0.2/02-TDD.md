# 2. Technical Design Document — BREACH V0.2

## 2.1 Princípios de arquitetura

A UE5 será a engine; C++ implementa as regras autoritativas, máquinas de estado e serviços reutilizáveis; Blueprints configuram conteúdo, apresentação e extensões controladas. Esta é uma arquitetura delegada [D], não uma auditoria da implementação existente. Antes de mudar o projeto, inventariar classes, assets, versão e plugins atuais. Manter a versão estável já utilizada, se viável. Identificadores de classes são exemplos de contratos, não nomes obrigatórios de refatoração.

- Separar definição imutável (Data Assets/Data Tables) de estado mutável (instâncias e sessão).
- Uma única autoridade altera estado compartilhado: anfitrião em coop, processo local em solo.
- Comunicação entre sistemas por interfaces, eventos tipados e IDs estáveis; evitar referências circulares. Dependência de apresentação em direção à lógica, nunca o inverso.
- Data-driven: novos personagens, armas, cartas, criaturas e módulos não exigem reescrever sistemas centrais.
- Geradores independentes de RNG para mapa, decoração, loot e ameaças, com seeds derivadas e estado registrável. Não usar a rodada na fórmula de ameaça.
- Componentes e serviços no módulo principal inicialmente; separar módulos/plugins somente com necessidade demonstrada.
- Funcionalidade solo offline com sincronização posterior de dados compatíveis. Integrações externas isoladas por interfaces e adaptadores, com implementação local para testes.

## 2.2 Responsabilidades e fronteiras

| Sistema | Responsabilidade / Interfaces |
|---|---|
| Session/Core | Game mode, estado replicado, lifecycle, registro de jogadores, relógio, derrota, modos. Publica eventos de sessão e rodada. |
| Horde Director | Baralhos globais por dificuldade, scheduler, tickets, contagem viva/pendente, estado do último inimigo. Não escolhe classe de inimigo pelo XP. |
| World Generation | Grafo, módulo, conectores, seed, landmarks, gates, setores, registro de spawns, validação. |
| Room/Access | Estado de descoberta, ocupação por inimigos, energia, portas, barricadas; publica evento de descoberta uma vez. |
| Combat | Validar ação, hit e categoria de dano; aplicar contrato de resistência/vulnerabilidade, gastar munição, replicar resultado. |
| Equipment/Inventory | Instâncias, slots, ativo, descarte/pickup, acessórios, consumo, idempotência. |
| Loot/Economy | Transação pesquisa, baralho ponderado, limite por jogador/rodada, pontos, resultado no mundo. |
| Characters/Abilities | Definições de personagem, identidade única, habilidade inicial, GAS, progressão e árvore. |
| Survival | HP discreto, estados/condições, medicamento, reanimação e arraste. |
| Enemy/AI | Percepção, navegação, comportamento, ataques, vulnerabilidades/fases e morte. |
| Mission Framework | Interface de objetivo, dependências, condições de vitória/saída e capítulo, sem conteúdo narrativo nesta baseline. |
| Progression/Profile | Conquistas, nível não XP, desbloqueios, registros, ranking e persistência versionada. |
| Networking | Replicação, autenticação de sessão/identidade, lobby, conexão tardia, reconexão, migração e previsões permitidas. |
| Presentation | HUD, menus, áudio, animações e VFX orientados aos eventos confirmados. |

Referências de implantação UE5 a confirmar com protótipos: GameMode e GameState para fluxo; PlayerState para estado de identidade/XP; componentes de inventário, combate e sobrevivência; Ability System Component e atributos/tags para habilidades e condições; GameInstance/Subsystem para serviços locais, seleção e perfil. Estado de regras de jogo deve sobreviver à troca de pawn e ser serializável para migração. Não copiar layout de projeto de terceiros.

## 2.3 Modelo e contratos de dados

Todos os registros possuem ID estável, versão do esquema, chave de localização, referência de asset opcional e tags. Usar IDs de definição separados de GUID de instância. O registro de conteúdo evita IDs duplicados, caminhos inválidos, referências cíclicas ou conteúdo desconhecido pela build.

| Definição | Campos mínimos de jogo |
|---|---|
| CharacterDef | CharacterId, unlockedBy, initialItemId (exatamente um), uniqueInitialAbilityId, nodesByLevel[1..6], visual/audio set. |
| AbilityDef | AbilityId, activationType, prerequisites, effects, cooldown/charges, cancellationPolicy, gameplay tags, display key. |
| WeaponDef | WeaponId, category, damageTier, ammoCategory, loadCapacity, fireMode, handling, action durations, compatibleAttachmentTags, effects references. Valores são fictícios. |
| ItemDef | ItemId, type, use policy, effect/capacity, tags, spawn rarity weight, visuals. SlotCost sempre 1. |
| EnemyDef | EnemyId, resistanceTier, sensing/perception, navigation type, behavior config, hit/weakpoint definitions, reward, mutability, visual/audio. |
| BossDef | EnemyId, phase graph, weakpoint requirements, transitions, damage acceptance and defeat condition, reward. |
| ThreatCard | CardId, enemy/composition IDs, countByLevel[6] por componente, timing profile, extraDrawDirective, event list. Composição independente de XP. |
| ThreatDeck | DifficultyId, lista de instâncias/multiplicidades de carta, shuffle policy, cycle reset, draw-chain safety. |
| LootDeck | Entries com ItemId ou IncidentId, pesos e multiplicidades, regra de reconstituição por dificuldade/perigo, nenhuma restrição por função de sala. |
| ModuleDef | ModuleId, theme, bounds, portas/connectors, direction, clearance, navigation hints, room type, spawn candidates, secret/access tags, variation groups. |
| MapDef | MapId, module pool, topology rules, sector ranges, insert/exit rules, spawn budgets by player count, environment variants, unlock requirement. |
| DifficultyDef | ThreatDeckId, LootDeckId, resource/survival settings, allowed presets, no XP-to-type mapping. |
| AchievementDef | AchievementId, condition expression, valid modes/config, Steam key, secret clue, reward definition. |
| ProfileSave | SchemaVersion, AccountId, unlocked IDs, cosmetics, stats, last history, discovered docs/creatures/items, sync metadata, integrity status. |
| SessionSnapshot | SessionId, BuildId, content hash, map seed/hash + graph, entities, players, item instances, deck/RNG state, tickets, clock/round, gates, active objectives, migration epoch. |

Proposta de nomenclatura: CHR-, WPN-, ENM-, BOS-, ITM-, CARD-, MOD-, MAP-, ACH- para IDs de conteúdo; use IDs não localizados. Nomes de exibição são independentes e alteráveis. Tipos enumerados para D1–D3 / R1–R3, estados de ação, modo, câmera, status do jogador e tickets. Todos os valores de tuning residem em tabelas versionadas; não espalhar números mágicos.

## 2.4 Estado de sessão e autoridade

Estados: Created → Lobby → Loading → Running → Debrief → Ended. Running contém máquina da rodada e, se aplicável, estados de objetivo. Transições são idempotentes e replicadas; apenas iniciadas pela autoridade. Não reaproveitar sessão encerrada. IDs de ação com sequência por jogador e confirmação/rejeição evitam duplicação. Cliente envia intenção; servidor valida identidade, alcance, vida, recursos, fase e revisão do estado; cliente pode prever animação e movimento, nunca conceder loot, XP ou morte.

Eventos exemplares: PlayerJoined, PlayerReconnected, PlayerIncapacitated, PlayerDied, DamageResolved, EnemySpawnQueued, EnemySpawned, EnemyDefeated, SectorDiscovered, ResearchCompleted, LootDropped, ItemPickedUp, AbilityChosen, RoundStarted, RoundCompleted, ProfileAwarded. Eventos carregam SessionId, EventId, fonte, tick e payload mínimo. A apresentação reage a eventos, sem comandar a lógica. Efeitos cosméticos locais não afetam a replicação de regras.

## 2.5 Diretor de hordas: algoritmo de referência

Pseudocódigo agnóstico, não código já implementado.

```
startRound(context):
  assert previousRoundClosed
  snapshot = capture(levelThreatMax, eligibleSpawnIds, difficultyId)
  # roundNumber somente log, HUD e limite de pesquisas; não entra em seleção de ameaças
  plan = []
  for spawnId in snapshot.eligibleSpawnIds:
      drawQueue = initialDrawCount(spawnId)
      while drawQueue not empty:
          card = deck.draw()  # RNG de ameaças, não condicionado ao XP
          amounts = card.countByLevel[snapshot.levelThreatMax]
          plan.append(resolve(card, amounts, spawnId))
          drawQueue += card.extraDrawDirective
          assert technicalChainBound()
  publishPlanInternally(plan)
  enqueueEverySpawnTicket(plan)
  executeScheduledEvents(plan)

onRoundTick():
  consumeEligibleTicketsWithinTechnicalCapacity()
  evaluateLastEnemyMutation()
  if noAliveEnemies AND noPendingTickets AND noScheduledThreatEvents
     AND noDiscoveryTransactionInFlight:
       beginShortAutomaticIntermission()

onNewSectorDiscovered(sector):
  if sector.firstDiscovery:
      markDiscoveredOnce()
      revealEncounterUsingDedicatedRNG()
      addTicketsToCurrentRound()
      registerFutureEligibleSpawns(sector)

onResearchEncounter(result):
  addTicketsToCurrentRound(result)
```

**Invariantes:** nenhum tipo de inimigo depende do XP. A definição da carta escolhida é a mesma em todas as seis colunas. Dificuldade selecionada pode escolher baralho diferente, mas não altera resistência natural. Spawn e distribuição podem mudar com quantidade de jogadores e setores; rodada e saúde não são entradas. O plano tem hash e estado serializáveis. O limite técnico de encadeamento deve impedir laço infinito mantendo os tickets já determinados; reportar ocorrência e ajustar definição de cartas, nunca reroll para proteger equipe.

O baralho híbrido usa, como implementação inicial [P], embaralhamento de instâncias e pilha de descarte; quando esgotado, reembaralhar conforme política. Cartas de evento podem incluir silêncio, ativação extra, grupo misto, chefe, sorteio adicional e liberação em grupos. Eventos não programados na rodada são limitados a mecanismos aprovados (descoberta, pesquisa, mutação), e não ao diretor decidindo melhorar/piorar a situação. A fila de entradas permanece até execução ou derrota da sessão; spawn inválido deve usar outro ponto legal conforme regra técnica ou marcar erro e recuperar, sem eliminar ameaça silenciosamente.

### Contrato de nível e pontos de spawn

Capturar maior nível efetivo dos jogadores elegíveis, inicialmente proposta de coluna máxima 6 após completar primeiro ciclo. Usar nível de ameaça monotônico individual dentro da sessão para evitar reset artificial; desconexão e migração não reiniciam XP. Na rodada atual, nenhuma alteração posterior reescreve cartas. O mapa disponibiliza conjunto de pontos candidatos; seleção da quantidade de pontos pela equipe fica em configuração por mapa e setores, nunca cria posições inexistentes. Composição não muda por número de jogadores além da quantidade de sorteios. Dificuldades distintas alteram baralho escolhido e recursos.

### Casos críticos

- Zero inimigos no sorteio: intervalo normal, sem adicionar inimigos artificiais.
- Último inimigo morto enquanto existem tickets: não transicionar.
- Spawn candidato inacessível: log, remapeamento legal, reavaliação; nunca duplicar ou descartar em silêncio.
- Desconexão durante entrada: preservar estado e tickets.
- Mudança de XP de 5 para 6 durante combate: efeito somente no novo sorteio.
- Setor aberto durante intervalo: cancelar fechamento de rodada até resolver encontro, ou aplicar uma regra equivalente transacional testada.
- Mutações: fase e resistência configuradas por tipo, tempo mensurado enquanto condição verdadeira; não transição de carta ou dificuldade.

## 2.6 Combate, inventário e interações transacionais

Fluxo de disparo/jogada: validar jogador operacional, instância equipada e estado da ação; consumir carga/munição exatamente uma vez, simular acerto autoritativo; classificar alvo/fogo amigo; decidir eficácia antes de aplicar efeitos funcionais; publicar resultado e atribuição de eliminação. Chefes usam weakpoint/phase resolver. Dano insuficiente jamais gera stun mecânico, dano cumulativo ou dano invisível que altere vida. Hitmarker e efeitos físicos são apresentação.

Recarga possui marcos: Begin, OldMagazineRemoved, NewMagazineInserted, Ready. Em OldMagazineRemoved, perder saldo do carregador. Em NewMagazineInserted, consumir fonte de munição válida e assentar nova carga. Cancelamento registra estado intermediário; próxima ação usa carga real, sem duplicação. Representar munição em unidade de inventário e contadores da arma; definir conversão de caixas/cargas no protótipo. Nenhuma simulação real de armas é necessária.

Inventário é lista fixa com ativo separado. Operações Equip, Swap, Drop, Pickup, Consume, Attach, Detach têm validação atomizada e revisão de instância. Pickup concorrente: o primeiro commit válido vence, demais recebem rejeição e estado atual. Drop cria uma única instância no mundo com ID preservado; morte descarrega todos os itens uma vez. Ao vestir proteção, validar política de slot (pendente). Uma instância não pode existir simultaneamente no chão e em múltiplos inventários.

Pesquisa: reservar interação, não carta; checar room occupancy, jogador e saldo; no commit verificar novamente, consumir oportunidade/custo, sortear, criar resultado. Servidor mantém mapa de pesquisas por PlayerId e rodada atual. Uso de item de XP registra consumo e incremento uma vez. Reanimação: validar alvo incapacitado, recurso e distância; compromisso do medicamento no marco de recuperação; cancelar antes deixa recurso intacto. Arraste não causa dano e respeita regras de colisão. Fogo amigo é configuração imutável da sessão (salvo futuro modo custom explícito).

## 2.7 Geração procedural e acessibilidade do mundo

Pipeline:
1. Definir MapDef, seed e configuração do modo.
2. Derivar RNG de grafo/decoração/spawns/objetivos independentemente.
3. Criar grafo de setores com inserção, nós obrigatórios, opcionais, conectores e conexões alternativas.
4. Instanciar módulos por regras de compatibilidade e espaço; usar geometria pré-produzida, sem colisões/sobreposição.
5. Aplicar variações internas permitidas sem bloquear portas, navegação ou interação.
6. Posicionar spawns legais, pontos de interação, gates e condições; instanciar entrada/saída se aplicável.
7. Validar acessibilidade por grafo com chave/energia/objetivo; a chave não fica atrás de sua própria porta, não depende de personagem exclusivo e nenhum elevador essencial fica sem rota de acesso viável.
8. Construir navegação e testar caminhos de jogador, infectado regular e criaturas especiais.
9. Publicar seed, versão e hash; distribuir descriptor de layout autoritativo. Clientes não inventam layout a partir de seed própria.

Se geração falhar, tentar novas configurações determinísticas usando sub-seed/contador de tentativa; limite técnico configurável e fallback para layout manual válido de mesmo mapa, identificado no relatório de dev. Não iniciar sessão com mapa inválido. Seed reproduz layout somente para mesma versão/configuração; não garante mesma partida, pois loot, escolhas e estado variam. Guardar gerações em ferramentas internas.

Setor tem estado Locked/Unlocked/Discovered, acesso e ocupação diferenciados. Uma porta aberta pode ser fechada; desbloqueio não retrocede. Módulos de ventilação têm links de navegação exclusivos de tipos permitidos, não para jogadores. Destruição física autoritativa atualiza o estado de colisão/nav apenas quando necessário. Ambientes/clima alteram renderização e percepção, não dano direto.

## 2.8 IA, entidades e desempenho

Usar Behavior Trees/StateTree conforme perfil de criatura, com componentes de percepção, navegação e ataque e tarefas comuns. Estados-base: Idle/Wander, Investigate, Pursue, Attack, Recover, Dead; especializações para grupo, destruição de porta, passagem técnica, sensor alternativo, fases e mutação. Detecção por visão/audição e outros sentidos configurados, sem conhecimento perfeito da posição do jogador. Ao perder alvo, investigar última informação válida. Não usar stagger em hit insuficiente.

NavMesh dinâmico/links especializados onde necessário; alterações de portas devem invalidar rotas localmente em vez de reconstruir indiscriminadamente. Usar relevância espacial, frequência de atualização por distância/ameaça, pools quando seguros, orçamento de pathfinding, otimizações de animação e replicação. A redução de frequência não deve alterar resultados lógicos injustamente. Atacar/destruir portas exige autorização por tipo. Corpo morto é separado do estado vivo para contagem de horda; cadáver não tem loot. Destruição de cadáver e decalques não pode remover entidades vivas.

**Meta de desempenho [A]:** referência 60 FPS e suporte a taxas maiores. Sem hardware/benchmark definido, não é possível garantir. Orçamento de frame de 16,67 ms é referência matemática; medir CPU game thread, render thread, GPU, memória, tráfego e picos, separando anfitrião de cliente. Limite simultâneo deve preservar fila. Testar em escala de seis jogadores, múltiplos chefes, mapa extenso, clima/partículas e cadáveres. Ferramentas expõem métricas para desenvolvimento, jamais contador de horda ao jogador.

## 2.9 Multiplayer, reconexão e migração

Modelo listen server com validação no anfitrião. Replicar estados relevantes e usar RPCs tipadas para intenções; minimizar tráfego e priorizar estado de combate e itens, não efeitos cosméticos. Interpolação/predição local conforme necessidade. Identidade Steam e IDs locais são abstraídos para eventual crossplay; não prometer suporte a outra plataforma.

### Conexão

Lobby contém BuildId, MapId, ModeId, DifficultyId, host, visibilidade, capacidade, readiness, personagens reservados e entitlements. Entrada tardia verifica versão, contexto, espaço, personagem disponível e posse de desbloqueio. Spawn do novo personagem em posição legal proposta, sem equipamento de recuperação artificial. Sincronizar descriptor do layout, estado de portas/energia, tickets/diretor, itens e inimigos relevantes, perfil da sessão e relógio. Reservar identidade durante desconexão; restaurar estado anterior. Proibir a mesma pessoa obter item/XP novamente por reentrada. Jogador morto permanece espectador.

### Migração de anfitrião (risco crítico)

Desenho proposto, a validar com prova de conceito, não garantia de funcionalidade nativa. Replicar snapshots compactos do estado de sessão em intervalos e nos marcos transacionais para candidatos autorizados. Na falha, eleger anfitrião elegível da mesma versão, congelar/reconciliar último snapshot confirmado, aumentar epoch, reconstruir sessão, restaurar mapa e entidades e reconectar clientes. Deduplicar eventos/ações pelo epoch/sequence. Não permitir dois hosts concorrentes. Snapshot é temporário, exclusivamente para migração da sessão ativa, não um save de incursão. Definir perda tolerada e política de fallback: se não for recuperável, comunicar encerramento sem duplicar recompensas; meta é minimizar falha e não mascará-la.

### Integridade e rankings

Listen server e solo offline não fornecem confiança forte equivalente a autoridade independente. Assinaturas/checksums locais podem detectar corrupção/acidentes, não garantir anti-cheat contra anfitrião manipulado. Proposta: marcar sessões oficiais, personalizadas e não verificadas; validar formato, configuração, versão, eventos e impossibilidades; submissão idempotente de resultados. Não publicar ranking global como verificável sem estratégia validada; definir qual resultado offline pode sincronizar. Usar Steam ou serviço autorizado somente se suportar requisitos e orçamento. Sem serviços pagos obrigatórios no protótipo.

## 2.10 Persistência, integração e localização

Perfil local versionado com escrita atômica (temp + replace), backup rotativo, migrações e recuperação de corrupção. Guardar apenas perfil, conquistas, desbloqueios, cosméticos, estatísticas, descobertas e configurações. Não guardar inventário/XP de sessão para continuar depois. Dados de perfil offline mesclados com regras idempotentes: união de conquistas por ID, desbloqueios derivados, registros de sessão por UUID, contadores reconstruídos ou agregados por evento único; não somar a mesma partida duas vezes. Conflito de save comunicado quando necessário. Verificar disponibilidade de APIs Steam, Steam Cloud, lobbies/conquistas/rankings, códigos de convite e direitos de conteúdo antes de compromisso; adaptadores substituíveis.

Localização por chaves; strings em recursos editáveis EN e PT-BR, plurais, formatos locais, legendas com identificação de falante, suporte a caracteres acentuados. Nunca embutir texto de UI em textura quando precisa traduzir. Dublagem EN, legendas EN/PT-BR. Expandir idioma sem recompilar a lógica.

## 2.11 Desenvolvimento, repositório e ferramentas

Estrutura lógica proposta: Source/Breach/{Core,Combat,Characters,Abilities,Inventory,Survival,Enemies,HordeDirector,WorldGeneration,Loot,Missions,Progression,Multiplayer,Persistence,UI}; Content/Breach/{Characters,Weapons,Creatures,Environments,Animations,Materials,Audio,Effects,Data,UI}; Config, Docs, Tests, Tools e Scripts. Preservar caminhos existentes quando compatíveis. Arquivos binários grandes em Git LFS; proteger credenciais, cache/build, Intermediate/Saved e artefatos gerados com regras de exclusão. Verificar limites de armazenamento e disponibilidade do LFS; orçamento inicial zero é meta, não garantia de custo final.

Ferramentas internas: Horde Lab (sorteio/cadeia e comparação de invariantes), Map Lab (seed e conectividade), Combat Lab (matriz D/R e cancelamento), Loot Simulator (distribuição/custos/concorrência), AI Inspector (estados/sensores), Network Inspector (latência, reconexão/migração), Asset Validator (IDs, colisão, materiais/licenças), Performance Monitor (frame, memória, entidades). Não criar todas antes do gameplay; implementar uma versão mínima conforme necessidade.

Scripts de build versionados, tags/revisões identificáveis, log por categoria e contexto, captura de falha e logs locais sem segredos. Pipeline: validar conteúdo → compilar → testes automatizados → smoke test → build de distribuição interna → evidência de versão. Provas de testes podem ser desabilitadas por usuário em tarefa individual, mas não declarar aceite sem testes ou validação.

## 2.12 Registro de parâmetros e validação

Todos os números de balanceamento, durações, pesos, níveis, quantidade simultânea, memória, limites de textura e metas de latência estão em registros separados de configuração; catálogo contém hipóteses iniciais. Critérios unitários: invariantes do diretor, D/R, inventário, economia, XP, gates, dados. Integração: duas ou mais instâncias, concorrência de pickup e revives, migração, geração de muitas seeds, eventos de horda e perfil. Validação manual: experiência, ritmo, resposta de animação/áudio, UI, legibilidade, acessibilidade, fidelidade 3D, stress multiplayer. Nenhuma tarefa entra como done sem evidência ou justificativa de teste não executado.
