# BREACH — Balanceamento de combate

Um acerto que passava a verificação D/R eliminava um infectado regular imediatamente. Chefes encerravam uma fase a cada acerto aceito. Só os perfis legados descontavam vida. O caminho de disparo aplica um impacto por traço ou varredura, e o servidor limita a cadência.

O impacto aceito agora desconta pontos de vida. A classe D controla se o ataque atravessa a resistência e a raridade continua sendo usada no sorteio de saque. Inimigos R2/R3 mantêm o ponto fraco R1 durante a recuperação, com acerto frontal na altura indicada. Chefes exigem uma janela de exposição e têm vida própria por fase. Armas D3 ficam disponíveis no saque e no arsenal dev.

| Região | Multiplicador |
|---|---:|
| Tronco lateral | 1,00× |
| Cabeça | 1,35× |
| Braço | 0,80× |
| Perna | 0,70× |
| Blindagem frontal R2/R3 | 0,65× |
| Ponto fraco exposto | 1,50× |

A Warden precisa de 6 impactos no tronco de um Errante. A Bastion precisa de 7 no tronco lateral de um Bruto e 11 pela frente blindada. O Corredor tem recuperação curta e 88 PV, com preparação maior e velocidade reduzida em relação à versão anterior. Essa diferença preserva a mobilidade como fonte de ameaça.

## Tabelas

- [Armas antes e depois](Armas-antes-depois.csv)
- [Inimigos antes e depois](Inimigos-antes-depois.csv)
- [Matriz de dano, impactos, TTK e munição nas 1.170 combinações](Matriz-impactos-e-TTK.csv)

O TTK começa no primeiro acerto e considera cadência, capacidade, custo por ataque e tempo de recarga quando o carregador precisa ser renovado. Supõe acertos consecutivos na mesma região, carregador cheio e recarga imediata. Os cálculos de dano e duração usam acertos sem crítico, exceto pela coluna de eliminação instantânea. Campos vazios indicam região indisponível ou classe incompatível. Para chefes, os impactos incluem todas as fases. O tempo calculado para eles exclui a espera pelas janelas de exposição e transições.

## Eliminações instantâneas em inimigos saudáveis

- **Leviathan:** acerto na cabeça de Errante, Corredor, Rastejante, Espreitador, Gregário ou Dormente.
- **Rail:** acerto na cabeça de Errante, Corredor, Rastejante, Espreitador ou Gregário. Vocalizador e Dormente exigem crítico na cabeça. Um crítico no tronco lateral também pode eliminar o Rastejante.

As duas armas são D3. Nenhum R2, R3 ou chefe saudável é eliminado em um único impacto.

## Arquivos e validação

- Dados e multiplicadores em `BreachArsenal.inl`, `BreachBestiary.inl`, `BreachCombat.h` e `BreachMap.h`.
- Resolução de acertos e integração em `BreachPrototype.h/.cpp`, `BreachSession.cpp` e `BreachInventory.cpp`.
- Seleção inicial e catálogo em `BreachMatchSetup.h`, `BreachGameMode.cpp`, `Menu/BreachLobby.cpp` e `Menu/BreachLibrary.cpp`.

As regiões usam a cápsula atual como aproximação. Precisão real, janelas dos chefes, cadência sob variação de FPS e consumo de munição durante partidas ficam para validação em jogo.
