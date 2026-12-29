# 4. Audio Design Document — BREACH V0.2

## 4.1 Direção sonora

O áudio apoia terror, ação pesada, orientação espacial e identificação de criaturas. Deve haver períodos prolongados de silêncio; música não deve antecipar as cartas ocultas ou indicar o número de inimigos restantes. O jogador ouve um perigo que se manifesta de forma diegética, não recebe um contador sonoro. O som das instalações varia com materiais, dimensões, clima, energia e oclusão. Todo áudio será próprio, licenciado ou produzido com autorização de uso comercial.

| Camada | Objetivo |
|---|---|
| Ambiência | Ventilação, maquinário, ruído estrutural, equipamentos, chuva e vento; identidade específica de ambiente. |
| Combate | Identidade exclusiva por arma, camadas de disparo, mecânica, recarga, impacto e acústica ambiental. |
| Criaturas | Sons reconhecíveis por tipo, variações de comportamento, distância, estado e mutação. |
| Personagens | Vozes próprias EN; falas contextuais e diálogos específicos entre personagens (roteiros e histórias futuros). |
| Interações | Feedback para pesquisa, item, porta, painel, medicamento, barricada e ações canceladas. |
| Interface | Toques discretos, confirmação, erro de ação, subida de nível e transição de rodada. |
| Trilha | Adaptativa, contextual, silenciosa em vários trechos; composição original, sem reproduzir música existente. |
| Comunicação | Voz por proximidade e rádio com tratamento/interferência que preserva inteligibilidade. |

## 4.2 Regras de eventos e mixagem

| Evento | Resposta / restrição |
|---|---|
| RoundStarted | Sinal sonoro discreto e diegético, sem indicar contagem/tipo sorteado. |
| SpawnManifested | Sons da criatura/entrada física; não tocar áudio que revele evento ainda oculto. |
| EnemyInvestigate | Passos, vocalização ou ruído coerente com tipo; sem identificação escrita obrigatória. |
| EnemyMutated | Alterar textura/vocalização e comportamento audível, comunicando mudança à equipe. |
| DamageResolved ineffective | Impacto característico e feedback não funcional; nenhuma confirmação falsa de eliminação. |
| DamageResolved effective | Som conforme arma, material e alvo, com reação localizada. |
| Reload stages | Sons nos marcos lógicos, suprimir partes futuras se ação cancelada. |
| LootResearch start/cancel/complete | Início sutil, cancelamento curto, resultado contextual; não revelar categoria antes do sorteio. |
| Item pickup/drop | Material/volume conforme item, confirmar commit autoritativo. |
| PlayerDown/Revive | Sinais de estado e apoio sem narrar informações de outros jogadores não percebidas. |
| AbilityChosen/LevelChanged | Feedback discreto, sem atrapalhar combate. |
| Door/Power/Barricade | Sons mecânicos e mudanças acústicas; barulho pode atrair inimigos, não gerar dano ambiental. |
| BossPhaseChanged | Identidade sonora própria e transição, sem informar número de fases pela UI. |
| Debrief | Tema breve conforme resultado confirmado. |

Propagação espacial: fontes 3D com atenuação, reverberação por volume acústico, oclusão por portas/paredes/geometria e material. Ajustar áudio através de pisos; sons distantes não devem parecer no mesmo cômodo. IA pode usar evento de ruído de jogo independente do volume definido pelo usuário; desligar efeitos no menu não torna personagem furtivo. Visualização/legenda de sons relevantes é opção de acessibilidade, sem revelar informação além do evento percebido.

Prioridades de mixagem [P]: voz e emergência relevantes, ataques próximos, equipamento do jogador, criaturas próximas, ambiente, trilha. Limitar simultaneidade, virtualizar fontes distantes e prevenir clipping em grandes hordas sem silenciar ameaças importantes. Canais separados master, música, efeitos, voz de personagens, chat, interface e ambiência quando útil. Opções de volume, mute, push-to-talk, proximidade/rádio e legendas com identificação de falante. Permitir reduzir picos e efeitos de conforto; configuração concreta a validar.

## 4.3 Trilha adaptativa

Estados propostos: Exploration (silêncio/ambiência), Contact (tensão a partir de ameaça percebida), Combat (camadas avolumadas conforme ação observável), Boss (identidade musical original quando encontro manifesta), Recovery/Intermission (redução baseada no estado confirmado), Debrief. Transições graduais e sem ritmos que funcionem como cronômetro. Nenhuma pista musical antecipa sorteios, quantidade restante, inimigo oculto ou mutação ainda não iniciada. Não empregar samples/canções de jogo existente.

## 4.4 Voz

Dez personagens com identidade vocal distinta, falas contextuais limitadas por cooldown, prioridade e repetição. Usar variantes de reação, aviso funcional, descoberta e apoio; não desenvolver roteiro, história pessoal ou diálogos definitivos nesta versão. Dublagem em inglês, subtítulos em inglês/português brasileiro. Contratar ou utilizar produção assistida por IA apenas sob direitos claros, sem clonagem não autorizada. Registrar língua, personagem, situação, prioridade e tamanho máximo do texto para localização.

## 4.5 Implementação e produção

MetaSounds, Sound Cues, submixes, volumes/reverberação e sistema de áudio espacial são opções técnicas, escolhidas conforme custos. Eventos de áudio usam IDs de gameplay e separam autoria de conteúdo da lógica. Reproduzir sons do próprio cliente com resposta rápida, votar estado autoritativo por eventos replicados quando necessário; não duplicar som por predição + confirmação. Áudio de voz deve continuar inteligível sob interferência: tratamento não altera informações de comunicação. Não armazenar conversas de voz por padrão.

| Entrega | Aceite |
|---|---|
| Protótipo | Sons provisórios originais/licenciados para arma, infectado, impacto válido/inválido, recarga, pesquisa, rodada e vida. |
| Vertical slice | Uma instalação com ambiência espacial, criaturas distintas, interação, música original contextual e mixagem escalável. |
| Alpha | Catálogo completo de eventos aprovados, dublagem quando conteúdo estiver definido, PT-BR/EN legendados. |
| Beta | Monitorar clipping/repetição, latência, oclusão, volume, headset/alto-falante e hordas; revisar acessibilidade e performance. |
| Demo/1.0 | Licenças verificadas, nenhum áudio temporário não autorizado, revisão de volume e consistência. |

Fonte de áudio deve ter manifesto (ID, procedência, direito de uso, duração, formatos, versões, canal, referência ao evento, idioma). Desenvolver bibliotecas por família sem reproduzir músicas, efeitos distintivos ou vozes de propriedade de terceiros. Não há material sonoro gerado neste pacote.
