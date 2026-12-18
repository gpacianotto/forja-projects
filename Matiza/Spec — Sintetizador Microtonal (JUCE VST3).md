# Spec — Sintetizador Microtonal (JUCE / VST3)

Nov 6, 2026 · @Guilherme

## Visão geral

Vamos construir um sintetizador VST3 em C++/JUCE que toca em qualquer divisão igual da oitava (EDO) e com frequência de referência ajustável. O synth calcula a frequência de cada nota por conta própria, sem depender de pitch bend, MPE ou do Tuning System do Live.

- **Nome:** Matiza, da marca Forja Instruments (definido em 10/11/2026; ver `.kanban/docs/Plano de produto — Matiza, by Forja Instruments.md`).
- **Plataforma do MVP:** Windows 11, formato VST3 e app Standalone, testado no Ableton Live 12.
- **Uso inicial:** próprio. A comercialização vem depois que o MVP se provar no dia a dia.
- **Diferencial:** funciona com qualquer EDO (24, 21, 31, 52…) e qualquer frequência base, com a afinação automatizável como parâmetro do plugin.

## Escopo do MVP

O MVP prova uma coisa: tocar uma escala de 24 EDO no Ableton e ouvir os quartos de tom afinados. Tudo o que não serve a isso fica para depois.

**Dentro do MVP**

- Synth polifônico (8 vozes) com um oscilador por voz: senoide, dente de serra, quadrada e triângulo.
- Envelope ADSR de amplitude.
- Filtro passa-baixa com cutoff e ressonância.
- Motor de afinação: divisões por oitava, frequência base e nota de referência.
- Pitch bend global simples (sem MPE).
- Interface genérica do JUCE (sliders automáticos) e depois uma interface própria mínima.
- Estado salvo no projeto do Ableton (parâmetros persistem ao reabrir o set).

**Fora do MVP**

- Importação de arquivos Scala (.scl/.kbm).
- Suporte a MTS-ESP e MPE.
- Wavetables, LFOs, efeitos internos.
- Sistema de presets próprio.
- macOS/AU, instalador, licenciamento e venda.

## Requisitos funcionais e parâmetros

Todos os parâmetros abaixo são expostos ao host, então podem ser automatizados no Ableton. Os valores de faixa são uma proposta inicial e podem ser ajustados.

| Grupo | Parâmetro (ID) | Faixa | Padrão |
| --- | --- | --- | --- |
| Afinação | Divisões por oitava (`edo`) | 1 a 72 (inteiro) | 12 |
| Afinação | Frequência base (`baseHz`) | 20 a 2000 Hz | 440 Hz |
| Afinação | Nota de referência (`refNote`) | 0 a 127 (nota MIDI) | 69 (A3 no Live) |
| Afinação | Pitch bend range (`bendSteps`) | 0 a 24 passos da EDO | 2 |
| Oscilador | Forma de onda (`wave`) | Seno, Serra, Quadrada, Triângulo | Serra |
| Envelope | Attack / Decay / Sustain / Release | 1 ms a 5 s / 1 ms a 5 s / 0 a 1 / 1 ms a 10 s | 5 ms / 200 ms / 0,8 / 300 ms |
| Filtro | Cutoff (`cutoff`) | 20 Hz a 20 kHz (escala log) | 8 kHz |
| Filtro | Ressonância (`reso`) | 0,1 a 10 | 0,7 |
| Saída | Volume (`gain`) | -48 a +6 dB | -12 dB |

**Parâmetros pós-MVP (v0.2)**

| Grupo | Parâmetro (ID) | Faixa | Padrão |
| --- | --- | --- | --- |
| Osciladores | Liga/desliga (`osc1On`, `osc2On`, `osc3On`) | sim/não | Osc 1 ligado; 2 e 3 desligados |
| Osciladores | Forma de onda (`wave` = osc 1, `osc2Wave`, `osc3Wave`) | Seno, Serra, Quadrada, Triângulo | Serra |
| Osciladores | Volume (`osc1Level`, `osc2Level`, `osc3Level`) | 0 a 100 % | 100 % |
| Osciladores | Oitava (`osc1Octave`, `osc2Octave`, `osc3Octave`) | -3 a +3 | 0 |
| Osciladores | Transposição (`osc1Steps`, `osc2Steps`, `osc3Steps`) | -24 a +24 passos da EDO | 0 |
| Osciladores | Desafinação fina (`osc1Fine`, `osc2Fine`, `osc3Fine`) | -100 a +100 cents | 0 |
| Vozes | Modo (`voiceMode`) | Poly, Mono | Poly |
| Vozes | Legato (`legato`) | sim/não | sim |
| Vozes | Glide (`glide`) | 0 a 2000 ms | 0 ms |
| Afinação | Trava de afinação (`tuningLock`) | sim/não (não automatizável) | não |
| Osciladores (RF12) | Unison (`osc1Unison`, `osc2Unison`, `osc3Unison`) | 1 a 8 cópias | 1 |
| Osciladores (RF12) | Detune (`osc1Detune`, `osc2Detune`, `osc3Detune`) | 0 a 100 cents | 25 ct |
| Osciladores (RF12) | Blend (`osc1Blend`, `osc2Blend`, `osc3Blend`) | 0 a 100 % | 50 % |
| Osciladores (RF12) | Width (`osc1Width`, `osc2Width`, `osc3Width`) | 0 a 100 % | 100 % |
| Osciladores (RF22) | Sem fundamental (`osc1NoFund`, `osc2NoFund`, `osc3NoFund`) | sim/não | não |
| Filtro (RF24) | Tipo (`filterType`) | Low-pass, High-pass, Band-pass, Notch, Ladder (RF29, no fim; lista fechada) | Low-pass |
| Filtro (RF24) | Inclinação (`filterSlope`) | 12 dB, 24 dB (lista fechada) | 12 dB |
| Filtro (RF24) | Osciladores no filtro (`filterOsc1`, `filterOsc2`, `filterOsc3`) | sim/não | sim |
| Macros (RF26) | Macro N (`macro1` … `macro4`) | 0 a 100 % | 0 % |
| Sub (RF28) | Liga/desliga (`subOn`) | sim/não | não |
| Sub (RF28) | Forma (`subWave`) | Sine, Triangle, Square (lista fechada) | Sine |
| Sub (RF28) | Oitava (`subOctave`) | -3 a -1 | -1 |
| Sub (RF28) | Volume (`subLevel`) | 0 a 100 % | 100 % |
| Ruído (RF28) | Liga/desliga (`noiseOn`) | sim/não | não |
| Ruído (RF28) | Volume (`noiseLevel`) | 0 a 100 % | 50 % |
| Ruído (RF28) | Cor (`noiseColor`) | 0 % (rosa) a 100 % (branco) | 100 % |
| Ruído (RF28) | Estéreo (`noiseStereo`) | sim/não | sim |
| Filtro (RF29) | Drive (`filterDrive`) | 0 a 100 % | 0 % |
| Filtro (RF28) | Sub e ruído no filtro (`filterSub`, `filterNoise`) | sim/não | Sub não; ruído sim |

**Parâmetros da matriz de modulação (v0.4)**

| Grupo | Parâmetro (ID) | Faixa | Padrão |
| --- | --- | --- | --- |
| Matriz | Fonte do slot N (`mod1Source` … `mod32Source`; 9 a 32 desde o RF27) | lista de fontes (abaixo), não automatizável | None |
| Matriz | Destino do slot N (`mod1Dest` … `mod32Dest`) | lista de destinos (abaixo), não automatizável | None |
| Matriz | Quantidade do slot N (`mod1Amount` … `mod32Amount`) | -100 a +100 % | 0 % |
| Mod Env | Attack / Decay / Sustain / Release (`modEnvAttack`, `modEnvDecay`, `modEnvSustain`, `modEnvRelease`) | mesmas faixas do envelope de volume | 5 ms / 300 ms / 0 / 300 ms |

**Listas fechadas** (a ordem é o valor salvo: nunca reordenar nem remover; opções novas só ocupam as vagas reservadas)

- Fontes: None, Velocity, Mod Wheel, Aftertouch, Key Track, Mod Env, LFO 1, LFO 2, LFO 3, Reserved 1, Reserved 2, Macro 1, Macro 2, Macro 3, Macro 4 (macros acrescentados no fim pelo RF26: a fonte de um slot não é automatizável, então o set guarda só o índice e nenhum índice antigo muda).
- Destinos: None, Cutoff, Resonance, Pitch, Osc 1 Level, Osc 1 Pitch, Osc 1 Fine, Osc 2 Level, Osc 2 Pitch, Osc 2 Fine, Osc 3 Level, Osc 3 Pitch, Osc 3 Fine, Reserved 1, Reserved 2, Reserved 3, Reserved 4, e no fim (RF27): Osc 1 Detune, Osc 1 Blend, Osc 1 Width, Osc 2 Detune, Osc 2 Blend, Osc 2 Width, Osc 3 Detune, Osc 3 Blend, Osc 3 Width, Align, Volume, LFO 1 Rate, LFO 2 Rate, LFO 3 Rate, Amp Attack, Amp Decay, Amp Release, Mod Env Attack, Mod Env Decay, Mod Env Release, e depois (RF28): Sub Level, Noise Level, Noise Color, e (RF29): Drive.

**Parâmetros dos LFOs (v0.5)** — N = 1, 2, 3

| Grupo | Parâmetro (ID) | Faixa | Padrão |
| --- | --- | --- | --- |
| LFO | Forma (`lfoNShape`) | Sine, Triangle, Saw Up, Saw Down, Square, Sample & Hold | Sine |
| LFO | Rate (`lfoNRate`) | 0,02 a 40 Hz (centro em 2 Hz) | 2 Hz |
| LFO | Sync (`lfoNSync`) | sim/não | não |
| LFO | Divisão (`lfoNDivision`) | 1/32, 1/16T, 1/16, 1/8T, 1/8, 1/8D, 1/4T, 1/4, 1/4D, 1/2, 1 Bar, 2 Bars, 4 Bars | 1/4 |
| LFO | Trigger (`lfoNTrigger`) | Free, Retrigger | Retrigger |

As listas de forma e divisão também são fechadas: nunca reordenar nem remover opções.

**Comportamentos obrigatórios**

- RF1: cada nota MIDI recebida toca na frequência calculada pelo motor de afinação.
- RF2: com `edo = 12`, `baseHz = 440` e `refNote = 69`, o synth soa idêntico ao temperamento padrão.
- RF3: mudar `edo`, `baseHz` ou `refNote` afeta as próximas notas tocadas (o reajuste de notas já presas fica para depois do MVP).
- RF4: notas cuja frequência fique abaixo de 20 Hz ou acima de 45% da taxa de amostragem são ignoradas, para evitar sons inaudíveis e aliasing.
- RF5: o estado completo é salvo e restaurado com o set do Ableton.
- RF6 (v0.2): cada voz tem 3 osciladores somados antes do filtro. A frequência de cada um é a da nota × 2^(oitava + passos / `edo` + cents / 1200). O oscilador 1 continua usando o parâmetro `wave`, e os osciladores 2 e 3 começam desligados, então sets salvos na v0.1 soam igual. Ligar, desligar ou mudar o volume de um oscilador é suavizado (20 ms) para não estalar. Um oscilador cuja frequência transposta saia da faixa do RF4 fica mudo; os outros continuam tocando. Não há compensação automática de volume: com 3 osciladores no máximo, o som fica mais alto.
- RF7 (v0.2): no modo **Poly**, o synth toca até 8 notas (comportamento da v0.1). No modo **Mono**, toca uma nota por vez, com prioridade para a última nota tocada; ao soltar a nota atual, volta para a nota anterior que ainda está pressionada. Com `legato` ligado, trocar de nota com outra tecla ainda pressionada não redispara o envelope; com `legato` desligado, toda nota redispara o envelope a partir do nível atual (sem estalo). O `glide` desliza a altura da nota anterior para a nova em tempo constante, linear em passos da EDO (exponencial em Hz), sempre que a voz já está soando. Trocar de modo solta todas as notas (com release).
- RF8 (v0.2): a interface é organizada em abas: **Oscillators**, **Amp & Filter** (vozes, envelope, filtro e volume) e **Tuning**. Na aba Tuning, o botão de trava (`tuningLock`) desabilita os knobs de afinação na interface para evitar mudanças acidentais. A trava é salva com o set, mas não é automatizável e não bloqueia automação do host.
- RF9 (v0.3): a aba Amp & Filter mostra dois gráficos que acompanham os knobs e a automação em tempo real: a curva de resposta do filtro passa-baixa (frequência em escala log de 20 Hz a 20 kHz, ganho em dB) e o desenho do envelope ADSR. Os tempos do envelope são desenhados em escala de raiz quadrada, para que um attack de 5 ms continue visível ao lado de um release de 10 s; o sustain ocupa uma faixa fixa. Um ponto mostra a posição atual do envelope da última nota tocada. Os gráficos só leem valores (atômicos), sem travar a thread de áudio.
- RF10 (v0.4): matriz de modulação com 8 slots (fonte → destino → quantidade), calculada por voz a cada bloco.
  - Fontes unipolares (0 a 1): Velocity, Mod Wheel, Aftertouch, Mod Env. Bipolares (-1 a +1): Key Track (−1 na nota MIDI 0, +1 na 127) e LFOs. LFOs valem 0 até o RF11.
  - A modulação soma `fonte × quantidade` ao valor normalizado (0 a 1) do destino, com limite nas pontas; vários slots no mesmo destino se somam. No Pitch, 100 % = 24 passos da EDO.
  - Mod Wheel e Aftertouch são suavizados (20 ms) para não estalar.
  - Interface: aba **Matrix** com alças arrastáveis das fontes, o Mod Env (knobs + gráfico com ponto) e a lista dos 8 slots. Soltar uma fonte num knob de destino ocupa o primeiro slot livre (com os 8 ocupados, aparece um aviso). Knobs modulados mostram um anel com o alcance da modulação; arrastar o anel ajusta a quantidade do primeiro slot ligado àquele knob (mudou no RF14: um anel por slot).
- RF11 (v0.5): 3 LFOs, fontes bipolares (-1 a +1) LFO 1–3 da matriz.
  - Formas: Sine, Triangle, Saw Up, Saw Down, Square, Sample & Hold (valor aleatório novo a cada ciclo).
  - Rate livre em Hz ou, com `Sync`, uma divisão do tempo do host (sem tempo disponível, usa 120 BPM).
  - Trigger **Free**: todas as vozes compartilham a mesma fase; com Sync e o Live tocando, a fase segue a posição da música (o LFO cai no tempo). Trigger **Retrigger**: cada nota reinicia o LFO da sua voz na fase 0.
  - Interface: aba **LFOs** com os 3 LFOs; com Sync ligado, o knob Rate é desabilitado e a divisão é habilitada. LFO 1–3 entram nas alças arrastáveis do cabeçalho.
  - Para a modulação rápida do LFO não ser abafada, a modulação do cutoff e do volume dos osciladores é interpolada a cada recálculo da matriz (32 amostras), separada da suavização de 20 ms dos knobs.

- RF12 (v0.6): unison em cada oscilador, como no Serum.
  - **Unison** (`osc1Unison`, `osc2Unison`, `osc3Unison`): 1 a 8 cópias da onda por nota. Com 1, o oscilador soa como antes (mesma fase inicial, centro, sem detune).
  - **Detune** (`osc1Detune`…): 0 a 100 cents. As cópias ficam espalhadas por igual entre −detune e +detune em volta da nota (em cents absolutos, iguais em qualquer EDO).
  - **Blend** (`osc1Blend`…): 0 a 100 %. Volume das cópias desafinadas em relação às centrais (a do meio, com número ímpar de cópias, ou as duas do meio, com número par). Com 0 %, só as centrais soam.
  - **Width** (`osc1Width`…): 0 a 100 %. Abertura estéreo: as cópias vão da esquerda (as mais graves) para a direita (as mais agudas), com pan de potência constante. Com 0 %, tudo fica no centro.
  - O volume do conjunto é normalizado pela potência (soma dos quadrados dos ganhos = 1): mudar o número de cópias ou o blend não muda muito o volume percebido.
  - Com 2 ou mais cópias, cada uma começa numa fase aleatória a cada nota, para o ataque não soar como um flanger.
  - A voz passa a ser estéreo: o filtro processa os dois canais.
  - Interface: knobs Unison, Detune, Blend e Width em cada grupo de oscilador, na aba Oscillators.

- RF13 (v0.7): os osciladores leem **wavetables** em vez de calcular a onda com PolyBLEP (etapa A do estudo de wavetable).
  - Cada forma de onda (seno, serra, quadrada, triângulo) é uma tabela de 2048 amostras com um ciclo, montada por soma de harmônicos no carregamento do plugin (fora da thread de áudio).
  - **Mipmaps:** 21 versões de cada tabela, duas por oitava, com 1023 harmônicos na primeira e 1 na última. O oscilador escolhe a versão com mais harmônicos que ainda fiquem abaixo de Nyquist para a frequência atual (pelo incremento de fase, então vale em qualquer taxa de amostragem e qualquer EDO).
  - Leitura com interpolação linear entre amostras vizinhas.
  - Formas e fases iguais às do PolyBLEP (serra subindo de −1 a +1, quadrada começando em +1, triângulo começando em 0 e descendo). Por serem limitadas em banda, a serra e a quadrada têm um pequeno sobressinal perto do salto (fenômeno de Gibbs, até ~18 %); numa nota muito aguda, a quadrada vira uma senoide de pico 4/π ≈ 1,27.
  - Parâmetros, IDs e interface não mudam.

- RF14 (v0.7): várias modulações no mesmo knob, cada uma controlável separadamente.
  - Cada fonte de modulação tem uma cor própria, nos tons da paleta Têmpera, usada nas alças do cabeçalho e nos anéis.
  - Um knob modulado mostra **um anel por slot**, concêntricos, na ordem dos slots (o slot de número menor fica por dentro), cada um na cor da sua fonte e com o alcance só daquele slot. Com mais de um anel, o knob encolhe um pouco para abrir espaço.
  - Arrastar um anel ajusta a quantidade do slot daquele anel (antes: sempre o primeiro slot do destino).
  - Clique direito no knob (ou num anel) abre um menu com cada slot ligado a ele ("LFO 1: +35 %"), com as ações **Invert**, **Set amount to 0 %** e **Remove**.

- RF15 (v0.8): formas desenhadas à mão nos LFOs e nos osciladores (etapa B do estudo de wavetable), com o mesmo editor de pontos.
  - Nova opção **Custom** no fim da lista de formas de cada LFO (`lfoNShape`) e de cada oscilador (`wave`, `osc2Wave`, `osc3Wave`). As formas prontas continuam exatas e automatizáveis; com Custom, toca a forma desenhada.
  - **Editor de pontos:** até 32 pontos ligados por segmentos. O primeiro ponto fica em x = 0 e o último em x = 1 (só a altura muda). Duplo clique num espaço vazio cria um ponto; duplo clique ou clique direito num ponto o apaga; arrastar move. Cada segmento tem uma alça no meio: arrastar para cima ou para baixo curva o segmento, duplo clique volta a reta.
  - **Grade:** Off, 1/4, 1/8 ou 1/16, com **Snap** opcional (x na grade, altura em passos de 1/4). Grade e Snap são da interface, não do som.
  - **Formas prontas como ponto de partida:** com uma forma pronta escolhida, o editor mostra os pontos dela (o seno é aproximado por curvas). A primeira edição muda a forma para Custom, partindo desses pontos. Sample & Hold não é editável.
  - Os pontos são salvos no estado do plugin (junto com o set), não são automatizáveis.
  - **Áudio:** a forma do LFO vira uma tabela de 2048 amostras; a do oscilador vira um wavetable com os mesmos 21 mipmaps do RF13 (montados com FFT, sem DC). As tabelas são montadas na thread da interface e entregues ao áudio por um buffer triplo com índices atômicos, sem lock e sem alocação no áudio.
  - Interface: na aba LFOs, cada LFO mostra o editor acima dos controles, com um ponto na fase atual. Na aba Oscillators, clicar no gráfico da onda abre o editor numa janela flutuante.
  - Compatibilidade: acrescentar Custom no fim das listas não muda os valores salvos no estado, mas muda a escala normalizada das escolhas, então automações gravadas das formas mudariam. Aceitável: a alpha ainda não foi distribuída.
- RF16 (v0.9): gráfico dos steps da EDO na aba Tuning, abaixo dos knobs de afinação, num painel **Steps** com duas sub-abas: **Circle** e **Line**. Só visualização (a edição é o RF17).
  - **Escala:** o espaçamento é em cents (escala logarítmica, a que o ouvido percebe). O step k de uma EDO N fica em k × 1200 / N cents; numa EDO, as linhas ficam equidistantes. Os Hz aparecem só como texto (régua da Line e lista de notas).
  - **Circle:** uma volta = uma oitava (1200 ¢). Uma linha do centro até a borda por step, começando no step 0 (Ref Note) no topo, em sentido horário; ângulo = cents × 360 / 1200. O step 0 tem cor própria (bronze). No centro, o número da EDO; o tamanho do step em cents fica no cabeçalho do painel ("19 EDO · 63.2 ¢/step"), junto dos botões Circle/Line e 12-TET. Os números dos steps ficam do lado de fora da borda; com mais de 24 steps, só os pares (com mais de 48, a cada 4), e os steps acesos sempre têm número.
  - **Line:** a mesma oitava, da esquerda (0 ¢) para a direita (1200 ¢), com linhas verticais. Régua em cents embaixo (marcas a cada 100 ¢) e em Hz em cima (de Base Freq até 2 × Base Freq). A última linha (0′) é o step 0 da oitava seguinte.
  - **Notas tocadas:** cada nota segurada acende a linha do seu step: step = (nota − `refNote`) mod N (resto sempre positivo, também para notas abaixo da Ref Note) e oitava = ⌊(nota − `refNote`) / N⌋. A linha acesa fica mais grossa, na cor primária, com brilho e um ponto na borda; ao soltar a nota, o brilho se apaga em cerca de 300 ms. Notas em oitavas diferentes acendem a mesma linha. Ao lado do gráfico, uma lista das notas seguradas: "MIDI 75 → step 6, oct +0 · 379 ¢ · 547,7 Hz".
  - **Pitch bend e glide:** o ponto da nota acompanha a altura que está soando (nota + glide + pitch bend), andando entre as linhas; a linha do step da nota tocada continua acesa. Modulação de pitch da matriz (LFO, envelope) e a transposição dos osciladores não entram, para o gráfico não tremer com o vibrato.
  - **Referência 12-TET:** botão **12-TET** no painel Steps. Ligado, mostra as 12 posições do temperamento comum (tracinhos fora da borda no Circle; marcas a cada 100 ¢ destacadas na Line). Desligado por padrão. É uma opção da interface, salva no estado do plugin, não é parâmetro do host.
  - **Áudio → interface:** para cada uma das 8 vozes, a thread de áudio publica em atômicos se a voz está tocando, a nota e a altura atual em steps (fracionária, com glide e bend), uma vez por bloco. A interface lê num timer de 30 Hz (como o ponto do envelope e a fase dos LFOs). Custo de CPU desprezível: 8 escritas atômicas por bloco.
  - A sub-aba escolhida e o botão 12-TET não mudam o som.
- RF17 (v0.10): afinação desenhada no gráfico do RF16 (arrastar as linhas dos steps).
  - Nas duas visões, cada linha (menos a do step 0) tem uma alça que o usuário arrasta. A linha fica sempre entre as vizinhas (não cruza) e mostra, enquanto arrasta, a posição em cents, a posição igual da EDO e o espaço até as vizinhas. O step 0 fica fixo em 0 ¢ e a oitava continua 1200 ¢.
  - A afinação desenhada é uma tabela com a posição em cents de cada step, guardada junto com o N para o qual foi feita. Salva no estado do plugin, não automatizável. No centro do Circle, "custom" substitui o tamanho do step.
  - **Reset:** botão **Reset (equal)** volta às linhas equidistantes. Mudar o `edo` por qualquer caminho (knob, automação do Ableton, preset) também descarta a afinação desenhada e volta ao equidistante com o novo número de linhas. Regra simples e sem lock: se o N da tabela for diferente do `edo` atual, vale a afinação igual.
  - **Lock:** com `tuningLock` ligado, as alças somem e o gráfico não aceita arrasto (só visualização), como os knobs de afinação.
  - **Afinação:** o `TuningEngine` passa a ler a tabela: f = baseHz × 2^((oitava × 1200 + cents[step]) / 1200). Alturas fracionárias (glide, pitch bend) interpolam linearmente em cents entre o step e o seguinte. A tabela vai da interface para o áudio pelo buffer triplo do RF15, sem lock e sem alocação no áudio.
  - **Tudo o que é medido em steps segue a tabela** (decidido em 12/11/2026): a transposição em steps de cada oscilador (RF6), o destino Pitch da matriz (RF10) e o pitch bend somam steps à altura da nota antes de consultar a tabela. Ex.: Osc 2 em +4 steps cai exatamente na quarta linha desenhada acima da nota, então o intervalo entre os osciladores pode mudar de nota para nota. A oitava do oscilador continua ×2 e o Fine continua em cents.
  - O ponto das notas no gráfico (RF16) também usa a tabela, então cai em cima das linhas desenhadas.
  - Notas já seguradas mantêm a altura ao mexer numa linha (como no RF3); as próximas notas usam a nova afinação.
  - [a definir] Importar e exportar arquivos Scala (.scl), formato padrão de afinações microtonais.
- RF18 (v0.11): seguir a afinação de um master do **MTS-ESP** (ODDSound), o padrão aberto que sincroniza a afinação entre plugins (Serum, u-he, Surge e dezenas de outros).
  - **Ativação automática** (decidido em 12/11/2026): botão **Follow MTS-ESP** na aba Tuning (parâmetro `mtsFollow`, ligado por padrão, salvo no set, não automatizável, como o `tuningLock`). Ligado e com master na sessão, o Matiza segue o master; sem master, ou com o botão desligado, vale a afinação interna (EDO, Base Freq, Ref Note e a afinação desenhada do RF17). É a recomendação da ODDSound: a afinação local pode sempre ser escolhida no lugar do master.
  - **Indicador** na aba Tuning: "MTS-ESP: connected · <nome da escala>" ou "MTS-ESP: no master".
  - **Com o master ativo:** cada nota MIDI toca na frequência que o master define para ela (`MTS_NoteToFrequency`, sem canal MIDI: tabelas por canal ficam para depois). Notas que o master filtra (`MTS_ShouldFilterNote`, teclas sem mapeamento num .kbm) não tocam. Os knobs EDO, Base Freq e Ref Note ficam desabilitados (como com o Lock); Bend Range continua valendo.
  - **"Step" com o master ativo = uma nota MIDI.** Pitch bend, transposição em steps dos osciladores e Pitch da matriz somam notas MIDI à nota tocada e consultam a tabela do master (mesma regra do RF17). Alturas fracionárias (glide, bend) interpolam em cents entre a nota e a seguinte. Fora de 0 a 127, a tabela continua com o intervalo da ponta (126 → 127 ou 0 → 1).
  - **Notas seguradas acompanham o master** (decidido em 12/11/2026): a frequência é consultada a cada bloco, então uma nota segurada muda de altura quando o master muda a afinação (masters de afinação dinâmica, como Infinitone DMT e Hπ, dependem disso). A afinação interna continua como no RF3 (nota segurada mantém a altura).
  - **Afinação desenhada (RF17) fica guardada** (decidido em 12/11/2026): continua no estado do plugin, mas não vale enquanto o master está ativo. Ao desligar o Follow MTS-ESP ou o master sair da sessão, o desenho volta.
  - **Gráfico dos steps com o master ativo:** só visualização (sem alças e sem Reset). O step 0 é a tecla de referência do master (`MTS_GetRefKey`) ou, se o master não informar, a Ref Note do Matiza. Uma volta (Circle) ou a largura (Line) = o período da escala do master (`MTS_GetPeriodRatio`, normalmente a oitava). As linhas são as notas a partir do step 0 cuja altura fica dentro de um período; notas tocadas acendem a linha (nota − step 0) mod número de linhas, e o ponto mostra a altura real dentro do período. No cabeçalho, "MTS-ESP · <nome da escala>".
  - **Threads:** a biblioteca cliente guarda caches sem atômicos, então só a thread de áudio chama as funções `MTS_*` (a leitura da tabela é sem lock e sem alocação, recomendada pela ODDSound para o áudio). A cada bloco, o áudio copia as 128 frequências e as notas filtradas para o `TuningEngine` e publica para a interface (master presente, nome da escala, período, frequências) por um buffer triplo, no sentido áudio → interface. O cliente é registrado no construtor do processador e liberado no destrutor.
  - **Biblioteca:** `libMTSClient.h/.cpp` da ODDSound (licença 0BSD: uso comercial livre, sem atribuição obrigatória) em `third_party/MTS-ESP/`, sem modificações. Ela só carrega a `LIBMTS.dll` instalada pelo MTS-ESP em `Common Files\MTS-ESP`; sem ela, o Matiza segue na afinação interna. Não acessa a rede.
  - [a definir] Mensagens MIDI Tuning Standard (SysEx) quando não houver master (`MTS_ParseMIDIData`).
  - [a definir] Tabelas por canal MIDI (controladores microtonais com mais de 128 teclas).
- RF19 (v0.12): gráfico do unison (RF12), como no Serum.
  - **Onde fica:** a aba Oscillators tem uma sub-aba por oscilador (Osc 1, Osc 2, Osc 3). Em cada uma, o grupo do oscilador em cima (On, Waveform, onda, Level, Octave, Steps, Fine) e, embaixo, o grupo **Unison** com o gráfico à esquerda e os knobs Unison, Detune, Blend e Width à direita. O gráfico fica sempre visível e acompanha knobs, automação e escala (decidido em 15/11/2026, depois do teste da primeira versão, em que o gráfico cobria a onda e ficava pequeno demais).
  - **Barras:** uma por cópia, num eixo horizontal de afinação de −100 a +100 cents em volta da nota (a faixa do Detune). Posição = desvio da cópia; altura = volume relativo (centrais = 1, laterais = Blend). Mesma conta do áudio (`Unison.h`), sem duplicar.
  - **Width:** uma régua L—C—R embaixo das barras, com um tique por cópia na posição do pan (decidido em 15/11/2026).
  - **Linhas da escala** atrás das barras: os steps vizinhos da afinação atual (EDO, afinação desenhada do RF17 ou master do MTS-ESP do RF18) que caem dentro do eixo, contados a partir do step 0. Com 12 EDO o eixo inteiro fica dentro de um semitom; com 19 EDO aparecem os steps ±1 (±63 ¢).
  - Não muda o tamanho mínimo da janela (840 × 560). Oscilador desligado: gráfico apagado, como a onda.
- RF20 (v0.12): modulação animada nos knobs e no gráfico do filtro.
  - **Knob:** nos knobs modulados (com anel, RF10/RF14), um ponto claro no anel de dentro mostra o valor modulado atual (soma de todos os slots daquele destino), andando dentro do alcance.
  - **Gráfico do filtro (RF9):** com Cutoff ou Resonance modulados, a curva desenhada usa os valores modulados; a curva do valor dos knobs fica apagada por trás (decidido em 15/11/2026).
  - **Fonte do valor:** a modulação é calculada por voz. No fim de cada bloco, o áudio publica em atômicos o deslocamento de cada destino da **última voz tocada** (a mesma do ponto do envelope do RF9). A interface lê a 30 Hz e só redesenha o que mudou.
  - **Sem nota tocando** (nenhuma voz ativa, contando o release): o ponto some e o gráfico mostra só a curva dos knobs (decidido em 15/11/2026).
  - [a definir] Outros gráficos afetados por destinos da matriz (ondas dos osciladores com Level, steps com Pitch).
- RF21 (v0.13): harmônicos alinhados à escala (ideia do William Sethares). O timbre se ajusta à afinação: os harmônicos de cada onda são puxados para as alturas da escala, e os acordes batem menos. Estudo: `.kanban/docs/Estudo — Harmônicos alinhados à escala.md` (15/11/2026).
  - **Knob Align global** (decidido em 15/11/2026): parâmetro `harmonicAlign`, 0 a 100 %, padrão 0 %, automatizável, na aba Tuning. Vale para os 3 osciladores. 0 % = harmônicos naturais (1×, 2×, 3×…); 100 % = cada harmônico na altura da escala mais próxima; no meio, interpola em cents.
  - **Align = 0 % soa e gasta igual a hoje:** a voz usa só o wavetable (RF13), sem o motor aditivo. Girar o Align acima de 0 com uma nota tocando liga o motor híbrido nela, começando na fase atual de cada cópia (sem salto: resto + senoides = a mesma onda). Ligado, fica ligado até a nota acabar, mesmo se o Align voltar a 0 (desligar no meio trocaria a onda de uma vez); a próxima nota com Align 0 volta ao wavetable puro.
  - **Lock:** o Align é timbre, não afinação; o `tuningLock` não o trava.
  - **Alvo do alinhamento: a afinação do teclado, vista do oscilador.** O ponto de partida é a altura do oscilador em steps (nota + steps do oscilador; a oitava do oscilador não entra, porque em escalas de oitava dá as mesmas razões), que cai numa altura da afinação. Cada harmônico h vai para a altura mais próxima de h × essa frequência entre as alturas que o teclado produz (EDO, afinação desenhada do RF17 ou as 128 notas do master do RF18, com o intervalo da ponta fora de 0..127). Assim os harmônicos das notas de um acorde caem exatamente uns sobre os outros. Pitch bend, Fine, detune do unison e modulação de pitch multiplicam o espectro inteiro (as razões não mudam).
  - **Quantos harmônicos:** os 24 primeiros. O alinhamento para no primeiro harmônico que cairia na mesma altura do anterior (limite de colisão: 22 em 12 EDO, 14 em 7 EDO, 10 em 5 EDO); dali até o 24º os harmônicos ficam naturais.
  - **Motor híbrido:** com Align > 0, cada cópia de unison soma um banco de 24 senoides (recorrência com SSE, na frequência alinhada e com a amplitude e a fase da "receita" da forma) a um wavetable "do resto" (os mipmaps da mesma forma sem os 24 primeiros harmônicos). Senoides acima de Nyquist são desligadas. Receitas: fórmula para as 4 formas prontas; DFT do ciclo para a forma desenhada (RF15), refeita junto com os mipmaps.
  - **Quando recalcular:** as razões são refeitas só quando mudam a nota, os steps do oscilador, o Align ou a afinação (o `TuningEngine` tem um contador de revisão; a tabela do master pode mudar a cada bloco). O giro de cada senoide (cos e sen) é refeito a cada 32 amostras, só se a frequência mudou; durante o glide, o wavetable acompanha a cada amostra e as senoides a cada 32. Sem alocação na thread de áudio.
  - CPU no pior caso (192 cópias = 8 vozes × 3 osc × 8 de unison), medida com as classes do plugin (`Oscillator` lendo o resto + `PartialBank`): cerca de 10 % de um núcleo (12 % com a frequência mudando a cada bloco), contra 2,8 % do wavetable puro.
  - **Interface** (etapa 24): a aba Tuning tem os knobs da afinação em cima e, embaixo, duas sub-abas: **Steps** (o painel do RF16/RF17, na largura toda) e **Harmonic Align** (o gráfico dos harmônicos e o knob Align). Decidido em 16/11/2026: lado a lado, o gráfico dos steps ficava espremido. Os knobs ficam fora das sub-abas, para mudar a EDO e ver os harmônicos seguirem.
    - Eixo horizontal em cents a partir da fundamental, até pouco acima do 24º harmônico (~5500 ¢), com marcas 1×, 2×, 4×, 8×, 16×.
    - Linhas em bronze: as alturas da escala acima da nota (mais fracas em escalas densas).
    - Uma barra por harmônico, na posição com o Align atual; altura = volume em dB (−48 dB até o mais forte da forma). Um risco fraco marca a posição natural quando a barra sai dela. Harmônicos acima do limite de colisão ficam apagados.
    - Forma mostrada: a do primeiro oscilador ligado (inclusive Custom). Nota: a mais grave segurada; sem nota, a Ref Note (ou a tecla de referência do master). Mesma conta da voz (`HarmonicsView.h`).
    - Título: "Osc 1 · Saw · note 60 · 22 of 24 aligned".
  - [a definir] Align como destino da matriz de modulação (usaria uma vaga reservada; o custo de recalcular por bloco foi medido no estudo).
- RF22 (v0.14): botão **No Fund** em cada oscilador, que tira a frequência fundamental (o 1º harmônico) da onda, como no Serum. Pedido em 16/11/2026.
  - **Uso típico (graves):** um oscilador com unison e sem a fundamental, outro com a fundamental limpa e mono. As cópias desafinadas da fundamental cancelam a fase no grave e desmoronam em mono; sem ela, a largura fica só nos harmônicos de cima. A nota continua sendo percebida pelos harmônicos (efeito da fundamental ausente).
  - **Parâmetro** `osc1NoFund`, `osc2NoFund`, `osc3NoFund`: sim/não, padrão não, salvo no set e automatizável (decidido em 18/11/2026: a rampa abaixo deixa a automação sem estalo).
  - **Como funciona, sem tabela nova** (decidido em 18/11/2026, no lugar de um conjunto de tabelas a mais por forma): o último mipmap de cada forma (nível 20 do RF13) só tem o 1º harmônico, ou seja, é exatamente a fundamental daquela forma, com a amplitude e a fase dela (inclusive na forma desenhada do RF15). O oscilador subtrai esse nível da tabela que está lendo, no mesmo índice e com a mesma interpolação: o 1º harmônico some e os outros ficam iguais. Custo: uma leitura de tabela a mais por amostra, só com o botão ligado; nenhuma memória a mais.
  - **Sem estalo:** ligar ou desligar com uma nota soando faz a fundamental sumir ou voltar em 20 ms (a quantidade subtraída anda de 0 a 1), como o liga/desliga do RF6. Nota nova começa direto no valor do botão.
  - **Sine:** a onda é só a fundamental, então o botão não vale com Sine (o oscilador toca normalmente) e aparece apagado na interface.
  - **Com o Align (RF21):** no motor híbrido a fundamental toca no banco de senoides; o botão zera o volume da senoide 1 (com a mesma rampa) e o wavetable do resto não muda. As razões do alinhamento também não mudam: a fundamental é a âncora, e os outros harmônicos ficam onde estavam.
  - Nota tão aguda que só a fundamental cabe abaixo de Nyquist: com o botão ligado, o oscilador fica mudo (não sobra harmônico para tocar).
  - **Interface:** botão **No Fund** no grupo de cada oscilador, ao lado da forma de onda. O gráfico da onda mostra a onda sem a fundamental; o gráfico dos harmônicos (RF21) esconde a barra do 1º harmônico quando o oscilador mostrado está sem a fundamental.
- RF23 (v0.15): **MIDI Learn** nos knobs, como no Serum: clique direito em qualquer knob → **MIDI Learn**, e o próximo CC que chegar do controlador passa a girar aquele knob. Pedido em 16/11/2026.
  - **Global** (decidido em 18/11/2026): o mapeamento é um perfil do controlador, salvo num arquivo do usuário (`%APPDATA%\Forja Instruments\Matiza\MidiLearn.txt` no Windows), e vale em todas as instâncias e todos os sets. Não vai no estado do plugin. Instâncias abertas ao mesmo tempo no Live (mesmo processo) compartilham o mapeamento na hora; o arquivo é lido quando o plugin abre e gravado a cada mudança.
  - **Pula na hora** (decidido em 18/11/2026, sem soft takeover): girar o controle físico leva o knob direto ao valor do CC (0 a 127 → posição 0 a 1 do knob, em qualquer escala do parâmetro), como no Serum e no MIDI Map do Live.
  - **Um CC por knob, um knob por CC:** aprender um knob que já tinha CC troca o CC; aprender um CC que já girava outro knob o move para o knob novo. Qualquer canal MIDI. CCs 0 a 119; os 120 a 127 são mensagens de modo do canal (All Notes Off etc.) e não entram.
  - **Menu do clique direito** em todos os knobs (antes só nos modulados, RF14): seção **MIDI** com "MIDI Learn" (ou "Cancel MIDI Learn" enquanto espera), "Remove MIDI (CC n)" quando mapeado. Mapear o CC 1 avisa no menu que ele também é a fonte Mod Wheel da matriz (as duas coisas acontecem).
  - **Esperando o CC:** o knob pisca com um contorno. Esc, clique fora do knob ou "Cancel MIDI Learn" cancelam. Knob mapeado mostra "CC n" pequeno no canto.
  - **Threads:** a thread de áudio só lê a tabela CC → parâmetro (128 atômicos) e anota o último valor de cada CC mapeado (atômicos); um timer de 60 Hz na thread da interface (do processador, funciona com a janela fechada) aplica o valor ao parâmetro com `setValueNotifyingHost` (o Live grava automação se estiver gravando), confirma o CC aprendido e grava o arquivo. Sem alocação nem lock no áudio. A suavização de cada parâmetro (cutoff, volumes) cuida dos degraus de 1/127 e do atraso de até ~17 ms.
  - O Live tem o próprio MIDI Map (Ctrl+M); o MIDI Learn interno é conveniência a mais. Se o mesmo CC estiver nos dois, os dois agem.
- RF24 (v0.16): **tipos de filtro, inclinação e escolha dos osciladores filtrados.** Pedido em 11/12/2026.
  - **Tipos** (`filterType`): Low-pass, High-pass, Band-pass e Notch. Lista fechada (a ordem é o valor salvo). Padrão Low-pass e 12 dB: sets antigos soam iguais.
  - **Inclinação** (`filterSlope`): 12 dB/oitava (1 estágio de 2 polos, o filtro de hoje) ou 24 dB/oitava (2 estágios em série). No 24 dB o primeiro estágio tem Q fixo de 0,707 (sem pico) e a ressonância fica só no segundo, para o pico não somar e estourar. No Band-pass o rótulo é a ordem do filtro: 12 dB cai 6 dB/oitava de cada lado; 24 dB, 12 de cada lado.
  - **Motor:** filtro state variable TPT próprio (`src/MultiFilter.h`, C++ puro, testável), com as mesmas contas do `juce::dsp::StateVariableTPTFilter` usado até a v0.15; cada estágio calcula as saídas LP, BP e HP de uma vez. Band-pass normalizado (pico de 0 dB no cutoff; a ressonância estreita a banda em vez de subir o volume). Notch = entrada − Band-pass normalizado.
  - **Sem estalo ao trocar tipo ou inclinação** com a nota soando (ou por automação): a voz guarda uma cópia do filtro com a configuração anterior (estado incluído) e faz um crossfade de 20 ms da saída antiga para a nova. O 2º estágio é zerado ao ser ligado (o crossfade esconde o começo).
  - **Osciladores no filtro** (`filterOsc1`…`filterOsc3`, ligados por padrão): oscilador desligado aqui pula o filtro e vai direto para o envelope de volume, somado depois do filtro. Ligar ou desligar anda em 20 ms (a parte de cada oscilador vai trocando entre o caminho filtrado e o direto), sem estalo. Uso típico: grave limpo (Osc 2 Sine sem filtro) com os outros osciladores passando por um High-pass ou por um filtro modulado.
  - **Modulação:** Cutoff e Resonance continuam destinos da matriz em todos os tipos. Tipo, inclinação e roteamento são automatizáveis, mas não são destinos da matriz.
  - **Interface:** no grupo Filter, acima dos knobs, a escolha do tipo, a da inclinação e três botões **1 2 3** (osciladores que passam pelo filtro). O gráfico (RF9/RF20) desenha a curva do tipo e da inclinação escolhidos, com os mesmos valores modulados.
- RF25 (v0.17): **sistema de presets.** Pedido em 11/12/2026 (análise de concorrentes: quem compra um synth abre a lista de presets antes de girar um knob).
  - **O que um preset guarda:** todos os parâmetros, menos os de sessão `tuningLock` e `mtsFollow` (são da música, não do timbre); as formas desenhadas dos LFOs e dos osciladores (RF15); a afinação desenhada (RF17). Não guarda preferências de tela (visão dos steps, 12-TET) nem o MIDI Learn (global, RF23).
  - **Grupo afinação:** `edo`, `baseHz`, `refNote`, `bendSteps` e a afinação desenhada.
  - **Cadeado Keep tuning** (decidido em 11/12/2026): no navegador, ligado por padrão. Ligado, carregar um preset não mexe no grupo afinação (quem compõe em 19 EDO troca de timbre sem perder a escala). Desligado, o preset traz a afinação dele. Salvo no estado do plugin (não é parâmetro).
  - **Parâmetro ausente no preset** (preset salvo numa versão anterior a um parâmetro novo) volta ao valor padrão, para o preset soar como quando foi salvo. Parâmetro que o plugin não conhece é ignorado.
  - **Arquivos:** XML com extensão `.matiza` (raiz `MatizaPreset`, atributo `version`, filho com o estado). Presets do usuário em `Documentos\Forja Instruments\Matiza\Presets\<Categoria>\<Nome>.matiza`; a categoria é a pasta (arquivo direto em `Presets` = categoria "User"). Presets de fábrica embutidos no plugin (BinaryData), só leitura; nesta versão só o **Init** (todos os padrões, formas e afinação desenhada iniciais).
  - **Navegador** (decidido em 11/12/2026, barra no cabeçalho): nome do preset atual, com `*` quando algo mudou depois de carregar ou salvar; setas ◀ ▶ (anterior/próximo na lista: fábrica e depois usuário, em ordem de categoria e nome, dando a volta); clique no nome abre um menu com **Factory** e **User**, cada um com submenus por categoria; botão de menu com **Save** (sobrescreve o preset do usuário atual; com preset de fábrica vira Save As), **Save As…**, **Init**, **Delete** (só preset do usuário, com confirmação), **Keep tuning**, **Open presets folder** e **Refresh**.
  - **Save As e Delete** abrem um painel por cima do editor (como a tela Sobre), nunca janela modal do sistema (em DAW abrem atrás do host ou travam a interface). Save As pede nome e categoria (lista das existentes, editável); nome com caracteres proibidos no Windows é limpo; nome existente pede confirmação para sobrescrever.
  - **Set do Live** guarda o nome e o caminho do preset atual e o `*`, para reabrir mostrando a mesma coisa. Set salvo antes do RF25 abre como **Untitled** (Save vira Save As); instância nova começa no **Init**.
  - **Threads:** leitura e escrita de arquivos só na thread da interface. Carregar um preset troca o estado como o `setStateInformation` (mesmo caminho do set), sem lock no áudio.
- RF26 (v0.18): **4 macros**, como no Vital e no Serum. Pedido em 11/12/2026.
  - **Parâmetros** `macro1` … `macro4` (0 a 100 %, padrão 0 %, automatizáveis): no Live aparecem na automação e podem ir para os knobs de um rack ou do Push.
  - **Fontes da matriz** Macro 1–4, unipolares (0 a 1), no fim da lista de fontes (ver "Listas fechadas"). Valor suavizado em 20 ms na voz (MIDI Learn e automação chegam em degraus). Arrastar a alça do macro até um knob cria o slot, como as outras fontes (RF10/RF14); cada ligação usa um dos 8 slots.
  - **Nome de cada macro** editável (duplo clique no nome), salvo no estado do plugin e nos presets (RF25); padrão "Macro N". Preset sem nomes volta ao padrão. A lista de slots e o menu dos anéis continuam mostrando "Macro N".
  - **Destinos:** os mesmos da matriz hoje (decidido em 11/12/2026). Quando a matriz ganhar destinos (card "Feat: matriz maior e qualquer knob como destino"), os macros os alcançam sem mudar nada aqui.
  - **Interface** (decidido em 11/12/2026): faixa **Macros** sempre visível embaixo da janela, em todas as abas, com os 4 knobs (com MIDI Learn, RF23), o nome e a alça de arrastar na cor do macro. Para as abas não perderem altura, o tamanho mínimo e inicial da janela passa de 840 × 560 para 840 × 650 (máximo 1680 × 1300).
- RF27 (v0.19): **matriz maior: 32 slots e qualquer knob de som como destino.** Pedido em 11/12/2026 (os macros do RF26 alcançavam só 12 destinos).
  - **32 slots** (eram 8; decidido em 11/12/2026). Os slots 9 a 32 são parâmetros novos: sets e presets antigos os abrem vazios. A lista da aba Matrix ganha rolagem.
  - **20 destinos novos**, no fim da lista (o destino não é automatizável, então nenhum índice antigo muda): Detune, Blend e Width de cada oscilador; Align (RF21); Volume (volume da voz, em dB sobre o knob Volume: ducking, tremolo); Rate dos 3 LFOs; Attack, Decay e Release do Amp Env e do Mod Env. Sustain, Unison (número de cópias), Octave/Steps e botões continuam fora.
  - **Regra geral:** cada destino soma na posição normalizada do próprio knob (0 a 1), como o Cutoff desde o RF10. O mapa destino → parâmetro fica em `ModTargets.h`; Pitch e Osc N Pitch continuam em passos da EDO.
  - **Rate dos LFOs:** a matriz multiplica a velocidade do LFO pela razão entre o valor modulado e o valor do knob, então vale também com Sync. Só no modo **Retrigger** (LFO por voz); no modo Free a fase é comum a todas as vozes e a modulação do rate não age.
  - **Align modulado** acima de 0 com a nota soando liga o motor híbrido (mesma regra do RF21).
  - **Envelopes:** a voz troca o `juce::ADSR` por um envelope próprio (`src/Envelope.h`) com as mesmas contas (igual bit a bit com tempos fixos: sets antigos soam iguais), que aceita mudar os tempos a qualquer momento. No release, a velocidade usa o nível do início do release (o `juce::ADSR` usava o sustain, o que deformava a curva). Tempos recalculados a cada 32 amostras, com a matriz.
  - **Interface:** anéis de modulação (RF14) e ponto animado (RF20) nos knobs Detune, Blend, Width, Align, Volume, LFO Rate e nos tempos dos dois envelopes; o menu de destinos da lista de slots é agrupado (filtro, volume, Align, cada oscilador, LFOs, envelopes).
- RF28 (v0.20): **sub-oscilador e ruído**, como no Serum. Pedido em 18/12/2026 (paridade com os concorrentes).
  - **Sub:** um oscilador a mais por voz, sem unison (mono, no centro), com forma Sine, Triangle ou Square (lista fechada própria, `subWave`; mesmo motor de wavetable do RF13, sem aliasing) e oitava própria de -3 a -1 (padrão -1). **Segue a nota tocada**, não o Osc 1: pitch bend, glide, afinação desenhada (RF17), MTS-ESP (RF18) e o destino Pitch da matriz valem para ele; Octave, Steps e Fine do Osc 1 não. Começa na fase 0 a cada nota (grave sempre igual). Fora da faixa tocável (RF4), fica mudo. Align (RF21) e No Fund (RF22) não se aplicam.
  - **Ruído:** knobs Level e **Color** (0 % = ruído rosa, cai 3 dB por oitava, mais escuro; 100 % = branco, brilhante; no meio, a mistura dos dois, com o rosa ajustado para ter o mesmo volume médio do branco). Botão **Stereo** (ligado por padrão): ruído diferente em cada lado; desligado, o mesmo ruído nos dois (mono, no centro). Gerador próprio (`src/NoiseSource.h`, C++ puro, testável), uma semente nova por nota.
  - **Padrões:** os dois começam desligados (sets e presets antigos soam iguais). Ligar, desligar ou mudar o volume anda em 20 ms, sem estalo (como os osciladores, RF6).
  - **Filtro (RF24):** a fileira de botões do grupo Filter passa a **1 2 3 S N**. O sub fica fora do filtro por padrão (grave limpo); o ruído passa por ele. Mesma rampa de 20 ms dos osciladores.
  - **Matriz:** 3 destinos novos no fim da lista (Sub Level, Noise Level, Noise Color), somando na posição normalizada do knob (RF27).
  - **Interface:** 4ª sub-aba **Sub & Noise** na aba Oscillators, com os grupos Sub (On, Waveform, Octave, Level) e Noise (On, Stereo, Level, Color); anéis de modulação (RF14) e ponto animado (RF20) em Sub Level, Noise Level e Noise Color.
- RF29 (v0.21): **drive e filtro Ladder**, como no Serum e no Pigments. Pedido em 18/12/2026 (paridade com os concorrentes).
  - **Drive** (`filterDrive`, 0 a 100 %, padrão 0 %): saturação suave (tanh) **antes do filtro**, só no que passa por ele (os botões 1 2 3 S N decidem; o que vai direto ao envelope passa limpo). Curva tanh(g·x) / tanh(g), com g = 5 × Drive: sinais fracos sobem até +14 dB e o pico (±1) fica no mesmo nível, então girar o knob muda o timbre sem estourar o volume. Em 0 % o sinal passa intacto (sets antigos soam iguais).
  - **Anti-aliasing do drive:** ADAA de 1ª ordem (anti-derivative anti-aliasing): em vez de tanh(x), a média da tanh entre a amostra anterior e a atual, calculada pela integral (log cosh). Reduz muito o aliasing sem oversampling (decidido em 18/12/2026). Efeito colateral aceito: um atraso de meia amostra e uma leve queda de agudos (cerca de -2 dB em 10 kHz a 48 kHz), só com o Drive acima de 0.
  - **Ladder** (decidido em 18/12/2026): 5º tipo, no fim da lista `filterType`. Passa-baixa de 24 dB estilo Moog: 4 estágios de 1 polo (TPT) em série com realimentação da saída, resolvida sem atraso (zero-delay feedback), e tanh na entrada da malha (satura com o sinal forte, segura a ressonância). Resonance 0,1–10 vira realimentação k = 4,2 × log(Q/0,1)/log(100): no máximo, auto-oscila. O grave cai com a ressonância (característica do Ladder), com compensação parcial: ganho de entrada (1 + k/2). Com Ladder o seletor de inclinação fica apagado (é sempre 24 dB).
  - **Sem estalo** ao trocar de/para Ladder: o mesmo crossfade de 20 ms do RF24.
  - **Matriz:** destino **Drive** no fim da lista; Cutoff e Resonance valem também no Ladder.
  - **Interface:** knob Drive no grupo Filter, depois de Cutoff e Resonance, com anel de modulação (RF14) e ponto animado (RF20); o gráfico desenha a curva do Ladder (modelo analógico, sem a saturação).
  - **Drive no gráfico** (pedido em 18/12/2026, como no Serum): a curva do filtro sobe pelo ganho que o Drive dá a um sinal fraco, 20·log10(g / tanh(g)) (0 dB em 0 %, ~+14 dB em 100 %), e o canto de cima mostra "Drive +x dB". Vale também com o Drive modulado pela matriz (curva animada, RF20). Acima do topo do gráfico (+24 dB) a curva fica no limite.

## Modelo de afinação

Cada tecla MIDI vira um passo da EDO, contado a partir da nota de referência, que soa na frequência base.

```latex
f(n) = f_{base} \cdot 2^{\frac{n - n_{ref}}{N}}
```

Na fórmula, n é a nota MIDI recebida, n\_ref é `refNote`, N é `edo` e f\_base é `baseHz`. Com pitch bend, o expoente ganha + bend × `bendSteps` / N, em que bend vai de -1 a +1.

**Exemplos (baseHz = 440, refNote = 69)**

| Nota MIDI | 12 EDO | 24 EDO |
| --- | --- | --- |
| 69 | 440,00 Hz | 440,00 Hz |
| 70 | 466,16 Hz | 452,89 Hz |
| 71 | 493,88 Hz | 466,16 Hz |
| 72 | 523,25 Hz | 479,82 Hz |

**Cobertura de oitavas**

São só 128 notas MIDI, então quanto maior a EDO, menos oitavas cabem no teclado. Com `refNote = 69`:

- 24 EDO cobre cerca de 5,3 oitavas, de 60 Hz a 2,3 kHz.
- 52 EDO cobre cerca de 2,4 oitavas, de 175 Hz a 953 Hz.

No MVP, mover `refNote` resolve isso: ele desloca a janela de notas audíveis para o grave ou para o agudo. Um seletor de oitava mais amigável entra no roadmap.

**Atenção no Ableton:** não carregue um Tuning System do Live no mesmo set. O Live mandaria pitch bend MPE e a afinação seria aplicada duas vezes. O piano roll continuará mostrando nomes de notas de 12 tons, que não correspondem ao que soa.

## Arquitetura técnica

O projeto usa JUCE 8 com CMake, e a afinação fica isolada numa classe pura (`TuningEngine`) que não depende do JUCE e pode ser testada sozinha.

&#91;embedded content: arquitetura · 7 componentes\]

O Live manda o MIDI ao PluginProcessor; cada voz consulta o TuningEngine no note-on, e o áudio volta ao Live pelo processBlock.

**Responsabilidades das classes**

| Classe | Base JUCE | Responsabilidade |
| --- | --- | --- |
| `PluginProcessor` | `juce::AudioProcessor` | Dono dos parâmetros (`AudioProcessorValueTreeState`), do `Synthesiser` e do estado salvo; repassa MIDI e áudio no `processBlock` |
| `PluginEditor` | `juce::AudioProcessorEditor` | Interface. Começa como `GenericAudioProcessorEditor`, depois vira knobs próprios |
| `TuningEngine` | nenhuma (C++ puro) | `noteToHz(note, bend)` a partir de `edo`, `baseHz`, `refNote`, `bendSteps`; sem alocação, segura para a thread de áudio |
| `MatizaVoice` | `juce::SynthesiserVoice` | Uma voz: oscilador, ADSR e filtro; pede a frequência ao `TuningEngine` no note-on |
| `MatizaSound` | `juce::SynthesiserSound` | Marcador exigido pelo `Synthesiser` (aceita todas as notas e canais) |
| `MatizaSynthesiser` | `juce::Synthesiser` | Guarda do RF4 e modo Mono (RF7): pilha de notas pressionadas e troca de nota na voz 0 |
| `Oscillator` | nenhuma (C++ puro) | Oscilador com PolyBLEP; cada voz tem 3 (RF6) |
| `Glide` | nenhuma (C++ puro) | Rampa linear da altura (em notas/passos) para o portamento |
| `NoteStack` | nenhuma (C++ puro) | Pilha de tamanho fixo das notas pressionadas no modo Mono, sem alocação |

**Estrutura de pastas**

```
matiza/
├── CMakeLists.txt
├── libs/
│   └── JUCE/              (submódulo git, JUCE 8)
├── src/
│   ├── PluginProcessor.h/.cpp
│   ├── PluginEditor.h/.cpp
│   ├── TuningEngine.h/.cpp
│   ├── MatizaVoice.h/.cpp
│   ├── MatizaSound.h
│   └── Parameters.h       (IDs e layout dos parâmetros)
└── tests/
    └── TuningEngineTests.cpp
```

**Trecho principal do CMakeLists.txt**

```cmake
cmake_minimum_required(VERSION 3.22)
project(Matiza VERSION 0.1.0)

add_subdirectory(libs/JUCE)

juce_add_plugin(Matiza
    COMPANY_NAME "Forja Instruments"
    PLUGIN_MANUFACTURER_CODE Forj
    PLUGIN_CODE Mtza
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    BUNDLE_ID com.forjainstruments.matiza
    PRODUCT_NAME "Matiza")

target_sources(Matiza PRIVATE
    src/PluginProcessor.cpp src/PluginEditor.cpp
    src/TuningEngine.cpp src/MatizaVoice.cpp)

target_link_libraries(Matiza PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
```

**Regras de thread de áudio**

- Nada de alocação de memória, locks ou I/O dentro do `processBlock` e das vozes.
- Parâmetros lidos via `getRawParameterValue()` (atômicos).
- O oscilador de dente de serra e o de quadrada usam PolyBLEP para reduzir aliasing.

## Ambiente de desenvolvimento (Windows 11)

O setup leva por volta de uma hora, e a maior parte é o download do Visual Studio.

- [ ] Instalar o **Visual Studio Community** (versão mais recente) com o workload "Desenvolvimento para desktop com C++"
- [ ] Instalar o **Git** e o **CMake** (3.22 ou superior; o do Visual Studio também serve)
- [ ] Criar o repositório `matiza` e adicionar o JUCE como submódulo: `git submodule add https://github.com/juce-framework/JUCE libs/JUCE`
- [ ] Baixar o **pluginval** (Tracktion) para validar o plugin
- [ ] Compilar o **AudioPluginHost** do JUCE (em `libs/JUCE/extras`) para testes rápidos fora do Ableton
- [ ] No Ableton: Preferências → Plug-Ins → ativar "Use VST3 Plug-in System Folders"

**Comandos de build**

```
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Debug
```

O gerador deve corresponder à versão do Visual Studio instalada. O arquivo `Matiza.vst3` sai em `build/Matiza_artefacts/Debug/VST3/`. Com `COPY_PLUGIN_AFTER_BUILD TRUE` no `juce_add_plugin`, o JUCE copia o plugin para `C:\Program Files\Common Files\VST3`, o que exige rodar o build como administrador. A alternativa é apontar uma pasta personalizada de VST3 no Ableton.

## Plano de implementação

São seis etapas curtas, e cada uma termina com algo que você pode tocar ou testar. A ordem prioriza provar a afinação o quanto antes (etapa 3).

| Etapa | Entrega | Critério de aceite |
| --- | --- | --- |
| 1. Esqueleto | Projeto CMake + JUCE compilando um plugin VST3 vazio | O Ableton lista e carrega o Matiza numa track MIDI sem crash |
| 2. Som básico | `Synthesiser` com 8 vozes, oscilador senoidal e ADSR fixo, afinação padrão do JUCE | Tocar o teclado no Live produz som com polifonia, sem estalos no note-off |
| 3. Motor de afinação | `TuningEngine` + parâmetros `edo`, `baseHz`, `refNote`; testes unitários passando | Com 24 EDO, a nota 70 mede cerca de 452,9 Hz no Tuner do Live |
| 4. Synth completo | Formas de onda com PolyBLEP, filtro passa-baixa, parâmetros de ADSR, ganho e pitch bend | Todos os parâmetros aparecem na automação do Live e respondem em tempo real |
| 5. Estado e robustez | Salvar/restaurar estado, guarda de Nyquist (RF4), pluginval | O set reabre com os mesmos valores; pluginval passa no nível 5 |
| 6. Interface própria | Editor com knobs agrupados (Afinação, Oscilador, Envelope, Filtro) | Usável sem a interface genérica; redimensiona sem quebrar o layout |

**Pós-MVP (v0.2)** — cards do kanban

| Etapa | Entrega | Critério de aceite |
| --- | --- | --- |
| 7. Múltiplos osciladores | 3 osciladores por voz (RF6) | Set da v0.1 soa igual; ligar o osc 2 uma oitava abaixo engrossa o som sem estalo |
| 8. Modo Mono | `voiceMode`, `legato`, `glide` (RF7) | Em Mono, segurar uma nota e tocar outra desliza (glide) sem redisparar o envelope; soltar volta à anterior |
| 9. Abas e trava | Abas Oscillators / Amp & Filter / Tuning e `tuningLock` (RF8) | Com a trava ligada, os knobs de afinação não mexem; reabrir o set mantém a trava |
| 10. Gráficos | Curva do filtro e desenho do ADSR com ponto de posição (RF9) | Girar Cutoff/Resonance/ADSR ou automatizá-los move os gráficos; tocar uma nota faz o ponto percorrer o envelope |
| 11. Matriz de modulação | 8 slots, Mod Env, aba Matrix, arrastar e soltar, anel nos knobs (RF10) | Velocity → Cutoff abre o filtro com notas fortes; arrastar Mod Env até o Cutoff cria o slot; o anel acompanha e ajusta a quantidade |
| 12. LFOs | 3 LFOs como fontes (RF11) | LFO 1 → Pitch faz vibrato audível; com sync, acompanha o tempo do Live |
| 13. Unison | Unison, detune, blend e largura estéreo em cada oscilador (RF12) | Serra com 7 cópias, detune 25 ct e width 100 % soa larga no estéreo; Unison 1 soa igual à versão anterior; 8 vozes × 3 osciladores × 8 cópias rodam no Live sem estalar |
| 14. Motor wavetable | Osciladores leem tabelas com mipmaps (RF13) | Mesmo som nas notas graves; notas agudas sem "notas fantasmas"; CPU menor com unison no máximo |
| 15. Várias modulações no knob | Cores por fonte, um anel por slot e menu do clique direito (RF14) | LFO 1 e Velocity no Cutoff mostram dois anéis de cores diferentes; arrastar cada um muda só o seu slot; o menu inverte e remove |
| 16. Formas desenhadas | Editor de pontos no LFO e nos osciladores, opção Custom (RF15) | Desenhar uma rampa no LFO 1 ligado ao Cutoff muda o filtro como desenhado; desenhar uma onda no Osc 1 muda o timbre sem estalo nem aliasing; reabrir o set mantém as formas |
| 17. Gráfico dos steps | Painel Steps com Circle e Line, notas acesas, ponto com bend/glide e botão 12-TET (RF16) | Com 19 EDO, as 19 linhas aparecem equidistantes nas duas visões; tocar um acorde acende as linhas dos seus steps; pitch bend e glide movem o ponto entre as linhas; mudar o EDO redesenha na hora |
| 18. Afinação desenhada | Arrastar as linhas, Reset, Lock e `TuningEngine` com tabela (RF17) | Arrastar a linha do step 4 de 7 EDO para 702 ¢ e tocar esse step mede ~660 Hz no Tuner do Live (Base 440); mudar o EDO volta ao equidistante; com Lock as linhas não mexem; reabrir o set mantém o desenho |
| 19. MTS-ESP | Cliente MTS-ESP, Follow MTS-ESP, indicador, gráfico com a afinação do master (RF18) | Com o MTS-ESP Mini carregando um .scl de 19 EDO numa track, o Matiza em outra track toca afinado com o master (Tuner do Live); mudar a escala no master muda a nota segurada; desligar o Follow volta à afinação interna; sem o MTS-ESP instalado, nada muda |
| 20. Gráfico do unison | Sub-abas Osc 1/2/3, grupo Unison com barras das cópias, régua L/R e linhas da escala (RF19) | Girar o Detune espalha as barras; Blend 0 deixa só as centrais; Width 0 junta os tiques no C; com 19 EDO aparecem as linhas ±63 ¢; automação do Detune move as barras; os 3 osciladores nas sub-abas |
| 21. Modulação animada | Ponto do valor modulado nos knobs e curva do filtro modulada (RF20) | LFO 1 → Cutoff: o ponto do knob e a curva do filtro andam juntos com uma nota segurada; dois slots no mesmo knob mostram um ponto só (a soma); soltar a nota e acabar o release some com o ponto |
| 22. Alinhamento (matemática) | `AlignedSpectrum.h`: razões alinhadas pela afinação do teclado, limite de colisão, receitas das formas (RF21); testes | Testes passando em 12, 19, 7 e 5 EDO, afinação desenhada e tabela de master |
| 23. Motor híbrido | Banco SSE de 24 senoides na voz, mipmaps "do resto", parâmetro `harmonicAlign` (RF21) | Align 0 soa idêntico ao atual; com Align 100 %, um acorde de 7 EDO bate menos; CPU medida no plugin; pluginval nível 5 |
| 24. Interface do Align | Knob Align na aba Tuning e gráfico dos harmônicos sobre as linhas da escala (RF21) | Girar o Align mostra os harmônicos andando até as linhas da escala |
| 25. Teste de escuta | Acordes em 7, 10, 12 e 19 EDO com e sem Align, teste cego com os produtores parceiros | Preferência pelo alinhado nas EDOs distantes do 12-TET |
| 26. Remover a fundamental | Botão No Fund por oscilador: subtração do nível 20, rampa de 20 ms, regra da Sine, senoide 1 do Align (RF22); testes | Grave com Osc 1 Saw unison 7 sem fundamental + Osc 2 Sine: em mono (Utility) o grave não cancela; ligar e desligar com a nota soando não estala; com o Align ligado a barra do 1º harmônico some e o som continua sem a fundamental |
| 27. MIDI Learn | `MidiMap` (lógica pura, testes), aprendizado e aplicação do CC no processador, arquivo global, menu MIDI em todos os knobs, contorno piscando e "CC n" (RF23) | No Live com um controlador: aprender o Cutoff num knob físico e girá-lo move o knob e o som; outra instância do Matiza já responde ao mesmo CC; fechar e reabrir o Live mantém o mapeamento; Remove MIDI desfaz; Esc cancela |
| 28. Tipos de filtro e roteamento | `MultiFilter` (LP, HP, BP, Notch, 12/24 dB) com testes, crossfade na troca, osciladores no filtro com rampa, interface e gráfico (RF24) | Set antigo soa igual (LP 12 dB); HP 24 dB tira o grave de uma serra; trocar o tipo com a nota soando não estala; Osc 2 Sine fora do filtro com o cutoff fechado continua soando inteiro; pluginval nível 5 |
| 29. Presets | `PresetLogic.h` (lógica pura: nomes de arquivo, lista e navegação, grupos de parâmetros) com testes; salvar/carregar no processador com Keep tuning; barra de presets no cabeçalho, painéis Save As e Delete; preset Init de fábrica (RF25) | Salvar um som, mudar tudo, carregar e voltar igual; com Keep tuning em 19 EDO, carregar o Init mantém 19 EDO; desligando, volta a 12; ◀ ▶ percorrem a lista; o `*` aparece ao girar um knob; reabrir o set mostra o nome; pluginval nível 5 |
| 30. Macros | Fontes Macro 1–4 no fim da lista, parâmetros `macroN`, suavização na voz, nomes no estado e nos presets, faixa Macros embaixo da janela (RF26); testes | Macro 1 arrastado até o Cutoff abre o filtro ao girar o macro; o anel aparece na cor do macro; renomear e salvar um preset mantém o nome; automação do Live no Macro 1 move o knob e o som; set antigo abre igual |
| 31. Matriz maior | 32 slots, 20 destinos novos (`ModTargets.h`), envelope próprio (`Envelope.h`) com testes, anéis nos knobs novos, lista com rolagem (RF27) | LFO 1 no Detune do Osc 1 faz o unison "respirar"; Macro 1 no Amp Release alonga as notas soltas; Velocity no Amp Attack deixa notas fracas mais lentas; set antigo soa igual; pluginval nível 5 |
| 32. Sub e ruído | `NoiseSource.h` (branco, rosa, cor, estéreo) com testes; sub e ruído na voz com rampas, roteamento do filtro e 3 destinos da matriz; sub-aba Sub & Noise e botões S N (RF28) | Sub Sine -1 sob um Saw com High-pass no filtro: grave limpo; Noise com Mod Env no Noise Level faz o ataque de um pluck; Color 0 % soa mais escuro que 100 %; Stereo desligado fica no centro; set antigo soa igual; pluginval nível 5 |
| 33. Drive e Ladder | `Drive.h` (tanh com ADAA) e Ladder no `MultiFilter.h` com testes; parâmetro `filterDrive`, tipo Ladder, destino Drive, knob e gráfico (RF29); CPU medida | Saw com Drive 60 % soa mais quente sem subir o volume; Ladder com ressonância alta engole o grave e auto-oscila no máximo; trocar para Ladder com a nota soando não estala; set antigo soa igual; pluginval nível 5 |

Uma sugestão de ritmo: as etapas 1 e 2 cabem numa primeira noite, e a etapa 3 é o marco que prova a ideia.

## Testes e validação

A afinação é verificada por código e de ouvido; a estabilidade é verificada pelo pluginval.

**Testes unitários do TuningEngine** (Catch2 ou `juce::UnitTest`)

- Com 12 EDO, 440 Hz e referência 69, `noteToHz` bate com `juce::MidiMessage::getMidiNoteInHertz` para as notas 0 a 127 (tolerância de 0,01 Hz).
- Subir N passos com N divisões dobra a frequência, para N = 12, 19, 24, 31 e 52.
- A nota de referência sempre devolve exatamente `baseHz`.
- Pitch bend máximo com `bendSteps = 2` equivale a tocar a nota dois passos acima.

**Testes manuais no Ableton**

- Colocar o Tuner do Live depois do Matiza e conferir a tabela de exemplos do modelo de afinação.
- Gravar automação de `edo` e `baseHz` e conferir que as notas seguintes mudam.
- Carregar 4 instâncias com 8 vozes cada e acompanhar a CPU no medidor do Live.
- Salvar o set, fechar, reabrir e conferir os parâmetros.

**Validação automática**

- pluginval com `--strictness-level 5` antes de considerar qualquer versão estável.

## Roadmap pós-MVP e questões em aberto

Depois que o MVP estiver em uso, a ordem abaixo prioriza o que mais diferencia o produto.

1. Reajuste das notas presas ao mudar a afinação, com glide suave (afinação automatizável "de verdade").
2. Seletor de oitava e teclado visual com N teclas por oitava.
3. Importação de arquivos Scala (.scl/.kbm) para afinações não iguais.
4. Cliente MTS-ESP, para obedecer à afinação de outros plugins.
5. Wavetables, LFOs e um sistema de presets.
6. Build para macOS (VST3 + AU), instalador, licenciamento e loja.

- Wavetable nos osciladores: estudo de viabilidade concluído em 10/11/2026 (`.kanban/docs/Estudo — Wavetable nos osciladores.md`). Recomendação: trocar o motor PolyBLEP por wavetable com mipmaps, depois onda desenhada e importação de .wav. Plano aguardando decisão.

**Questões em aberto**

- [x] Nome definitivo do produto e códigos de fabricante e plugin → **Matiza**, fabricante **Forja Instruments**, códigos `Forj` e `Mtza` (10/11/2026).
- [ ] Faixa máxima de EDO: 72 é suficiente, ou vale ir até 128 ou mais?
- [ ] Unidade do pitch bend: passos da EDO (proposto) ou cents?
- [x] Qual biblioteca de testes usar: Catch2 ou `juce::UnitTest`? → **Catch2 v3** (07/11/2026), testa o `TuningEngine` sem JUCE.
- [ ] Licença do código: repositório privado (closed source) desde já?
