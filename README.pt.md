<div align="center">

<img src="docs/logo.svg" alt="" width="120">

# Pseudoscope

*[English](README.md) · [Italiano](README.it.md) · [Español](README.es.md)*

[![CI](https://github.com/GritHat/pseudoscope/actions/workflows/ci.yml/badge.svg)](https://github.com/GritHat/pseudoscope/actions/workflows/ci.yml)
[![License: Apache 2.0](https://img.shields.io/badge/license-Apache%202.0-blue.svg)](LICENSE)
![C11](https://img.shields.io/badge/C11-no%20dependencies-informational.svg)

</div>

Pseudocódigo e projetos que ganham vida no terminal. Escreva um algoritmo, algumas
classes, um sistema distribuído ou um diagrama; veja-o funcionar passo a passo, para a
frente e para trás, de fora ou em cada detalhe; teste-o; traduza-o para C, C++, Java,
Rust, TypeScript, JavaScript ou Python.

![Pseudoscope em quarenta e cinco segundos](docs/demo/preview.gif)

**[O vídeo completo, no YouTube](https://youtu.be/h44POh3ymnc)** (9:50, em inglês), capítulo por capítulo:
[0:00 O primeiro algoritmo](https://youtu.be/h44POh3ymnc?t=0) ·
[1:55 Recursão e estruturas](https://youtu.be/h44POh3ymnc?t=115) ·
[2:34 O seu pseudocódigo](https://youtu.be/h44POh3ymnc?t=154) ·
[3:13 Classes e herança](https://youtu.be/h44POh3ymnc?t=193) ·
[4:05 Projetar](https://youtu.be/h44POh3ymnc?t=245) ·
[5:18 Anotações e artigos](https://youtu.be/h44POh3ymnc?t=318) ·
[5:53 Um sistema inteiro](https://youtu.be/h44POh3ymnc?t=353) ·
[6:52 Quando as coisas dão errado](https://youtu.be/h44POh3ymnc?t=412) ·
[7:36 Algoritmos avançados](https://youtu.be/h44POh3ymnc?t=456) ·
[7:57 Sistemas distribuídos](https://youtu.be/h44POh3ymnc?t=477) ·
[8:34 E se estivesse errado?](https://youtu.be/h44POh3ymnc?t=514) ·
[9:08 Sete linguagens](https://youtu.be/h44POh3ymnc?t=548) ·
[9:39 Para começar](https://youtu.be/h44POh3ymnc?t=579)

As imagens seguem o tema desta página, claro ou escuro: a interface faz o mesmo com o terminal.

<table>
<tr>
<td width="50%"><picture><source media="(prefers-color-scheme: light)" srcset="docs/shots/function-light.png"><img src="docs/shots/function-dark.png" alt="Nível Função: o código, e os dados que mudam"></picture><br><sub>Nível Função: o código, e os dados que mudam</sub></td>
<td width="50%"><picture><source media="(prefers-color-scheme: light)" srcset="docs/shots/tree-light.png"><img src="docs/shots/tree-dark.png" alt="Os ponteiros, desenhados como uma árvore"></picture><br><sub>Os ponteiros, desenhados como uma árvore</sub></td>
</tr>
<tr>
<td width="50%"><picture><source media="(prefers-color-scheme: light)" srcset="docs/shots/program-light.png"><img src="docs/shots/program-dark.png" alt="Nível Programa: as chamadas, e quem espera por quem"></picture><br><sub>Nível Programa: as chamadas, e quem espera por quem</sub></td>
<td width="50%"><picture><source media="(prefers-color-scheme: light)" srcset="docs/shots/system-light.png"><img src="docs/shots/system-dark.png" alt="Nível Sistema: um teste, mensagem por mensagem"></picture><br><sub>Nível Sistema: um teste, mensagem por mensagem</sub></td>
</tr>
</table>

## O que faz

- **Executa o pseudocódigo passo a passo**, para a frente e para trás, em cinco níveis:
  do diagrama de sequência de um sistema inteiro aos bytes na memória.
- **Lê o pseudocódigo que você já tem**: P-like em todas as suas grafias, PSeInt,
  VisuAlg, Portugol Studio, Cambridge e o livro de Cormen, com suas bibliotecas de textos, números,
  arquivos e desenhos.
- **Classes e herança**: classes abstratas, interfaces, várias classes base; o método é
  escolhido pelo objeto.
- **Sistemas**: componentes que trocam mensagens por ligações que as atrasam e as
  perdem, e testes que dizem o que deve acontecer de uma ponta à outra.
- **Diagramas para percorrer**: UML (sequência, estados, atividade, classes, tempos),
  Gantt, entidades e relacionamentos, mapas mentais, EAP, linhas do tempo, em PlantUML,
  Mermaid e Graphviz.
- **Documentos**: os programas e diagramas dentro de anotações em Markdown e artigos em
  LaTeX se abrem onde estão.
- **Sete linguagens**: C, C++, Java, Rust, TypeScript, JavaScript e Python, testes e
  simulação incluídos; o que uma linguagem não sabe dizer é recusado com o motivo.
- **No seu idioma**: interface, erros e ajuda em inglês, italiano, espanhol e português.

Nasceu como um projeto de primeiro ano para executar o P-like, o pseudocódigo usado nas
nossas aulas. Aquele pseudocódigo nunca teve uma sintaxe fixa, por isso todas as grafias
são aceitas: `A[i,j]`, `A[i][j]` ou `A(i,j)`, `and`, `.AND.` ou `&&`, `end f` ou
`endfunction`, e assim por diante.

## Compilar

Precisa de um compilador C11, make e um sistema POSIX. Os testes precisam também de
Python 3.

```sh
git clone https://github.com/GritHat/pseudoscope
cd pseudoscope
make                 # bin/pseudoscope
make install         # opcional, PREFIX=/usr/local: também man pseudoscope,
                     # e o completamento das opções em bash, zsh e fish
```

## Começar

```sh
bin/pseudoscope                           # a pasta atual
bin/pseudoscope ui examples/sorting.pscope
tools/pseudoscope-window examples         # em uma janela nova, com qualquer terminal
```

Os programas terminam em `.pscope` (`.plike` continua valendo), ou em nada: um arquivo é
o que suas primeiras linhas dizem.

Enter desce ao detalhe, Esc sobe, `r` executa, `t` roda os testes, `?` lista as teclas.
Descobre o que o terminal sabe fazer e tira o melhor dele: qualquer cor no kitty,
Ghostty, WezTerm, GNOME Terminal, Konsole, iTerm2 ou Windows Terminal, 256 no xterm, tmux e
screen, 16 no console do Linux, nenhuma com `NO_COLOR`; Unicode, ou ASCII onde não houver.
Sobre um fundo claro escreve em escuro sem que se peça; chinês, japonês e emoji mantêm as suas
colunas; Ctrl-Z e `fg` funcionam como em qualquer programa. Veja
[docs/interface.md](docs/interface.md).

Fala inglês, italiano, espanhol e português: o idioma do sistema, ou `--lang=pt`, ou
`PSEUDOSCOPE_LANG=pt`. Para acrescentar outro basta um arquivo: veja
[docs/localization.md](docs/localization.md).

## Um programa, cinco níveis

O nível decide o que se vê e quanto dura um passo.

| Nível | Vê-se | Um passo é |
|---|---|---|
| Sistema | diagramas de sequência, de estados, de tempos e outros, ao vivo | uma mensagem |
| Programa | as chamadas, e quem espera quem | uma chamada ou um retorno |
| Função | o código, ou seu diagrama de atividade, e seus dados: vetores, listas, árvores | uma instrução |
| Instrução | uma expressão que se torna seu valor | uma operação |
| Memória | o código C, endereços, bytes | uma leitura ou uma escrita |

Qualquer passo pode ser desfeito. Qualquer subprograma pode ser testado sozinho, com
valores digitados ou gerados. Cada acesso é verificado, e os erros dizem o que
aconteceu.

## Do primeiro programa aos sistemas distribuídos

| | Experimente | Veja |
|---|---|---|
| Ordenação | `examples/sorting.pscope` | nível Função, `v` para barras, ← para voltar |
| Recursão | `examples/fib.pscope` | nível Programa |
| Listas e árvores | `examples/list.pscope`, `tree.pscope` | os ponteiros como setas |
| Grafos | `examples/advanced/dijkstra.pscope` | os testes (`t`), que verificam também uma propriedade |
| Classes | `examples/advanced/stack_class.pscope` | Objetos |
| Herança | `examples/advanced/shapes.pscope` | `T`: as mesmas classes em cada linguagem |
| Um projeto sem código | `examples/design/shop.pscope` | Sequência |
| Um protocolo | `examples/systems/stop_and_wait.pscope` | o que acontece quando pacotes se perdem |
| De ponta a ponta | `examples/systems/login.pscope` | um teste, enquanto roda |
| Consenso | `examples/systems/election.pscope` | Tempos: quem lidera, e quando |
| Ache o erro | `examples/exercises/two_leaders.pscope` | que regra falta? Os testes mostram |
| UML | `examples/uml` | diagramas para percorrer |
| Planos, entidades, mapas mentais | `examples/diagrams` | um Gantt dia a dia |
| Anotações e artigos | `examples/documents` | Markdown e LaTeX, abertos como pastas |
| Arquivos e desenhos | `examples/libraries` | `d`: o que um programa em Portugol desenha |
| Como no livro de Cormen | `examples/cormen` | `r` sobre um procedimento: nada é declarado; `graphs.clrs` para conjuntos, `G.V` e `G.Adj[u]`, `btree.clrs` para os vetores dentro dos objetos, `heap.clrs` para `A.heap-size` e `S.top`, `kruskal.clrs` para as linhas que o livro escreve em palavras |

Os componentes trocam mensagens por ligações que as atrasam e as perdem; os testes dizem
o que deve acontecer de uma ponta à outra:

```pascal
test "the right password logs in"
begin
    step "the user types the password"
    send Click(2, 2222) to client
    run
    expect client -> server: Login
    expect server -> client: Welcome
    check client.state = LoggedIn
end test
```

## Sete linguagens

```sh
pseudoscope translate --to=java program.pscope     # ou então -o Program.java
pseudoscope run --to=python program.pscope
pseudoscope test --to=rust system.pscope           # os testes, traduzidos
```

| | As classes estendem | |
|---|---|---|
| C | nada | `float`, ponteiros, verificação de índices com `-b` |
| C++ | várias classes | referências, `std::vector` |
| Java | uma classe, e interfaces | o que um subprograma altera volta em um `record` |
| Rust | interfaces (traits) | tuplas; `unsafe` só com variáveis globais e ponteiros |
| TypeScript, JavaScript | uma classe, e interfaces | passa no `tsc --strict` |
| Python | várias classes | anotações de tipo, `abc` |

O que uma linguagem não sabe dizer é recusado com o motivo, não escrito errado. Os
componentes e os testes também são traduzidos, simulação incluída: um teste dá o mesmo
resultado nas sete. `make targets` verifica isso, programa por programa. Veja
[docs/translation.md](docs/translation.md).

## Linha de comando

```sh
pseudoscope exec program.pscope            # executa, sem compilador C
pseudoscope test program.pscope            # roda seus testes
pseudoscope program.pscope -o program.c    # traduz para C (ou .cpp .java .rs .ts .js .py)
pseudoscope run program.pscope             # compila e executa
pseudoscope build program.pscope -o program
pseudoscope check program.psc             # só informa os erros
pseudoscope ast diagram.puml              # o que foi entendido (--dot para Graphviz)
```

`exec`, `run` e `build` começam por um procedimento chamado `main`, sem parâmetros. `-`
lê a entrada padrão. `pseudoscope --help` lista as opções; estas escolhem a grafia do
P-like:

| Opção | Valores | Padrão |
|---|---|---|
| `-a`, `--assignment` | `colon-equals`, `equals` | `colon-equals` |
| `-i`, `--indexing` | `one`, `zero` | `one` |
| `-p`, `--params` | `decl`, `body`, `mixed` | `mixed` |
| `--operators` | `standard`, `dotted`, `mixed` | `mixed` |
| `-m`, `--mixed-arrays` | `true`, `false` | `true` |

`-b` acrescenta a verificação de índices ao programa gerado.

## Limites

Os arquivos, os desenhos e as outras funções de biblioteca dos pseudocódigos são
executados aqui e não são traduzidos. Os ponteiros para valores simples só existem em C,
C++ e Rust. Não se leem `algorithm2e` nem o teclado, o mouse e a rede do Portugol Studio.
Cada documento diz o que mais falta.

## Documentação

Em inglês:

- [A interface](docs/interface.md)
- [A linguagem](docs/language.md)
- [Sistemas: classes, componentes, testes](docs/systems.md)
- [Traduzir: sete linguagens](docs/translation.md)
- [Outros pseudocódigos](docs/dialects.md)
- [Diagramas e documentos](docs/diagrams.md)
- [Os idiomas: inglês, italiano, espanhol, português, e como acrescentar outro](docs/localization.md)
- [Como funciona](docs/design.md)
- [O manual](docs/pseudoscope.1): `man pseudoscope`, depois de instalado
- [O que mudou](CHANGELOG.md)

## Testes

```sh
make test       # unidade, de ponta a ponta, telas, um terminal de verdade, catálogos, encaixe, sintaxe
make sanitize   # o mesmo, com o programa sob ASan e UBSan
make targets    # cada programa em cada linguagem cujas ferramentas estejam instaladas
make fuzz       # programas e diagramas alterados, teclas ao acaso
```

## O vídeo

`tools/demo/make.py` filma a interface real, guiada pelas teclas escritas em
`tools/demo/story.py`, e os comandos reais: `--preview` faz o curto acima. A música é
escrita nota por nota por `tools/demo/music.py`, portanto não é de mais ninguém, e
`tools/demo/logo.py` desenha o símbolo. O vídeo completo não fica no repositório: está
[no YouTube](https://youtu.be/h44POh3ymnc). `--card` faz `docs/social-card.png`, a imagem que representa o
repositório onde o seu link é compartilhado.
`--shots` faz as imagens acima, em `docs/shots`, em um terminal escuro e em um claro.

## Licença

[Apache License 2.0](LICENSE). Copyright 2024-2026 GritHat.
