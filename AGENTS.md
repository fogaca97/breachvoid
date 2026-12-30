# BREACH

Para criar ou substituir personagens, inimigos, equipamentos e assets de cenário, siga [a direção de arte do jogo](Docs/BREACH-Direcao-de-Arte.md) e a ficha do conteúdo correspondente. A identidade de marca e interface continua em [BV-BRAND-MASTER-001](Docs/BV-BRAND-MASTER-001.md).

Em toda solicitação sobre o BREACH, comece pela consulta ao Graphify, assim que a tarefa exigir acesso ao projeto. Antes de fazer buscas amplas ou abrir arquivos de implementação, rode `powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Graphify.ps1 query "símbolo ou sistema" --budget 350`. Se houver ambiguidade, use o caminho e o símbolo indicados pelo comando. Abra os arquivos relevantes e confirme o comportamento na fonte. Se o grafo estiver ausente ou desatualizado após uma mudança estrutural, rode o mesmo script sem argumentos para atualizá-lo. Use busca direta quando o grafo estiver indisponível ou não cobrir o conteúdo necessário.
