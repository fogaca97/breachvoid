# Efeitos funcionais das habilidades V1

Implementação disponível por compilação do projeto. O estado abaixo descreve a integração feita no código. A compilação não valida o balanceamento nem o comportamento em sessão.

- Implementadas: 38
- Parciais: 21
- Dependência pendente: 12
- Reservadas: 4

## Arquitetura e arquivos

- Novos: `BreachSkillEffects.cpp`, `BreachSkillTuning.h` e este relatório.
- Modificados: `BreachPrototype.h/.cpp`, `BreachProgression.cpp`, `BreachSkillInput.cpp`, `BreachGameMode.cpp`, `BreachHUD.cpp`, `BreachPlayerInventory.cpp`, `BreachInventory.h`, `BreachInventoryLayout.h`, `BreachSession.h`, `BreachMapAssembly.cpp`, `BreachMapV2Catalog.cpp` e `Config/DefaultGame.ini`.
- Os valores principais ficam em `[Breach.SkillEffects]`. O servidor valida habilidades adquiridas, escolhas, dispensa de saque e impacto. Os temporizadores ativos usam o relógio autoritativo e são associados ao ID de habilidade, independentemente do espaço equipado.
- Pesquisa, terminais compatíveis e tratamento passaram a ter duração para que os atributos de velocidade tenham um efeito real. A munição finita passou a respeitar o teto da categoria, calculado a partir das reservas do arsenal.
- Nenhum teste de partida, balanceamento, rede ou desempenho foi executado. Sem dados de execução, não há conclusão sobre combinações dominantes ou custo nas hordas maiores.

## Conferência manual

Abra `Jogar BREACH.bat` e use **H** para consultar as habilidades e **Q/X** para ativar as equipadas. Em desenvolvimento local, `BreachXP add 25` ou `BreachXP complete` liberam acesso às habilidades. Confirme as especializações de HAB-31, HAB-56 e HAB-57 no painel após adquirir a habilidade.

- **Combate:** compare disparos, recargas parciais, ataque corpo a corpo e dois infectados alinhados. Verifique os cronômetros antes e depois de trocar espaços ativos.
- **Defesa e movimento:** experimente empurrão, investida, corrida, armadura e dano crítico. Compare corredores abertos e portas fechadas.
- **Pesquisa e inventário:** segure **E** em uma caixa ou terminal. Com opções de saque, pressione o número mostrado para receber uma. Verifique os espaços adicionais, o limite da reserva e o tratamento.
- **Suporte e IA:** confira provocações próximas e cômodos descobertos adjacentes no mapa. Verificar auras entre computadores exige o fluxo de multiplayer do projeto.

## Matriz de implementação

| ID | Habilidade | Estado | Integração ou dependência |
| --- | --- | --- | --- |
| HAB-01 | Reflexos rápidos | IMPLEMENTADA | Reduz saque, troca e recarga. O tempo de manuseio bloqueia disparos e dirige a pose. |
| HAB-02 | Prontidão de combate | IMPLEMENTADA | Eliminação atribuída renova a janela de manuseio e recarga. |
| HAB-03 | Golpes rápidos | PARCIAL | Reduz intervalo corpo a corpo. Consumo por golpe depende de fôlego. |
| HAB-04 | Gatilho rápido | IMPLEMENTADA | Ajusta o intervalo semiautomático e mantém um disparo por comando. |
| HAB-05 | Fôlego extra | DEPENDÊNCIA PENDENTE | Depende de um recurso de fôlego consumido ao correr. |
| HAB-06 | Pesquisa rápida | IMPLEMENTADA | Reduz a duração de pesquisa por interação sustentada. |
| HAB-07 | Operador técnico | IMPLEMENTADA | Reduz a duração dos dispositivos eletrônicos com interação sustentada. |
| HAB-08 | Experiência de combate | IMPLEMENTADA | Aplica bônus a impactos diretos contra infectados. |
| HAB-09 | Brutalidade | IMPLEMENTADA | Aumenta dano dos ataques corpo a corpo. |
| HAB-10 | Balística avançada | IMPLEMENTADA | Aumenta dano de impactos diretos de armas de fogo. |
| HAB-11 | Controle de combate | PARCIAL | Reduz os dois eixos de recuo. A arma atual usa traçado central sem dispersão simulada. |
| HAB-12 | Golpe preciso | IMPLEMENTADA | Aumenta dano corpo a corpo em cabeça ou ponto fraco modelado. |
| HAB-13 | Mãos firmes | PARCIAL | Acelera retorno do recuo. Oscilação de mira ainda não possui sistema próprio. |
| HAB-14 | Sortudo | IMPLEMENTADA | Rola uma opção adicional com seleção autoritativa e limite de três opções. |
| HAB-15 | Franco-atirador | IMPLEMENTADA | Aplica bônus de ponto vulnerável além da distância configurada. |
| HAB-16 | À queima-roupa | IMPLEMENTADA | Aumenta dano de disparo abaixo da distância configurada. |
| HAB-17 | Escalada | IMPLEMENTADA | Acumula bônus por eliminações e expira com tempo desde a última. |
| HAB-18 | Perfuração | IMPLEMENTADA | Permite segundo impacto com retenção de energia e limite de dois alvos. |
| HAB-19 | Reflexos de combate | PARCIAL | Detecta alvo inédito dentro do campo de visão e melhora o saque. Entrada em mira depende de ADS. |
| HAB-20 | Sede de sangue | PARCIAL | Melhora cadência corpo a corpo. Redução de consumo depende de fôlego. |
| HAB-21 | Investida | IMPLEMENTADA | Avança em etapas varridas com colisão e desequilibra infectados leves. |
| HAB-22 | Empurrão | IMPLEMENTADA | Afeta até cinco infectados leves visíveis, com deslocamento e interrupção. |
| HAB-23 | Provocação | PARCIAL | Prioriza o jogador e reproduz um som espacial. Falta percepção auditiva e seleção por caminho. |
| HAB-24 | Disparada | IMPLEMENTADA | Impulso temporário de corrida, preservando impedimentos de postura. |
| HAB-25 | Imparável | DEPENDÊNCIA PENDENTE | Depende de penalidade de lentidão causada por ataque e estados de agarrão. |
| HAB-26 | Atacar e correr | PARCIAL | Concede impulso de velocidade após eliminação. Falta reserva de fôlego. |
| HAB-27 | Transposição | DEPENDÊNCIA PENDENTE | Depende de transposição de obstáculos com validação de destino. |
| HAB-28 | Blindagem reforçada | IMPLEMENTADA | Aumenta o teto da armadura, preservando a carga anterior; manutenção usa esse teto. |
| HAB-29 | Manutenção preventiva | IMPLEMENTADA | Restaura a armadura equipada sobrevivente uma vez por horda. |
| HAB-30 | Durão | IMPLEMENTADA | Absorve o primeiro ataque elegível depois de período sem dano. |
| HAB-31 | Resistência adaptativa | IMPLEMENTADA | Permite fixar redução para uma categoria R1–R3; exclui chefes. |
| HAB-32 | Médico de campo | PARCIAL | Acelera tratamento próprio. Falta reanimação de aliados. |
| HAB-33 | Líder nato | IMPLEMENTADA | Aura de recarga e interação sem empilhamento; solo recebe interação. |
| HAB-34 | Sentidos aprimorados | DEPENDÊNCIA PENDENTE | Depende de vocalizações direcionais dos infectados e de oclusão sonora. |
| HAB-35 | Pesquisa dupla | IMPLEMENTADA | Gera alternativas autoritativas e entrega uma escolha, com limite de três. |
| HAB-36 | Especialista em robótica | RESERVADA | Reservada para robótica. |
| HAB-37 | Especialista em defesa | RESERVADA | Reservada para defesa. |
| HAB-38 | Engenheiro militar | RESERVADA | Reservada para engenharia militar. |
| HAB-39 | Ambidestro | DEPENDÊNCIA PENDENTE | Depende de empunhadura dupla real e carregadores independentes no arsenal. |
| HAB-40 | Mestre das lâminas | DEPENDÊNCIA PENDENTE | Depende de dois slots corpo a corpo compatíveis e ataques alternados por mão. |
| HAB-41 | Especialista em armas duplas | RESERVADA | Reservada para integração futura com Ambidestro. |
| HAB-42 | Camuflagem | PARCIAL | Limita a aquisição de alvo novo após ficar parado e agachado. A IA atual não possui canais visual e sonoro completos. |
| HAB-43 | Irmão de armas | IMPLEMENTADA | Modificador de recuo por proximidade em equipe ou vida cheia em solo. |
| HAB-44 | Fogo concentrado | IMPLEMENTADA | Acumula por disparo contra o alvo principal e reseta ao errar, trocar ou expirar. |
| HAB-45 | Predador | PARCIAL | Conta ameaças próximas com linha livre; navegação de curta distância ainda não participa da consulta. |
| HAB-46 | Ceifador | IMPLEMENTADA | Admite segundo alvo dentro do volume do golpe, com dano secundário reduzido. |
| HAB-47 | Força bruta | PARCIAL | Desequilibra inimigos leves com imunidade de repetição. Falta parâmetro de impacto-base por arma. |
| HAB-48 | Perfil discreto | DEPENDÊNCIA PENDENTE | Depende de estímulos auditivos de passos e interações percebidos pela IA. |
| HAB-49 | Salva-vidas | PARCIAL | Bônus solo em vida crítica. Falta arraste de aliados incapacitados. |
| HAB-50 | Sucateiro | PARCIAL | Rola um recurso básico em pesquisa de miscelânea. Tabela usa kit médico ou reparo conforme o modo. |
| HAB-51 | Estrategista | IMPLEMENTADA | Mostra categoria de cômodos descobertos adjacentes pela conexão real. |
| HAB-52 | Sacrifício | PARCIAL | Consome recurso elegível e conserva vida mínima uma vez na partida. Reconexão autoritativa segue pendente. |
| HAB-53 | Instinto de sobrevivência | PARCIAL | Aplica janela de recarga no início da horda. Falta recuperação de fôlego. |
| HAB-54 | Alcance ampliado | PARCIAL | Estende alcance com queda na faixa extra. O traçado anterior não possuía curva própria para deslocar. |
| HAB-55 | Marcha forçada | IMPLEMENTADA | Melhora a caminhada com arma, fora da corrida e do transporte de missão. |
| HAB-56 | Especialização ofensiva | IMPLEMENTADA | Escolha permanente de combate próximo ou à distância, com bônus de dano. |
| HAB-57 | Especialista em armamento | PARCIAL | Escolha por categoria real da arma, com saque e recuo. Falta dispersão simulada. |
| HAB-58 | Preparação tática | PARCIAL | Entrega kit básico uma vez ou tenta deixar no chão. Lista configurável de equipamentos e restauração em reconexão pendentes. |
| HAB-59 | Último carregador | IMPLEMENTADA | Recuo e recarga melhoram com reserva baixa; exclui munição infinita. |
| HAB-60 | Recarga tática | IMPLEMENTADA | Reduz tempo quando a recarga começa com munição no carregador. |
| HAB-61 | Mochileiro | IMPLEMENTADA | Dois espaços gerais adicionais com movimentação e descarte pelo inventário. |
| HAB-62 | Carregador de munição | IMPLEMENTADA | Reserva máxima por categoria em +30%, sem preencher munição. |
| HAB-63 | Arrombador | IMPLEMENTADA | Reduz abertura forçada e preserva travas e verificações de missão. |
| HAB-64 | Fortificador | DEPENDÊNCIA PENDENTE | Depende de construção e reparo de barricadas em pontos autorizados. |
| HAB-65 | Engenharia improvisada | DEPENDÊNCIA PENDENTE | Depende de fluxo de reparo com duração, materiais e cancelamento de barricadas e dispositivos. |
| HAB-66 | Sangue frio | DEPENDÊNCIA PENDENTE | Depende de uma componente de oscilação de mira causada por ferimentos. |
| HAB-67 | Último sobrevivente | PARCIAL | Redução por equipe incapacitada ou janela solo em vida crítica. Falta estado formal de incapacitação e reconexão. |
| HAB-68 | Adrenalina | PARCIAL | Aumenta movimentação ao cruzar vida crítica. Falta restaurar fôlego. |
| HAB-69 | Execução | IMPLEMENTADA | Aplica dano adicional abaixo do limiar e usa valor distinto para chefes. |
| HAB-70 | Caçador de aberrações | IMPLEMENTADA | Aplica dano adicional aos IDs ENM-15 a ENM-18 e chefes. |
| HAB-71 | Discrição tática | DEPENDÊNCIA PENDENTE | Depende de supressor funcional e eventos auditivos da IA. |
| HAB-72 | Especialista em contenção | IMPLEMENTADA | Aumenta a duração de isca e torreta já existentes. |
| HAB-73 | Paramédico | PARCIAL | Permite tratamento em caminhada lenta no solo. Falta arraste com arma secundária em coop. |
| HAB-74 | Reserva de emergência | IMPLEMENTADA | Adiciona espaço exclusivo de medicamentos, compatível com Mochileiro. |
| HAB-75 | Veterano | DEPENDÊNCIA PENDENTE | Depende de penalidade de velocidade calculada pelo peso do equipamento. |
