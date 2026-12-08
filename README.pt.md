[Español](README.md) · [English](README.en.md) · Português · [Français](README.fr.md) · [Deutsch](README.de.md) · [العربية](README.ar.md) · [中文](README.zh.md)

# Downyt

Um programa pequeno para Windows que baixa o áudio de vídeos do YouTube
e o converte para MP3. Funciona com vídeos avulsos, listas de reprodução
e canais inteiros.

## Como usar

1. Copie `Downyt.exe` para qualquer pasta.
2. Abra-o com um clique duplo.
3. Cole o link do YouTube no campo de texto. Você também pode colar
   vários links separados por espaços ou um por linha: cada quebra de
   linha vira um espaço automaticamente, e eles são baixados um após
   o outro.
4. Clique em **Baixar** (ou pressione **Enter** no campo do link).
5. O MP3 é salvo na pasta de downloads (por padrão, a pasta Música
   do Windows com uma subpasta chamada **Downyt**).
6. Quando termina, a tela muda: o link e os botões Baixar, Opções e
   Cancelar desaparecem, e só ficam três botões: **Abrir arquivo**
   (abre o MP3 com o programa padrão), **Abrir pasta** (abre a pasta
   de downloads) e **Baixar mais** (volta para a tela inicial para
   outro download). Com uma lista de reprodução ou um canal não
   aparece **Abrir arquivo**, porque são vários arquivos: só
   **Abrir pasta** e **Baixar mais**. Atenção: um link de vídeo que
   contém `&list=` conta como lista de reprodução, então para um só
   vídeo use um link sem `&list=`.

## O progresso no título

Não há caixa de estado: o progresso só aparece no título da janela,
que mostra sempre qual vídeo está sendo baixado, em qual número está
e a porcentagem real. O título nunca mostra a versão.

- Vídeo avulso: "Downyt - Baixando vídeo: Nome da música - 45%".
- Lista de reprodução: "Downyt - Baixando lista de reprodução
  Nome da lista: vídeo 3 de 24 - 45%".
- Canal: "Downyt - Baixando canal Nome do canal: vídeo 3 de 24 - 45%".

Se algo falhar, uma caixa de mensagem diz o que aconteceu.

O programa lê o título e o tamanho de cada vídeo antes de baixá-lo,
e enquanto baixa observa o tamanho do arquivo que está sendo baixado
para calcular a porcentagem real. Baixa os pedaços do áudio em paralelo.

## Subpastas

Quando você baixa uma lista de reprodução, um artista ou um canal, os
arquivos são salvos em uma subpasta com o nome dele dentro da pasta de
downloads. Os vídeos avulsos vão direto para a pasta de downloads.

## Uso com teclado e NVDA

Toda a janela pode ser usada só com o teclado:

- **Tab** percorre os controles em ordem: link, **Baixar**,
  **Opções**, **Cancelar** e, depois de um download, **Abrir
  arquivo**, **Abrir pasta** e **Baixar mais**. **Shift+Tab** volta
  pelos mesmos controles. Quando um download termina, os controles de
  entrada somem de verdade (não são só desativados), então o Tab não
  passa por eles: só percorre os três botões de depois do download.
- **Enter** no campo do link começa o download direto.
- O título da janela mostra o progresso enquanto baixa: o que está
  sendo baixado, em qual número está e a porcentagem (por exemplo:
  "Downyt - Baixando vídeo: Nome da música - 45%").
- A janela de Opções também pode ser percorrida com Tab: pasta,
  **Procurar...**, qualidade, idioma, tema, **Doar para apoiar o
  desenvolvimento**, **Verificar atualizações**, **Sobre**,
  **Relatar um problema**, **OK** e **Cancelar**.
- As perguntas de sim/não (falta o yt-dlp ou o ffmpeg, fechar com
  downloads em andamento) são caixas de mensagem normais, que o NVDA
  lê bem.

## Idioma

Na primeira vez, o programa usa o idioma do Windows: espanhol,
inglês, francês, alemão, árabe, chinês ou português. Em **Opções**
há um seletor de idioma (**Español**, **English**, **Français**,
**Deutsch**, **العربية**, **中文**, **Português**) que é aplicado na
hora e salvo. Todos os textos da janela, as mensagens e os avisos
existem nos sete idiomas.

## Primeira vez: programas necessários

O programa precisa de dois arquivos junto ao `.exe` para funcionar:

- `yt-dlp.exe` — baixa o áudio do YouTube.
- `ffmpeg.exe` — converte o áudio para MP3.

Se faltar algum ao clicar em **Baixar**, o programa pergunta se você
quer baixá-lo agora. Diga que sim e ele baixa sozinho:

- O yt-dlp é baixado da sua página oficial no GitHub.
- O ffmpeg é baixado de gyan.dev (versão "essentials") e extraído sozinho.

Se algum dos dois estragar (arquivo vazio ou que não abre), o programa
percebe antes de baixar e oferece baixar de novo. Não é preciso
instalar mais nada.

## Atualizações e doações

Em **Opções** há mais quatro botões:

- **Verificar atualizações**: verifica se há uma versão nova no
  GitHub (repositório Nadayy/Downyt). Se houver, pergunta se você
  quer baixá-la e instalá-la: ele baixa, fecha o Downyt, instala e
  abre de novo com a versão nova. Se não houver conexão ou o
  repositório ainda não existir, avisa que não foi possível verificar.
  O Downyt também verifica sozinho se há uma versão nova ao abri-lo
  e, se houver, pergunta se você quer baixá-la e instalá-la.
- **Doar para apoiar o desenvolvimento**: se você gosta do Downyt, pode me pagar um café no Ko-fi (ko-fi.com/naday).
- **Sobre**: mostra a versão do Downyt e uma descrição curta.
- **Relatar um problema**: abre a página do GitHub onde problemas
  podem ser avisados (é preciso uma conta do GitHub).

## Tema claro e escuro

Em **Opções** há um seletor de **Tema** com três opções:

- **Sistema** (padrão): segue o tema do Windows (claro ou escuro
  conforme o ajuste do Windows).
- **Claro**: sempre claro.
- **Escuro**: sempre escuro.

É aplicado na hora e salvo. No modo escuro, a janela, os textos, os
campos, os botões e a janela de Opções ficam escuros, incluindo a
barra de título no Windows 10 e 11. Se você mudar o tema do Windows
com o programa aberto e ele estiver em **Sistema**, o programa muda
junto. As caixas de mensagem normais do Windows (perguntas de
sim/não) seguem a aparência do sistema, não o tema do programa.

## Aparência

A janela tem um título em negrito, botões do mesmo tamanho em uma
linha centralizada e margens iguais em todos os lados. Usa a fonte
Segoe UI e os controles modernos do Windows.

## Configurações

O botão **Opções** abre uma janela com oito itens:

- **Pasta de downloads**: onde os MP3s são salvos. Clique em
  **Procurar...** para escolher outra pasta.
- **Qualidade do MP3**: 128, 192, 256 ou 320 kbps (192 por padrão).
- **Idioma**: Español, English, Français, Deutsch, العربية, 中文
  ou Português (aplicado na hora).
- **Tema**: Sistema, Claro ou Escuro (aplicado na hora).
- **Doar para apoiar o desenvolvimento**: se você gosta do Downyt, pode me pagar um café no Ko-fi.
- **Verificar atualizações**: verifica se há uma versão nova e, se houver, pergunta se você quer baixá-la e instalá-la.
- **Sobre**: mostra a versão do Downyt e uma descrição curta.
- **Relatar um problema**: abre a página do GitHub onde problemas podem ser avisados.

Os ajustes são salvos no arquivo `Downyt.ini`, junto ao `.exe`.

## Cancelar e fechar

- O botão **Cancelar** para o download em andamento.
- Se você tentar fechar o programa (com o X ou Alt+F4) com um
  download em andamento, ele pergunta: "Há downloads em andamento.
  Deseja cancelá-los e fechar o programa?" Se disser que sim, cancela
  o download e fecha; se disser que não, o programa continua aberto
  e o download continua.

## Notas

- Com uma lista de reprodução ou um canal, todos os vídeos são
  baixados, um por um. O título da janela mostra o progresso de
  cada vídeo.
- O nome do MP3 é o título do vídeo.
- **Abrir arquivo** sempre aparece com um vídeo avulso: o programa
  pede ao yt-dlp o caminho final do MP3 e, se isso falhar, procura
  o MP3 mais recente na pasta de downloads.
- O programa é um só `.exe` e não precisa de instalação.

## Como foi feito

Um único arquivo `Downyt.cpp` em C++17, usando apenas a API do
Windows (Win32). Ele é compilado para Windows de 64 bits com:

```
x86_64-w64-mingw32-g++ -std=c++17 -O2 -mwindows -static-libgcc -static-libstdc++ \
    -o Downyt.exe Downyt.cpp \
    -lurlmon -lole32 -lshell32 -lcomdlg32 -lcomctl32 -lshlwapi -luuid -luxtheme
```
