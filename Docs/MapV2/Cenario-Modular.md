# Cenário modular

A montagem aplica os módulos visuais sobre o descritor procedural já replicado. Paredes e portas usam as dimensões e os ângulos de cada segmento. O piso continua triangulado pelo contorno da sala. O catálogo de apresentação cobre S01–S25, com a sala vazia sem mobiliário.

A decoração usa uma sequência por chunk no domínio `Environment`. A distribuição reserva folga nos contornos, nos marcadores e nas rotas entre portas e interiores. As peças repetidas usam instâncias com descarte por distância. Portas e arcas usam os componentes de colisão e interação já existentes. Os estados de pesquisa continuam individuais e aparecem na mira.

## Fontes

- ENV-01 · Modular Sci-Fi MegaKit Standard · Quaternius · CC0 1.0. [Downloads](https://quaternius.itch.io/modular-sci-fi-megakit)
- ENV-03 · Sci-Fi Essentials Kit Standard · Quaternius · CC0 1.0. [Downloads](https://quaternius.itch.io/sci-fi-essentials-kit)
- ENV-04 · Concrete Floor 02 · Rob Tuytel / Poly Haven · CC0 1.0. [Download e licença](https://polyhaven.com/a/concrete_floor_02)
- ENV-02 · Sci-Fi Corridor Kit LITE · aquisição pendente no Fab. Quando disponível, coloque os arquivos originais em `Saved/BreachAssetSources/ENV-02/` para seleção e importação. [Página do pacote](https://www.fab.com/listings/13267114-583c-4f3b-bfdf-1647e97f540d)

Os originais ficam em `Saved/BreachAssetSources`. Os scripts `fetch_environment.py` e `import_environment.py` preparam os arquivos usados e geram registros da origem e da importação. As malhas usam dimensões, orientação e materiais ajustados na montagem.

Faltam peças especializadas como macas, racks de servidores e equipamentos cirúrgicos, representadas por objetos genéricos do catálogo. Sinalização dedicada, decals, partículas e efeitos de emergência ainda estão pendentes. Desempenho, capturas em partida e comportamento multiplayer aguardam validação.
