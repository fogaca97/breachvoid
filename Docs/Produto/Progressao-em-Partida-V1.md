# Progressão em partida V1

O catálogo de 75 habilidades e as dez árvores fixas ficam em `BreachSkills.h`. Os requisitos de XP e os multiplicadores dos ciclos ficam na seção `Breach.SkillProgression` de `Config/DefaultGame.ini`. O grau de apelação é reservado ao catálogo interno.

O jogador recebe a habilidade inicial ao entrar na partida. Eliminações atribuídas e itens de XP continuam usando os valores já configurados. O XP acumulado libera oportunidades em ordem de ciclo e nível. O primeiro e o segundo ciclos exigem uma escolha por linha. O terceiro concede a última opção de cada linha, em ordem, conforme o XP e as escolhas anteriores permitirem. As escolhas, o XP e os espaços ativos são controlados pelo servidor durante a sessão. Após completar a árvore, o XP continua sendo contado para estatísticas.

Abra o painel com **H**, navegue pelas setas e confirme com **V**. No painel, **Q** e **X** equipam uma habilidade ativa adquirida no espaço correspondente. Os controles podem ser alterados em `Config/DefaultInput.ini`. A interação continua em **E** e o atalho de arsenal em **K**.

Cada horda usa o maior nível efetivo da equipe no momento do planejamento para acrescentar inimigos, limitado pelo orçamento existente. Os ciclos posteriores mantêm o nível de ameaça 6. A seleção de categorias e as regras de spawn existentes continuam em uso.

## Comandos de desenvolvimento

Em partida solo de desenvolvimento, use o console com `BreachXP add 25`, `BreachXP burst 250`, `BreachXP level 4`, `BreachXP cycle`, `BreachXP reset`, `BreachXP status`, `BreachXP complete` ou `BreachXP validate`. O comando de nível avança até o limiar solicitado no ciclo atual. O comando de validação enumera os 243 caminhos do primeiro ciclo por personagem. Use **Teste de personagens** no pré-lobby para acessar os dez operadores.

A etapa 03 deverá implementar efeitos, duração e recarga das habilidades. A restauração após reanimação e reconexão depende dos sistemas correspondentes. A morte atual encerra a progressão e limpa os espaços ativos, mantendo o histórico da partida no estado do jogador.
