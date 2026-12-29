# Geração de mapas V2

No pré-lobby, abra a configuração do mapa, escolha perfil, tamanho e seed, ajuste os percentuais e gere a prévia. A confirmação leva o manifesto aprovado ao modo de jogo, que verifica o hash e usa o mesmo contorno, conexões e aberturas para montar a partida.

O controle **Chance de salas com pé-direito alto** sorteia salas internas com 6,40 m de altura. O padrão é 25%, a altura comum é 4 m e a prévia informa quantas salas altas entraram no manifesto.

O perfil de hordas (`UBreachHordeProfile`) define orçamento, crescimento, ritmo e regras de distância e visão. No padrão, começam com seis inimigos no solo, crescem em média 1,5 por rodada e somam três por jogador adicional antes do multiplicador de população. A capacidade simultânea começa em seis, sobe um inimigo a cada quatro rodadas e respeita o teto de desempenho do mapa. A distância mínima padrão é 8 m. Na sala inicial, após uma busca sem ponto oculto ou fora do campo de visão, o diretor pode usar um ponto visível que ainda cumpra distância, espaço livre e rota navegável.

O catálogo original está em `Content/BreachMapV2/catalog.json`. `BreachMapV2Geometry.cpp` resolve e verifica o layout. `BreachMapAssembly.cpp` monta a geometria e a colisão com placeholders. `BreachSession.cpp` recebe o descritor replicado durante a partida. O pré-lobby atual oferece o fluxo solo.

Em Development, a prévia oferece inspeção de chunks, alas, grids locais e exportação JSON. O comando de console `BreachSimularSeeds 100 435109237` grava os resultados em NDJSON no diretório Saved. Para carregar o gerador anterior, use a opção de viagem `?LegacyMap`.
