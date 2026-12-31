# Geração procedural V6.3

O pré-lobby gera a planta selecionada e usa seu manifesto como fonte para a partida. O servidor monta o cenário e replica o manifesto, incluindo a versão do gerador, o catálogo, a seed e o hash.

| | Legacy V5 | Procedural V6 |
|---|---|---|
| Planejamento | Crescimento incremental do gerador poligonal existente | Grafo de circulação e alas planejados antes do encaixe físico |
| Orçamento | Chunks do catálogo legado | Salas, corredores e exteriores calculados separadamente |
| Geometria | Formas e dimensões do V5 | Envelopes por função, corredores estratificados, chanfros e encaixes por aresta |
| Seleção | Primeiro candidato válido | Maior nota entre 3–5 candidatos válidos, com recuperação determinística |
| Inserção e extração | Regras originais | Salas elegíveis e distância estimada pelo grafo de circulação |

## Uso

1. No pré-lobby, escolha modo de jogo, missão e dificuldade. Abra **Personalizar mapa e briefing**.
2. Selecione perfil, tamanho, preset e organização. Digite uma seed decimal ou escolha **Sortear seed**.
3. Selecione **Gerar prévia**. Confira a versão, a organização resultante e a nota antes de confirmar.
4. Abra **Configurações avançadas de geração** para ajustar os percentuais. Em builds de desenvolvimento, o seletor alterna Legacy V5 e Procedural V6. O ajuste padrão da versão também está disponível em **Project Settings → BREACH - Geração arquitetônica V6**.

## Parâmetros

Além dos 12 ajustes do V5, o V6 acrescenta densidade de salas, comprimento e variação dos corredores e frequência de chanfros. Os presets Compacta, Misto, Corredores longos, Aleatório e Personalizado ajustam a circulação independentemente dos padrões Linear, Ramificada, Radial, Híbrida e Aleatória.

Em Project Settings, o V6 permite ajustar os cinco intervalos de orçamento, multiplicadores dimensionais, pesos da organização aleatória, número de candidatos e distância mínima relativa de extração. O perfil continua controlando pesos temáticos e o limite de áreas externas.

## Laboratório

- Em **Configurações avançadas de geração**, alterne as camadas de alas, geometria, funções, pontos de jogo, infectados e rotas. Use a roda para zoom, arraste para mover e clique em um cômodo para inspecionar.
- Fixe a planta atual, gere outra com a mesma seed e alterne a referência para comparar V5 e V6 ou duas configurações do V6.
- Use **Sortear spawn e extração** para reavaliar inserção e destino no mesmo candidato. Se a nova combinação não atender ao plano da missão, a prévia exibe o erro.
- No console do menu, `BreachSimularSeeds 100 42` ou `BreachSimularSeeds 1000 42` gera arquivos CSV e JSON em `Saved`. `BreachSimularParametro 13 100 42` mantém as seeds e percorre 0%, 25%, 50%, 75% e 100%. Índices 0–11 seguem a ordem dos controles legados. Índices 12–15 são densidade, comprimento, variação e chanfros. Os limites oficiais de cada perfil continuam valendo.

As seeds 42 e 63001 podem ser usadas para reproduzir comparações futuras. As ferramentas de lote registram tempo, falhas, nota e composição. Nenhum lote foi executado nesta entrega.

## Implementação

- **Criados:** `BreachMapV6.h` e `BreachMapV6.cpp` concentram as configurações, o grafo planejado, a geometria, o encaixe com índice espacial, a seleção de inserção e a pontuação.
- **Adaptados:** `BreachMap.h/.cpp`, `BreachMapV2.h`, `BreachMapV2Catalog.h/.cpp` e `BreachMapV2Geometry.cpp` compartilham serialização, geometria, paredes, marcadores e loot. O algoritmo de planejamento Legacy permanece no caminho anterior.
- **Integrados:** `BreachGameMode.cpp` consome os dados de versão, portas e cartões do V6. `BreachMapSetup.cpp`, `BreachMapPreview.cpp`, `BreachMapSimulator.cpp`, `BreachMenuMode.h/.cpp` e `BreachMenuWidget.h` conectam prévia, partida e laboratório.

O V6 valida encaixes, sobreposição, orçamento, estágios de acesso e requisitos reconhecidos pelo planejador das operações antes de escolher a planta. A montagem 3D, a IA, os materiais, o combate, a economia do Clássico e a validação física das operações continuam usando os sistemas do jogo.

## Limites e validação

- As rotas da prévia são estimadas pelo grafo e pelos vãos. A navegação dos agentes e o percurso físico do robô e do carrinho usam a validação em partida.
- Rotas alternativas são aproveitadas quando existe contato de arestas com folga. Os ciclos podem variar entre plantas e valores idênticos de conexão alternativa.
- Paredes curvas são aproximadas por segmentos. O simulador registra o tempo total de geração. Desempenho de navegação, montagem, memória, replicação tardia e jogabilidade dependem de medição em partida.
- O balanceamento econômico de rotas continua apoiado no diagnóstico das operações em runtime. A geração do candidato não simula a renda acumulada de combate.
- Não foram executados testes ou partidas de validação. Não há dados medidos de diversidade, sucesso por seed, regressão V5 ou multiplayer.
