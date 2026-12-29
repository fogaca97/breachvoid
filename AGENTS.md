# BREACH

Para criar ou substituir personagens, inimigos, equipamentos e assets de cenário, siga [a direção de arte do jogo](Docs/BREACH-Direcao-de-Arte.md) e a ficha do conteúdo correspondente. A identidade de marca e interface continua em [BV-BRAND-MASTER-001](Docs/BV-BRAND-MASTER-001.md).

Para localizar código, se `graphify-out/graph.json` estiver disponível, comece com `powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Graphify.ps1 query "símbolo ou sistema" --budget 1000` e abra os arquivos indicados. Confirme o comportamento no código. Para atualizar o grafo após mudanças estruturais, rode o mesmo script sem argumentos.
