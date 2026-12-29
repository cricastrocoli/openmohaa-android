# OpenMoHAA Android

**[English](README.md)** · Português (Brasil)

**Medal of Honor: Allied Assault** no Android, em portáteis com controles físicos, com o
motor livre [OpenMoHAA](https://github.com/openmoh/openmohaa). Ele vem com um launcher próprio
que instala o jogo direto do instalador da GOG, no próprio aparelho, sem precisar de computador.

> 🎮 **Tem um Steam Deck?** Existe uma edição feita para ele, com mira por giroscópio, os
> trackpads, os botões traseiros e Adicionar à Steam: **[OpenMoHAA Steam Deck](https://github.com/cricastrocoli/openmohaa-steamdeck)**.

![Tela inicial do launcher](docs/screenshots/pt-home.jpg)

> Os arquivos do jogo **não** estão incluídos. Você precisa ter a sua cópia original
> (por exemplo, [Medal of Honor: Allied Assault War Chest na GOG](https://www.gog.com/en/game/medal_of_honor_allied_assault_war_chest)).

## Destaques

🆕 marca o que é novo na 2.6.

- 🆕 **Menus do jogo pelo direcional**: ele vai de botão em botão, pelas listas e pelas barras
  deslizantes. Os analógicos continuam movendo o ponteiro.
- 🆕 **Salve o seu layout de toque num arquivo** e carregue de volta, neste aparelho ou em outro.
- 🆕 **Mods com arquivos de mesmo nome** não se sobrescrevem mais.
- **Muito mais rápido** (2.5): cada quadro exige menos da metade do trabalho do processador. Num
  Retroid Pocket 6 com gráficos em Muito alto, o desembarque em Omaha foi de 82 para 120 FPS, o
  limite da tela, com a mesma imagem.
- **Menu de ajustes dentro do jogo** (2.5): pause e aperte Y (ou toque em **Ajustes**) para mudar
  a taxa de quadros, a mira, o giroscópio, a vibração e mais, sem sair da missão.
- **Distância dos detalhes** (2.5): árvores, sacos de areia, soldados e outros modelos podem manter
  a versão detalhada 2 ou 4 vezes mais longe.
- **Os botões de agachar, andar devagar e inclinar ficam acesos** (2.5) enquanto estão ligados, e
  andar não cancela mais a inclinação por toque.
- **Steam Deck** (2.4): agora existe uma edição para Steam Deck, com mira por giroscópio, o
  trackpad como mouse, os botões traseiros e Adicionar à Steam:
  [OpenMoHAA Steam Deck](https://github.com/cricastrocoli/openmohaa-steamdeck).
- **Botões de salvamento e carregamento rápido** (2.4): dê a eles qualquer botão na página
  Controles, inclusive os botões extras **C** e **Z** do Retroid Pocket 6 e do Pocket Nova.
- **Giroscópio só enquanto um botão é segurado** (2.4; o LT, por exemplo, para mirar pela alça),
  ou sempre.
- **Vibração nas metralhadoras fixas e na do caminhão** (2.4), e mira por giroscópio mais suave.
- **Vibração** (2.3): o controle vibra quando você atira, leva um tiro ou algo explode perto (com
  os controles de toque, o aparelho vibra). Fraca, forte ou desligada.
- **Mais botões de toque** (2.3): andar, guardar e soltar a arma, e ARMA 6 (armas pesadas, como a
  bazuca); e **Duplicar** no editor de layout, para ter um segundo botão de atirar do outro
  lado, por exemplo.
- **Mods feitos de vários .pk3** (2.3), vindos de um .zip, são um mod só: ligam, desligam e são
  removidos juntos.
- **Controles de toque do seu jeito**: mude cada botão de lugar e de tamanho, e o quanto
  eles aparecem, num editor de layout. Um novo layout padrão deixa o canto inferior direito
  livre para girar a visão, e o analógico fica sempre no mesmo lugar (2.2.1; dá para ele
  seguir o polegar, se preferir).
- **Mais botões de toque** (2.2.2): ARMA 1 a 5 para escolher a arma direto (opcional),
  placar e console. Os botões também podem ser só botões, para jogar com mais dedos.
  2.2.3: oculte os botões que não usa, incline para os lados e mude qualquer botão de lugar.
- **Brilho** com prévia ao vivo, numa cena dos seus próprios saves. As fases escuras agora
  clareiam de verdade: as sombras também, não só as texturas.
- **Cartão de memória**: mova o jogo para o cartão SD, e de volta.
- **Controles deslizantes nos menus do jogo** funcionam por toque: segure e arraste.
- A **aceleração da mira por toque** pode ser desligada.
- **Arquivos do jogo ao seu alcance**: os arquivos do app aparecem como "OpenMoHAA" no app
  Arquivos do Android, e dá para movê-los para uma pasta OpenMoHAA no armazenamento interno,
  onde qualquer gerenciador de arquivos alcança (do Android 11 em diante, Android/data fica
  escondida).
- **Mods de mira (iron sight) sem defeito**: a arma não aparece mais cortada ao mirar.
- **Multiplayer online e em rede local**: lista de servidores da internet (mais de 200),
  entrada nas partidas, ou partida criada na sua rede para outro aparelho.
- **Mira assistida** (só na campanha, opcional): a mira desacelera e acompanha o inimigo
  quando passa sobre ele, com um leve toque em direção ao tórax. Quem mira continua sendo você. Na metralhadora do
  caminhão ela gruda mais no inimigo, a curta distância; nas metralhadoras fixas fica desligada.
- **Mira por giroscópio**: gire ou incline o aparelho para mirar. Ligada por padrão quando
  não há controle.
- **Proporção da imagem**: widescreen, **menus em 4:3** (menus e vídeos sem esticar,
  partida em widescreen) ou 4:3, como no original num monitor CRT.
- **Presets gráficos** (de baixo a muito alto), **HUD maior** para telas pequenas e
  **filtro de scanlines**.
- **Exportar saves** para levar a outro aparelho ou ao PC.
- **Teclado na tela** dentro do jogo (Select + Start, ou um botão com os controles por
  toque), para o nome do jogador, endereços de servidor e o console.
- **Instalação direto do instalador da GOG, no aparelho.** Baixe o instalador para Windows
  (o `setup_….exe` e os arquivos `.bin`), escolha-os no launcher e pronto: o app extrai o jogo
  sozinho. No Retroid Pocket 6 isso leva cerca de **70 segundos** para os três jogos (2,7 GB).
- **Até 120 FPS** em telas de 120 Hz.
- **Controles por toque** para celulares sem controle, **botões configuráveis**, mira
  analógica refinada, **mods e traduções**, e o M1 Garand que **recarrega a qualquer momento**
  (opcional).
- Allied Assault, Spearhead e Breakthrough num só app, os três testados, em telas 16:9 e 4:3.

<p>
  <img src="docs/screenshots/game-1.jpg" width="32%" alt="M1 Garand à noite">
  <img src="docs/screenshots/game-2.jpg" width="32%" alt="MP40 diante de uma base fortificada">
  <img src="docs/screenshots/game-3.jpg" width="32%" alt="Cena num jipe">
</p>

*Rodando no Retroid Pocket 6 (com a tradução para o português).*

<p>
  <img src="docs/screenshots/nova.jpg" width="49%" alt="Uma missão na tela 4:3 do Retroid Pocket Nova">
  <img src="docs/screenshots/scanlines.jpg" width="49%" alt="Uma missão com o filtro de scanlines leve">
</p>

*À esquerda, no Retroid Pocket Nova (4:3). À direita, o filtro de scanlines leve.*

## Multiplayer

Os menus de multiplayer do próprio jogo funcionam: **Join Internet Game** lista os
servidores dos servidores mestres da comunidade (os originais da GameSpy acabaram há anos), e
**Join LAN Game** encontra partidas na sua rede. Para criar uma, use **Start Game** na sala do
multiplayer e deixe **Dedicated server** desmarcado (um servidor dedicado não tem jogador,
então num portátil a tela simplesmente para).

<p>
  <img src="docs/screenshots/online-servers.jpg" width="49%" alt="A lista de servidores da internet">
  <img src="docs/screenshots/online-match.jpg" width="49%" alt="Uma partida online">
</p>
<p>
  <img src="docs/screenshots/online-lan-rp6.jpg" width="49%" alt="Uma partida em rede local vista no Retroid Pocket 6">
  <img src="docs/screenshots/online-lan-nova.jpg" width="49%" alt="A mesma partida vista no Retroid Pocket Nova">
</p>

*Partida em rede local entre um Retroid Pocket 6 (à esquerda) e um Retroid Pocket Nova (à direita).*

A mira assistida nunca funciona no multiplayer.

## Novidades deste port

Tudo abaixo foi feito para esta versão Android:

### Launcher

- Tela inicial com a campanha escolhida, resumo das configurações e o fundo com uma imagem de
  briefing tirada dos seus próprios arquivos do jogo.
- Navegação completa pelo controle (direcional, A, B, LB / RB) e também por toque.
- Português (Brasil) e inglês, conforme o idioma do aparelho.
- Créditos na abertura do jogo.
- Atualização pelo próprio app (a partir da 1.2.1): quando sai uma versão nova, a tela
  inicial avisa; um toque mostra as novidades dela, e **Atualizar** baixa a atualização e
  o Android pede para confirmar (na primeira vez, também para autorizar o app a instalar
  atualizações). Jogo, saves e configurações continuam.
  Ele consulta a página de versões deste projeto no GitHub no máximo uma vez por dia; nada
  sobre você ou o aparelho é enviado.

### Arquivos do jogo

![Arquivos do jogo](docs/screenshots/pt-files.jpg)

- **Instalador da GOG** (`setup_….exe` + `.bin`): extraído no aparelho com o
  [innoextract](https://constexpr.org/innoextract/). Só as pastas de dados do jogo são
  copiadas (`main`, `mainta`, `maintt`). O app confere o espaço livre antes de começar e avisa
  se faltar alguma parte do instalador.
- Pasta do jogo já instalado (copiada de um PC, por exemplo).
- `.zip` da pasta do jogo (ou só da pasta `main`).
- Importar de novo pula o que já está igual, então uma importação interrompida continua de onde
  parou.
- **Importar saves** de um PC ou de outro aparelho: os arquivos `.sav` (com os `.ssv` e
  `.tga`), ou um `.zip` da pasta `save`. As pastas `main`, `mainta` ou `maintt` do zip mandam
  cada save para o jogo certo. Os saves deste aparelho nunca são substituídos: um que já
  está aqui é pulado, e um cujo nome já existe aqui (cada aparelho numera os saves do mesmo
  jeito) entra com o próximo número livre.
- **Exportar saves**: os saves de todas as campanhas num `.zip`, salvo onde você escolher.
  Ele pode ser importado em outro aparelho ou descompactado na pasta do OpenMoHAA no PC.
- **Mover os arquivos do jogo**: eles ficam na pasta do app (Android/data) por padrão. Podem
  ir para:
  - `OpenMoHAA` no armazenamento interno, onde qualquer gerenciador de arquivos alcança e eles
    ficam mesmo se o app for desinstalado. A mudança pede o acesso a todos os arquivos (o app
    só usa a pasta OpenMoHAA dele).
  - o **cartão de memória** (a pasta do app nele; sem permissão nenhuma). O app confere
    antes se há espaço. Se o cartão for retirado, o launcher avisa, em vez de oferecer
    importar o jogo de novo, e volta a usar o cartão assim que ele for recolocado.

  Dá para voltar do mesmo jeito.
- **Abrir os arquivos no app Arquivos do Android**: o jogo, os mods, as configurações e os
  saves aparecem em "OpenMoHAA", no menu lateral, onde quer que estejam, para copiar, editar
  ou apagar.

![Mover os arquivos do jogo: armazenamento interno ou cartão de memória](docs/screenshots/pt-move.jpg)

### Configurações

![Configurações](docs/screenshots/pt-settings.jpg)

| Opção | Valores |
|---|---|
| Jogo | Allied Assault, Spearhead, Breakthrough (os que estiverem instalados) |
| **Vídeo** | |
| Resolução | Nativa, ou 900, 720 ou 540 linhas (a largura segue o formato da tela) |
| Proporção da imagem | Widescreen, **menus em 4:3**, 4:3 (telas 4:3 começam em 4:3) |
| Qualidade gráfica | Personalizado (menus do jogo), baixo, médio, **alto**, muito alto |
| Brilho | 80% a 200% (**100%**), com prévia |
| Taxa de quadros | 30, **60** (padrão), 90, **120**, sem limite |
| Tamanho do HUD | 100%, **125%** (padrão), 150% |
| Filtro de scanlines | **Desligado**, leve, médio, forte |
| **Gameplay** | |
| Mira assistida | Ligada / **desligada** (só na campanha) |
| Velocidade da mira | 50% a 150% |
| Mira por giroscópio | **Automático** (média sem controle, desligada com controle), desligada, baixa, média, alta |
| Inverter mira vertical | Ligado / desligado |
| Recarregar o rifle a qualquer momento | Ligado / **desligado** (padrão) |

- **A velocidade da mira é a mesma em qualquer formato de tela**: o jogo mostra mais dos
  lados em telas mais largas, então o giro é ajustado pela proporção da imagem (com o 16:9 como
  referência).
- **Presets gráficos** ajustam o detalhe e a filtragem das texturas, o nível de detalhe, as
  sombras, os efeitos, as marcas de tiro e a fumaça. Uma instalação nova começa no Alto (o
  padrão do jogo), e o Muito alto é o melhor visual; se você já jogava, o Personalizado mantém o que você ajustou nos menus do
  jogo.
- **Distância dos detalhes**: a que distância os modelos trocam para as versões mais simples.
  A do próprio jogo (o padrão), 2 ou 4 vezes mais longe. Mais longe desenha mais, então pesa
  mais em aparelhos fracos.
- O **Brilho** tem uma página própria: uma cena dos seus saves (o jogo guarda uma imagem
  junto com cada save; a mais escura vem primeiro) clareia ou escurece conforme você desliza,
  do jeito que o jogo vai ficar. Toque na imagem ou use LB / RB para trocar de cena. No
  Android, o jogo só clareava as texturas, e as sombras continuavam pretas; agora a
  iluminação também clareia, como no PC.

![A página de brilho](docs/screenshots/pt-brightness.jpg)

- **Menus em 4:3**: os menus e vídeos do jogo foram feitos para 4:3 e ficavam esticados em
  telas largas; esta opção os desenha numa área 4:3 com laterais pretas, e a partida continua
  em widescreen.

![O menu principal em 4:3 na tela widescreen do Retroid Pocket 6](docs/screenshots/menus-43.jpg)

### Controles

![Controles](docs/screenshots/pt-controls.jpg)

Padrão (todos os botões podem ser trocados na página **Controles**):

| Botão | Ação |
|---|---|
| Analógico esquerdo | Andar |
| Analógico direito | Mirar / olhar |
| RT | Atirar |
| LT | Tiro secundário / mira |
| A | Pular |
| B | Usar (portas, metralhadoras) |
| X | Recarregar |
| Y | Binóculo / item |
| LB / RB | Arma anterior / próxima |
| L3 | Agachar (aperta uma vez agacha, outra vez levanta) |
| R3 | Andar devagar (liga / desliga) |
| Direcional ↑ | Granada |
| Direcional ↓ | Guardar a arma |
| Direcional ← / → | Inclinar para a esquerda / direita |
| Start | Menu |
| Select | Objetivos |
| Select + LB / Select + RB | Salvamento rápido / carregamento rápido |
| Você escolhe (nenhum por padrão) | Salvamento / carregamento rápido, em botões próprios |
| Select + Start | Teclado na tela (abrir / fechar) |
| Botão Voltar do Android | Menu |

Agachar e andar devagar funcionam como **liga/desliga** em vez de segurar, que é mais
confortável num portátil. **Inclinar** é segurando, como no PC; a opção **Inclinar**, na
página Controles, faz funcionar como liga/desliga também (um toque inclina, o
próximo volta, e dá para andar inclinado), no controle e nos botões de toque. O Allied Assault não tem inclinação na
campanha, como no PC (só no multiplayer); ligue **Inclinar na campanha do Allied Assault**, na
página Controles, para inclinar lá também. No Spearhead e no Breakthrough, só inclina com você
parado.

**Salvamento rápido** e **carregamento rápido** também estão na página Controles, sem botão
no começo: dê a eles qualquer botão, como os botões extras **C** e **Z** do Retroid Pocket 6
(na traseira) e do Pocket Nova (em cima).

**Giroscópio ativo**: sempre, ou só enquanto um botão do controle é segurado (LT, RT, LB, RB,
L3, R3, C ou Z). O botão continua com a própria ação: com o LT, o giroscópio mira enquanto você
mira pela alça.

**Vibração** (página Controles): **Fraca** (padrão), **Forte** ou **Desligada**. O controle vibra
quando você atira (foguetes mais forte, metralhadoras de leve, inclusive as fixas e a do
caminhão), leva um tiro (mais, quanto mais
forte o tiro) ou algo explode perto. Com os controles de toque, o aparelho vibra no lugar. O
jogo de PC não tem vibração.

Nos menus do jogo, o analógico move o ponteiro, **A** clica, **B** / **Start** voltam e o
direcional vai de botão em botão (e pelas listas e barras). Para escolher numa lista que se
abre, **A** abre, o direcional anda, **A** escolhe e **B** fecha. Depois de carregar uma fase, o ponteiro já aparece sobre o
botão **Continuar**.

### Mods e traduções

![Mods](docs/screenshots/pt-mods.jpg)

- Importe arquivos `.pk3`, ou um `.zip` com arquivos `.pk3` dentro, ou um `.zip` com os
  arquivos soltos do mod (`global/`, `textures/`, `sound/`…). Zips organizados como
  `MeuMod/main/…` também funcionam: o launcher arruma as pastas sozinho, e a parte de cada
  expansão (`mainta/`, `maintt/`) vai para o jogo certo.
- Ligue e desligue cada mod (A) ou remova (Y). Um mod feito de vários `.pk3`, importado de
  um `.zip`, aparece uma vez só e liga, desliga e é removido inteiro.
- Um `.zip` que o Android não abre (alguns usam a compressão Deflate64) mostra uma mensagem
  dizendo isso: extraia no computador e importe os arquivos `.pk3`.
- Os mods são carregados por cima dos arquivos do jogo, em ordem alfabética.

**Tradução para o português:** a tradução da comunidade feita por **Jenner e MaxFox
(GameVicio)**, distribuída pela Central de Traduções, funciona com este port. Ela não está
incluída aqui, porque é trabalho dos autores dela. O instalador dela é um `.exe` para Windows:
abra-o com o [7-Zip](https://www.7-zip.org/) num computador, compacte a pasta `main` que está
dentro dele num `.zip` e importe esse `.zip` na página **Mods**.

### Correções no jogo

- O brilho também clareia a iluminação das fases (antes as sombras continuavam pretas).
- Apertar próxima ou anterior arma de novo durante uma troca de arma vai uma arma adiante,
  em vez de escolher a mesma outra vez (na campanha e em servidores com este port).
- Os controles deslizantes dos menus do jogo podem ser arrastados por toque.
- A arma na mão é desenhada a partir de mais perto do olho que o resto do cenário, então
  mods que a deixam colada na câmera (iron sight) não a mostram mais cortada.
- Jogo online: o navegador de servidores não fecha mais o jogo e volta a listar servidores.
- Desligar um mod agora o desliga de verdade (o motor continuava carregando os arquivos
  desligados).
- O HUD em telas 4:3 tem o mesmo tamanho das telas 16:9.
- Salvamentos: se o jogo não conseguir salvar (por exemplo, sem espaço), ele avisa, em vez de
  mostrar "Jogo salvo" mesmo assim.
- Caixas de mensagem do jogo maiores e legíveis em telas pequenas.

## Controles por toque

![Controles por toque numa missão, com os botões das armas e os opcionais à mostra](docs/screenshots/touch.jpg)

Para jogar no celular sem controle. No modo padrão (**Automático**) os controles na tela só
aparecem enquanto não há controle conectado: conecte ou pareie um, mesmo no meio da partida, e
eles somem. Dá para mudar na página **Controles**: Automático, **Sempre** ou **Nunca** (a tela
ignora toques, então um toque sem querer não faz nada).

- **Andar:** um analógico fixo no canto inferior esquerdo (mude o lugar e o tamanho no
  editor de layout). Com o **Analógico fixo** desligado (página Controles), ele aparece onde o
  polegar encostar, na parte esquerda da tela.
- **Mirar:** arraste em qualquer ponto da parte direita, inclusive a partir dos botões (com
  **Botões também miram** desligado, na página Controles, os botões são só botões: para a
  pegada em garra).
  Arrastos lentos são precisos; movimentos rápidos giram mais, para virar depressa (a
  opção **Aceleração da mira por toque**, na página Controles, desliga isso). Com a **mira por
  giroscópio**, girar o celular faz o ajuste fino.
- **Botões:** atirar e mira (segurar), recarregar, pular, agachar, usar, arma (que também
  escolhe a granada), item, menu e placar (segurar, como o Tab no PC). Atirar, mira e pular
  agem assim que tocados; os outros agem num toque, e um arrasto que começa neles gira a
  visão. No padrão, eles ficam na lateral direita, deixando o canto inferior direito livre
  para girar a visão. Toques rápidos seguidos contam todos, então o botão de arma passa
  por várias armas. Opcionais (mostre no editor de layout): **andar** (liga/desliga, como o
  R3 no controle), **guardar** a arma (para as missões em que você mostra seus documentos) e
  **soltar** a arma (multiplayer).
- **Botões das armas** (opcionais, página Controles): ARMA 1 a ARMA 6, no alto, escolhem
  direto a pistola, o fuzil, a submetralhadora, a metralhadora, a granada ou a arma pesada
  (bazuca), como as teclas 1 a 6 do PC.
- **Teclado:** o botão na borda esquerda abre o teclado do Android (ele se afasta da câmera
  frontal, se ela estiver na tela). O botão **>_** acima dele abre o console do jogo, com o
  teclado para digitar.
- **Menus:** toque no que quiser, como em qualquer app (também com controle conectado, a menos
  que o toque esteja em Nunca). Segure e arraste para mover controles deslizantes. Sem
  controle, as páginas do launcher têm um botão de voltar.
- **Editor de layout** (Controles → Editar os controles de toque): arraste um botão ou o
  analógico para mudá-lo de lugar, faça pinça nele ou use − / + para mudar o tamanho (60% a 200%), e ajuste o
  quanto os controles aparecem (50% a 300%). **Oculte** qualquer botão que você não usa
  (no editor, botões apagados estão ocultos: escolha um e toque em **Mostrar**), inclusive os
  de teclado e de console, que também podem mudar de lugar. Os botões de **inclinar para a
  esquerda** e **para a direita** estão lá, à direita do analógico, ocultos até você mostrá-los (os dois aparecem juntos). Andar,
  guardar e soltar também, ocultos no começo. **Duplicar** cria mais um do botão escolhido
  (atirar dos dois lados, por exemplo), até quatro; **Remover** tira uma cópia. Arraste o painel do
  editor pelo título para alcançar o que está embaixo dele. Padrão volta tudo ao original.
- **Salvar o layout num arquivo** e **Carregar um layout salvo** (abaixo do botão do editor)
  guardam uma cópia do seu layout, ou o levam para outro aparelho.

![O editor de layout dos controles de toque](docs/screenshots/pt-layout.jpg)

Um controle continua sendo o melhor jeito de jogar: a mira no analógico é mais precisa.

![Digitando o nome do jogador com o teclado do Android](docs/screenshots/keyboard.jpg)

## Requisitos

- Android 8.0 ou mais novo, 64 bits (arm64).
- Um controle (embutido no aparelho, USB ou Bluetooth) é recomendado; em celulares sem
  controle, os controles por toque funcionam.
- Os arquivos originais do jogo: a versão da **GOG** (War Chest, com as duas expansões) foi a
  testada.
- Espaço livre: cerca de 2,7 GB para o jogo e as expansões. Para instalar pelo instalador da
  GOG, o instalador (cerca de 2,5 GB) precisa estar no aparelho durante a instalação; depois
  ele pode ser apagado.

**Testado em** (todos com a qualidade gráfica padrão, Alta):

| Aparelho | Processador | Resultado |
|---|---|---|
| Retroid Pocket 6 | Snapdragon 8 Gen 2 (QCS8550) | Resolução nativa (1080p), 120 FPS |
| Retroid Pocket Nova | Snapdragon 8 Gen 2 (QCS8550) | Resolução nativa (1280×960, 4:3), 120 FPS |
| Retroid Pocket 5 | Snapdragon 865 | Resolução nativa (1080p), 60 FPS estáveis |
| Samsung Galaxy S23 (Android 16) | Snapdragon 8 Gen 2 | Resolução nativa, 120 FPS; instalado pelo instalador da GOG em cerca de 2 minutos |
| Anbernic RG55G1 | Snapdragon G1 Gen 2 | Resolução nativa (1080p), 60 FPS estáveis (testado por Joel Lima) |
| Mangmi AIR X | Snapdragon 662 | Resolução nativa (1080p), 60 FPS (testado por Joel Lima) |

O RG55G1 e o AIR X têm processadores de entrada: o jogo não precisa de um aparelho topo de linha.
Outros aparelhos com processadores parecidos devem funcionar. Relatos são bem-vindos nas
[Issues](../../issues).

## Instalação

1. Baixe o `OpenMoHAA-Android-….apk` mais recente na página de
   [Releases](../../releases) e instale.
2. Baixe da sua conta da GOG o instalador **para Windows** de *Medal of Honor: Allied Assault
   War Chest*: o `setup_medal_of_honor_….exe` e os arquivos `….bin`. Deixe todos na mesma
   pasta do aparelho (por exemplo, `Download`).
3. Abra o app, vá em **Arquivos do jogo → Importar de arquivos** e selecione **o `.exe` e
   todos os `.bin`** (toque e segure no primeiro para selecionar vários).
4. Espere a barra chegar ao fim e aperte **Jogar**.

Se você já tem o jogo instalado num PC, também pode copiar a pasta dele (ou um `.zip` dela)
para o aparelho e usar **Importar de uma pasta** ou **Importar de arquivos**.

> O seletor de pastas do Android não deixa escolher a raiz de `Download` nem do armazenamento
> (o botão "Usar esta pasta" não aparece). Use uma subpasta, como `Download/MOHAA`, ou
> selecione os arquivos.

## Problemas conhecidos

- O multiplayer foi testado em servidores públicos, numa partida criada no aparelho e em
  partidas em rede local entre dois aparelhos.

## Compilar a partir do código-fonte

Precisa de: Android SDK com NDK 27.2.12479018 e CMake 3.31.6, JDK 17, `flex` e `bison`
(no macOS: `brew install flex bison`).

```bash
./scripts/fetch-sources.sh
```

```bash
cd android && ./gradlew assembleRelease
```

O APK sai em `android/app/build/outputs/apk/release/`. O innoextract já vem compilado em
`android/app/src/main/jniLibs/`; para compilar de novo, use `native/build-innoextract.sh`.

As mudanças no motor estão no branch
[`rp6-android`](https://github.com/cricastrocoli/openmohaa/tree/rp6-android) do fork do
OpenMoHAA.

## Créditos

Port para Android por **cricastrocoli**, desenvolvido com auxílio de IA generativa:
**Claude** (Anthropic) no desenvolvimento e **DeepSeek** na revisão do planejamento e do código.

Este projeto só existe graças a:

- **[OpenMoHAA](https://github.com/openmoh/openmohaa)**, da equipe OpenMoHAA: o motor livre
  que recria o Medal of Honor: Allied Assault.
- **[emileb](https://github.com/emileb/openmohaa)**: adaptações do OpenMoHAA para Android e o
  fork do gl4es usado aqui.
- **id Software** e **[ioquake3](https://ioquake3.org/)**: o motor do Quake III Arena, base do
  OpenMoHAA.
- **[SDL](https://www.libsdl.org/)**, **[OpenAL Soft](https://openal-soft.org/)** e
  **[gl4es](https://github.com/ptitSeb/gl4es)** (ptitSeb): vídeo, entrada, áudio e OpenGL no
  Android.
- **[innoextract](https://constexpr.org/innoextract/)**, de Daniel Scharrer, com Boost, bzip2
  e xz: a instalação pelo instalador da GOG.
- zlib, libjpeg (Independent JPEG Group), libogg e libvorbis (Xiph.Org), libmad e Recast
  Navigation.

Detalhes e licenças em [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

📺 Apresentação do projeto no YouTube: [youtube.com/@cricas](https://www.youtube.com/@cricas)

## Licença

GNU General Public License, versão 2 ([LICENSE](LICENSE)), como o OpenMoHAA.

*Medal of Honor* é marca registrada da Electronic Arts Inc. Este projeto não tem afiliação
nem endosso da Electronic Arts e não inclui nenhum arquivo do jogo.
