# 1. Game Design Document — BREACH V0.2

## 1.1 Visão e escopo

BREACH é um FPS cooperativo premium de sobrevivência, ação e terror, para 1 a 6 jogadores. O combate é letal, lento, pesado e realista na apresentação; as regras são deliberadamente discretas e legíveis. Exploração modular, sorteios globais de equipamentos, hordas imprevisíveis e evolução temporária dos personagens formam a experiência principal. O jogador mantém controle sobre suas ações, mas não sobre as oportunidades e ameaças que encontrará.

| Produto | Definição [A] |
|---|---|
| Plataforma | PC, distribuição inicial exclusiva Steam; Unreal Engine 5. |
| Público e estilo | Ação/terror equilibrados, realismo visual próximo de AAA, violência intensa de ficção. |
| Partida | Solo ou cooperativa para até seis; tempo variável; sem salvamento de incursões. |
| Conteúdo 1.0 | 10 personagens (6 básicos + 4 desbloqueáveis), 30+ armas, 15+ tipos de infectados, 8+ chefes, 6+ mapas, 75 conquistas. |
| Modos planejados | Horda infinita, missões de operações e campanha em capítulos; todos os modos disponíveis de início. |
| Progressão | Seis níveis por ciclo durante a partida; perfil sem XP ou moeda permanentes; desbloqueios por conquistas. |
| Comercialização | Edição padrão paga; demo gratuita solo/coop; expansões futuras; sem loja, passe, pay-to-win ou conteúdo temporário exclusivo. |
| Localização | Interface e legendas EN e PT-BR; dublagem inglesa. |
| Narrativa | Origem biológica dos infectados; história, universo detalhado e missões narrativas não definidos nesta revisão. |

### Pilares e limites

- Combate letal sem esponjas de bala: acertos eficazes eliminam ameaças comuns; dano insuficiente não acumula.
- Incerteza sem perda de agência: mapa, itens, cartas e encontros são aleatórios; mira, posição, escolha e execução pertencem ao jogador.
- Recompensa pela exploração: abrir setores é escolher novas oportunidades e novos riscos.
- Cooperação sem classes obrigatórias: personagens individuais, especializações, resgates e compartilhamento físico.
- Dificuldade emergente: rodada não é escala de poder; quantidade vem do XP e das cartas, composição da aleatoriedade.
- Rejogabilidade sem grind: todos começam cada incursão com apenas um item; nenhum bônus de poder permanente.
- Identidade própria: referências de gênero não autorizam reproduzir mapas, interface, assets, personagens, nomes distintivos ou áudio de outros jogos.

## 1.2 Modos e ciclo de jogo

| ID | Regra |
|---|---|
| MOD-01 [A] | Horda infinita: sobreviver ao máximo de rodadas, começando do zero; derrota após fim da equipe. Sem ondas de turnos. |
| MOD-02 [A] | Operações: exploração, objetivos, encontros especiais/chefes e evacuação; conteúdo específico será definido posteriormente. |
| MOD-03 [A] | Campanha em capítulos para 1–6 jogadores, com variações de inimigos, equipamento e organização ambiental. Duração, história, checkpoints e estrutura de missões ficam pendentes. |
| MOD-04 [A] | Três dificuldades com configurações próprias de baralhos, disponibilidade de recursos e sobrevivência; resistência natural não muda. |
| MOD-05 [A] | Partidas Horda usam presets, sem editor de parâmetros do modo. Não há modo de desafio por seed. |
| MOD-06 [D/P] | Seeds são reproduzíveis para geração e uso em sessões personalizadas permitidas; não alterar arbitrariamente os presets Horda. Regras exatas de sessões customizadas de outros modos serão especificadas quando esses modos forem definidos. |

Fluxo de uma incursão: selecionar modo, mapa, dificuldade e personagem; confirmar o lobby; gerar mapa, baralhos e estado inicial; inserir jogadores com item único; descobrir salas; pesquisar, combater, coletar, evoluir e cooperar em tempo real; sobreviver às rodadas ou cumprir objetivos conforme o modo; evacuar quando aplicável ou morrer; exibir relatório final; persistir apenas conquistas, desbloqueios, coleções e registros autorizados.

**Não há turnos de ações.** As rodadas são ciclos do diretor, não pausas de gameplay. A exploração e as pesquisas podem ocorrer durante a rodada se a sala estiver livre. Um intervalo curto automático ocorre depois da eliminação completa. A duração não é fixa; o protótipo pode ter sessões-alvo de 10–15 minutos somente para validar o loop.

## 1.3 Movimento e interação

| ID | Regra |
|---|---|
| MOV-01 [A] | FPS com braços, equipamento e pernas visíveis. Movimento com sensação de massa e transições realistas, sem mobilidade arcade. |
| MOV-02 [P] | Caminhar, correr, agachar, pular pequenos obstáculos, mirar e alternar equipamentos. Velocidades, aceleração, stamina e penalidades físicas são parâmetros de playtest, não números aprovados. |
| MOV-03 [A] | Animações canceláveis livremente. Cancelar não desfaz estados já efetivados (munição descartada, item aplicado, porta já aberta). |
| MOV-04 [A] | Colisão entre jogadores com solução anti-bloqueio; exploração separada sem limite artificial de distância. |
| MOV-05 [P] | Interagir por comando contextual, aproximação e validação de alcance/estado. Cancelamento e concorrência devem ser consistentes. |
| MOV-06 [A] | Lanterna pessoal integrada para todos, não conta como item inicial. Não há dano ambiental direto; clima e luz alteram percepção, não tiram vida. |

## 1.4 Combate e dano discreto

| ID | Especificação |
|---|---|
| CBT-01 [A] | Cada arma tem categoria de dano D1, D2 ou D3; cada ameaça possui resistência R1, R2 ou R3. Um acerto válido com D >= R neutraliza ameaças comuns. Não se sorteia se uma colisão válida causou dano. |
| CBT-02 [A] | D < R gera impacto visual/sonoro, sem dano, stagger funcional, interrupção de ataque, desmembramento funcional ou acúmulo de efeito. Vulnerabilidade definida explicitamente pode ter resistência própria diferente. |
| CBT-03 [A] | Chefes podem usar fases, pontos vulneráveis e soluções com recursos D3; um D3 não implica necessariamente morte instantânea de qualquer chefe. Cada ficha define a resolução. |
| CBT-04 [A] | Armas diferem por categoria, cadência, alcance, dispersão, recuo, manuseio, recarga e capacidade; valores são de jogo e não simulações físicas obrigatórias. |
| CBT-05 [A] | Cada categoria de arma usa uma categoria de munição; sem munição universal. Armas encontradas estão prontas para uso; sem desgaste ou falhas por durabilidade. |
| CBT-06 [A] | Recarga que descarta carregador perde a munição restante. Cancelamento preserva transições já efetivadas. |
| CBT-07 [A] | Corpo a corpo com armas D1–D3 conforme raridade; ataques desarmados emergenciais disponíveis. |
| CBT-08 [A] | Fogo amigo configurado antes da partida. Inimigos não causam dano entre si. |
| CBT-09 [A] | Impactos, reações localizadas e desmembramento visual em acertos válidos; sem informação de vida/resistência flutuando sobre inimigos. Hitmarker opcional. |
| CBT-10 [P] | Arma básica inicial vem carregada, sem reserva; loot de arma de fogo vem com carga inicial. Armas especiais encontradas funcionam imediatamente, ainda que exijam consumíveis específicos para reposição. |

| Dano de acerto válido | R1 | R2 | R3 |
|---|---|---|---|
| D1 | Eficaz | Ineficaz | Ineficaz |
| D2 | Eficaz | Eficaz | Ineficaz |
| D3 | Eficaz | Eficaz | Eficaz |

O teste de eficácia antecede efeitos funcionais de impacto. Se o alvo for um chefe, aplique a máquina de fases/vulnerabilidades da criatura. A geometria e a animação de impacto não substituem esse contrato. Armas D3 e chefes têm parâmetros ficcionais abstraídos, não especificações de armamentos reais.

**Critérios de aceite:** 100 impactos D1 em alvo R2 sem vulnerabilidade não acumulam vida perdida; D2 em alvo R2 comum neutraliza no acerto válido; cancela recarga em cada marco sem duplicação; munição de categoria incompatível não é consumida; ataques de inimigos não ferem outros inimigos. Tolerância audiovisual à latência não altera autoridade do dano.

## 1.5 Equipamento e inventário

| ID | Especificação |
|---|---|
| INV-01 [A] | Seis espaços de armazenamento mais um exclusivo para arma equipada, cada item exatamente um espaço; habilidades podem ampliar capacidade. |
| INV-02 [A] | Qualquer quantidade de armas dentro da capacidade. Sem peso, grid de tamanhos, limite por categoria ou empilhamento. Cada unidade/embalagem de munição ou consumível é um item indivisível para inventário. |
| INV-03 [A] | Compartilhamento exclusivamente por descarte físico; qualquer jogador pode recolher primeiro. Itens de mortos permanecem disponíveis. |
| INV-04 [A] | Coletes e capacetes encontrados na partida; lanterna integrada; diversos consumíveis de suporte/defesa; robôs auxiliares, torretas e dispositivos. |
| INV-05 [A] | Sem crafting; equipamento deve estar pronto ou ser combinação de acessório pronto, não fabricação. Raridade interna invisível. |
| INV-06 [D] | Acessórios modulares simplificados (miras, empunhaduras, supressores, lanternas adicionais e carregadores alternativos); compatibilidades universais e específicas por categoria; aquisição separada ou instalada; instalação em sala sem inimigos. |
| INV-07 [D/P] | Acessório instalado integra a arma; acessório solto ocupa um espaço. Equipamentos de proteção ocupam slots normais inclusive quando vestidos, como regra operacional proposta; não criam espaços extras. |
| INV-08 [A] | Atributos detalhados e comparação; inspeção de primeira pessoa e ficha técnica (delegada). |

Cada instância tem identidade única, estado de uso, carga e acessórios. O botão de equipar troca a arma ativa com um slot de armazenamento; itens não armados são usados de seus slots. Trocar não cria uma vaga adicional além do slot ativo. Quando a capacidade está cheia, o jogador pode descartar, equipar ou deixar o resultado no chão. Itens não são destruídos apenas porque o inventário está cheio. Uma caixa de munição é um item com capacidade própria; não é empilhável com outra caixa. Contas de munição já carregada na arma fazem parte da instância da arma.

Equipamentos automatizados têm uso/energia/munição limitada, efeitos abstratos de jogo e regras de propriedade para atribuição de eliminação. Sem crafting e sem desgaste de armas; consumíveis e cargas se esgotam por uso. Proposta: ativação de dispositivo mediante ação cancelável e remoção do item no momento de implantação; suas eliminações atribuem XP ao proprietário. Os detalhes de cada dispositivo serão parametrizados.

## 1.6 Pesquisa e economia da incursão

| ID | Regra |
|---|---|
| ECO-01 [A] | Primeira pesquisa gratuita de cada jogador em cada rodada, extras com custo crescente; saldo individual. XP e pontos de pesquisa separados. |
| ECO-02 [A] | Pesquisa genérica em qualquer sala válida, independentemente da função visual; não exige armário ou caixa. Cada jogador tem limite próprio; outras pessoas podem pesquisar na mesma sala. |
| ECO-03 [D] | Baralho global virtual compartilhado pela sessão, ponderado, sem reposição imediata; renovação ao esgotar. |
| ECO-04 [D] | Pesquisa só em sala sem inimigos. Inimigo entra durante a busca: cancelar sem débito ou gasto da pesquisa gratuita, salvo resultado já confirmado. |
| ECO-05 [A] | Sorteio pode resultar em arma, equipamento, cura, munição, item de XP, consumível ou encontro inesperado, inclusive inimigo. Armas especiais disponíveis desde início; maior perigo aumenta probabilidade de loot especial, não de tipo de inimigo no diretor. |
| ECO-06 [A] | Resultado apresentado fisicamente com informação contextual; jogador escolhe recolher ou deixar. Inventário cheio não impede busca. |
| ECO-07 [P] | Aquisição de pontos por eliminação e recompensas de chefes; valores em tabela de balanceamento, sem compra fora da partida. Fontes adicionais não definidas; objetivos narrativos não implementados. |

**Fluxo transacional:** validar jogador vivo e sala sem inimigos; validar custo da próxima pesquisa; reservar interação; permitir cancelamento; revalidar ao concluir; retirar carta, debitar custo e incrementar contador uma única vez; criar item no ambiente ou registrar encontro; publicar evento. O saldo permanece não negativo. Pesquisa cancelada não retira carta. Custos reiniciam na transição de rodada, saldo não; caso a transição ocorra durante pesquisa, cancelar sem efeito e permitir nova interação.

Modelo de custo proposto: primeira = 0; segunda = 100; terceira = 200; quarta = 300 pontos; aumento linear configurável. O modelo é apenas um ponto de partida para evitar pesquisa ilimitada. A disponibilidade e os pesos são recalculados por dificuldade/perigo de loot no momento de reconstituir o baralho, preservando itens remanescentes e a possibilidade de raros cedo; mudança imediata de pesos sem reposição também poderá ser testada. A função da sala nunca filtra o conjunto global.

## 1.7 BREACH Director V2.1 — regra central

O diretor é uma simulação de acontecimentos, não uma calculadora de quantidade fixa ou de dificuldade por rodada. As cartas são internas e originais; nunca exibidas na partida. A rodada serve para registrar sobrevivência, renovar oportunidade gratuita e coordenar transições.

| ID | Regra |
|---|---|
| DIR-01 [A] | Sistema híbrido de baralhos e eventos dinâmicos definidos no sorteio inicial; um ou mais sorteios por spawn ativo, conforme cartas. |
| DIR-02 [A] | Número da rodada não influencia dificuldade, quantidade, composição ou resistência. |
| DIR-03 [A] | O tipo de ameaça é determinado pelo sorteio; XP mais alto da equipe só seleciona a quantidade correspondente à carta. Todos os tipos/chefes podem surgir desde a primeira rodada, com as probabilidades da dificuldade escolhida. |
| DIR-04 [A] | Mais jogadores ajustam quantidade de pontos de surgimento; exploração pode ativar pontos adicionais. Não escala resistência, dano natural ou probabilidade de tipo pelo XP. |
| DIR-05 [A] | Início de cada rodada: sortear eventos; execução simultânea ou em grupos sucessivos. Não sortear outra horda durante combate por decisão arbitrária do diretor. |
| DIR-06 [A] | Ameaças reveladas ao abrir setor e por incidente de pesquisa entram na contagem da rodada atual; não são nova horda arbitrária. |
| DIR-07 [A] | Todos os inimigos devem morrer para avançar, incluindo chefes e revelações. Sem ameaças persistentes entre rodadas. Intervalo automático curto. |
| DIR-08 [A] | Último inimigo pode ser mantido vivo; sofre mutações em estágios, elevando agressividade e resistência. Exceção explícita à resistência natural fixa; não depende do XP ou rodada. |
| DIR-09 [A] | Rodadas excepcionalmente difíceis permitidas sem proteção de balanceamento: sem redução de ameaça por pouca vida/munição, repetição forçada de sorteio benigno ou chefe único máximo. |
| DIR-10 [A] | HUD mostra somente número da rodada, de forma discreta permanente com destaque nas transições; sem contador ou cartas. |
| DIR-11 [A/D] | Limite técnico dinâmico de inimigos simultâneos por equipamento, dificuldade e equipe; fila mantém eventos sorteados. Avisos ambientais diegéticos, não informação explícita do resultado. |
| DIR-12 [P] | Maior nível efetivo de ameaça é capturado ao iniciar a rodada; após completar o primeiro ciclo, ameaça permanece na coluna 6. Entradas/saídas e evolução durante a rodada valem para o próximo sorteio, sem reescrever o anterior. |

### Carta de ameaça e exemplo

Cada carta define tipo ou composição, seis colunas de quantidade, efeito especial opcional e cronograma de execução. Duas cartas do mesmo tipo podem ter quantidades diferentes. A seguir, números exclusivamente para prototipagem, não reproduções de cartas de outro jogo.

| Carta exemplo [P] | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---:|---:|---:|---:|---:|---:|
| Grupo comum pequeno | 2 | 4 | 6 | 8 | 10 | 14 |
| Grupo comum numeroso | 3 | 5 | 8 | 10 | 14 | 18 |
| Corredores | 1 | 2 | 3 | 4 | 6 | 8 |
| Resistentes | 1 | 1 | 2 | 3 | 4 | 5 |
| Aberração | 1 | 1 | 1 | 2 | 2 | 3 |
| Silêncio | 0 | 0 | 0 | 0 | 0 | 0 |

Sorteios adicionais podem ser determinados por cartas especiais. A quantidade de sorteios não depende do XP. Cartas de evento podem aumentar agressividade de infectados existentes ou agendar execuções, mas não criar uma nova escolha adaptativa depois do fechamento do plano da rodada. O baralho da dificuldade pode diferir no conteúdo e na distribuição; trocar a coluna de XP não muda carta nem tipo. Sorteios registrados com fonte de RNG própria; limite de encadeamento é técnico, documentado, não destinado a suavizar hordas.

### Máquina de rodada

1. **Preparação:** capturar jogadores elegíveis, nível máximo efetivo, mapa de spawns ativos e dificuldade; congelar contexto.
2. **Sorteio:** selecionar cartas em cada ponto elegível, resolver encadeamentos, agendar entradas; registrar tickets, tipo, quantidade, origem e estado.
3. **Execução:** criar inimigos conforme agenda e capacidade técnica; não descartar pendentes.
4. **Combate:** atualizar vivos, pendentes e encontros de setor/pesquisa. Mutações são consequências do último inimigo e não uma nova carta.
5. **Conclusão:** somente com zero inimigos vivos, zero pendentes e nenhum evento de surgimento previamente agendado/descoberta em processamento. Se tudo sorteou silêncio, respeitar intervalo e prosseguir, sem criação artificial.
6. **Intervalo:** curto, automático, sem bloquear a exploração. Eventos de descoberta durante intervalo reabrem o ciclo corrente antes de incrementar rodada, como proposta operacional.
7. **Transição:** avançar o contador, zerar limites de pesquisa por rodada e repetir.

### Último inimigo e viabilidade

Temporizador começa quando resta exatamente um inimigo vivo e nenhum pendente. Se novas ameaças aparecem, suspender/reavaliar a condição. A mutação aumenta agressividade e eventualmente resistência em estágios comunicados por som/comportamento/aparência. Os tempos são de playtest. Não criar invulnerabilidade técnica: quando uma mutação eleva a resistência, o catálogo deve oferecer uma via de combate por vulnerabilidade ou recurso disponível no sistema. Isso não significa entregar equipamento automaticamente, reduzir dificuldade ou garantir vitória. É permitido perder por azar ou decisões ruins; não é permitido travar por inimigo inacessível, spawn inválido, contagem incorreta ou dependência impossível do mapa. Sem orçamento fixo de horda. Chefes múltiplos permitidos, respeitando apenas o planejamento das cartas e capacidade técnica.

**Critérios de aceite:** com mesma seed/contexto/RNG e baralho, mudar somente XP preserva identidades/tipos/cartas/spawns, alterando somente quantidades; mudar somente número de rodada não altera o sorteio equivalente; entrada tardia não altera tickets atuais; fila nunca desaparece ao reduzir limite; abrir setor adiciona ameaça atual; matar último com tickets pendentes não encerra rodada; não há reroll motivado pela saúde da equipe.

## 1.8 Infectados, chefes e ameaças

| ID | Regra |
|---|---|
| ENM-01 [A] | 15+ infectados incluindo básicos, corredores, resistentes, especiais, experimentais e aberrações; diferentes estágios de mutação. Aparência fixa por tipo (sem roupas/rostos aleatórios). |
| ENM-02 [A] | Identificação por silhueta, aparência, sons e comportamento. Nenhum nome, barra de vida ou resistência sobre a criatura. |
| ENM-03 [A] | IA diferenciada por tipo: visão, audição, sentidos próprios; iluminação afeta conforme criatura; alguns têm comportamento coletivo. |
| ENM-04 [A] | Fora de combate vagam, investigam sons e interagem com ambiente; alguns destroem portas. Passagens técnicas/ventilação acessíveis apenas aos tipos compatíveis. |
| ENM-05 [A] | Cadáveres permanecem conforme limites técnicos, com remoção mais antiga gradual; não há loot/pesquisa de cadáveres. |
| ENM-06 [A] | Sem dano entre infectados. Somente inimigos são perigos ambientais diretos, com exceção do fogo amigo opcional. |
| BOS-01 [A] | 8+ chefes além dos tipos regulares; aparecem aleatoriamente conforme configuração das cartas; múltiplos na rodada. |
| BOS-02 [A] | Chefes têm mecânicas individuais e mudança de comportamento por dano/fases, D3 e vulnerabilidades; alternativas de habilidade em vez de esponja de bala. |
| BOS-03 [A] | Eliminação concede XP e pontos de pesquisa; não garante item especial. |

Um encontro revela o tipo, não a ficha. Conhecimento é registrado no bestiário fora da partida; as informações podem ser descobertas progressivamente. As fichas de protótipo no catálogo são conceitos de produção e não nomes definitivos.

## 1.9 Personagens e evolução

| ID | Regra |
|---|---|
| CHR-01 [A] | 10 personagens individualizados no lançamento, seis disponíveis de início e quatro desbloqueáveis por conjuntos de conquistas. Sem classe selecionável. |
| CHR-02 [A] | Cada personagem tem especialização intrínseca, 1 habilidade inicial exclusiva, 1 item inicial simples único; sem arma avançada, reserva ou acessório inicial. |
| CHR-03 [A] | Sem repetição na equipe. Só proprietário do desbloqueio utiliza o personagem. Personagens distintos podem compartilhar algumas habilidades, mas combinação é única. Todos podem usar categorias de armas; proficiência é vantagem e não bloqueio geral. |
| CHR-04 [A] | Seis níveis de evolução na partida; árvore fixa própria com escolhas. Habilidades ativas e passivas. Após nível máximo, novo ciclo para escolher opções ainda não selecionadas. |
| CHR-05 [A] | XP individual exclusivamente de eliminações atribuídas e itens que concedam XP. Sem XP compartilhado, médico/reparo/exploração não recebem XP automaticamente. |
| CHR-06 [A] | Dificuldade pelo maior nível de XP da equipe só muda quantidade nas cartas; sem tipos mais fortes por XP. |
| CHR-07 [A] | Progressão, XP, armas e itens zerados entre incursões. Habilidades exclusivas ao conjunto de cada personagem, porém habilidades individuais podem existir em conjuntos de outros. |
| CHR-08 [F] | Cada personagem terá história, relações e identidade narrativa próprias. Nenhum conteúdo biográfico final nesta versão. |

Proposta operacional: nível 1 já possui habilidade exclusiva; os níveis 2–6 oferecem conjuntos fixos, um ponto de escolha por desbloqueio. Sem repetir a mesma habilidade; ciclos recuperam opções não adquiridas; quando todas estiverem selecionadas, manter o estado máximo sem conceder bônus infinito. A abertura do painel não pausa. Pontos de XP podem ser ganhos em combate; o jogador decide quando abrir o painel e fazer escolha. Nomes, faixas de XP, árvores, atributos e efeitos numéricos estão no catálogo como propostas de playtest.

## 1.10 Vida, ferimentos e defesa

| ID | Regra |
|---|---|
| SRV-01 [A] | Pontos de vida discretos combinados com condições físicas; sem regeneração automática. Medicamento obrigatório para curar ou reanimar. |
| SRV-02 [A] | Jogador incapacitado rasteja; companheiros podem arrastá-lo e reanimá-lo consumindo medicamento. Qualquer personagem pode curar aliados conscientes e incapacitados; habilidade melhora eficiência. |
| SRV-03 [A] | Limite de reanimações dependente exclusivamente de medicamentos disponíveis, sem contador artificial de revives ou redução máxima obrigatória. |
| SRV-04 [A] | Morte definitiva: perde progresso da incursão; itens ficam para recuperação da equipe; espectador alterna aliados. |
| SRV-05 [A] | Barricadas fixas em portas e pontos predefinidos, danificáveis, reparáveis. Sem construção livre. |
| SRV-06 [P] | 3 pontos de vida como hipótese inicial; dano padrão 1 ponto; medicamento recupera 1; após reanimar volta com 1. Tempos, dano por tipo e condições precisam de playtest. |
| SRV-07 [P] | Quando HP chega a zero, entra em estado caído com janela de resgate; expiração causa morte definitiva. Sem aliados capazes de agir, encerra partida, salvo se existir recuperação futura aprovada; solo sem autorreanimação no escopo inicial (não decidido expressamente). |
| SRV-08 [F] | Lista e duração de condições físicas (ex. sangramento, mobilidade reduzida), armadura, duração de queda e proteção contra contaminação são parâmetros/mecânicas ainda não fechados. Não introduzir dano ambiental ou infecção de jogador automaticamente. |

Máquina: operacional → ferido (HP positivo) → incapacitado (HP zero) → recuperado mediante medicamento ou morto definitivamente. Cancelar reanimação antes de conclusão preserva o recurso; conclusão consome uma vez. Não é permitido regenerar por espera ou voltar da morte após reconectar. A última pessoa caída sem capacidade de resgate implica derrota por padrão de protótipo. Armadura deverá absorver/evitar dano de forma configurável e legível; não representa resistência R dos inimigos. O sistema não concede XP por curas ou reparos, conforme decisão original.

## 1.11 Mapas e exploração

| ID | Regra |
|---|---|
| MAP-01 [A] | 6+ instalações/ambientes científicos, militares, industriais e urbanos; tamanhos variados com grandes áreas internas e externas. |
| MAP-02 [A/D] | Módulos manuais compartilhados e exclusivos, com organização procedural e variações internas; verticalidade com escadas, elevadores e conexões convencionais, caminhos interconectados, atalhos. |
| MAP-03 [A] | Entrada sorteada conforme mapa/modo; evacuação procedural onde aplicável; quantidade de setores varia por mapa, modo e configuração; repetição limitada. |
| MAP-04 [A] | Seed reproduzível; mapa de navegação progressivo com objetivos e descobertas. |
| MAP-05 [A] | Passagens por portas, cartões de acesso, energia, ferramentas ou objetivos; exploração em ordem livre desde que requisitos sejam cumpridos. Alguns setores opcionais; salas secretas por condição especial. |
| MAP-06 [A] | Desbloqueio é permanente na incursão, retorno livre. Portas podem abrir/fechar e barricadas podem atrasar passagem, mas não revogar desbloqueio nem bloquear permanentemente caminho obrigatório. Nenhuma sala é permanentemente segura. |
| MAP-07 [D] | Energia por setor, geradores/painéis, iluminação dinâmica; objetos funcionais; câmeras e alarmes controláveis; destruição física localizada de portas, vidros, barricadas e objetos selecionados. |
| MAP-08 [A/D] | Ventilação técnica exclusiva de inimigos compatíveis; sinalização física e marcadores opcionais; objetivos somente quando consultados. |
| MAP-09 [A/D] | Horário sorteado no início; clima muda durante a partida; ambiente não causa dano direto, sem perigo de incêndio/eletricidade/contaminação como fonte de dano. |
| MAP-10 [A] | Primeiro acesso a um setor pode sortear encontro inicial uma única vez; entra na horda atual. Reabrir não reinicia descoberta. Pesquisa não depende da função da sala. |

Validação: conectividade entre inserção e áreas obrigatórias; nenhuma dependência circular de chave/energia; módulos sem sobreposição; caminho e largura navegáveis; spawns alcançáveis por IA; espaço de circulação/combate para 1–6 jogadores; não gerar evacuação inacessível. A semântica da arquitetura deve parecer coerente, sem garantir tipo de loot por localização. Evacuação/objetivos específicos dependem do futuro design de missões.

## 1.12 Multiplayer e cooperação

| ID | Regra |
|---|---|
| MUL-01 [A] | 1–6 jogadores, um anfitrião (listen server); lobbies públicos, privados ou amigos; lista de partidas, Steam e código de convite. |
| MUL-02 [A] | Todos confirmam prontidão antes da partida; personagem disponível escolhido livremente, sem duplicidade. |
| MUL-03 [A] | Entrada tardia a qualquer momento com vaga/personagem elegível; reconexão enquanto sessão ativa; migração de anfitrião com reconexão. |
| MUL-04 [A] | Jogadores circulam livremente; colisão com mecanismo anti-bloqueio. Fogo amigo configurável antes da partida. |
| MUL-05 [A/D] | Voz por proximidade e rádio; chat de texto de equipe no lobby/partida; pings temporários contextuais de objetos, inimigos, locais e objetivos. |
| MUL-06 [A] | Não há bots aliados. Pausa somente solo; inventário/mapa/painéis não pausam automaticamente. Sem salvar e continuar incursão. |
| MUL-07 [A] | Expulsão: anfitrião em privada, votação em pública. Sem sistema abrangente de moderação, denúncia ou bloqueio adicional aprovado. |
| MUL-08 [A] | Estatísticas detalhadas de combate, exploração e cooperação. Crossplay previsto na arquitetura, sem obrigação no lançamento. |

Propostas necessárias: entrada tardia inicia com um item e nível básico em posição válida; não altera horda em execução; desconectado mantém vínculo de identidade/personagem/estado enquanto a sessão existe, sem benefício de fuga à morte; reconectar recupera estado, inclusive morto. Uma nova pessoa não pode ocupar personagem reservado a desconectado dentro da janela definida pelo servidor. Regras de expiração/entrada segura precisam de testes. Migração de anfitrião é transferência de uma sessão viva, não salvamento para continuar depois. Requer snapshots e validação de versão/identidade, conforme TDD.

## 1.13 Progressão permanente, recompensas e coleções

| ID | Regra |
|---|---|
| PER-01 [A] | Nível de perfil com títulos e cosméticos, sem XP permanente, moeda, atributos, equipamentos ou habilidades permanentes superiores. |
| PER-02 [A] | Cosméticos somente por conquistas: uniformes preservam identidade, pinturas/acabamentos/modelos de armas sem alteração funcional, acessórios visuais, emblemas e títulos. |
| PER-03 [A] | 75 conquistas no lançamento internas e integradas à Steam; secretas com pistas indiretas. Personagens desbloqueados por conjuntos próprios de conquistas. Alguns mapas também por conquistas. |
| PER-04 [A] | Sem desafios diários/semanais, maestria, prestígio, passe de batalha, loja paga, conteúdo temporário exclusivo ou eventos especiais. |
| PER-05 [A] | Dificuldades podem conceder conquistas, títulos e cosméticos exclusivos. Derrotas preservam estatísticas e conquistas obtidas; não preservam itens ou XP da incursão. |
| PER-06 [A] | Bestiário progressivo: comportamento, vulnerabilidades, informações e estatísticas. Enciclopédia com modelos/informações de equipamentos; documentos narrativos registrados quando conteúdo estiver disponível. |
| PER-07 [A] | Histórico detalhado; rankings globais e entre amigos por mapa, dificuldade e número de jogadores; sessões personalizadas em categorias próprias. |
| PER-08 [D] | Progresso no perfil, lobby e relatório final, com opções de privacidade. |
| PER-09 [P] | Nível de perfil calculado a partir de conquistas únicas desbloqueadas (oito patamares sugeridos); não usa XP permanente. |
| PER-10 [F] | Rankings verificados requerem solução de integridade para sessões hospedadas pelo jogador e offline. Não prometer classificação global íntegra antes de validar. |

Desbloqueios de personagens e mapas são opções laterais de conteúdo, não vantagens de poder. Proposta: mapa bloqueado pode ser jogado como convidado de anfitrião que o possui, sem desbloqueio automático; regra final depende do multiplayer. A derrota não apaga conquistas já registradas. Sincronizar de forma idempotente para não duplicar progresso.

## 1.14 Interface e experiência

| ID | Regra |
|---|---|
| UI-01 [A] | Interface industrial/militar/científica; menu principal sobre cenário 3D animado. |
| UI-02 [A] | HUD minimalista contextual: pontos de vida discretos, munição exata sempre visível, mira dinâmica, número de rodada discreto permanente com destaque na transição, indicador discreto de evolução com destaque ao subir. |
| UI-03 [A] | Painel de inventário e habilidades sobreposto sem pausa; grade de seis slots + ativo (delegado); atalhos numéricos e radial. |
| UI-04 [A/D] | Ficha técnica e comparação, inspeção física; resultado físico de pesquisa com informação contextual. Aliados identificados quando próximos/sob mira; estado incapacitado com aviso contextual, sem contorno permanente através de paredes. |
| UI-05 [A] | Dano recebido físico/sonoro, hitmarker opcional, resposta visual/sonora da eliminação, feedback audiovisual característico de dano insuficiente. Sem contador de horda ou vida dos inimigos. |
| UI-06 [A] | Mapa em tela cheia manual, progresso de descoberta; consultar objetivos para exibir marcadores; destaque de objetos ao aproximar/mirar. |
| UI-07 [A] | Conquista notificada discretamente; relatório final por categorias; HUD com visibilidade, tamanho e opacidade configuráveis. |
| UI-08 [A] | Legendas e daltonismo; remapeamento, alternância/segurar, sensibilidades; FOV, motion blur, balanço de câmera, tremores e efeitos luminosos. |
| UI-09 [A] | EN e PT-BR; dublagem inglesa e legendas PT-BR/EN. |

Tela inicial → jogar → seleção modo/mapa/dificuldade → lobby/lista → prontidão → HUD/menus em tempo real → relatório. Menus de perfil, personagens, arsenal, bestiário, conquistas, documentos (quando houver), rankings, histórico e configurações. Não incluir campo de treinamento. Tutorial separado interativo e instruções contextuais opcionais.

## 1.15 Estratégia de produto e lançamento

- [A] Demo pública gratuita solo/coop antes do lançamento completo, um mapa no modo horda e personagens selecionados. [P] Se a demo suportar seis jogadores sem repetir personagens, disponibilizar os seis básicos; alternativamente reduzir o limite de jogadores da demo, mas somente com aprovação. Proposta inicial: 10 armas, 6 infectados, 2 chefes, 1 dificuldade; sem limite de tempo de utilização. Nenhuma dessas quantidades da demo é aprovada.
- [A] Todas as modalidades 1.0 inicialmente disponíveis; alguns mapas por conquistas; três dificuldades. [P] Nomes Operacional, Crítico, Colapso, com baralhos e recursos respectivamente menos/mais exigentes; nenhum tipo alterado pelo XP e nenhuma redução adaptativa por crise.
- [A] Preço só após avaliação do produto, preços regionais adaptados; edição padrão única Steam.
- [A/D] Expansões temáticas completas, sem calendário: podem incluir ameaças extraterrestres, pré-históricas ou tecnológicas, novos mapas, personagens, armas, inimigos, conquistas e futuro conteúdo narrativo. Não antecipar lore.
- [D] Compartilhamento de expansão pelo anfitrião para mapas/loot/criaturas; personagens exclusivos exigem propriedade e desbloqueio próprio. Armas das expansões em todos os mapas da sessão habilitada. Viabilidade e direitos técnicos devem ser validados.
- [A] Correções, melhorias, balanceamento e conteúdo ocasional gratuitos. Mods/editor de mapa são possibilidade futura, não requisito de lançamento.
- [A] Prioridade: gameplay funcional, depois vertical slice visual representativa. Realismo AAA é meta, não certificação. Demonstração e lançamento exigem estabilidade, conteúdo, desempenho e validação da experiência.
- [F] História, universo, missões, capítulos, duração da campanha, preço, hardware mínimo e data continuam explicitamente pendentes.

## 1.16 Critérios globais de aceitação

Uma sessão Horda precisa validar todo o caminho da criação ao resultado, inclusive as condições de derrota, sem história. O diretor, inventário, combate, pesquisa, personagens, mapa e multiplayer devem funcionar de forma independente e combinada. As regras de jogo têm prioridade sobre efeitos visuais. Não confundir parâmetros experimentais com metas finais e não prometer o lançamento integral até produzir e validar o conteúdo.
