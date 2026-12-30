# Operações BREACHVOID

Em uma compilação Development, abra **Pré-lobby → Operação dev**. Cada clique avança a seleção. A sequência inclui a incursão legada, MIS-01 a MIS-14 e duas variantes explícitas de MIS-15. Gere a prévia e confirme a missão. Se o plano não tiver posições ou passagem compatíveis, gere outra seed. O código verifica o hash do plano novamente ao abrir a partida.

| Operação | Caminho |
|---|---|
| MIS-01 | Recolher as amostras necessárias em salas elegíveis e extrair. |
| MIS-02 | Dar energia ao robô, iniciar retorno, acompanhar, reativar após ataques e extrair. |
| MIS-03 | Localizar a arena, eliminar definitivamente o chefe e extrair. |
| MIS-04 | Destruir os três equipamentos estratégicos a tiros e extrair. |
| MIS-05 | Abrir duas entradas, reunir operadores vivos na sala, ativar alarme, aguardar o fechamento e eliminar invasores internos. Vitória local. |
| MIS-06 | Iniciar e defender o download, recolher a unidade e extrair. |
| MIS-07 | Acionar transmissor, sobreviver até descobrir o destino e usar a extração após a chegada. |
| MIS-08 | Assumir o carrinho, entregar a carga e extrair. Enquanto vinculado, o jogador anda mais devagar e só dispara a secundária. |
| MIS-09 | Defender o túnel durante a retirada do comboio e extrair após a confirmação. |
| MIS-10 | Extrair dentro do prazo enquanto perigos estruturais anunciados são ativados. |
| MIS-11 | Obter a arma experimental, registrar eliminações causadas por armas experimentais e extrair. |
| MIS-12 | Investigar três pontos, destruir a origem revelada e extrair. |
| MIS-13 | Abrir todos os acessos, acionar o controle e eliminar infectados restantes após o bloqueio de novos spawns. Vitória local. |
| MIS-14 | Religar geradores e restabelecer iluminação progressivamente antes de extrair. |
| MIS-15 | Religar bombas. A variante de desenvolvimento escolhida determina vitória local ou extração. |

## Configuração e diagnóstico

- **Project Settings → BREACH - Operações de desenvolvimento** reúne durações de defesa, resgate, fechamento e colapso, duração de evento, durabilidade dos equipamentos e meta de eliminações experimentais. São valores provisórios. Os pesos de caixas, preços e regras comuns de inventário permanecem no sistema existente.
- **BreachEventoOperacao 1–6** no console do servidor local aciona apagão, isolamento, interferência de rádio, gás, alarme falso ou névoa. Os eventos começam desligados. O acionamento é recusado em fases incompatíveis. Gás e névoa afetam a leitura ambiental. Os eventos usam retorno automático.
- Os logs registram identidade da execução, seed por meio do manifesto, hashes, missão, fases, objetivos e interações aceitas. O mapa em partida usa o objetivo público. A origem secreta e o destino futuro do resgate ficam fora da apresentação até a revelação.
- Contagens de coleta e entrega são do grupo. A retirada segue a confirmação no terminal por um operador elegível, como no fluxo legado, até haver decisão de extração coletiva.

## Limites desta integração

Os alvos usam apresentação provisória. MIS-02 e MIS-08 verificam a folga do percurso planejado por volumes, simulando as folhas do percurso abertas. O log estima compras sem pagar duas vezes pela mesma porta e registra a primeira insuficiência de saldo com e sem reposição de munição, antes dos ganhos de combate.

Na MIS-13, só contam como candidatos a selamento os acessos entre setores externos e internos. O fechamento precisa preservar caminhos entre setores internos e rejeita batentes obstruídos ou isolamento de operadores e infectados vivos. Em uma seed sem acesso externo isolável, a operação registra esse resultado e bloqueia as novas entradas de infectados pelo serviço de spawn.

A política final de MIS-15, a frequência automática de eventos e a calibração dos modos permanecem abertas.

Não foram executados testes em partida ou multiplayer nesta entrega.
