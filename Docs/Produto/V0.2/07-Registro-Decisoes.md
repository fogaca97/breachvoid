# 7. Registro de decisões, precedência e pendências

## 7.1 Baseline

Referência: GDD-Projeto-Jogo-V0.1.docx, datado de 27/12/2026 (15 páginas; revisão 0 consultada), e decisões posteriores registradas no chat. Esta revisão é uma consolidação nova, não alteração do arquivo original. A baseline V0.1 diferenciava definido, proposta V0 e em aberto. Nesta revisão, [A] aprovado, [D] delegado, [P] proposta e [F] futuro/pendente têm significado descrito no README. As escolhas mais recentes prevalecem apenas nos temas conflitantes.

## 7.2 Rastreabilidade das rodadas

| Rodada | Síntese preservada | Seções |
|---|---|---|
| 1 — Direção criativa | Terror/ação, combate pesado, exploração/objetivos/chefes/evacuação, perda de sessão, sem poder permanente, 1–6, duração variável, infecção biológica, premium com expansões. Classes substituídas por personagens. | 1.1–1.2, 1.9, 1.13–1.15 |
| 2 — Gameplay | Pesquisa grátis + extras crescentes; saldo individual; XP separado; baralho global e sala limpa delegados; rodadas, mutação, dano sem efeito, munição, recarga, inventário, XP individual, vida/medicamento/barricadas, três modos. | 1.4–1.10 |
| 3 — Personagens | Personagens únicos, seis níveis, habilidade exclusiva, combinações diversas, ciclos, XP de eliminações/itens, desbloqueáveis, ativas/passivas, histórias futuras. Ajuste posterior: 6 básicos + 4 unlock, item único simples. | 1.9, 5.1 |
| 4 — Armas | 30+, variações, D1–3, acessórios delegados, armas prontas sem desgaste, 6+1, não empilhar, drop físico, automação, sem crafting, iluminação integrada e pesquisa genérica. | 1.4–1.6, 5.2–5.3 |
| 5 — Criaturas | 15+ tipos, aparência fixa e percepção própria, portas destrutíveis, 8+ chefes, sem dano entre inimigos/ambiental, sem loot de cadáveres, bestiário. Diretor alterado por 5.1/2.1. | 1.7–1.8, 5.4–5.5 |
| 5.1 e ajuste posterior | Baralhos/eventos, múltiplos sorteios por spawn, rodada não escala, eventos iniciais, sem proteção de balanceamento, XP só quantidade da carta, número da rodada no HUD. | 1.7, 2.5 |
| 6 — Mapas | 6+, temas variados, interiores/exteriores, geração modular, seed, gates, salas secretas, retorno livre, spawns dinâmicos, mapa progressivo, sistemas delegados. | 1.11, 2.7, 3.5, 5.6 |
| 7 — Missões | Adiada explicitamente; modos e framework mantidos, sem conteúdo de missão. | 1.2, 2.2, DEV-051/052 |
| 8 — História | Adiada explicitamente; nenhuma narração/organização/cronologia definida. | README, 1.1, DEV-052 |
| 9 — Multiplayer | Host jogador, lobbies/lista, entrada/reconexão/migração, fogo amigo configurado, colisão, voz, pings, arraste/revive, loot livre, spawns por equipe, sem bots, solo pausa, sem save, dados e convites. | 1.12, 2.9 |
| 10 — Permanência | Nível sem XP/moeda, só conquistas, 75, segredos, sem maestria/desafios/passe/loja, bestiário, histórico e rankings. | 1.13, 5.7 |
| 11 — UI | HUD contextual, HP/munição/rodada, mira, inventário, mapa manual, UX, conforto, EN/PT-BR. | 1.14, 3.2 |
| 12 — Arte/áudio | Realismo AAA, PBR, iluminação/sombras, clima, horário, física, animação cancelável, gore, áudio espacial, silêncio, voz EN, 60 FPS escalável. | 3; 4 |
| 13 — Lançamento | Demo pública, mapa horda, desbloqueio de mapas, modos iniciais, tutorial sem treino, presets, três dificuldades, sem seed challenge, Steam, edição única, expansões e atualizações. | 1.15, 6.1 |
| 14 — Arquitetura | UE5 C++/BP, componentes, dados, GAS, autoridade, IA, rede, offline, assets licenciados/IA, protótipo visual depois, LFS, testes, build e ferramentas. | 2; 6 |

## 7.3 Divergências resolvidas

| Tema | Baseline atual / razão |
|---|---|
| Classes fixas vs personagens | Personagem individual selecionável, especialização embutida. Sem seleção de classe; 10, seis básicos e quatro desbloqueáveis. Decisão posterior explícita. |
| Equipamento inicial abundante | Um item simples por personagem; apenas pistola básica, corpo a corpo ou medicamento, sem arma avançada; lanterna universal não ocupa item. |
| Hordas sem rodadas vs rodadas | Rodadas em tempo real mantidas; número serve para sobrevivência/limites de pesquisa, não dificuldade. |
| Quantidade fixa crescente / orçamento | Removidos como regra de desenho. Cartas e eventos iniciais imprevisíveis; fila/limites exclusivamente técnicos. Múltiplos chefes, sem teto artificial de rodada. |
| XP influencia tipo de ameaça | Não. A última decisão determina somente quantidades por coluna de carta. Dificuldade selecionada pode escolher baralho próprio. |
| Eventos dinâmicos durante horda | Sem sorteio arbitrário do diretor durante combate. Setor/pesquisa/mutação preservados como mecânicas independentes prévias; inimigos entram na rodada corrente. |
| Inimigos resistentes persistentes | Não: todos devem morrer, incluindo descobertas. |
| XP compartilhado/suporte | Não: só responsável pela eliminação e item de XP; suporte não dá XP por si. |
| Dano insuficiente com stagger | Revogado: audiovisual apenas; vulnerabilidades explicitamente elegíveis são exceção. |
| Raridade por tier visual | Não: probabilidade interna, sem rótulo de raridade. D1-D3 continua informação funcional na ficha. |
| Peso/stack/crafting | Não; 6 slots fixos + exclusivo de arma, cada item um espaço, sem empilhamento/crafting. Instalar acessório pronto não é fabricar. |
| Arma especial depende de peça antes de funcionar | Revogado pelo critério posterior de armas encontradas sempre prontas; reposição limitada é permitida. |
| Contaminação ambiental, fogo elétrico | Não são perigo letal; somente inimigos causam dano (fogo amigo opcional é interação entre jogadores). Clima/energia alteram percepção e acesso. |
| Todos personagens liberados vs unlock | Seis básicos e quatro desbloqueáveis por conjuntos; escolhas laterais, sem superioridade permanente. |
| XP permanente vs nível de perfil | Nível baseado em conquistas é proposta coerente; XP e moeda permanentes ausentes. |
| Seed/custom vs apenas presets | Seed para reproduzir layout mantida; sem modo competitivo de desafio por seed; Horda usa presets, custom de outros modos só quando definido. Rankings separados quando custom estiver disponível. |
| 3 personagens na demo vs coop 6 sem repetir | Proposta corrigida: seis básicos na demo se admitir seis jogadores; alternativa reduzir capacidade depende de aprovação. |
| Desconexão e save | Reconexão/migração de sessão viva permitidas; não salvar e continuar depois. |
| História e missões | Adiadas; preservar intenção de três modos 1.0, mas não criar enredo, campanha ou missões concretas agora. |

## 7.4 Questões ainda não fechadas

| Status | Assunto | Condição para fechamento |
|---|---|---|
| F | História/universo, motivações, organizações, biografias, cronologia e origem detalhada | Rodada narrativa futura. |
| F | Missões, objetivos concretos, capítulos, checkpoints, evacuação e duração da campanha | Após narrativa; framework genérico sem conteúdo agora. |
| P | Tempos de rodada/mutação, HP/condições/queda, dano de inimigos, valores de cura e armadura, stamina | Playtest do loop; registrar parâmetros. |
| P | Baralho de ameaças, sorteios encadeados, pesos/tamanhos/agenda, quantidade por carta e coluna, spawns por mapa/equipe | Horde Lab e sessões reais; invariantes imutáveis. |
| P | Custo/ganho de pontos, distribuição do loot, renovação e risco de pesquisa | Loot Simulator e testes solo/coop. |
| P | XP por tipo/item e níveis, ciclos depois de todas as habilidades, habilidades específicas | Testar ritmo e viabilidade de suporte. |
| P | Catálogos finais, nomes, aparências e atributos | Aprovação de conceitos e integração. |
| P | Condições de 68 conquistas conceituais e sete reservadas | Validar catálogo, narrativa futura e integrações Steam. |
| P | Regras de desconectado, chegada tardia, timeout, política de migração, slots de proteção | Testes de rede e aceitação. |
| F | Confiabilidade de rankings, integração Steam/cloud/licenciamento de expansões, crossplay | Provas técnicas e análise de viabilidade. |
| F | Hardware mínimo/recomendado, budget por asset, desempenho mensurado e requisitos de armazenamento | Vertical slice e beta. |
| F | Preço, taxas/custos de ferramentas/publicação, datas, classificação, conteúdo exato da demo, expansões | Avaliação perto de publicação. |
| F | Estado atual do código e arte existente | Auditoria DEV-001 antes de aplicar arquitetura. |

A documentação foi finalizada até o escopo de planejamento não narrativo efetivamente definido. Não é uma certificação de implementação, balanceamento, licença, performance, publicação ou conclusão do jogo. O registro impede que lacunas sejam ocultadas por uma aparência de documento finalizado.
