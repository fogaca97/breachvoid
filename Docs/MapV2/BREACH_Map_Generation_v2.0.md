# BREACH — Especificação técnica de geração procedural
Baseline arquitetônica 1.0 · Catálogo 25 salas · Revisão 2.0 para implementação UE5 — especificação consolidada e anexos executáveis

## 1. Mandato ao Codex
Implementar o gerador de mapas no projeto existente, preservando jogabilidade, armas, personagens, menus e integrações já funcionais. Antes de editar, inventariar classes, Blueprints, assets, mapas, fluxo de seleção e autoridade multiplayer. Reutilizar convenções existentes; nomes de classes neste documento são sugestões, não pressupõem arquivos existentes. Não substituir o projeto por um protótipo isolado. Trabalhar incrementalmente, com testes automatizados e relatório de arquivos alterados, limitações e decisões. Não criar assets finais fictícios: usar placeholders identificados quando necessário. O briefing de missão é uma extensão proposta, não uma decisão final de UX.

## 2. Baseline congelada
A instalação deve parecer contemporânea, terrestre, abandonada em contexto apocalíptico, com tecnologia moderna plausível. Zombicide Invader inspira modularidade, não estética espacial. O jogador reconhece o tema, mas não prevê a próxima sala. Hierarquia: mapa → alas → grids locais → chunks → componentes modulares. Grids são referenciais que podem se sobrepor; volumes físicos não. Não usar grid global de células iguais nem obrigar corredor central. Dimensões independentes, encaixes por arestas, deslocamento lateral, rotações locais, paredes parcialmente compartilhadas, conexões diretas e caminhos alternativos. Organização moderada dentro de alas, liberdade entre alas. Coerência funcional probabilística, sem sequências obrigatórias. Áreas internas, externas e semiabertas. Paredes, portas, janelas e decoração independentes. Toda área jogável deve ser acessível. Não implementar spawns, loot, objetivos, IA, zonas seguras ou lógica de combate nesta entrega. O jogo não possui zonas seguras artificiais.

## 3. Perfis oficiais e configuração inicial
Os valores numéricos são parâmetros iniciais ajustáveis, não cotas. Externos e corredores são probabilidades por chunk; o restante são salas internas. Semi-abertos podem ser classificados como subtipo externo ou interno conforme cobertura, sem dupla contagem. MAP-01 não admite espaço aberto ao céu; pátios subterrâneos são internos. A escolha do perfil define tema e orçamento padrão, substituível pelo seletor independente de tamanho.

| Perfil | Nome | Chunks | Externo | Corredor | Coerência | Geometria | Angular | Deslocamento | Compactação | Loops |
|---|---|---|---|---|---|---|---|---|---|---|
| MAP-01 | Complexo de pesquisa subterrâneo | 19–30 | 0 | 20 | 65 | 75 | 45 | 65 | 85 | 35 |
| MAP-02 | Complexo militar | 31–45 | 20 | 15 | 70 | 50 | 30 | 50 | 60 | 45 |
| MAP-03 | Instalação industrial | 31–45 | 25 | 10 | 55 | 65 | 40 | 70 | 55 | 45 |
| MAP-04 | Hospital de isolamento | 19–30 | 5 | 25 | 70 | 55 | 25 | 45 | 85 | 55 |
| MAP-05 | Distrito urbano isolado | 46–65 | 40 | 5 | 45 | 85 | 65 | 85 | 70 | 65 |
| MAP-06 | Estação científica isolada | 19–30 | 15 | 15 | 60 | 65 | 40 | 60 | 65 | 40 |

Escalas: muito pequeno 6–10; pequeno 11–18; médio 19–30; grande 31–45; muito grande 46–65. Sorteio inclusivo do orçamento. Área física é métrica adicional, não substitui a contagem. Valores em porcentagem na tabela, exceto chunks. Variação por seed pode ser configurada em torno do perfil, mas deve ser registrada na configuração resolvida e respeitar limites absolutos.

## 4. Catálogo e matriz temática
Pesos relativos de 0 a 100: 0 incompatível; 1–14 raro; 15–34 incomum; 35–59 ocasional; 60–84 frequente; 85–100 predominante. Não são chances percentuais. Colunas seguem MAP-01 a MAP-06. Objetos são requisitos de kit sugeridos, não uma lista de assets já existentes.

| ID | Sala | 01 | 02 | 03 | 04 | 05 | 06 | Kit / variantes |
|---|---|---|---|---|---|---|---|---|
| S01 | Escritório |70|65|65|65|70|60| Mesa, cadeira, computador, gaveteiro |
| S02 | Reuniões |50|60|30|30|25|50| Mesa grande, cadeiras, quadro |
| S03 | Recepção |25|35|45|80|60|25| Balcão, computador, bancos |
| S04 | Depósito |80|95|100|75|70|80| Estantes, caixas, pallets; arsenal, farmácia, armazém |
| S05 | Dormitório |30|100|5|25|100|100| Cama, armário, mesa; alojamento ou quarto |
| S06 | Descanso |60|70|60|60|90|80| Sofá, mesa, cadeira; sala residencial |
| S07 | Refeitório |60|80|55|65|35|80| Mesas, cadeiras, balcão; cantina, restaurante |
| S08 | Banheiro |85|85|80|95|100|85| Vaso, pia, espelho, divisórias |
| S09 | Vestiário |80|85|90|75|20|45| Armários metálicos, bancos |
| S10 | Segurança |85|100|55|45|25|50| Monitores, mesa, armário; comando, monitoramento |
| S11 | Manutenção |75|80|100|45|40|85| Bancada, ferramentas, estante |
| S12 | Enfermaria |70|65|25|100|25|70| Cama hospitalar, cortina, armário; consultório, isolamento |
| S13 | Laboratório |100|15|30|75|5|100| Bancadas, vidrarias, computadores |
| S14 | Sala técnica |90|80|95|65|30|90| Painéis, tubulações; comunicação, controle elétrico |
| S15 | Sala vazia |40|40|45|35|65|35| Sem objeto obrigatório |
| S16 | Contenção |100|20|10|85|0|65| Vidro reforçado, divisórias, observação |
| S17 | Descontaminação |90|35|25|90|0|55| Chuveiros, ralos, tubulações |
| S18 | Servidores |85|70|50|45|15|80| Racks, cabeamento, refrigeração |
| S19 | Produção |25|10|100|0|10|10| Máquinas, esteiras, bancadas |
| S20 | Máquinas |80|65|100|50|25|85| Geradores, motores, bombas |
| S21 | Garagem/hangar |0|100|85|20|80|45| Veículos, portões, ferramentas |
| S22 | Centro cirúrgico |35|15|0|100|0|10| Mesa cirúrgica, luminárias, equipamentos |
| S23 | Necrotério |45|5|0|85|0|5| Gavetas refrigeradas, mesas metálicas |
| S24 | Cozinha |55|75|40|65|100|80| Fogão, geladeira, pia, armários |
| S25 | Área comercial |0|0|0|5|100|0| Prateleiras, balcões, vitrines, caixa |

## 5. Determinismo e contrato de dados
A mesma seed, perfil, configuração resolvida, versão do algoritmo e versão do catálogo devem produzir o mesmo layout lógico. Não depender de ordem de TMap, relógio, frame, endereço de objeto, física assíncrona ou RNG global. Definir serialização canônica, IDs estáveis e ordenação explícita. Usar RNG versionado (por exemplo PCG32 com operações inteiras definidas), hash estável de seed + namespace + ID. Seed principal uint64 serializada como string decimal para evitar perda de precisão em JSON. Substreams: Geometry, Wings, Connections, RoomAssignment, Openings, Materials, Decoration, Degradation. Reservar namespaces PlayerSpawn, EnemySpawn, Loot, Objectives sem implementá-los. Alterar decoração não pode alterar geometria. Registrar attemptIndex determinístico para retries. Quantizar coordenadas e ângulos em tolerâncias documentadas; não prometer igualdade bit a bit entre plataformas sem testes. Servidor/host autoritativo gera ou valida manifesto; clientes recebem manifesto ou regeneram e verificam hash; divergência solicita manifesto autoritativo. Não confiar em seed enviada por cliente sem validação.

Estruturas sugeridas (C++ USTRUCT / DataAssets, adaptáveis ao projeto):

- FMapGenerationRequest: MasterSeed, ProfileId, GeneratorVersion, CatalogVersion, SizeCategoryOverride (opcional), Overrides.
- FResolvedMapConfig: SizeCategory, MinChunks, MaxChunks, TargetChunks, parâmetros resolvidos, limites físicos, tolerâncias, versões.
- FWing: WingId, origem em coordenadas mundo, orientação, passo modular local, membros, tipo de transição.
- FChunk: ChunkId, WingId, GeometryId, contorno local CCW, transform, altura, categoria (Indoor/Outdoor/SemiOpen/Corridor), RoomTypeId, VariantId, área, conectores, segmentos de parede, footprint de objetos.
- FConnector: ID, ChunkId, EdgeId, intervalo na aresta, posição, tangente, normal externa, largura livre, altura, tipo, estado.
- FConnection: ID, dois ChunkIds, conectores, intervalo compartilhado, abertura e tipo de transição.
- FMapManifest: request, resolved config, wings, chunks, connections, openings, métricas, hash canônico, status e warnings.
- FGenerationResult: sucesso/falha, manifesto, diagnostics, tentativas, tempo; falha não publica mapa incompleto.

Separar módulo de geração lógica (sem Actors) da montagem UE5, UI e gameplay. Sugestões: UMapProfileDataAsset, URoomCatalogDataAsset, UGeometryCatalogDataAsset, UProceduralMapSubsystem, FLayoutSolver, FRoomAssignmentSolver, FOpeningSolver, FMapValidator, AMapAssembler, UMissionBriefingViewModel. Integrar nomes e ciclo de vida reais após inspeção do repositório.

## 6. Geometria e dimensões
Catálogo de 24 famílias: quadrado, retângulo, trapezoidal, pentagonal, hexagonal, octogonal, diagonal, semicircular; L, T, U, Z, S, H, cruz, escalonada; assimétrica, nicho lateral, anexo, recuo duplo, chanfrada, expansão central, curva lateral, multifacetada. Parametrizar largura, profundidade, recortes, chanfros, raio, rotação, espelhamento; não escalar indiscriminadamente portas e mobiliário. Contornos simples, sem auto-interseção, área positiva, largura útil mínima, sem pontas ou gargalos impraticáveis. Curvas podem ser facetadas com tolerância de aproximação. Distribuição de referência: 40% quadrados/retângulos, 30% compostos, 15% recortados, 8% diagonais/chanfrados, 5% poligonais, 2% curvas; complexidade geométrica ajusta distribuição. Classificar famílias sem dupla contagem. Corredores: reto, L, T, cruzamento, diagonal, deslocado, U, curvo; fim cego e paralelo como variantes. Largura, comprimento e número de portas variáveis. Dimensões finais não aprovadas: como ponto de partida de teste, módulo local 0,5 m, sala 4–12 m de largura, 4–13 m de profundidade, corredor livre 2,5–4 m, porta 1,2 m, pé-direito 3–4 m. UE usa centímetros. Validar contra cápsula, câmera, movimentação e assets reais; não congelar esses valores.

## 7. Algoritmo de geração — núcleo V5
V5 demonstrou encaixe por arestas, dimensões independentes, deslocamento e rotação; não é código de produção. O algoritmo definitivo deve implementar alas explicitamente, catálogo completo, interseção robusta e navegação. Não reproduzir a limitação de células quadradas da V4.

1. Resolver perfil, seed, orçamento e parâmetros. Construir plano de alas com orçamentos cuja soma seja o total. Quantidade de alas configurável; proposta inicial: 1–2 em mapas pequenos, 2–4 médios, 3–5 grandes, 4–7 muito grandes. Alas não são setores funcionais obrigatórios.
2. Criar primeira ala com origem e orientação. Gerar chunk inicial neutro, sem semântica de spawn. Registrar arestas livres e intervalos ocupados.
3. Escolher fronteira de expansão por sorteio ponderado: área disponível, compactação, ramificação, orçamento da ala. Compactação favorece preenchimento de vazios úteis e proximidade, não um corredor central.
4. Selecionar família geométrica, dimensões e categoria estrutural. Gerar polígono local, validar contorno. Selecionar aresta candidata com largura suficiente.
5. Alinhar tangente da aresta candidata em sentido oposto à tangente da aresta existente, garantindo normais externas opostas. Calcular rotação e translação. Para aresta existente de comprimento L e candidata de comprimento C, com largura mínima de acesso d, deslocamento t deve estar em [d−C, L−d]. Interseção compartilhada é [max(0,t), min(L,t+C)]. Rejeitar se menor que d. Deslocamento controla a amostragem desse intervalo. Verificar que a abertura cabe com folgas laterais e altura.
6. Respeitar orientação preferencial da ala, permitindo desvios configuráveis. Ao iniciar outra ala, escolher nova origem/orientação e conectá-la por chunk de transição, corredor angular ou área externa. Não rotacionar uma sala arbitrariamente após encaixe. Grid local é referência de construção, não restrição global de ocupação.
7. Validar colisão: broad phase AABB/índice espacial; narrow phase interseção robusta de polígonos côncavos (triangulação e testes convexos ou biblioteca de clipping robusta). Contato de borda permitido, interseção de área positiva acima de tolerância proibida. Não confiar apenas em vértices ou amostras. Validar volumes de parede e folgas, não apenas pisos. Registrar conexão e reservar intervalo compartilhado; nunca duplicar parede física.
8. Repetir até orçamento. Tentativas limitadas por chunk e por mapa; fallback determinístico com formas mais simples, outra fronteira, backtracking e nova tentativa versionada. Se falhar, retornar diagnóstico; não reduzir silenciosamente o orçamento. Não bloquear game thread indefinidamente.
9. Buscar pares adjacentes ainda não conectados por índice espacial. Identificar arestas colineares com sobreposição suficiente e normais opostas. Sortear conexões extras com parâmetro de loops; não abrir parede sem espaço livre. Permitir múltiplos acessos quando válidos. Grafo inicial conectado por construção; loops = E−V+1 para grafo conectado, considerando conexões físicas distintas.
10. Classificar cobertura e função após geometria; aplicar regras do perfil. Validar conectividade novamente após cada etapa que possa bloquear passagem. Gerar aberturas, montagem, decoração, degradação e NavMesh.

Pseudocódigo de referência:

```text
Generate(request):
  cfg = ResolveAndValidate(request)
  for attempt in boundedAttempts:
    streams = DeriveStreams(cfg, attempt)
    plan = PlanWings(cfg, streams.Wings)
    layout = GrowByEdges(plan, streams.Geometry)
    if not LayoutValid(layout): continue
    AddAlternativeConnections(layout, streams.Connections)
    AssignRoomFunctions(layout, cfg, streams.RoomAssignment)
    BuildWallIntervalsAndOpenings(layout, streams.Openings)
    if not StructuralValidation(layout): continue
    manifest = Canonicalize(layout, cfg, attempt)
    return Success(manifest, Hash(manifest))
  return Failure(diagnostics)
```

## 8. Seleção funcional e diversidade
Para cada chunk interno não corredor, filtrar por peso temático >0, área, largura útil, altura, forma, acesso, cobertura, kit e requisitos de circulação. Não permitir garagem sem portão adequado ou centro cirúrgico sem área para equipamentos. Avaliar footprint real dos kits, não apenas bounding box. Se nenhum tipo elegível, tentar S15 quando válido ou reparar geometria; não violar peso zero. Ordenar chunks e candidatos por ID para sorteio reproduzível. Afinidade usa vizinhos conectados já atribuídos, sem obrigar pares; exemplos escritório/reuniões, banheiro/vestiário, depósito/manutenção. Setores: administrativo, operacional, convivência, alojamento, médico/científico, armazenamento, neutro. Matriz de afinidade editável, valores positivos para combinações permitidas. Evitar impor setor contíguo.

Fórmula proposta para implementação: base = (peso/100)^(0,25 + 2 × identidade/100); afinidade = interpolação entre 1 e afinidade normalizada positiva, conforme coerência/100; diversidade = 1/(1 + ocorrências anteriores × diversidadePercentual/35); pesoFinal = base × afinidade × diversidade × elegibilidade (0 ou 1). Normalizar pelos pesos elegíveis. Identidade inicial 80, diversidade 60 (ajustáveis). Chance inicial não é chance de aparecer ao menos uma vez no mapa. Não impor cotas, nem eliminar repetições naturais. Registrar histogramas por seed e perfil para balanceamento. Se identidade temática insuficiente em testes, ajustar pesos ou critérios de qualidade sem introduzir sequência fixa; requisitos mínimos de salas características dependem de aprovação futura.

## 9. Paredes, portas e janelas
Separar contorno de piso, teto e segmentos de parede. Dividir arestas nos pontos de interseção com vizinhos, portas e janelas. Classificar cada intervalo: interno–interno, interno–corredor, interno–externo, interno–vazio não jogável, externo–externo. Parede compartilhada possui um único proprietário determinístico e acabamentos por face. Acesso do grafo gera abertura real, nunca apenas marcador. Paredes externas podem ter janelas quando adjacência permite; vazio não classificado não implica exterior. J01 convencional (escritório, dormitório), J02 elevada (banheiro, depósito, técnica), J03 observação interna (laboratório, segurança, contenção), J04 panorâmica (recepção, refeitório, fachada). Banheiro não recebe janela para corredor; dormitório não recebe janela para outra sala comum. Observação interna é exceção explícita. Não sobrepor janela a porta, pilar, parede adjacente ou equipamento. Estados: intacta, suja, quebrada preexistente, bloqueada. Destruição dinâmica, passagem e disparos através de janelas são escopo futuro. Não implementar visibilidade de interiores/ocultação de tetos nesta etapa; manter componentes independentes.

## 10. Áreas externas e arte modular
Reutilizar geometrias sem teto, com pisos de asfalto, concreto, pavimento, terra, grama ou cascalho; decals de faixas, estacionamento, rachaduras. Tipos visuais: rua, beco, estacionamento, pátio, carga, entrada, cobertura, área técnica, verde. Semiabertos: corredor coberto, garagem coberta, marquise, doca, passarela, pátio coberto. Três camadas: área jogável 3D com colisão; fachadas próximas simplificadas sem interiores não jogáveis; cenário distante por panorama/skybox/billboards e névoa, cuidando de paralaxe. Kits externos: carro, van, caminhão, poste, cerca, portão, muro, barreira, contêiner, caçamba, árvore, arbusto. Não usar cenário distante como superfície navegável. Fundo urbano, industrial, suburbano ou natural conforme tema.

Kit arquitetônico: parede reta, diagonal, curva, cantos internos/externos, porta, janela, pilar, piso e teto gerados pelo contorno. Triangular pisos côncavos, UV em escala física, normais corretas, colisão adequada. Reutilizar instâncias para props repetidos quando possível. Mobiliário por sockets/footprints, folgas de portas, corredores livres e rota até saídas. Estados de conservação: preservado, abandonado, saqueado, devastado; materiais, decals e objetos deslocados sem bloquear rota obrigatória. Não criar 600 modelos completos: 25 funções × 24 geometrias são combinações teóricas, sujeitas a compatibilidade.

## 11. Briefing de missão — proposta de integração
Incorporar o gerador como ferramenta de desenvolvimento e, opcionalmente, visualização diegética no pré-lobby. Usar o mesmo manifesto que será carregado na partida, nunca uma segunda geração visual independente. Fluxo sugerido: selecionar perfil existente → resolver seed/configuração → gerar layout lógico → exibir briefing → confirmar → carregar/montar exatamente o manifesto aprovado. Preservar seleção de personagem/arma e fluxo atual. Não criar personagens, armas, objetivos ou história novos. Se cancelado, voltar sem iniciar partida. Se perfil/seed mudar, invalidar preview e confirmação. Desabilitar confirmação durante geração ou falha. Em multiplayer, somente host altera configuração; clientes visualizam estado replicado e hash. Em solo, fluxo equivalente local.

Dois modos: Developer Sandbox com seed editável, sliders de coerência, geometria, liberdade angular, deslocamento, compactação, externos, corredores, loops, identidade e diversidade; visualização funcional, geométrica, orientação/alas, grids locais, nomes, janelas, seleção de chunk, estatísticas e exportação JSON. Mission Briefing para jogador com identidade visual BREACH (escuro, âmbar, tipografia técnica), nome/código do mapa, tamanho, seed opcional, estimativa de área e planta estilizada. Decisão ainda aberta: planta integral, parcial ou somente silhueta; recomendar parcial/silhueta por padrão para não destruir exploração, com planta completa em modo debug. Não mostrar spawns, inimigos, loot, zonas seguras ou objetivos inexistentes. Não inventar informações de inteligência narrativa. Controles de personalização ficam disponíveis ao host/jogador solo no pré-lobby, conforme seção 15; ferramentas de diagnóstico permanecem em debug. Suportar zoom/pan, legenda, estados carregando/erro, teclado/controle e layout responsivo. Preview 2D desenha polígonos reais e aberturas a partir do manifesto; não usar imagem estática ou retângulos substitutos.

## 12. Validação, testes e critérios de aceite
Testes unitários: RNG e hash com vetores fixos; serialização; polígonos côncavos, contato de arestas, sobreposição fina, contenção, rotação, espelhamento; intervalos de conectores; peso zero; normalização; filtros dimensionais; regras de janela; grafo conectado; ausência de sobreposição. Testes de propriedade: executar inicialmente 100 seeds por perfil, incluindo limites e seeds 435109237 e 695165094; registrar sucesso, tentativas, área, tipos, loops, alas, tempo e falhas. Não afirmar desempenho sem medição. Repetir mesma seed/configuração e comparar hash; mudar stream de decoração e verificar layout idêntico; variar seed e medir diversidade. Validar mapa subterrâneo sem exterior aberto. Verificar que geometria não volta a grid global, que há dimensões distintas, deslocamentos e alas quando configuração permitir. Testar montagem UE5, colisão, portas, NavMesh e caminho entre pontos representativos de todos os chunks. Testar multiplayer host/cliente, divergência de hash, cancelamento, regeneração, carregamento e retorno ao lobby. Não aceitar mapa incompleto, abertura sem conexão, sala inacessível ou preview divergente. Falhas devem ser reproduzíveis com seed e diagnóstico.

## 13. Plano incremental para Codex
Fase A: inventário do projeto, contratos, DataAssets e matriz; testes de determinismo. Fase B: solver poligonal, alas, grids locais, conectores, loops e validação; sandbox 2D com manifesto. Fase C: distribuição funcional, paredes/janelas e métricas. Fase D: montagem modular com placeholders, colisão e NavMesh. Fase E: decoração e perfis visuais. Fase F: integração ao pré-lobby/briefing sob feature flag, mantendo fluxo anterior funcional. Fase G: testes em lote, multiplayer e otimização medida. Entregar por fase com documentação, comandos de teste e limitações. Não expandir escopo para spawns. Não alterar baseline sem aprovação.

## 14. Decisões pendentes e limites
Dimensões finais, tolerâncias geométricas, quantidade de alas, catálogo de assets real, orçamento de performance, regras de câmera/visibilidade, verticalidade e grau de revelação do briefing permanecem pendentes. A matriz e parâmetros são propostas iniciais aprovadas como direção, não balanceamento validado. O protótipo anterior não comprovou colisão robusta nem NavMesh; esta especificação exige ambos. A documentação não inspecionou o código atual do jogo: Codex deve fazê-lo antes de implementar. Não confundir seed arquitetônica com seed de gameplay. Nenhuma zona segura artificial deverá ser introduzida.


## 15. Personalização do mapa pelo jogador — requisito de implementação
A seleção de perfil carrega os valores padrão da seção 3, mas não fixa os percentuais. Adicionar a opção **Personalizar mapa** no pré-lobby, antes do briefing e da confirmação. Disponibilizar modo Padrão (perfil original) e Personalizado (overrides explícitos). Não confundir personalização estrutural com dificuldade ou spawns. A baseline V5 continua obrigatória em qualquer configuração.

| Controle | Campo sugerido | Faixa inicial | Efeito de 0% → máximo |
|---|---|---|---|
| Coerência arquitetônica | ArchitecturalCoherence | 0–100% | Afinidade neutra → forte preferência funcional, nunca sequência obrigatória |
| Complexidade geométrica | GeometricComplexity | 0–100% | Formas simples → maior frequência de formas complexas |
| Liberdade angular | AngularFreedom | 0–100% | Orientações ortogonais preferidas → maior liberdade entre alas e arestas compatíveis |
| Deslocamento dos encaixes | AttachmentOffset | 0–100% | Encaixes centralizados → deslocamento lateral variável dentro do intervalo válido |
| Compactação | Compactness | 0–100% | Expansão dispersa → preferência por candidatos próximos ao conjunto existente |
| Áreas externas | OutdoorProbability | 0–50% | Nenhum externo → maior frequência de espaços descobertos; MAP-01 bloqueado em 0 |
| Corredores | CorridorProbability | 0–40% | Conexões diretas predominantes → mais circulação dedicada |
| Conexões alternativas | LoopProbability | 0–100% | Somente conexões necessárias → tentativa de conectar todos os pares adicionais elegíveis |
| Identidade temática | ThemeIdentity | 0–100% | Pesos mais equilibrados → maior destaque dos tipos característicos |
| Diversidade de salas | RoomDiversity | 0–100% | Sem penalidade por repetição → penalidade crescente por tipos já usados |
| Degradação | DegradationIntensity | 0–100% | Conservado → mais abandono e danos cosméticos, sem bloquear acessos válidos |

Faixas e passo de 5 pontos percentuais são propostas iniciais de UX. Identidade padrão 80%, diversidade 60% (valores do simulador); degradação padrão 50% é sugestão nova, ajustável. Tamanho é um controle independente e obrigatório na interface de personalização, com valor inicial herdado do perfil. Todos os seis perfis oferecem as cinco categorias, sujeitas à validação estrutural. Seed editável e botão de nova seed. Nenhum percentual garante a proporção final: apresentar métricas realizadas separadamente. Externos e corredores são categorias mutuamente exclusivas no sorteio, com soma <= 100%; salas ocupam a probabilidade restante. Peso temático zero e restrições físicas continuam absolutos. Nenhum slider pode desativar validações, impor grid global ou permitir sobreposição.

### 15.1 Fluxo e interface
Selecionar perfil → Personalizar mapa (opcional) → selecionar tamanho e editar sliders com valor numérico e descrição → Gerar prévia → revisar briefing → confirmar missão. Oferecer Restaurar padrões do perfil, Nova seed, Cancelar e Aplicar. Alterar um parâmetro invalida o manifesto anterior e a confirmação; não regenerar Actors a cada movimento do slider. Gerar prévia lógica assíncrona ao aplicar, com cancelamento e descarte de respostas obsoletas. Exibir contagem de chunks, área estimada, proporções efetivas, conexões e status; respeitar a política de revelação da planta definida na seção 11. Em multiplayer, somente host edita; clientes recebem configuração resolvida e manifesto aprovado. Não expor ferramentas de debug ou dados de gameplay no briefing normal.

### 15.2 Contrato e precedência
Resolver configuração na ordem: defaults versionados do perfil → variação determinística opcional apenas nos campos sem override → overrides explícitos → validação de limites e restrições do perfil. Não sortear novamente valores explicitamente escolhidos pelo jogador. Guardar valores solicitados e resolvidos, perfil, seed, versões e hash no manifesto. Rejeitar valores inválidos com mensagem clara; não alterar silenciosamente escolhas. Mesma seed com configuração diferente pode produzir outro mapa; reproduzir exige configuração resolvida e versões iguais. Copiar/exportar configuração completa, não somente seed. Restaurar padrões remove overrides. A confirmação fixa o manifesto e a montagem usa exatamente esse resultado.

### 15.3 Critérios de aceite adicionais
- Os seis perfis carregam seus percentuais originais e permitem personalização sem alterar o DataAsset base.
- MAP-01 bloqueia áreas abertas ao céu mesmo com tentativa de override via JSON/rede.
- Testar mínimos, máximos, combinações extremas e restauração dos padrões; todos os mapas publicados continuam conectados e sem sobreposição.
- Verificar efeito estatístico dos controles em lotes de seeds; não exigir monotonicidade de cada mapa isolado.
- Alterar tamanho ou slider invalida prévia; confirmar usa o hash do último manifesto válido. Falha de geração não inicia partida.
- Clientes não conseguem alterar configuração autoritativa; reprodução por seed e configuração exportada é verificável.
- Não implementar spawns, loot, objetivos ou zonas seguras nesta etapa.


### 15.4 Seleção independente do tamanho — requisito obrigatório (revisão 1.2)
O perfil define tema e pesos de salas, não limita a categoria de tamanho. Exibir seletor de tamanho antes dos sliders, com cinco opções e seus intervalos inclusivos:

| Categoria | ID estável sugerido | Chunks |
|---|---|---|
| Muito pequeno | VerySmall | 6–10 |
| Pequeno | Small | 11–18 |
| Médio | Medium | 19–30 |
| Grande | Large | 31–45 |
| Muito grande | VeryLarge | 46–65 |

Defaults: MAP-01 Medium; MAP-02 Large; MAP-03 Large; MAP-04 Medium; MAP-05 VeryLarge; MAP-06 Medium. Modo Padrão usa o default; alterar tamanho ativa Personalizado. Restaurar padrões ou selecionar outro perfil restaura seu tamanho padrão. O host controla o tamanho em multiplayer.

Resolver categoria antes de gerar alas e chunks. Sortear TargetChunks deterministicamente dentro do intervalo da categoria selecionada usando substream versionado dedicado ao orçamento. O tamanho conta todos os chunks jogáveis, inclusive corredores e externos. Não redimensionar artificialmente os modelos para cumprir a contagem. Ajustar número de alas e distribuição espacial ao orçamento; não exigir todas as 25 salas em mapas pequenos. Manter pesos temáticos e restrições absolutas do perfil. Não publicar mapa abaixo do orçamento escolhido: executar retries determinísticos limitados e reportar falha se não houver solução válida, sem trocar categoria silenciosamente.

Persistir categoria solicitada e resolvida, intervalo e TargetChunks no manifesto, exportação e hash canônico. Alterar tamanho invalida preview e confirmação; briefing mostra categoria e quantidade efetiva conforme política de revelação. A montagem carrega o mesmo manifesto confirmado.

Aceite: testar as 30 combinações perfil × tamanho com múltiplas seeds; verificar limites, determinismo, conectividade, ausência de sobreposição, restrições temáticas, restauração do padrão, invalidação de preview e autoridade do host. Intervalos permanecem parâmetros iniciais de balanceamento, não limites definitivos de desempenho.


## 16. Anexos normativos e decisões técnicas propostas
O arquivo catalog.json é a fonte de dados inicial para importar os 150 pesos, 625 afinidades, 24 contornos e seis perfis. As afinidades, dimensões mínimas e fórmulas adicionais desta revisão são propostas de engenharia, não balanceamento aprovado. Em caso de conflito, as premissas congeladas e os requisitos de segurança estrutural prevalecem. Não confundir a implementação de referência com a UE5 final.

### 16.1 Contornos normalizados
Cada vértice (u,v) é multiplicado por largura e profundidade em metros. G01 exige largura=profundidade; G02 permite razão variável. Arestas consecutivas, incluindo fechamento, são candidatas a encaixe se comprimento e folga forem suficientes. Manter ordem anti-horária, espelhamento com inversão de ordem, sem auto-interseção. Recortes podem variar ±10% da dimensão local, rejeitando gargalos; curvas facetadas são aproximações, não arcos exatos. Não obrigar todas as formas a todas as funções.

| ID | Família | Vértices normalizados |
|---|---|---|
| G01 | Quadrado | (0,0) (1,0) (1,1) (0,1) |
| G02 | Retângulo | (0,0) (1,0) (1,1) (0,1) |
| G03 | Trapezoidal | (0,0) (1,0) (0.8,1) (0,1) |
| G04 | Pentagonal | (0,0) (1,0) (1,0.5) (0.5,1) (0,0.5) |
| G05 | Hexagonal | (0.25,0) (0.75,0) (1,0.5) (0.75,1) (0.25,1) (0,0.5) |
| G06 | Octogonal | (0.2,0) (0.8,0) (1,0.2) (1,0.8) (0.8,1) (0.2,1) (0,0.8) (0,0.2) |
| G07 | Diagonal | (0,0) (1,0) (1,0.35) (0.35,1) (0,1) |
| G08 | Semicircular | (0,0) (1,0) (1,0.5) (0.93,0.75) (0.75,0.93) (0.5,1) (0.25,0.93) (0.07,0.75) (0,0.5) |
| G09 | L | (0,0) (1,0) (1,0.45) (0.55,0.45) (0.55,1) (0,1) |
| G10 | T | (0,0) (1,0) (1,0.4) (0.7,0.4) (0.7,1) (0.3,1) (0.3,0.4) (0,0.4) |
| G11 | U | (0,0) (1,0) (1,1) (0.7,1) (0.7,0.45) (0.3,0.45) (0.3,1) (0,1) |
| G12 | Z | (0,0) (0.75,0) (0.75,0.25) (1,0.25) (1,1) (0.25,1) (0.25,0.75) (0,0.75) |
| G13 | S | (0,0) (0.75,0) (0.75,0.25) (1,0.25) (1,0.75) (0.5,0.75) (0.5,1) (0,1) (0,0.5) (0.25,0.5) (0.25,0.25) (0,0.25) |
| G14 | H | (0,0) (0.25,0) (0.25,0.25) (0.75,0.25) (0.75,0) (1,0) (1,1) (0.75,1) (0.75,0.75) (0.25,0.75) (0.25,1) (0,1) |
| G15 | Cruz | (0.3,0) (0.7,0) (0.7,0.3) (1,0.3) (1,0.7) (0.7,0.7) (0.7,1) (0.3,1) (0.3,0.7) (0,0.7) (0,0.3) (0.3,0.3) |
| G16 | Escalonada | (0,0) (1,0) (1,0.4) (0.75,0.4) (0.75,0.7) (0.5,0.7) (0.5,1) (0,1) |
| G17 | Assimétrica | (0,0) (0.7,0) (1,0.35) (1,1) (0.3,1) (0.3,0.65) (0,0.65) |
| G18 | Nicho lateral | (0,0) (1,0) (1,0.3) (0.75,0.3) (0.75,0.7) (1,0.7) (1,1) (0,1) |
| G19 | Anexo | (0,0) (0.7,0) (0.7,0.25) (1,0.25) (1,0.75) (0.7,0.75) (0.7,1) (0,1) |
| G20 | Recuo duplo | (0,0) (1,0) (1,0.25) (0.75,0.25) (0.75,0.75) (1,0.75) (1,1) (0,1) (0,0.75) (0.25,0.75) (0.25,0.25) (0,0.25) |
| G21 | Chanfrada | (0,0) (1,0) (1,0.65) (0.65,1) (0,1) |
| G22 | Expansão central | (0,0) (0.65,0) (0.65,0.2) (1,0.2) (1,0.8) (0.65,0.8) (0.65,1) (0,1) |
| G23 | Curva lateral | (0,0) (0.5,0) (0.8,0.1) (1,0.35) (1,0.65) (0.8,0.9) (0.5,1) (0,1) |
| G24 | Multifacetada | (0,0) (0.75,0) (1,0.25) (1,0.75) (0.5,1) (0,0.75) |

### 16.2 Fichas funcionais iniciais
Os kits da seção 4 são o núcleo visual; instanciar ao menos um exemplar dos elementos característicos quando disponível. Props opcionais universais: lixo, papel, luminária, sinalização, caixas, decals. Portas comuns 1,2 m livres; garagem exige abertura veicular dimensionada ao asset. Banheiros e descontaminação exigem privacidade; salas técnicas exigem folga de manutenção. Preferências geométricas não são proibições: testar footprint, acesso e circulação antes de aceitar.

| Sala | Área mínima m² | Largura livre inicial m | Janela preferencial |
|---|---:|---:|---|
| S01 Escritório | 12 | 3 | exterior |
| S02 Reuniões | 20 | 3 | exterior |
| S03 Recepção | 18 | 3 | exterior |
| S04 Depósito | 12 | 3 | exterior |
| S05 Dormitório | 12 | 3 | exterior |
| S06 Descanso | 15 | 3 | exterior |
| S07 Refeitório | 28 | 3 | exterior |
| S08 Banheiro | 8 | 2.5 | high |
| S09 Vestiário | 12 | 3 | high |
| S10 Segurança | 12 | 3 | observation |
| S11 Manutenção | 18 | 3 | exterior |
| S12 Enfermaria | 18 | 3 | exterior |
| S13 Laboratório | 24 | 3 | observation |
| S14 Sala técnica | 10 | 2.5 | high |
| S15 Sala vazia | 6 | 2.5 | exterior |
| S16 Contenção | 24 | 3 | observation |
| S17 Descontaminação | 12 | 3 | none |
| S18 Servidores | 16 | 3 | none |
| S19 Produção | 45 | 4 | exterior |
| S20 Máquinas | 24 | 3 | exterior |
| S21 Garagem/hangar | 45 | 4 | exterior |
| S22 Centro cirúrgico | 25 | 4 | exterior |
| S23 Necrotério | 20 | 3 | none |
| S24 Cozinha | 16 | 3 | exterior |
| S25 Área comercial | 25 | 3 | exterior |

### 16.3 Afinidade completa
A matriz 25×25 em catalog.json é simétrica nesta versão. Índices seguem S01–S25. Diagonal 1,6; pares especiais 2,2; mesmo grupo 1,5; neutro 1; demais 0,75. Nenhuma afinidade elimina uma sala elegível. Para vários vizinhos, usar média geométrica dos fatores e interpolar com 1 pelo controle de coerência. Sem vizinhos atribuídos, fator 1. A matriz pode tornar-se direcional em versão futura.

### 16.4 Matemática dos controles
Normalizar sliders por 100. Complexidade g: probabilidade de família não básica = g; escolher entre famílias complexas com pesos internos editáveis, inicialmente uniformes. Angular a: probabilidade de aceitar orientação não ortogonal ao referencial da ala = a; testar diferença angular módulo 90° com tolerância inicial 5°. Transições de ala podem escolher orientação nova com a mesma regra. Offset o: t = (L-C)/2 + (U-0,5)(L+C-2d)o, U uniforme; limitar ao intervalo válido. Compactação c: selecionar candidato com peso exp(-3c D/R), D distância ao centroide do conjunto, R raio médio com mínimo de 1 m; usar amostragem de fronteiras, não obrigar preenchimento retangular. Externos e corredores: sorteio categórico exclusivo com probabilidades e e k, restante interno. Loops: sortear uma vez por par de arestas elegível com probabilidade l; validar folgas. Identidade e diversidade: fórmulas da seção 8. Degradação d: sortear estado por pesos de distribuição binomial de ordem 3: (1-d)^3, 3d(1-d)^2, 3d²(1-d), d³; estados preservado, abandonado, saqueado, devastado. Não mudar geometria por degradação.

### 16.5 Corredores e alas
Reto: faixa longitudinal; L: duas faixas ortogonais; T: três braços; cruzamento: quatro braços; diagonal: faixa rotacionada; deslocado: duas faixas paralelas ligadas por trecho transversal; U: três faixas; curvo: faixa facetada. Construir por união poligonal de faixas com largura livre constante, sem gargalos. Fim cego é variante de acesso; paralelo é arranjo de dois corredores. Orçamento de alas: muito pequeno 1; pequeno 1–2; médio 2–4; grande 3–5; muito grande 4–7. Distribuir chunks com mínimo 2 por ala quando possível; transições contam no orçamento. Uma ala tem origem, orientação, passo de referência e membros. Para iniciar outra ala, selecionar aresta de transição compatível, fixar sua orientação a partir do primeiro chunk e crescer localmente; não simplesmente rotular chunks independentes depois.

### 16.6 Interface integrada e contrato de confirmação
Tela única de configuração: perfil, tamanho, seed, modo padrão/personalizado, 11 sliders agrupados em estrutura/distribuição/identidade, restaurar, gerar prévia, cancelar e confirmar. Em desktop, controles à esquerda e planta à direita; em telas estreitas, abas Configuração e Prévia. Prévia tem zoom, pan, legenda, status, métricas e hash. Sandbox adicional: inspeção por chunk, modos função/geometria/ala, grids locais, nomes, janelas e exportação. Estados Idle, Dirty, Generating, Valid, Failed, Confirmed, Loading. Cada solicitação recebe revisionId; descartar respostas antigas. Confirmar somente se revisionId e hash correspondem ao manifesto válido atual. Host replica configuração e manifesto confirmado; clientes não regeneram por conta própria para iniciar. Briefing completo/parcial permanece decisão de UX; implementar política configurável, sem revelar gameplay.

### 16.7 Critérios rastreáveis
| ID | Verificação |
|---|---|
| MAP-001/002 | Repetição de hash; 30 combinações perfil/tamanho, orçamento exato |
| MAP-003–009 | Contornos variados, dimensões independentes, encaixes por aresta, teste de interseção robusto |
| MAP-010–014 | Testes estatísticos de pesos, afinidade, diversidade, loops e ausência de corredor central obrigatório |
| MAP-015–017 | Cobertura, paredes únicas, aberturas físicas e janelas válidas |
| MAP-018 | Alas explícitas e transições conectadas |
| MAP-019/020 | Nenhum sistema de spawn ou zona segura introduzido |
| UI-001 | Perfil, tamanho, seed e 11 sliders persistidos |
| UI-002 | Preview invalidado após alteração; briefing e partida usam mesmo manifesto |
| NET-001 | Host autoritativo; cliente rejeita manifesto divergente |

### 16.8 Gate de entrega
Codex deve apresentar resultados reais de testes e screenshots do sandbox, comparar seeds 435109237 e 695165094 com a direção visual V5 e registrar métricas de geração. Não declarar concluído enquanto houver mapas desconectados, sobrepostos ou abaixo do orçamento. O anexo de referência é um demonstrador lógico, não substitui o solver UE5, montagem, NavMesh, nem os testes multiplayer.
