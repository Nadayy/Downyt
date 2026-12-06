# Downyt

Programa pequeño para Windows que descarga el audio de videos de YouTube
y lo convierte a MP3. Funciona con videos sueltos, listas de reproducción
y canales completos.

## Cómo se usa

1. Copia `Downyt.exe` a cualquier carpeta.
2. Ábrelo con doble clic.
3. Pega el enlace de YouTube en el cuadro de texto. También puedes pegar
   varios enlaces separados por espacios: se descargan uno tras otro.
4. Pulsa **Descargar** (o pulsa **Enter** en el cuadro de enlace).
5. El MP3 se guarda en la carpeta de descargas (por defecto, la carpeta
   Música de Windows con una subcarpeta llamada **Downyt**).
6. Cuando termina, la pantalla cambia: desaparecen el enlace, los
   botones de Descargar y Opciones, el botón de Cancelar y la barra
   de progreso, y solo quedan el estado y tres botones: **Abrir
   archivo** (abre el MP3 con el programa por defecto), **Abrir
   carpeta** (abre la carpeta de descargas) y **Descargar más**
   (vuelve a la pantalla de entrada para otra descarga). Con una
   lista de reproducción o un canal no aparece **Abrir archivo**,
   porque son varios archivos: solo **Abrir carpeta** y **Descargar
   más**. Ojo: un enlace de un video que lleva `&list=` cuenta como
   lista de reproducción, así que para un solo video usa un enlace
   sin `&list=`.

## El estado en directo

Mientras descarga, el cuadro de estado dice en todo momento qué está
pasando:

- Video suelto: "Descargando video: Nombre de la canción - 45%".
- Lista de reproducción: "Descargando lista de reproducción Nombre
  de la lista: 3 de 24 - Nombre de la canción (quedan 21)".
- Canal: "Descargando canal Nombre del canal: 3 de 24 - Nombre de la
  canción (quedan 21)".
- Varios enlaces pegados: "Varios videos, enlace 2 de 3: ..." delante
  de lo anterior.

El programa lee el título y el tamaño de cada video antes de bajarlo,
y mientras baja mira el tamaño del archivo que está descargando para
calcular el porcentaje real. Y descarga más rápido que antes: baja
los trozos del audio en paralelo.

## Subcarpetas

Cuando descargas una lista de reproducción, un artista o un canal, los
archivos se guardan en una subcarpeta con su nombre dentro de la
carpeta de descargas. Los videos sueltos van directos a la carpeta
de descargas.

## Uso con teclado y NVDA

Toda la ventana se puede usar solo con el teclado:

- **Tab** recorre los controles en orden: enlace, **Descargar**,
  **Opciones**, **Cancelar**, el cuadro de estado y, después de una
  descarga, **Abrir archivo**, **Abrir carpeta** y **Descargar más**.
  **Mayús+Tab** vuelve hacia atrás por los mismos controles. Cuando
  termina una descarga, los controles de entrada se ocultan de verdad
  (no solo se desactivan), así que Tab no pasa por ellos: solo recorre
  el estado y los tres botones de después de la descarga.
- **Enter** en el cuadro de enlace empieza la descarga directamente.
- El cuadro de estado es de solo lectura y está en el recorrido de Tab:
  al llegar a él, NVDA lee el estado actual de la descarga. Es de una
  sola línea a propósito: con el cuadro multilínea de antes, Tab y
  Mayús+Tab se atascaban en él; de una línea, se pasa por él como por
  cualquier otro control.
- El título de la ventana muestra el porcentaje mientras descarga
  (por ejemplo: "Downyt - 45%").
- La ventana de Opciones también se recorre con Tab: carpeta,
  **Examinar...**, calidad, idioma, tema, **Donar para apoyar el
  desarrollo**, **Buscar actualizaciones**, **Aceptar** y **Cancelar**.
- Las preguntas de sí/no (falta yt-dlp o ffmpeg, cerrar con descargas
  en curso) son cuadros de mensaje normales, que NVDA lee bien.

## Idioma

La primera vez, el programa usa el idioma de Windows: español si el
sistema está en español, inglés en los demás casos. En **Opciones**
hay un selector de idioma (**Español** / **English**) que se aplica
al momento y se guarda. Todos los textos de la ventana, los mensajes
y los avisos existen en los dos idiomas.

## Primera vez: programas que necesita

El programa necesita dos archivos junto al `.exe` para funcionar:

- `yt-dlp.exe` — descarga el audio de YouTube.
- `ffmpeg.exe` — convierte el audio a MP3.

Si falta alguno al pulsar **Descargar**, el programa pregunta si quieres
descargarlo ahora. Di que sí y lo descarga solo:

- yt-dlp se descarga de su página oficial en GitHub.
- ffmpeg se descarga de gyan.dev (versión "essentials") y se extrae solo.

Si alguno de los dos se estropea (archivo vacío o que no arranca), el
programa lo detecta antes de descargar y ofrece descargarlo de nuevo.
No hace falta instalar nada más.

## Actualizaciones y donaciones

En **Opciones** hay dos botones más:

- **Buscar actualizaciones**: comprueba si hay una versión nueva en
  GitHub (repositorio Nadayy/Downyt). Si la hay, pregunta si quieres
  abrir la página de descarga. Si no hay conexión o el repositorio
  todavía no existe, avisa de que no se pudo comprobar.
- **Donar para apoyar el desarrollo**: abre la página de Ko-fi de la autora (ko-fi.com/naday)
  en el navegador.

## Tema claro y oscuro

En **Opciones** hay un selector de **Tema** con tres opciones:

- **Sistema** (por defecto): sigue el tema de Windows (claro u oscuro
  según el ajuste de Windows).
- **Claro**: siempre claro.
- **Oscuro**: siempre oscuro.

Se aplica al momento y se guarda. En modo oscuro, la ventana, los
textos, los cuadros, los botones, la barra de progreso y la ventana
de Opciones se ven oscuros, incluida la barra de título en Windows 10
y 11. Si cambias el tema de Windows mientras el programa está abierto
y está en **Sistema**, el programa cambia con él. Los cuadros de
mensaje normales de Windows (preguntas de sí/no) siguen el aspecto
del sistema, no el tema del programa.

## Aspecto

La ventana tiene un título en negrita, los botones del mismo tamaño
y en fila centrada, y márgenes iguales en todos lados. Usa la fuente
Segoe UI y los controles modernos de Windows.

## Configuración

El botón **Opciones** abre una ventana con seis cosas:

- **Carpeta de descargas**: donde se guardan los MP3. Pulsa
  **Examinar...** para elegir otra carpeta.
- **Calidad MP3**: 128, 192, 256 o 320 kbps (por defecto 192).
- **Idioma**: Español o English (se aplica al momento).
- **Tema**: Sistema, Claro u Oscuro (se aplica al momento).
- **Donar para apoyar el desarrollo**: abre la página de Ko-fi en el navegador.
- **Buscar actualizaciones**: comprueba si hay una versión nueva.

Los ajustes se guardan en el archivo `Downyt.ini`, junto al `.exe`.

## Cancelar y cerrar

- El botón **Cancelar** detiene la descarga en curso.
- Si intentas cerrar el programa (con la X o con Alt+F4) mientras hay
  una descarga en curso, pregunta: "Hay descargas en curso. ¿Deseas
  cancelarlas y cerrar el programa?" Si dices que sí, cancela la
  descarga y cierra; si dices que no, el programa sigue abierto y la
  descarga continúa.

## Notas

- Con una lista de reproducción o un canal se descargan todos los videos,
  uno por uno. La barra de progreso muestra el avance de cada video.
- El nombre del MP3 es el título del video.
- **Abrir archivo** siempre aparece con un video suelto: el programa
  le pide a yt-dlp la ruta final del MP3 y, si eso fallara, busca el
  MP3 más reciente en la carpeta de descargas.
- El programa es un solo `.exe` y no necesita instalación.

## Cómo se hizo

Un solo archivo `Downyt.cpp` en C++17, solo con la API de Windows
(Win32). Se compila para Windows de 64 bits con:

```
x86_64-w64-mingw32-g++ -std=c++17 -O2 -mwindows -static-libgcc -static-libstdc++ \
    -o Downyt.exe Downyt.cpp \
    -lurlmon -lole32 -lshell32 -lcomdlg32 -lcomctl32 -lshlwapi -luuid
```

---

# Downyt

A small Windows program that downloads the audio of YouTube videos
and converts it to MP3. It works with single videos, playlists and
whole channels.

## How to use

1. Copy `Downyt.exe` to any folder.
2. Open it with a double click.
3. Paste the YouTube link in the text field. You can also paste
   several links separated by spaces: they download one after another.
4. Press **Download** (or press **Enter** in the link field).
5. The MP3 is saved in the download folder (by default, the Windows
   Music folder with a subfolder called **Downyt**).
6. When it finishes, the screen changes: the link field, the
   Download and Options buttons, the Cancel button and the progress
   bar disappear, and only the status and three buttons remain:
   **Open file** (opens the MP3 with the default program), **Open
   folder** (opens the download folder) and **Download more** (goes
   back to the input screen for another download). With a playlist
   or a channel there is no **Open file**, because there are several
   files: only **Open folder** and **Download more**. Note: a video
   link that contains `&list=` counts as a playlist, so for a single
   video use a link without `&list=`.

## Live status

While downloading, the status box always says what is happening:

- Single video: "Downloading video: Song title - 45%".
- Playlist: "Downloading playlist Playlist name: 3 of 24 - Song
  title (21 left)".
- Channel: "Downloading channel Channel name: 3 of 24 - Song title
  (21 left)".
- Several pasted links: "Several videos, link 2 of 3: ..." in front
  of the above.

The program reads each video's title and size before downloading
it, and while downloading it watches the size of the file being
downloaded to work out the real percentage. And it downloads
faster than before: it downloads the audio chunks in parallel.

## Subfolders

When you download a playlist, an artist or a channel, the files are
saved in a subfolder named after it inside the download folder.
Single videos go directly into the download folder.

## Keyboard and NVDA use

The whole window can be used with the keyboard only:

- **Tab** moves through the controls in order: link, **Download**,
  **Options**, **Cancel**, the status box and, after a download,
  **Open file**, **Open folder** and **Download more**.
  **Shift+Tab** goes back through the same controls. When a download
  finishes, the input controls are really hidden (not just disabled),
  so Tab does not go through them: it only moves through the status
  and the three after-download buttons.
- **Enter** in the link field starts the download directly.
- The status box is read-only and is in the Tab order: when you reach
  it, NVDA reads the current download status. It is single-line on
  purpose: with the old multiline box, Tab and Shift+Tab got stuck in
  it; as a single line, you move through it like any other control.
- The window title shows the percentage while downloading
  (for example: "Downyt - 45%").
- The Options window is also Tab navigable: folder, **Browse...**,
  quality, language, theme, **Donate to support development**, **Check for updates**,
  **OK** and **Cancel**.
- The yes/no questions (missing yt-dlp or ffmpeg, closing with
  downloads in progress) are standard message boxes, which NVDA
  reads fine.

## Language

On first run, the program follows the Windows language: Spanish if
the system is in Spanish, English otherwise. In **Options** there is
a language picker (**Español** / **English**) that applies immediately
and is saved. Every text in the window, the messages and the prompts
exists in both languages.

## First run: programs it needs

The program needs two files next to the `.exe` to work:

- `yt-dlp.exe` — downloads the audio from YouTube.
- `ffmpeg.exe` — converts the audio to MP3.

If either is missing when you press **Download**, the program asks
whether to download it now. Say yes and it downloads it by itself:

- yt-dlp is downloaded from its official GitHub page.
- ffmpeg is downloaded from gyan.dev ("essentials" build) and
  extracted by itself.

If either one breaks (empty file or one that will not start), the
program detects it before downloading and offers to download it
again. Nothing else needs to be installed.

## Updates and donations

In **Options** there are two more buttons:

- **Check for updates**: checks whether a new version is available
  on GitHub (Nadayy/Downyt repository). If there is one, it asks
  whether to open the download page. If there is no connection or
  the repository does not exist yet, it says the check could not
  be done.
- **Donate to support development**: opens the author's Ko-fi page (ko-fi.com/naday) in
  the browser.

## Light and dark theme

In **Options** there is a **Theme** picker with three choices:

- **System** (default): follows the Windows theme (light or dark
  according to the Windows setting).
- **Light**: always light.
- **Dark**: always dark.

It applies immediately and is saved. In dark mode, the window, the
texts, the text fields, the buttons, the progress bar and the Options
window all go dark, including the title bar on Windows 10 and 11. If
you change the Windows theme while the program is open and it is set
to **System**, the program follows it. Standard Windows message boxes
(yes/no questions) follow the system look, not the app theme.

## Look

The window has a bold title, same-size buttons in a centered row, and
equal margins everywhere. It uses the Segoe UI font and the modern
Windows controls.

## Settings

The **Options** button opens a window with six things:

- **Download folder**: where the MP3s are saved. Press **Browse...**
  to pick another folder.
- **MP3 quality**: 128, 192, 256 or 320 kbps (192 by default).
- **Language**: Español or English (applies immediately).
- **Theme**: System, Light or Dark (applies immediately).
- **Donate to support development**: opens the Ko-fi page in the browser.
- **Check for updates**: checks whether a new version is available.

Settings are saved in the `Downyt.ini` file, next to the `.exe`.

## Cancel and close

- The **Cancel** button stops the download in progress.
- If you try to close the program (with the X or Alt+F4) while a
  download is in progress, it asks: "Downloads are in progress. Do
  you want to cancel them and close the program?" If you say yes, it
  cancels the download and closes; if you say no, the program stays
  open and the download continues.

## Notes

- With a playlist or a channel, every video is downloaded, one by one.
  The progress bar shows the progress of each video.
- The MP3 is named after the video title.
- **Open file** always shows for a single video: the program asks
  yt-dlp for the final MP3 path and, if that failed, looks for the
  newest MP3 in the download folder.
- The program is a single `.exe` and needs no installation.
