Español · [English](README.en.md) · [Português](README.pt.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [العربية](README.ar.md) · [中文](README.zh.md)

# Downyt

Programa pequeño para Windows que descarga el audio de videos de YouTube
y lo convierte a MP3. Funciona con videos sueltos, listas de reproducción
y canales completos.

## Cómo se usa

1. Copia `Downyt.exe` a cualquier carpeta.
2. Ábrelo con doble clic.
3. Pega el enlace de YouTube en el cuadro de texto. También puedes pegar
   varios enlaces separados por espacios o uno por línea: cada salto de
   línea se convierte en un espacio automáticamente, y se descargan uno
   tras otro.
4. Pulsa **Descargar** (o pulsa **Enter** en el cuadro de enlace).
5. El MP3 se guarda en la carpeta de descargas (por defecto, la carpeta
   Música de Windows con una subcarpeta llamada **Downyt**).
6. Cuando termina, la pantalla cambia: desaparecen el enlace y los
   botones de Descargar, Opciones y Cancelar, y solo quedan tres
   botones: **Abrir archivo** (abre el MP3 con el programa por
   defecto), **Abrir carpeta** (abre la carpeta de descargas) y
   **Descargar más** (vuelve a la pantalla de entrada para otra
   descarga). Con una lista de reproducción o un canal no aparece
   **Abrir archivo**, porque son varios archivos: solo **Abrir
   carpeta** y **Descargar más**. Ojo: un enlace de un video que
   lleva `&list=` cuenta como lista de reproducción, así que para un
   solo video usa un enlace sin `&list=`.

## El progreso en el título

No hay cuadro de estado: el progreso solo se ve en el título de la
ventana, que dice siempre qué video se está descargando, en qué número
va y el porcentaje real. El título nunca lleva la versión.

- Video suelto: "Downyt - Descargando video: Nombre de la canción - 45%".
- Lista de reproducción: "Downyt - Descargando lista de reproducción
  Nombre de la lista: video 3 de 24 - 45%".
- Canal: "Downyt - Descargando canal Nombre del canal: video 3 de 24 - 45%".

Si algo falla, un cuadro de mensaje dice qué pasó.

El programa lee el título y el tamaño de cada video antes de bajarlo,
y mientras baja mira el tamaño del archivo que está descargando para
calcular el porcentaje real. Baja los trozos del audio en paralelo.

## Subcarpetas

Cuando descargas una lista de reproducción, un artista o un canal, los
archivos se guardan en una subcarpeta con su nombre dentro de la
carpeta de descargas. Los videos sueltos van directos a la carpeta
de descargas.

## Uso con teclado y NVDA

Toda la ventana se puede usar solo con el teclado:

- **Tab** recorre los controles en orden: enlace, **Descargar**,
  **Opciones**, **Cancelar** y, después de una descarga,
  **Abrir archivo**, **Abrir carpeta** y **Descargar más**.
  **Mayús+Tab** vuelve hacia atrás por los mismos controles. Cuando
  termina una descarga, los controles de entrada se ocultan de verdad
  (no solo se desactivan), así que Tab no pasa por ellos: solo recorre
  los tres botones de después de la descarga.
- **Enter** en el cuadro de enlace empieza la descarga directamente.
- El título de la ventana muestra el progreso mientras descarga:
  qué se está descargando, en qué número va y el porcentaje (por
  ejemplo: "Downyt - Descargando video: Nombre de la canción - 45%").
- La ventana de Opciones también se recorre con Tab: carpeta,
  **Examinar...**, calidad, idioma, tema, **Donar para apoyar el
  desarrollo**, **Buscar actualizaciones**, **Acerca de**,
  **Reportar un problema**, **Aceptar** y **Cancelar**.
- Las preguntas de sí/no (falta yt-dlp o ffmpeg, cerrar con descargas
  en curso) son cuadros de mensaje normales, que NVDA lee bien.

## Idioma

La primera vez, el programa usa el idioma de Windows: español,
inglés, francés, alemán, árabe, chino o portugués. En **Opciones**
hay un selector de idioma (**Idioma del sistema**, **Deutsch**, **English**, **Español**,
**Français**, **Português**, **العربية**, **中文**) que se aplica al
momento y se guarda. Todos los textos de la ventana, los mensajes y
los avisos existen en los siete idiomas.

## Primera vez: programas que necesita

El programa necesita dos archivos junto al `.exe` para funcionar:

- `yt-dlp.exe` — descarga el audio de YouTube.
- `ffmpeg.exe` — convierte el audio a MP3.

Si falta alguno al pulsar **Descargar**, el programa pregunta si quieres
descargarlo ahora, con opciones **Sí**, **No** y **Examinar...**.
Examinar te deja elegir una copia que ya tengas en tu PC.
Di que sí y lo descarga solo:

- yt-dlp se descarga de su página oficial en GitHub.
- ffmpeg se descarga de gyan.dev (versión "essentials") y se extrae solo.

Si alguno de los dos se estropea (archivo vacío o que no arranca), el
programa lo detecta antes de descargar y ofrece descargarlo de nuevo.
No hace falta instalar nada más.

## Actualizaciones y donaciones

En **Opciones** hay cuatro botones más:

- **Buscar actualizaciones**: comprueba si hay una versión nueva en
  GitHub (repositorio Nadayy/Downyt). Si la hay, pregunta si quieres
  descargarla e instalarla: la descarga, cierra Downyt, la instala y
  vuelve a abrirlo con la versión nueva. Si no hay conexión o el
  repositorio todavía no existe, avisa de que no se pudo comprobar.
  Downyt también comprueba solo si hay una versión nueva al abrirlo y,
  si la hay, te pregunta si quieres descargarla e instalarla.
- **Donar para apoyar el desarrollo**: si te gusta Downyt, puedes invitarme un café en Ko-fi (ko-fi.com/naday).
- **Acerca de**: muestra la versión de Downyt y una descripción corta.
- **Reportar un problema**: abre la página de GitHub donde se pueden
  avisar problemas (hace falta una cuenta de GitHub).

## Tema claro y oscuro

En **Opciones** hay un selector de **Tema** con tres opciones:

- **Sistema** (por defecto): sigue el tema de Windows (claro u oscuro
  según el ajuste de Windows).
- **Claro**: siempre claro.
- **Oscuro**: siempre oscuro.

Se aplica al momento y se guarda. En modo oscuro, la ventana, los
textos, los cuadros, los botones y la ventana de Opciones se ven
oscuros, incluida la barra de título en Windows 10 y 11. Si cambias el tema de Windows mientras el programa está abierto
y está en **Sistema**, el programa cambia con él. Los cuadros de
mensaje normales de Windows (preguntas de sí/no) siguen el aspecto
del sistema, no el tema del programa.

## Aspecto

La ventana tiene un título en negrita, los botones del mismo tamaño
y en fila centrada, y márgenes iguales en todos lados. Usa la fuente
Segoe UI y los controles modernos de Windows.

## Configuración

El botón **Opciones** abre una ventana con ocho cosas:

- **Carpeta de descargas**: donde se guardan los MP3. Pulsa
  **Examinar...** para elegir otra carpeta.
- **Calidad MP3**: 128, 192, 256 o 320 kbps (por defecto 192).
- **Idioma**: Idioma del sistema, Deutsch, English, Español,
  Français, Português, العربية o 中文 (se aplica al momento).
- **Ruta de yt-dlp.exe** y **Ruta de ffmpeg.exe**: examina para elegir
  copias que ya tengas en tu PC, o déjalas vacías para usar las copias
  junto a Downyt.exe.
- **Tema**: Sistema, Claro u Oscuro (se aplica al momento).
- **Donar para apoyar el desarrollo**: si te gusta Downyt, puedes invitarme un café en Ko-fi.
- **Buscar actualizaciones**: comprueba si hay una versión nueva y, si la hay, pregunta si quieres descargarla e instalarla.
- **Acerca de**: muestra la versión de Downyt y una descripción corta.
- **Reportar un problema**: abre la página de GitHub donde se pueden avisar problemas.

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
  uno por uno. El título de la ventana muestra el avance de cada video.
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
    -lurlmon -lole32 -lshell32 -lcomdlg32 -lcomctl32 -lshlwapi -luuid -luxtheme
```
