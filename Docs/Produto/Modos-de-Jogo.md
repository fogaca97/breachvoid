# BREACHVOID — Modos de jogo

No pré-lobby, selecione **Modo de jogo** antes de definir o mapa e confirmar a partida. O anfitrião fixa a regra para a sessão. O menu de pausa exibe a regra recebida do servidor.

| Regra | Clássico | Sobrevivência |
|---|---|---|
| Economia | Tesouraria, moedas por eliminação, portas pagas e estações | Sem moedas, compras ou estações |
| Portas | Fluxo original | Manual, forçada ou com cartão de equipe, conforme a seed |
| Munição convencional | Reserva por categoria, saque e compra | Reserva infinita para leve, média, cartuchos e pesada, com carregador e recarga |
| Munição especial | Fluxo original | Reserva infinita de explosivos, energia e combustível do Inferno, com recarga |
| Equipamentos | Fluxo original | Durabilidade por instância, kit de reparo, calor para armas de energia e granada de uso único |

Os dois modos usam o mesmo combate, arsenal, IA, hordas, inventário, geração procedural, personagens, missões e progressão. O limite de pesquisas por jogador por rodada continua em vigor. O saque de Sobrevivência redistribui o peso relativo dos resultados elegíveis ao retirar todas as categorias de munição e adicionar reparos e granadas de uso único. Os cartões são coletados para a equipe. Forçar uma porta faz ruído e pode ser interrompido.

## Configuração

Em **Project Settings → BREACH - Sobrevivência**, os valores iniciais são 25% para portas forçadas, 20% para portas com cartão, 2,5 s para forçar, reparo de 35%, peso de saque 8 para o kit e dissipação de 25 pontos de calor por segundo após 0,4 s sem atirar. O calor bloqueia o disparo em 100 e libera em 35. O percentual de reparo é aplicado ao máximo da arma equipada. O kit é consumido somente se recuperar durabilidade.

## Arsenal

A tabela deriva do cadastro atual. Para armas reparáveis, a durabilidade máxima é o arredondamento para cima de 140 dividido pelo dano base, multiplicado por 825, 594, 400 ou 244 conforme a raridade. Uma escopeta conta um cartucho. A perfuração conta um disparo. A Ripper contabiliza contato durante a ação contínua, em dez unidades por segundo.

| ID | Arma | Raridade | Dano base | Durabilidade máxima | Desgaste |
|---|---|---|---:|---:|---|
| P01 | Warden | Comum | 16 | 7425 | Disparo |
| P02 | Hammer | Incomum | 27 | 3564 | Disparo |
| P03 | Gemini X2 | Rara | 14 | 4000 | Disparo |
| SM01 | Viper | Comum | 12 | 9900 | Disparo |
| SM02 | Vector | Incomum | 9 | 9504 | Disparo |
| SM03 | Phantom | Rara | 16 | 3600 | Disparo |
| SM04 | Jackal | Incomum | 11 | 7722 | Disparo |
| AR01 | Vanguard | Comum | 17 | 7425 | Disparo |
| AR02 | Bastion | Incomum | 23 | 4158 | Disparo |
| AR03 | Falcon | Rara | 28 | 2000 | Disparo |
| AR04 | Cyclone | Rara | 12 | 4800 | Disparo |
| AR05 | Predator | Rara | 17 | 3600 | Disparo |
| SG01 | Bulldog | Comum | 38 | 3300 | Disparo |
| SG02 | Crusher | Incomum | 52 | 1782 | Disparo |
| SG03 | Rampage | Rara | 36 | 1600 | Disparo |
| SR01 | Spectre | Incomum | 49 | 1782 | Disparo |
| SR02 | Titan | Rara | 54 | 1200 | Disparo |
| SR03 | Ghost | Rara | 36 | 1600 | Disparo |
| MG01 | Sentinel | Incomum | 15 | 5940 | Disparo |
| MG02 | Guardian | Rara | 20 | 2800 | Disparo |
| MG03 | Avalanche | Épica | 13 | 2684 | Disparo |
| HW01 | Hellstorm | Lendária | 8 | ∞ | Indestrutível |
| HW02 | Inferno | Rara | 13 | ∞ | Indestrutível |
| HW03 | Havoc | Rara | 51 | 1200 | Disparo |
| HW04 | Obliterator | Épica | 54 | 732 | Disparo |
| HW05 | Leviathan | Lendária | 78 | ∞ | Indestrutível |
| HW06 | Shredder | Épica | 28 | 1220 | Disparo |
| ML01 | Fang | Comum | 26 | 4950 | Acerto |
| ML02 | Cleaver | Comum | 38 | 3300 | Acerto |
| ML03 | Breaker | Incomum | 64 | 1782 | Acerto |
| ML04 | Talon | Incomum | 44 | 2376 | Acerto |
| ML05 | Ripper | Rara | 16 | 3600 | Tempo em contato |
| ML06 | Executioner | Épica | 56 | 732 | Acerto |
| ML07 | Ravager | Rara | 21 | ∞ | Indestrutível |
| ML08 | Volt Gauntlet | Rara | 34 | 2000 | Acerto |
| ML09 | Revenant | Épica | 48 | 732 | Acerto |
| ML10 | Titan Cutter | Épica | 80 | 488 | Acerto |
| EX01 | Arc | Épica | 29 | 1220 | Disparo |
| EX02 | Pulsar | Épica | 42 | 976 | Disparo |
| EX03 | Rail | Lendária | 74 | ∞ | Indestrutível |
| EX04 | Frost | Épica | 16 | ∞ | Indestrutível |
| EX05 | Singularity | Lendária | 62 | ∞ | Indestrutível |
| EX06 | Annihilator | Lendária | 17 | ∞ | Indestrutível |
| EX07 | Disruptor | Épica | 43 | 976 | Disparo |
| EX08 | Corrosion | Épica | 20 | ∞ | Indestrutível |

## Arquivos da implementação

- **Regras e sessão:** `BreachSurvival.h`, `BreachGameMode.cpp`, `BreachSession.h`, `BreachSession.cpp`.
- **Combate e inventário:** `BreachPrototype.h`, `BreachPrototype.cpp`, `BreachPlayerInventory.cpp`, `BreachInventory.h`, `BreachInventory.cpp`.
- **Interface:** `BreachHUD.cpp`, `BreachVisuals.cpp`, `Menu/BreachLobby.cpp`, `Menu/BreachMenuWidget.h`, `Menu/BreachMenuWidget.cpp`.

As restrições já cadastradas para armas exclusivas de prévia continuam valendo. A granada reutiliza a interação de inventário e o combate da sessão. A validação em partida, incluindo regressão do Clássico, rotas das 15 missões e sessão cooperativa, está pendente por solicitação.
