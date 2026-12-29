# 3. Art Bible — BREACH V0.2

## 3.1 Direção visual

Meta aprovada: realismo próximo de produções AAA, sem copiar assets ou identidade de outros jogos. Os ambientes alternam atmosfera científica, industrial, militar e urbana; horror não exige escuridão constante. Materiais PBR, marcas de uso e sujeira controladas, detalhes de fabricação, superfícies coerentes. A leitura da ameaça prevalece sobre ornamentação. Escala humana e postura pesada, sem proporções cartoon. A origem detalhada da infecção, símbolos de organizações e história dos personagens não devem ser definidos pela equipe de arte antes da etapa narrativa.

| Sistema | Diretriz |
|---|---|
| Armas | Proporções realistas e silhuetas próprias; metal escuro, polímeros e acentos amarelo-ocre discretos; versão de primeira pessoa de alta fidelidade e versões otimizadas. Reutilizar conceito já aprovado pelo idealizador, sem recriar modelos de terceiros. |
| Personagens | Humanos realistas, distinguíveis por rosto/silhueta/vestuário; profissões e identidades funcionais, não uniformidade de classes. Roupas alternativas preservam identidade. |
| Infectados | Mutações biológicas complexas, silhueta fixa por tipo, sem variações aleatórias de rosto/roupa por tipo. Reconhecimento por proporção, postura, animação e som. |
| Chefes | Escala e anatomia distintas; vulnerabilidade legível pela forma e reação sem indicadores flutuantes. |
| Cenários | Coerência de arquitetura, escala, materiais, iluminação e objetos. Cenários internos/externos, múltiplos andares; geometria modular artesanal. |
| Clima e horário | Hora do dia definida no começo; clima muda durante exploração. Mapas possuem condições coerentes com seu tema. |
| Violência visual | Intensa, com reações a impactos, ferimentos e desmembramento localizado em criaturas ficcionais. Efeitos não substituem regra mecânica D/R. |
| Performance | Escalabilidade de iluminação, sombras, decalques, partículas, animação, geometria e pós-processamento. Realismo é meta artística, não promessa técnica. |

## 3.2 Linguagem de forma, paleta e UI

Paleta conceitual proposta [P] para interface e equipamentos, não regra rígida para todas as paisagens:

| Cor | Hex | Uso |
|---|---|---|
| Carbon Black | #14171B | Fundo da UI e superfícies neutras |
| Gunmetal | #252B31 | Painéis, aço, estruturas |
| Hazard Gold | #B58B43 | Identidade e destaques contextuais |
| Steel White | #E5E7E9 | Dados, texto, contraste |
| Critical Red | #A83D36 | Estado crítico |
| Operational Green | #66816D | Estado operacional |

Títulos técnicos condensados, números tabulares, texto de apoio legível; licenciar tipografia escolhida. Evitar cartões excessivamente arredondados, gradientes, hologramas ornamentais e barras exageradas. Estados também possuem forma/ícone/texto, não apenas cor. UI precisa suportar escalas e proporções diferentes e opções de daltonismo. A identidade visual deve ser reconhecível também sem logotipo: formas geométricas, contraste neutro, sinalização funcional e acabamento industrial.

Composição de HUD: número de rodada discreto na região superior; vida discreta e progressão em uma região inferior; arma e munição exata em outra região inferior; mira dinâmica central. Não mostrar contador de inimigos, barra de vida de criatura, feed de eliminações ou minimapa. Inventário sobreposto em grade 6+1, índices de atalhos; comparar item no contexto; mapa manual de tela cheia. Interface com visibilidade/tamanho/opacidade independentes. Menu principal 3D animado, ambiente próprio sem composição copiada de jogo existente.

## 3.3 Pipeline de assets

| Etapa | Entrega / critério verificável |
|---|---|
| Brief e conceito | ID, função, categoria, escala, silhueta, materiais, referência autorizada, vistas necessárias; aprovar direção antes de detalhar. |
| Blockout | Validar dimensões, peso visual, comprimentos, escala relativa a personagem/porta; corrigir proporção primeiro. |
| High poly | Detalhes de superfície e mecânicos visualmente coerentes, componentes separados onde animáveis; não produzir modelos funcionais de fabricação real. |
| Game ready | Topologia apropriada, pivôs, normais, colisões simplificadas, rig e deformações; orçamento adaptado ao uso. |
| UV e materiais | Texturas PBR (base color, roughness, metallic, normal e AO quando útil), sem luz pintada incoerente; nomear e documentar canais. |
| Animações | Rig, sockets, poses, clips e transições específicas quando exigido; cancelar preservando marcos de ação. |
| Otimização | LODs ou Nanite quando aplicável, instanciamento, materiais compartilhados, redução de sombras/VFX distantes. |
| Integração | Importação UE5, escala, validação de materiais, referência de dados, colisão, preview de gameplay, performance e evidência. |

Produção provisória primeiro: modelos simples, animações mínimas, sons provisórios licenciados/originais. Substituição gradual sem alterar contratos. Para o trabalho já existente de armas, preservar conceitos e revisões aprovadas; não assumir que arquivos anteriores estejam perfeitos ou integrados. A presença de ZIP/JPG não certifica qualidade game-ready. Revisar no Blender e na UE5 separadamente, quando autorizado. Nenhum asset aprovado deve ser sobrescrito sem versão.

### Manifesto mínimo de procedência

Para cada asset registrar ID, tipo, autor/origem, licença/termos aplicáveis, URL ou referência local, data, alterações, ferramenta de geração quando usada, direitos de uso comercial, restrições de redistribuição, textura/áudio dependente e arquivo-fonte. Assets duvidosos ficam fora do build. IA auxilia na produção, não substitui verificação visual, licenciamento, topologia e integração. Não incluir marcas, logotipos ou músicas protegidas sem direito adequado.

## 3.4 Armas, equipamentos e personagens

Armas: vista de primeira pessoa, vista lateral, silhueta em terceira pessoa, detalhes de material, partes animáveis e ficha de jogo. Não exagerar arredondamento, manter proporções do conceito aprovado. Mapeamento de animação deve abranger idle, movimento, mira, disparo, recarga, troca, inspeção, cancelamento e vazio. Acessórios têm sockets e compatibilidades explícitas. Equipamentos consumíveis, vestimenta e dispositivos automatizados precisam de estados visuais claros (disponível/ativo/consumido), sem crafting. A versão visual de item no chão deve ser identificável e não depender exclusivamente de texto.

Personagens: corpo realista, silhueta distinta, movimentos pesados, braços/armas/pernas visíveis em FPS. Cada um começa com item simples; não representar armadura, arma ou ferramenta equipável extra como vantagem oculta. Cosméticos alteram apenas apresentação; não mudam hitbox, percepção, alcance, recuo ou atributos. Face e traje definitivo aguardam aprovação de conceito.

Infectados: modelo e animação exclusivos por arquétipo. Diferenciar via postura e som; manter aparência fixa de tipo, salvo reações a dano, mutações aprovadas e estados de chefe. Reações físicas por região só são funcionais para dano eficaz; caso contrário, resposta superficial audiovisual. Desmembramento localizado não deve alterar resistência/contagem de rodada por erro. Chefes têm sinalização de fases por comportamento, forma, animação e som.

## 3.5 Ambiente modular

Cada módulo deve apresentar conectores declarados e pontos de entrada visíveis, pivô consistente, unidades padronizadas, footprint, alturas e colisões, limites de mobiliário, navegação e variantes. Conectores devem alinhar sem frestas; variações não bloqueiam corredores, portas, objetos interativos, spawns ou objetivos. Repetição limitada sem exigir geometria única para cada sala. Sinalização deriva de tipo/ID de setor, com textos localizados separados da arte. Acessos técnicos para inimigos precisam de legibilidade visual para os jogadores; não oferecer passagem jogável se regra proíbe.

| Família de módulo | Aplicação |
|---|---|
| Corredores/curvas/interseções | Conectar setores e fornecer navegação clara. |
| Salas pequenas | Pesquisa, encontros, barricadas e atividades contextuais. |
| Átrios/galpões | Grupos de inimigos e reposicionamento. |
| Contenção/laboratório | Identidade científica e encontros especiais. |
| Manutenção/segurança | Energia, painéis, portas e câmeras. |
| Ruas/pátios | Áreas externas amplas, linhas de visão e clima. |
| Escadas/elevadores | Verticalidade validada e acesso contínuo. |
| Segredos e saída | Acessos condicionais, locais autorizados de interação/evacuação. |

## 3.6 Iluminação, VFX, animações e conforto

Iluminação e sombras dinâmicas escaláveis: Lumen, Virtual Shadow Maps e Nanite são opções delegadas, condicionadas a plataforma e validação de recursos. Niagara para partículas, chuva, fumaça e efeitos volumétricos; Chaos para objetos selecionados, não destruição estrutural total. Ambientes externos têm clima variável, horário fixado por partida. Sem dano climático ou hazards letais. Ambientes escuros mantêm pistas de direção, lanterna integrada e leitura de silhueta. Cor/clarão não substitui informação necessária para acessibilidade.

Animações de movimentação pesadas e realistas; recarga própria por arma, interações principais animadas. Controle de estados técnico deve preservar marcos mesmo quando cancelar livremente. Braços, armas e pernas visíveis em FPS. Arraste, rastejo, reanimação, pesquisa, abrir porta e bancada/instalação de acessório apresentam ação legível. Evitar camera shake excessivo; controle de FOV, movimento de câmera, tremores, motion blur, flashes conforme configuração.

Sangue, ferimentos e cadáveres permanecem por tempo prolongado dentro de orçamento medido. Remoção gradual dos elementos mais antigos e menos relevantes, sem remover inimigo vivo ou afetar loot. Gore em contexto ficcional; prever redução de efeitos luminosos e opções de conforto. Classificação indicativa e política comercial serão avaliadas ao aproximar publicação.

## 3.7 Orçamento e qualidade

O objetivo é 60 FPS, com suporte a taxas superiores. Não há hardware mínimo escolhido. Proposta: criar orçamento por classe de asset após vertical slice, não estabelecer polígonos arbitrários antes de medir. Tamanho de texturas, número de materiais, quantidade de ossos, custo de partículas, LODs, instâncias, decalques e visibilidade têm planilha interna por mapa/asset e critérios de aprovação. Medir vista FPS, cenas com múltiplos jogadores e chefes, clima, hordas, corredor e área aberta. Predefinições de qualidade e ajustes individuais, resolução dinâmica e upscaling conforme compatibilidade. Tecnologia não é requisito quando alternativa produz resultado e desempenho melhores.

Aceite artístico: forma e acabamento correspondem ao conceito; escala coerente; nenhum clipping grave; texturas e materiais corretos; colisões funcionais; silhueta dos tipos reconhecível; animações sem duplicar estado; HUD legível em EN/PT-BR; teste de desempenho e licença validados. O líder criativo aprova aparência antes de torná-la asset definitivo.
