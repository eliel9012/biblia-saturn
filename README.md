# Bíblia para Sega Saturn

[English](#english) · [Português](#português)

## English

The complete Bible in Portuguese (Almeida Corrigida Fiel, ACF) for the Sega Saturn, made to be read on a CRT television. The disc image is ready to use: `saturn_app/game.cue` and `saturn_app/game.iso`.

| Home | Books |
|:---:|:---:|
| <img src="docs/screenshots/inicio.png" width="400" alt="Home"> | <img src="docs/screenshots/livros.png" width="400" alt="Books"> |
| **Chapters** | **Reading** |
| <img src="docs/screenshots/capitulos.png" width="400" alt="Chapters"> | <img src="docs/screenshots/leitura.png" width="400" alt="Reading"> |
| **Search** | **Results** |
| <img src="docs/screenshots/pesquisa.png" width="400" alt="Search"> | <img src="docs/screenshots/resultados.png" width="400" alt="Results"> |
| **Bookmarks** | **About** |
| <img src="docs/screenshots/marcadores.png" width="400" alt="Bookmarks"> | <img src="docs/screenshots/sobre.png" width="400" alt="About"> |

### What it does

- 66 books, 1,189 chapters and 31,106 verses, with a picture for each book
- a hand-drawn font with 2-pixel stems and every Portuguese accent
- all text inside the CRT safe area, over a darkened copy of the picture
- word search: one or more words, accents ignored, with suggestions as you type
- 40 bookmarks and the last position, kept in the console's backup RAM (file `BIBLIA_ACF1`)

### Controls

| Button | Reading | Other screens |
|---|---|---|
| Up / Down | previous / next verse | move |
| Left / Right | page; at the end, changes chapter | move |
| L / R | previous / next chapter | page |
| A or C | mark or unmark the verse | open (in search, C is a space) |
| B | back | back (in search, erases) |
| X | | remove a bookmark |
| START | home | open (in search, runs the search) |

### Before and after

| Before | Now |
|:---:|:---:|
| <img src="docs/screenshots/antes/livros.png" width="400" alt="Books, Before"> | <img src="docs/screenshots/livros.png" width="400" alt="Books, Now"> |
| <img src="docs/screenshots/antes/capitulos.png" width="400" alt="Chapters, Before"> | <img src="docs/screenshots/capitulos.png" width="400" alt="Chapters, Now"> |
| <img src="docs/screenshots/antes/leitura.png" width="400" alt="Reading, Before"> | <img src="docs/screenshots/leitura.png" width="400" alt="Reading, Now"> |

### Build

Python 3 with Pillow, and [Yaul](https://github.com/yaul-org/libyaul), either installed (`YAUL_INSTALL_ROOT` set) or through Docker (image `ijacquez/yaul`):

```bash
./saturn_app/compile.sh
```

Version 2.0 moved from Jo Engine to Yaul.

- `saturn_app/`: `main.c` (screens), `gfx.c` (drawing), `data.c` (CD files and search), `save.c` (backup RAM)
- `tools/`: generators for the font, pictures, Bible data and search index
- `tools/emu_test.py`: plays a list of buttons in Mednafen and saves each screen (needs NumPy, FFmpeg and your own BIOS files)
- `acf_clean.json`: the Bible text

### Status

Every screen was checked in Mednafen with the Japanese BIOS. Version 2.0 has not been tested on a real console yet.

The title on the cover uses [Cinzel](https://fonts.google.com/specimen/Cinzel) (SIL Open Font License).

© Eliel 2026

## Português

A Bíblia completa em português (Almeida Corrigida Fiel, ACF) para Sega Saturn, feita para ler em TV de tubo. A imagem do disco está pronta para usar: `saturn_app/game.cue` e `saturn_app/game.iso`.

| Início | Livros |
|:---:|:---:|
| <img src="docs/screenshots/inicio.png" width="400" alt="Início"> | <img src="docs/screenshots/livros.png" width="400" alt="Livros"> |
| **Capítulos** | **Leitura** |
| <img src="docs/screenshots/capitulos.png" width="400" alt="Capítulos"> | <img src="docs/screenshots/leitura.png" width="400" alt="Leitura"> |
| **Pesquisa** | **Resultados** |
| <img src="docs/screenshots/pesquisa.png" width="400" alt="Pesquisa"> | <img src="docs/screenshots/resultados.png" width="400" alt="Resultados"> |
| **Marcadores** | **Sobre** |
| <img src="docs/screenshots/marcadores.png" width="400" alt="Marcadores"> | <img src="docs/screenshots/sobre.png" width="400" alt="Sobre"> |

### O que faz

- 66 livros, 1.189 capítulos e 31.106 versículos, com uma imagem para cada livro
- fonte desenhada à mão, com hastes de 2 pixels e todos os acentos do português
- todo o texto dentro da área segura da TV de tubo, sobre uma cópia escurecida da imagem
- pesquisa de palavras: uma ou mais, sem diferenciar acentos, com sugestões enquanto você escreve
- 40 marcadores e a última posição, guardados na memória de backup do console (arquivo `BIBLIA_ACF1`)

### Controles

| Botão | Leitura | Outras telas |
|---|---|---|
| Cima / Baixo | versículo anterior / seguinte | mover |
| Esquerda / Direita | página; no fim, muda de capítulo | mover |
| L / R | capítulo anterior / seguinte | página |
| A ou C | marca ou desmarca o versículo | abrir (na pesquisa, C é espaço) |
| B | voltar | voltar (na pesquisa, apaga) |
| X | | remove um marcador |
| START | início | abrir (na pesquisa, busca) |

### Antes e depois

| Antes | Agora |
|:---:|:---:|
| <img src="docs/screenshots/antes/livros.png" width="400" alt="Livros, Antes"> | <img src="docs/screenshots/livros.png" width="400" alt="Livros, Agora"> |
| <img src="docs/screenshots/antes/capitulos.png" width="400" alt="Capítulos, Antes"> | <img src="docs/screenshots/capitulos.png" width="400" alt="Capítulos, Agora"> |
| <img src="docs/screenshots/antes/leitura.png" width="400" alt="Leitura, Antes"> | <img src="docs/screenshots/leitura.png" width="400" alt="Leitura, Agora"> |

### Compilar

Python 3 com Pillow e o [Yaul](https://github.com/yaul-org/libyaul), instalado (`YAUL_INSTALL_ROOT` definido) ou pelo Docker (imagem `ijacquez/yaul`):

```bash
./saturn_app/compile.sh
```

A versão 2.0 trocou o Jo Engine pelo Yaul.

- `saturn_app/`: `main.c` (telas), `gfx.c` (desenho), `data.c` (arquivos do CD e pesquisa), `save.c` (memória de backup)
- `tools/`: geradores da fonte, das imagens, dos dados da Bíblia e do índice de pesquisa
- `tools/emu_test.py`: executa uma lista de botões no Mednafen e salva cada tela (precisa de NumPy, FFmpeg e dos seus arquivos de BIOS)
- `acf_clean.json`: o texto da Bíblia

### Situação

Todas as telas foram conferidas no Mednafen com a BIOS japonesa. A versão 2.0 ainda não foi testada num console real.

O título da capa usa a fonte [Cinzel](https://fonts.google.com/specimen/Cinzel) (SIL Open Font License).

© Eliel 2026
