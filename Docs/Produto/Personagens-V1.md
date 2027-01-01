# Personagens jogáveis V1

O pré-lobby oferece dez operadores. Seis são iniciais e quatro exigem conquistas. Cada ficha exibe as três afinidades e a habilidade inicial prevista. O personagem confirmado segue para a partida pelo identificador CHR e aparece no HUD. A escolha de arma inicial continua independente.

## Perfil e conquistas

Os requisitos ficam no catálogo `BreachCharacters.inl`. O perfil local guarda contadores acumulados, melhores marcas e desbloqueios no slot `BreachCharacterProfileV1`. A exploração conta a entrada física em cada cômodo uma vez por partida. A detecção usa o início de perseguição ou ataque do infectado. A morte é o evento de incapacitação disponível nesta versão.

O Architect recebe crédito por dispositivos concluídos. Os requisitos de barricadas aguardam o sistema de construção e reparo, que deverá chamar `RecordBarricadeWork` somente após uma ação válida.

## Sessão

A autoridade reserva um índice por jogador ativo durante a entrada na partida. O perfil local é validado antes do início da partida solo. O pré-lobby atual é local. A seleção remota simultânea, a validação de conquistas remotas, a indicação de operador ocupado no lobby e a recuperação de reservas em reconexão dependem de um lobby em rede e de uma identidade persistente de sessão.

## Conferência no jogo

1. Abra `Jogar BREACH.bat` e entre em **Jogar → Personagem**.
2. Em um perfil novo, confira os seis personagens iniciais e abra a ficha de um bloqueado. A opção de confirmar deverá ficar desabilitada.
3. Confirme um personagem inicial, escolha a arma, gere a prévia e inicie a missão. Confira o codinome no HUD e a arma escolhida.
4. Na versão de desenvolvimento, use **Teste de personagens** para selecionar um operador bloqueado. Partidas iniciadas com essa opção não registram conquistas.
