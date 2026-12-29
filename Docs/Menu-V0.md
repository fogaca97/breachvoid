# Menu principal V0

BREACHVOID: LAST STAND abre em um corredor de contenção com câmera lenta, iluminação industrial, alertas vermelhos e névoa volumétrica. A cena usa geometria provisória do Unreal Engine e um material parametrizado para metal, sinalização e emissores.

A [especificação de identidade v2.0](BV-BRAND-MASTER-001.md) orienta novas telas e apresentações. Use a paleta central de `Source/Breach/BreachBrand.h` para manter a mesma semântica no menu, na pausa, no HUD e na arena. O título atual é editorial e o letreiro vetorial, o símbolo e os ícones derivados aguardam aprovação dos arquivos mestres.

## Executar

1. Abra `Breach.uproject` no Unreal Engine 5.9. Compile o módulo C++ caso o editor solicite.
2. Abra `Content/Maps/MainMenu.umap` se outro nível estiver aberto.
3. Use **Play → Standalone Game** para validar resolução, modo de exibição e saída em uma janela independente. O Play normal serve para pré-visualizar o menu e navegar até a arena.
4. Use **Jogar** para abrir o pré-lobby. Escolha mapa, personagem e arma e selecione **Iniciar partida**. Use o mouse, as setas ou o D-pad. **Enter** confirma e **Esc** volta. Em **Opções**, use **←/→** ou clique na linha para alterar o valor.

## Comportamento

- **Jogar** abre o pré-lobby solo. Cada categoria confirma ou cancela separadamente. A partida registra o perfil escolhido, carrega a `CombatArena` e equipa a arma confirmada.
- Cadastre IDs, referências e textos em `Source/Breach/BreachMatchSetup.h`. Mapas associam um nível ao perfil. Personagens apontam para subclasses de `ABreachPlayer`. Armas usam as malhas e o equipamento do protótipo, com `bPreviewOnly` para itens disponíveis só no Arsenal Dev. Ao adicionar malhas fora das pastas atuais, inclua os assets no cook.
- Os perfis de mapa compartilham a arena. A equipe tem uma posição local e cinco vagas visuais. O operador usa apresentação provisória e o catálogo de armas reaproveita as malhas do projeto para prévia 3D.
- Em **Dificuldade**, `1,00×` preserva a velocidade e a quantidade base. A velocidade vai de `0,25×` a `3,00×` e a quantidade de `0,00×` a `3,00×`, em passos de `0,25×`. Quantidade zero deixa a arena livre de infectados. God Mode começa desligado e impede perda de vida no modo solo. Os ajustes são mantidos ao reiniciar a rodada.
- As hordas usam marcadores acessíveis e navegáveis, a capacidade simultânea existente e o perfil atual. Por padrão, a primeira onda começa após 5 s, e a próxima é anunciada 12 s após limpar a anterior.
- **Opções** oferece resolução, janela, janela sem bordas, tela cheia, presets de qualidade e volume geral. O modo sem bordas usa a resolução da área de trabalho.
- A mudança de vídeo é aplicada como teste. Use **Manter** em até 12 segundos para gravar a configuração. O botão de restauração ou o fim da contagem devolve o modo anterior. Qualidade e volume são gravados em `GameUserSettings.ini` após aplicar. O volume é pré-visualizado e volta ao valor anterior ao sair de Opções sem aplicar.
- **Sair** pede confirmação. A ação inicial na tela de confirmação é **Voltar**.

## Arquitetura e arquivos

| Arquivo | Responsabilidade |
| --- | --- |
| `Content/Maps/MainMenu.umap` | Mapa de entrada exclusivo. Configura `BreachMenuMode` nos World Settings e contém o ator do corredor. |
| `Content/Menu/M_Containment.uasset` | Material de superfície compartilhado com parâmetros de cor, metal, rugosidade e emissão. |
| `Source/Breach/Menu/BreachMenuScene.h/.cpp` | Geometria modular provisória, materiais por superfície, névoa, iluminação e câmera. |
| `Source/Breach/Menu/BreachMenuWidget.h/.cpp` | Interface UMG nativa responsiva, foco, navegação e transições entre telas. |
| `Source/Breach/Menu/BreachMenuMode.h/.cpp` | GameMode sem personagem, PlayerController de entrada e persistência via subclasse de `UGameUserSettings`. |
| `Source/Breach/Breach.Build.cs` | Dependências de UMG e Slate no módulo existente. |
| `Config/DefaultEngine.ini` | Mapa inicial e classe de configurações. Mantém o GameMode global do combate. |
| `Config/DefaultGame.ini` | Inclui os dois mapas na lista para empacotamento. |

Para adicionar seleção de personagem ou lobby, acrescente uma página ao widget e encaminhe a ação ao PlayerController do menu. Hoje ele abre a arena diretamente. O ator de cenário não depende da navegação ou do fluxo de partida.

## Limitações da V0

- O corredor e a marca são provisórios. O menu não adiciona trilha sonora ao projeto. O volume altera o ganho geral do dispositivo de áudio do Unreal.
- As opções de vídeo devem ser verificadas em Standalone ou em um executável. O viewport incorporado ao editor usa as dimensões do próprio editor.
- O empacotamento final e o teste com controle físico são validações separadas.

## Validação em Windows

- Build `BreachEditor Win64 Development` concluído no Unreal Engine 5.9.
- Menu renderizado em 1280 × 720 e 960 × 540. As telas de opções e confirmação ficaram legíveis sem sobrepor a porta.
- Navegação testada com mouse e teclado, incluindo navegação vertical, ajuste horizontal, confirmação de vídeo e encerramento pelo menu.
- `Jogar` carregou `CombatArena` com `BreachGameMode`, confirmado no log e na janela jogável.
- Configuração de teste confirmada, gravada e recarregada após reiniciar com janela em 960 × 540, qualidade média e volume geral em 90%. A validação usou um arquivo separado em `Saved/MenuValidation`.
