// Downyt.cpp
// Downyt: descargador de YouTube a MP3 para Windows.
// Interfaz en español e inglés, API Win32, C++17. Sin librerías externas.
// Usa yt-dlp.exe y ffmpeg.exe que deben estar junto a este .exe
// (si faltan o están rotos, el programa ofrece descargarlos de nuevo).
// Uso con teclado y NVDA: Tab recorre enlace, Descargar, Opciones y
// Cancelar. El progreso solo se ve en el título de la ventana: qué se
// está descargando, en qué número va y el porcentaje. El título nunca
// lleva la versión; la versión se ve en Opciones > Acerca de.
// El progreso no depende solo de la salida de yt-dlp: antes de bajar,
// el programa lee el título y el tamaño de cada video, y un hilo aparte
// mira el tamaño del archivo .part que está bajando para calcular el
// porcentaje real, aunque la salida de yt-dlp llegue tarde por el
// búfer de Python.
// Idiomas: español, inglés, francés, alemán, árabe y chino. Los textos
// se guardan en UTF-8 y se muestran con las funciones W de Windows,
// así se ven bien en cualquier Windows, incluido Windows 7.
// La descarga usa --concurrent-fragments 4: baja los trozos del
// audio en paralelo.
// Al terminar una descarga, los controles de entrada desaparecen y
// solo quedan las opciones: Abrir archivo, Abrir carpeta y Descargar
// más. "Descargar más" devuelve la pantalla de entrada.
// Tema claro, oscuro o del sistema (Opciones > Tema).
// Se pueden pegar varios enlaces separados por espacios para
// descargarlos uno tras otro. Las listas de reproducción y los
// canales se guardan en una subcarpeta con su nombre.
// Compilar con:
//   x86_64-w64-mingw32-windres Downyt.rc -O coff -o Downyt.res
//   x86_64-w64-mingw32-g++ -std=c++17 -O2 -mwindows -static-libgcc -static-libstdc++ \
//       -o Downyt.exe Downyt.cpp Downyt.res \
//       -lurlmon -lole32 -lshell32 -lcomdlg32 -lcomctl32 -lshlwapi -luuid -luxtheme

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <knownfolders.h>
#include <shlwapi.h>
#include <urlmon.h>
#include <wininet.h>
#include <uxtheme.h>
#include <objbase.h>
#include <string>
#include <vector>
#include <cctype>
#include <cstdio>
#include <cstring>

// ---------------------------------------------------------------------------
// Constantes y globales
// ---------------------------------------------------------------------------

#define ID_EDIT_URL      101
#define ID_BTN_DESCARGAR 102
#define ID_BTN_CANCELAR  103
#define ID_BTN_OPCIONES  104
#define ID_TXT_ENLACE    107
#define ID_BTN_ABRIR_ARCHIVO 109
#define ID_BTN_ABRIR_CARPETA 110
#define ID_BTN_DESCARGAR_MAS 111
#define ID_TXT_TITULO    112
#define ID_SEPARADOR     113

#define ID_CFG_EDIT_CARPETA 201
#define ID_CFG_BTN_EXAMINAR 202
#define ID_CFG_COMBO_CALIDAD 203
#define ID_CFG_BTN_ACEPTAR  204
#define ID_CFG_BTN_CANCELAR 205
#define ID_CFG_COMBO_IDIOMA 206
#define ID_CFG_TXT_TEMA    207
#define ID_CFG_COMBO_TEMA  208
#define ID_CFG_BTN_DONAR   209
#define ID_CFG_BTN_ACTUALIZAR 210
#define ID_CFG_BTN_ACERCA  211
#define ID_CFG_BTN_REPORTAR 212
#define ID_CFG_EDIT_YTDLP 213
#define ID_CFG_BTN_YTDLP 214
#define ID_CFG_EDIT_FFMPEG 215
#define ID_CFG_BTN_FFMPEG 216

// Mensajes propios entre el hilo de trabajo y la ventana principal.
#define WM_APP_PROGRESO (WM_APP + 1)  // wParam = porcentaje (-1 = sin cambio), lParam = char* (hay que liberarlo con free)
#define WM_APP_FIN      (WM_APP + 2)  // wParam = 1 éxito / 0 error, lParam = char* mensaje (hay que liberarlo con free)
#define WM_APP_ACTUALIZACION (WM_APP + 3)  // lParam = DatosActualizacion* (hay que liberarlo con delete)

static const char* VERSION_APP = "1.0.6";
static const char* URL_YTDLP = "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe";
static const char* URL_FFMPEG_ZIP = "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip";
static const char* URL_API_ACTUALIZACIONES = "https://api.github.com/repos/Nadayy/Downyt/releases/latest";
static const char* URL_LANZAMIENTOS = "https://github.com/Nadayy/Downyt/releases/latest";
static const char* URL_DONAR = "https://ko-fi.com/naday";
static const char* URL_REPORTAR = "https://github.com/Nadayy/Downyt/issues/new";

// Tamaño de la ventana principal: grande con los controles de entrada,
// pequeña cuando solo quedan las opciones de después de la descarga.
static const int ANCHO_VENTANA = 540;
static const int ALTO_VENTANA_ENTRADA = 230;
static const int ALTO_VENTANA_FIN = 130;

static HINSTANCE g_hInst = nullptr;
static HWND g_hMain = nullptr;
static HWND g_hTxtTitulo = nullptr;
static HWND g_hTxtEnlace = nullptr;
static HWND g_hEditUrl = nullptr;
static HWND g_hBtnDescargar = nullptr;
static HWND g_hBtnCancelar = nullptr;
static HWND g_hBtnOpciones = nullptr;
static HWND g_hBtnAbrirArchivo = nullptr;
static HWND g_hBtnAbrirCarpeta = nullptr;
static HWND g_hBtnDescargarMas = nullptr;

// Resultado de la última descarga: ruta del MP3 (solo video suelto)
// y si fue una lista de reproducción o un canal (varios archivos).
static std::string g_archivoDescargado;
static bool g_multi = false;
// Momento en que empezó la descarga (para buscar el MP3 más reciente).
static FILETIME g_inicioDescarga = {0};

// Tipo de lo que se está descargando ahora mismo (para el texto de estado).
enum TipoDescarga { T_VIDEO, T_LISTA, T_CANAL };
static TipoDescarga g_tipoActual = T_VIDEO;
static std::string g_nombreLista;     // nombre de la lista o del canal
static std::string g_tituloCancion;   // título del video que suena ahora
static std::string g_idVideo;         // identificador del video en curso, si no se conoce su título
static int g_itemX = 0, g_itemY = 0;  // elemento actual de la lista/canal
static int g_enlaceActual = 0;        // enlace actual de la cola
static int g_totalEnlaces = 0;        // enlaces en total
static int g_pctActual = -1;          // último porcentaje visto
static int g_pctTitulo = -1;          // último porcentaje mostrado en el título (pegajoso)
static long long g_totalBytes = -1;   // tamaño total del archivo en curso, leído de la línea "[download] ... of X"
static std::string g_carpetaDescarga; // carpeta real de esta descarga (subcarpeta si hay)

// Información leída antes de bajar (título y tamaño de cada video del
// enlace actual). Con ella el estado muestra la canción y el porcentaje
// aunque la salida de yt-dlp llegue tarde por el búfer.
struct InfoVideo { std::string titulo; long long tamano; }; // tamano en bytes, -1 si no se sabe
static std::vector<InfoVideo> g_infoVideos;
static volatile bool g_pollerActivo = false; // el hilo de progreso sigue vigilando
static HANDLE g_hPoller = nullptr;
static volatile bool g_enDescarga = false;  // hay una descarga en curso ahora mismo
static FILETIME g_inicioEnlace = {0};       // cuándo empezó el enlace actual

// Pantalla actual: false = entrada, true = terminada (solo estado y opciones).
static bool g_terminado = false;

// Estado del trabajo en curso.
static HANDLE g_hHilo = nullptr;
static HANDLE g_hHijo = nullptr;      // proceso yt-dlp en curso (para Cancelar)
static volatile bool g_cancelar = false;

// Configuración.
static std::string g_carpeta;         // carpeta de descargas
static int g_calidad = 192;           // calidad MP3 en kbps
static std::string g_idioma = "es";   // "es" | "en" | "fr" | "de" | "ar" | "zh"
static std::string g_tema = "system"; // "system" | "light" | "dark"
static std::string g_rutaYtDlp;       // ruta elegida de yt-dlp.exe (vacía = junto al exe)
static std::string g_rutaFfmpeg;      // ruta elegida de ffmpeg.exe (vacía = junto al exe)

// Controles de la ventana de configuración (se definen más abajo;
// se declaran aquí porque AplicarTema los usa).
static HWND g_hCfgVentana = nullptr;
static HWND g_hCfgCombo = nullptr;
static HWND g_hCfgComboIdioma = nullptr;
static HWND g_hCfgComboTema = nullptr;
static HWND g_hCfgBtnExaminar = nullptr;
static HWND g_hCfgBtnAceptar = nullptr;
static HWND g_hCfgBtnCancelar = nullptr;
static HWND g_hCfgBtnDonar = nullptr;
static HWND g_hCfgBtnActualizar = nullptr;
static HWND g_hCfgBtnAcerca = nullptr;
static HWND g_hCfgBtnReportar = nullptr;
static HWND g_hCfgBtnYtDlp = nullptr;
static HWND g_hCfgBtnFfmpeg = nullptr;

// Fuentes (Segoe UI, la fuente normal de Windows).
static HFONT g_fuente = nullptr;
static HFONT g_fuenteTitulo = nullptr;

// Colores y pinceles del tema actual.
static HBRUSH g_brFondo = nullptr;
static HBRUSH g_brEdit = nullptr;
static HBRUSH g_brBoton = nullptr;
static COLORREF g_colTexto = RGB(0, 0, 0);
static COLORREF g_colTextoEdit = RGB(0, 0, 0);
static bool g_sistemaOscuro = false;  // lo que dice Windows ahora mismo

// ---------------------------------------------------------------------------
// Textos en los dos idiomas
// ---------------------------------------------------------------------------

struct Textos {
    const char* titulo;          // "Downyt", igual en todos los idiomas
    const char* etiquetaEnlace;
    const char* btnDescargar;
    const char* btnOpciones;
    const char* btnCancelar;
    const char* btnAbrirArchivo;
    const char* btnAbrirCarpeta;
    const char* btnDescargarMas;
    const char* empezando;
    const char* empezandoDescarga;
    const char* descargandoYtDlp;
    const char* descargandoFfmpeg;
    const char* extrayendoFfmpeg;
    const char* ytDlpDescargado;
    const char* ffmpegDescargado;
    const char* fmtDescargando;     // "Descargando..." (sin porcentaje: va en el título)
    const char* descargandoLista;
    const char* leyendoLista;
    const char* convirtiendo;
    const char* leyendoEnlace;
    const char* fmtListo;           // "¡Listo! El MP3 está en: %s"
    const char* cancelado;
    const char* cancelando;
    const char* errorDescarga;
    const char* errorYtDlp;
    const char* errorFfmpeg;
    const char* faltaEnlace;
    const char* tituloFaltaEnlace;
    const char* faltaYtDlp;
    const char* tituloFaltaYtDlp;
    const char* faltaFfmpeg;
    const char* tituloFaltaFfmpeg;
    const char* tituloConfig;
    const char* etiquetaCarpeta;
    const char* btnExaminar;
    const char* etiquetaCalidad;
    const char* btnAceptar;
    const char* etiquetaIdioma;
    const char* etiquetaTema;
    const char* temaSistema;
    const char* temaClaro;
    const char* temaOscuro;
    const char* tituloExaminar;
    const char* cerrarPregunta;
    const char* cerrarTitulo;
    const char* btnDonar;
    const char* btnActualizar;
    const char* rotoYtDlp;
    const char* tituloRotoYtDlp;
    const char* rotoFfmpeg;
    const char* tituloRotoFfmpeg;
    const char* actualizando;
    const char* hayActualizacion;   // "Hay una versión nueva: %s. ¿Actualizar ahora?"
    const char* tituloActualizacion;
    const char* sinActualizacion;
    const char* errorActualizacion;
    const char* descargandoActualizacion;
    const char* errorDescargaActualizacion;
    const char* actualizacionLista;
    const char* actualizacionEnDescarga;
    const char* fmtVideo;           // "Descargando video: %s"
    const char* fmtLista;           // "Descargando lista de reproducción %s: video %d de %d"
    const char* fmtCanal;           // "Descargando canal %s: video %d de %d"
    const char* fmtListaSinNombre;  // "Descargando lista de reproducción: video %d de %d"
    const char* fmtCanalSinNombre;  // "Descargando canal: video %d de %d"
    const char* btnAcerca;
    const char* tituloAcerca;
    const char* fmtAcerca;          // "Downyt %s\n\n..."
    const char* btnReportar;
    const char* etiquetaYtDlp;
    const char* etiquetaFfmpeg;
    const char* btnSi;
    const char* btnNo;
    const char* idiomaSistema;
};

static const Textos TEXTOS_ES = {
    "Downyt",
    "Enlace de YouTube:",
    "Descargar",
    "Opciones",
    "Cancelar",
    "Abrir archivo",
    "Abrir carpeta",
    "Descargar más",
    "Empezando...",
    "Empezando la descarga...",
    "Descargando yt-dlp...",
    "Descargando ffmpeg...",
    "Extrayendo ffmpeg...",
    "yt-dlp descargado.",
    "ffmpeg descargado.",
    "Descargando...",
    "Descargando lista...",
    "Leyendo la lista de reproducción...",
    "Convirtiendo a MP3...",
    "Leyendo el enlace de YouTube...",
    "¡Listo! El MP3 está en: %s",
    "Cancelado.",
    "Cancelando...",
    "Error al descargar. Revisa el enlace e inténtalo de nuevo.",
    "No se pudo descargar yt-dlp. Revisa tu conexión a internet.",
    "No se pudo descargar ffmpeg. Revisa tu conexión a internet.",
    "Pega un enlace de YouTube primero.",
    "Falta el enlace",
    "Falta yt-dlp. ¿Descargarlo ahora?",
    "Falta yt-dlp",
    "Falta ffmpeg. ¿Descargarlo ahora?",
    "Falta ffmpeg",
    "Configuración",
    "Carpeta de descargas:",
    "Examinar...",
    "Calidad MP3 (kbps):",
    "Aceptar",
    "Idioma:",
    "Tema:",
    "Sistema",
    "Claro",
    "Oscuro",
    "Elige la carpeta donde se guardarán los MP3:",
    "Hay descargas en curso. ¿Deseas cancelarlas y cerrar el programa?",
    "Descargas en curso",
    "Donar para apoyar el desarrollo",
    "Buscar actualizaciones",
    "yt-dlp está roto o no funciona. ¿Descargarlo de nuevo?",
    "yt-dlp roto",
    "ffmpeg está roto o no funciona. ¿Descargarlo de nuevo?",
    "ffmpeg roto",
    "Buscando actualizaciones...",
    "Hay una versión nueva: %s. ¿Actualizar ahora?",
    "Actualización",
    "Ya tienes la versión más reciente.",
    "No se pudo comprobar si hay actualizaciones. Revisa tu conexión a internet.",
    "Descargando la actualización...",
    "No se pudo descargar la actualización. ¿Abrir la página de descarga?",
    "La actualización se descargó. Downyt se cerrará y se abrirá con la versión nueva.",
    "Hay una descarga en curso. Espera a que termine o cancélala antes de actualizar.",
    "Descargando video: %s",
    "Descargando lista de reproducción %s: video %d de %d",
    "Descargando canal %s: video %d de %d",
    "Descargando lista de reproducción: video %d de %d",
    "Descargando canal: video %d de %d",
    "Acerca de",
    "Acerca de Downyt",
    "Downyt %s\n\nAplicación pequeña para Windows que descarga audio de YouTube como MP3.\nEspañol, English, Français, Deutsch, العربية, 中文, Português.\n\nhttps://github.com/Nadayy/Downyt",
    "Reportar un problema",
    "Ruta de yt-dlp.exe (vacío = junto a Downyt):",
    "Ruta de ffmpeg.exe (vacío = junto a Downyt):",
    "Sí",
    "No",
    "Idioma del sistema",
};

static const Textos TEXTOS_EN = {
    "Downyt",
    "YouTube link:",
    "Download",
    "Options",
    "Cancel",
    "Open file",
    "Open folder",
    "Download more",
    "Starting...",
    "Starting the download...",
    "Downloading yt-dlp...",
    "Downloading ffmpeg...",
    "Extracting ffmpeg...",
    "yt-dlp downloaded.",
    "ffmpeg downloaded.",
    "Downloading...",
    "Downloading playlist...",
    "Reading the playlist...",
    "Converting to MP3...",
    "Reading the YouTube link...",
    "Done! The MP3 is in: %s",
    "Cancelled.",
    "Cancelling...",
    "Download error. Check the link and try again.",
    "Could not download yt-dlp. Check your internet connection.",
    "Could not download ffmpeg. Check your internet connection.",
    "Paste a YouTube link first.",
    "Missing link",
    "yt-dlp is missing. Download it now?",
    "yt-dlp is missing",
    "ffmpeg is missing. Download it now?",
    "ffmpeg is missing",
    "Settings",
    "Download folder:",
    "Browse...",
    "MP3 quality (kbps):",
    "OK",
    "Language:",
    "Theme:",
    "System",
    "Light",
    "Dark",
    "Choose the folder where the MP3s will be saved:",
    "Downloads are in progress. Do you want to cancel them and close the program?",
    "Downloads in progress",
    "Donate to support development",
    "Check for updates",
    "yt-dlp is broken or does not work. Download it again?",
    "yt-dlp broken",
    "ffmpeg is broken or does not work. Download it again?",
    "ffmpeg broken",
    "Checking for updates...",
    "A new version is available: %s. Update now?",
    "Update",
    "You already have the latest version.",
    "Could not check for updates. Check your internet connection.",
    "Downloading the update...",
    "Could not download the update. Open the download page?",
    "The update downloaded. Downyt will close and reopen with the new version.",
    "A download is in progress. Wait for it to finish or cancel it before updating.",
    "Downloading video: %s",
    "Downloading playlist %s: video %d of %d",
    "Downloading channel %s: video %d of %d",
    "Downloading playlist: video %d of %d",
    "Downloading channel: video %d of %d",
    "About",
    "About Downyt",
    "Downyt %s\n\nSmall Windows app that downloads YouTube audio as MP3.\nEspañol, English, Français, Deutsch, العربية, 中文, Português.\n\nhttps://github.com/Nadayy/Downyt",
    "Report a problem",
    "yt-dlp.exe path (empty = next to Downyt):",
    "ffmpeg.exe path (empty = next to Downyt):",
    "Yes",
    "No",
    "System language",
};

static const Textos TEXTOS_FR = {
    "Downyt",
    "Lien YouTube :",
    "Télécharger",
    "Options",
    "Annuler",
    "Ouvrir le fichier",
    "Ouvrir le dossier",
    "Télécharger plus",
    "Démarrage...",
    "Démarrage du téléchargement...",
    "Téléchargement de yt-dlp...",
    "Téléchargement de ffmpeg...",
    "Extraction de ffmpeg...",
    "yt-dlp téléchargé.",
    "ffmpeg téléchargé.",
    "Téléchargement...",
    "Téléchargement de la liste...",
    "Lecture de la liste de lecture...",
    "Conversion en MP3...",
    "Lecture du lien YouTube...",
    "Terminé ! Le MP3 est dans : %s",
    "Annulé.",
    "Annulation...",
    "Erreur de téléchargement. Vérifiez le lien et réessayez.",
    "Impossible de télécharger yt-dlp. Vérifiez votre connexion internet.",
    "Impossible de télécharger ffmpeg. Vérifiez votre connexion internet.",
    "Collez d'abord un lien YouTube.",
    "Lien manquant",
    "yt-dlp est manquant. Le télécharger maintenant ?",
    "yt-dlp manquant",
    "ffmpeg est manquant. Le télécharger maintenant ?",
    "ffmpeg manquant",
    "Paramètres",
    "Dossier de téléchargement :",
    "Parcourir...",
    "Qualité MP3 (kbps) :",
    "OK",
    "Langue :",
    "Thème :",
    "Système",
    "Clair",
    "Sombre",
    "Choisissez le dossier où les MP3 seront enregistrés :",
    "Des téléchargements sont en cours. Voulez-vous les annuler et fermer le programme ?",
    "Téléchargements en cours",
    "Faire un don pour soutenir le développement",
    "Rechercher des mises à jour",
    "yt-dlp est cassé ou ne fonctionne pas. Le télécharger à nouveau ?",
    "yt-dlp cassé",
    "ffmpeg est cassé ou ne fonctionne pas. Le télécharger à nouveau ?",
    "ffmpeg cassé",
    "Recherche de mises à jour...",
    "Une nouvelle version est disponible : %s. Mettre à jour maintenant ?",
    "Mise à jour",
    "Vous avez déjà la dernière version.",
    "Impossible de vérifier les mises à jour. Vérifiez votre connexion internet.",
    "Téléchargement de la mise à jour...",
    "Impossible de télécharger la mise à jour. Ouvrir la page de téléchargement ?",
    "La mise à jour a été téléchargée. Downyt va se fermer et se rouvrir avec la nouvelle version.",
    "Un téléchargement est en cours. Attendez qu'il se termine ou annulez-le avant de mettre à jour.",
    "Téléchargement de la vidéo : %s",
    "Téléchargement de la liste %s : vidéo %d sur %d",
    "Téléchargement de la chaîne %s : vidéo %d sur %d",
    "Téléchargement de la liste : vidéo %d sur %d",
    "Téléchargement de la chaîne : vidéo %d sur %d",
    "À propos",
    "À propos de Downyt",
    "Downyt %s\n\nPetite application Windows qui télécharge l'audio YouTube en MP3.\nEspañol, English, Français, Deutsch, العربية, 中文, Português.\n\nhttps://github.com/Nadayy/Downyt",
    "Signaler un problème",
    "Chemin de yt-dlp.exe (vide = à côté de Downyt) :",
    "Chemin de ffmpeg.exe (vide = à côté de Downyt) :",
    "Oui",
    "Non",
    "Langue du système",
};

static const Textos TEXTOS_DE = {
    "Downyt",
    "YouTube-Link:",
    "Herunterladen",
    "Optionen",
    "Abbrechen",
    "Datei öffnen",
    "Ordner öffnen",
    "Mehr herunterladen",
    "Wird gestartet...",
    "Download wird gestartet...",
    "yt-dlp wird heruntergeladen...",
    "ffmpeg wird heruntergeladen...",
    "ffmpeg wird entpackt...",
    "yt-dlp heruntergeladen.",
    "ffmpeg heruntergeladen.",
    "Wird heruntergeladen...",
    "Playlist wird heruntergeladen...",
    "Playlist wird gelesen...",
    "Wird zu MP3 konvertiert...",
    "YouTube-Link wird gelesen...",
    "Fertig! Die MP3 ist in: %s",
    "Abgebrochen.",
    "Wird abgebrochen...",
    "Download-Fehler. Überprüfen Sie den Link und versuchen Sie es erneut.",
    "yt-dlp konnte nicht heruntergeladen werden. Überprüfen Sie Ihre Internetverbindung.",
    "ffmpeg konnte nicht heruntergeladen werden. Überprüfen Sie Ihre Internetverbindung.",
    "Fügen Sie zuerst einen YouTube-Link ein.",
    "Link fehlt",
    "yt-dlp fehlt. Jetzt herunterladen?",
    "yt-dlp fehlt",
    "ffmpeg fehlt. Jetzt herunterladen?",
    "ffmpeg fehlt",
    "Einstellungen",
    "Download-Ordner:",
    "Durchsuchen...",
    "MP3-Qualität (kbps):",
    "OK",
    "Sprache:",
    "Design:",
    "System",
    "Hell",
    "Dunkel",
    "Wählen Sie den Ordner, in dem die MP3s gespeichert werden:",
    "Downloads laufen noch. Möchten Sie sie abbrechen und das Programm schließen?",
    "Downloads laufen",
    "Spenden, um die Entwicklung zu unterstützen",
    "Nach Updates suchen",
    "yt-dlp ist beschädigt oder funktioniert nicht. Erneut herunterladen?",
    "yt-dlp beschädigt",
    "ffmpeg ist beschädigt oder funktioniert nicht. Erneut herunterladen?",
    "ffmpeg beschädigt",
    "Es wird nach Updates gesucht...",
    "Eine neue Version ist verfügbar: %s. Jetzt aktualisieren?",
    "Update",
    "Sie haben bereits die neueste Version.",
    "Updates konnten nicht geprüft werden. Überprüfen Sie Ihre Internetverbindung.",
    "Update wird heruntergeladen...",
    "Das Update konnte nicht heruntergeladen werden. Download-Seite öffnen?",
    "Das Update wurde heruntergeladen. Downyt wird geschlossen und mit der neuen Version neu geöffnet.",
    "Ein Download läuft noch. Warten Sie, bis er fertig ist, oder brechen Sie ihn vor dem Update ab.",
    "Video wird heruntergeladen: %s",
    "Playlist %s wird heruntergeladen: Video %d von %d",
    "Kanal %s wird heruntergeladen: Video %d von %d",
    "Playlist wird heruntergeladen: Video %d von %d",
    "Kanal wird heruntergeladen: Video %d von %d",
    "Über",
    "Über Downyt",
    "Downyt %s\n\nKleine Windows-App, die YouTube-Audio als MP3 herunterlädt.\nEspañol, English, Français, Deutsch, العربية, 中文, Português.\n\nhttps://github.com/Nadayy/Downyt",
    "Problem melden",
    "Pfad zu yt-dlp.exe (leer = neben Downyt):",
    "Pfad zu ffmpeg.exe (leer = neben Downyt):",
    "Ja",
    "Nein",
    "Systemsprache",
};

static const Textos TEXTOS_AR = {
    "Downyt",
    "رابط يوتيوب:",
    "تنزيل",
    "الخيارات",
    "إلغاء",
    "فتح الملف",
    "فتح المجلد",
    "تنزيل المزيد",
    "جارٍ البدء...",
    "جارٍ بدء التنزيل...",
    "جارٍ تنزيل yt-dlp...",
    "جارٍ تنزيل ffmpeg...",
    "جارٍ استخراج ffmpeg...",
    "تم تنزيل yt-dlp.",
    "تم تنزيل ffmpeg.",
    "جارٍ التنزيل...",
    "جارٍ تنزيل قائمة التشغيل...",
    "جارٍ قراءة قائمة التشغيل...",
    "جارٍ التحويل إلى MP3...",
    "جارٍ قراءة رابط يوتيوب...",
    "تم! ملف MP3 موجود في: %s",
    "تم الإلغاء.",
    "جارٍ الإلغاء...",
    "خطأ في التنزيل. تحقق من الرابط وحاول مرة أخرى.",
    "تعذّر تنزيل yt-dlp. تحقق من اتصالك بالإنترنت.",
    "تعذّر تنزيل ffmpeg. تحقق من اتصالك بالإنترنت.",
    "الصق رابط يوتيوب أولاً.",
    "الرابط مفقود",
    "yt-dlp مفقود. هل تريد تنزيله الآن؟",
    "yt-dlp مفقود",
    "ffmpeg مفقود. هل تريد تنزيله الآن؟",
    "ffmpeg مفقود",
    "الإعدادات",
    "مجلد التنزيل:",
    "تصفح...",
    "جودة MP3 (كيلوبت في الثانية):",
    "موافق",
    "اللغة:",
    "المظهر:",
    "النظام",
    "فاتح",
    "داكن",
    "اختر المجلد الذي سيتم حفظ ملفات MP3 فيه:",
    "هناك تنزيلات جارية. هل تريد إلغاءها وإغلاق البرنامج؟",
    "تنزيلات جارية",
    "تبرع لدعم التطوير",
    "التحقق من وجود تحديثات",
    "yt-dlp معطوب أو لا يعمل. هل تريد تنزيله مرة أخرى؟",
    "yt-dlp معطوب",
    "ffmpeg معطوب أو لا يعمل. هل تريد تنزيله مرة أخرى؟",
    "ffmpeg معطوب",
    "جارٍ التحقق من وجود تحديثات...",
    "يتوفر إصدار جديد: %s. هل تريد التحديث الآن؟",
    "تحديث",
    "لديك بالفعل أحدث إصدار.",
    "تعذّر التحقق من وجود تحديثات. تحقق من اتصالك بالإنترنت.",
    "جارٍ تنزيل التحديث...",
    "تعذّر تنزيل التحديث. هل تريد فتح صفحة التنزيل؟",
    "تم تنزيل التحديث. سيتم إغلاق Downyt وإعادة فتحه بالإصدار الجديد.",
    "هناك تنزيل جارٍ. انتظر حتى ينتهي أو ألغه قبل التحديث.",
    "جارٍ تنزيل الفيديو: %s",
    "جارٍ تنزيل قائمة التشغيل %s: الفيديو %d من %d",
    "جارٍ تنزيل القناة %s: الفيديو %d من %d",
    "جارٍ تنزيل قائمة التشغيل: الفيديو %d من %d",
    "جارٍ تنزيل القناة: الفيديو %d من %d",
    "حول",
    "حول Downyt",
    "Downyt %s\n\nتطبيق Windows صغير يقوم بتنزيل صوت يوتيوب بصيغة MP3.\nEspañol, English, Français, Deutsch, العربية, 中文, Português.\n\nhttps://github.com/Nadayy/Downyt",
    "الإبلاغ عن مشكلة",
    "مسار yt-dlp.exe (فارغ = بجانب Downyt):",
    "مسار ffmpeg.exe (فارغ = بجانب Downyt):",
    "نعم",
    "لا",
    "لغة النظام",
};

static const Textos TEXTOS_ZH = {
    "Downyt",
    "YouTube 链接：",
    "下载",
    "选项",
    "取消",
    "打开文件",
    "打开文件夹",
    "下载更多",
    "正在开始...",
    "正在开始下载...",
    "正在下载 yt-dlp...",
    "正在下载 ffmpeg...",
    "正在解压 ffmpeg...",
    "yt-dlp 已下载。",
    "ffmpeg 已下载。",
    "正在下载...",
    "正在下载播放列表...",
    "正在读取播放列表...",
    "正在转换为 MP3...",
    "正在读取 YouTube 链接...",
    "完成！MP3 位于：%s",
    "已取消。",
    "正在取消...",
    "下载出错。请检查链接并重试。",
    "无法下载 yt-dlp。请检查网络连接。",
    "无法下载 ffmpeg。请检查网络连接。",
    "请先粘贴 YouTube 链接。",
    "缺少链接",
    "缺少 yt-dlp。现在下载吗？",
    "缺少 yt-dlp",
    "缺少 ffmpeg。现在下载吗？",
    "缺少 ffmpeg",
    "设置",
    "下载文件夹：",
    "浏览...",
    "MP3 质量 (kbps)：",
    "确定",
    "语言：",
    "主题：",
    "系统",
    "浅色",
    "深色",
    "选择 MP3 的保存文件夹：",
    "下载正在进行中。是否取消并关闭程序？",
    "下载进行中",
    "捐赠以支持开发",
    "检查更新",
    "yt-dlp 已损坏或无法使用。重新下载吗？",
    "yt-dlp 已损坏",
    "ffmpeg 已损坏或无法使用。重新下载吗？",
    "ffmpeg 已损坏",
    "正在检查更新...",
    "有新版本：%s。现在更新吗？",
    "更新",
    "你已拥有最新版本。",
    "无法检查更新。请检查网络连接。",
    "正在下载更新...",
    "无法下载更新。打开下载页面吗？",
    "更新已下载。Downyt 将关闭并以新版本重新打开。",
    "下载正在进行中。请等待完成或取消后再更新。",
    "正在下载视频：%s",
    "正在下载播放列表 %s：第 %d 个视频，共 %d 个",
    "正在下载频道 %s：第 %d 个视频，共 %d 个",
    "正在下载播放列表：第 %d 个视频，共 %d 个",
    "正在下载频道：第 %d 个视频，共 %d 个",
    "关于",
    "关于 Downyt",
    "Downyt %s\n\n一款小巧的 Windows 应用，可将 YouTube 音频下载为 MP3。\nEspañol, English, Français, Deutsch, العربية, 中文, Português。\n\nhttps://github.com/Nadayy/Downyt",
    "报告问题",
    "yt-dlp.exe 路径（留空 = 与 Downyt 同一文件夹）：",
    "ffmpeg.exe 路径（留空 = 与 Downyt 同一文件夹）：",
    "是",
    "否",
    "系统语言",
};

static const Textos TEXTOS_PT = {
    "Downyt",
    "Link do YouTube:",
    "Baixar",
    "Opções",
    "Cancelar",
    "Abrir arquivo",
    "Abrir pasta",
    "Baixar mais",
    "Começando...",
    "Começando o download...",
    "Baixando yt-dlp...",
    "Baixando ffmpeg...",
    "Extraindo ffmpeg...",
    "yt-dlp baixado.",
    "ffmpeg baixado.",
    "Baixando...",
    "Baixando lista...",
    "Lendo a lista de reprodução...",
    "Convertendo para MP3...",
    "Lendo o link do YouTube...",
    "Pronto! O MP3 está em: %s",
    "Cancelado.",
    "Cancelando...",
    "Erro ao baixar. Verifique o link e tente novamente.",
    "Não foi possível baixar o yt-dlp. Verifique sua conexão com a internet.",
    "Não foi possível baixar o ffmpeg. Verifique sua conexão com a internet.",
    "Cole um link do YouTube primeiro.",
    "Falta o link",
    "Falta o yt-dlp. Baixar agora?",
    "Falta o yt-dlp",
    "Falta o ffmpeg. Baixar agora?",
    "Falta o ffmpeg",
    "Configurações",
    "Pasta de downloads:",
    "Procurar...",
    "Qualidade do MP3 (kbps):",
    "OK",
    "Idioma:",
    "Tema:",
    "Sistema",
    "Claro",
    "Escuro",
    "Escolha a pasta onde os MP3 serão salvos:",
    "Há downloads em andamento. Deseja cancelá-los e fechar o programa?",
    "Downloads em andamento",
    "Doar para apoiar o desenvolvimento",
    "Buscar atualizações",
    "O yt-dlp está quebrado ou não funciona. Baixar novamente?",
    "yt-dlp quebrado",
    "O ffmpeg está quebrado ou não funciona. Baixar novamente?",
    "ffmpeg quebrado",
    "Buscando atualizações...",
    "Há uma versão nova: %s. Atualizar agora?",
    "Atualização",
    "Você já tem a versão mais recente.",
    "Não foi possível verificar se há atualizações. Verifique sua conexão com a internet.",
    "Baixando a atualização...",
    "Não foi possível baixar a atualização. Abrir a página de download?",
    "A atualização foi baixada. O Downyt será fechado e reaberto com a versão nova.",
    "Há um download em andamento. Espere terminar ou cancele antes de atualizar.",
    "Baixando vídeo: %s",
    "Baixando lista de reprodução %s: vídeo %d de %d",
    "Baixando canal %s: vídeo %d de %d",
    "Baixando lista de reprodução: vídeo %d de %d",
    "Baixando canal: vídeo %d de %d",
    "Sobre",
    "Sobre o Downyt",
    "Downyt %s\n\nAplicativo pequeno para Windows que baixa áudio do YouTube como MP3.\nEspañol, English, Français, Deutsch, العربية, 中文, Português.\n\nhttps://github.com/Nadayy/Downyt",
    "Relatar um problema",
    "Caminho do yt-dlp.exe (vazio = ao lado do Downyt):",
    "Caminho do ffmpeg.exe (vazio = ao lado do Downyt):",
    "Sim",
    "Não",
    "Idioma do sistema",
};

static const Textos* g_T = &TEXTOS_ES;

// Textos del idioma indicado ("es" si no se reconoce el código).
static const Textos* TextosParaIdioma(const std::string& codigo) {
    if (codigo == "en") return &TEXTOS_EN;
    if (codigo == "fr") return &TEXTOS_FR;
    if (codigo == "de") return &TEXTOS_DE;
    if (codigo == "ar") return &TEXTOS_AR;
    if (codigo == "zh") return &TEXTOS_ZH;
    if (codigo == "pt") return &TEXTOS_PT;
    return &TEXTOS_ES;
}

// Idioma del sistema: el de la interfaz de Windows, si Downyt lo tiene.
static std::string DetectarIdiomaSistema() {
    LANGID id = GetUserDefaultUILanguage();
    switch (PRIMARYLANGID(id)) {
        case LANG_SPANISH: return "es";
        case LANG_ENGLISH: return "en";
        case LANG_FRENCH:  return "fr";
        case LANG_GERMAN:  return "de";
        case LANG_ARABIC:  return "ar";
        case LANG_CHINESE: return "zh";
        case LANG_PORTUGUESE: return "pt";
        default:           return "en";
    }
}
static std::string IdiomaEfectivo(const std::string& codigo) {
    return codigo == "system" ? DetectarIdiomaSistema() : codigo;
}

// ---------------------------------------------------------------------------
// Tema claro / oscuro
// ---------------------------------------------------------------------------

// Lee el ajuste de Windows: AppsUseLightTheme (1 = claro, 0 = oscuro).
// Si no existe el valor, se supone claro.
static bool LeerAppsUseLightTheme() {
    HKEY h = nullptr;
    DWORD v = 1, tam = sizeof(v), tipo = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER,
            "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            0, KEY_READ, &h) == ERROR_SUCCESS) {
        if (RegQueryValueExA(h, "AppsUseLightTheme", nullptr, &tipo,
                             (LPBYTE)&v, &tam) != ERROR_SUCCESS)
            v = 1;
        RegCloseKey(h);
    }
    return v != 0;
}

// ¿El tema que hay que usar ahora mismo es oscuro?
static bool EsTemaOscuro() {
    if (g_tema == "dark") return true;
    if (g_tema == "light") return false;
    return g_sistemaOscuro;  // "system": lo que diga Windows
}

// Barra de título oscura (Windows 10 1809 o más nuevo). Se carga
// DwmSetWindowAttribute en tiempo de ejecución para no fallar en
// Windows 7, donde esa función no existe.
static void AplicarModoOscuroTitulo(HWND h, bool oscuro) {
    if (!h) return;
    HMODULE hDwm = LoadLibraryA("dwmapi.dll");
    if (!hDwm) return;
    typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
    PFN_DwmSetWindowAttribute pfn =
        (PFN_DwmSetWindowAttribute)GetProcAddress(hDwm, "DwmSetWindowAttribute");
    if (pfn) {
        BOOL v = oscuro ? TRUE : FALSE;
        pfn(h, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &v, sizeof(v));
    }
    FreeLibrary(hDwm);
}

// Declaraciones para usarlas antes de definirlas.
static void AplicarTema();

// Colores para WM_CTLCOLOR*: textos, cuadros de edición, botones y listas.
static HBRUSH TemaColorControl(UINT msg, WPARAM wParam) {
    HDC hdc = (HDC)wParam;
    bool oscuro = EsTemaOscuro();
    if (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX) {
        SetTextColor(hdc, g_colTextoEdit);
        SetBkColor(hdc, oscuro ? RGB(0x2D, 0x2D, 0x2D) : RGB(0xFF, 0xFF, 0xFF));
        return g_brEdit ? g_brEdit : (HBRUSH)(COLOR_WINDOW + 1);
    }
    if (msg == WM_CTLCOLORBTN) {
        SetTextColor(hdc, g_colTexto);
        SetBkMode(hdc, TRANSPARENT);
        return g_brBoton ? g_brBoton : (HBRUSH)(COLOR_BTNFACE + 1);
    }
    // WM_CTLCOLORSTATIC
    SetTextColor(hdc, g_colTexto);
    SetBkMode(hdc, TRANSPARENT);
    return g_brFondo ? g_brFondo : (HBRUSH)(COLOR_BTNFACE + 1);
}

// Aplica el tema actual a toda la ventana principal y a la de
// configuración (si está abierta): fondos, textos, botones, combos,
// barra de progreso y barra de título.
static void AplicarTema() {
    g_sistemaOscuro = !LeerAppsUseLightTheme();
    bool oscuro = EsTemaOscuro();

    // Pinceles nuevos primero; los viejos se borran después para que
    // ninguna ventana se quede con un pincel ya borrado.
    HBRUSH nuevoFondo, nuevoEdit, nuevoBoton;
    COLORREF nuevoTexto, nuevoTextoEdit;
    if (oscuro) {
        nuevoFondo = CreateSolidBrush(RGB(0x20, 0x20, 0x20));
        nuevoEdit = CreateSolidBrush(RGB(0x2D, 0x2D, 0x2D));
        nuevoBoton = CreateSolidBrush(RGB(0x3A, 0x3A, 0x3A));
        nuevoTexto = RGB(0xF0, 0xF0, 0xF0);
        nuevoTextoEdit = RGB(0xFF, 0xFF, 0xFF);
    } else {
        nuevoFondo = CreateSolidBrush(RGB(0xF0, 0xF0, 0xF0));
        nuevoEdit = CreateSolidBrush(RGB(0xFF, 0xFF, 0xFF));
        nuevoBoton = CreateSolidBrush(RGB(0xF0, 0xF0, 0xF0));
        nuevoTexto = RGB(0x00, 0x00, 0x00);
        nuevoTextoEdit = RGB(0x00, 0x00, 0x00);
    }
    if (g_brFondo) DeleteObject(g_brFondo);
    if (g_brEdit) DeleteObject(g_brEdit);
    if (g_brBoton) DeleteObject(g_brBoton);
    g_brFondo = nuevoFondo;
    g_brEdit = nuevoEdit;
    g_brBoton = nuevoBoton;
    g_colTexto = nuevoTexto;
    g_colTextoEdit = nuevoTextoEdit;

    if (g_hMain) {
        SetClassLongPtrA(g_hMain, GCLP_HBRBACKGROUND, (LONG_PTR)g_brFondo);
        AplicarModoOscuroTitulo(g_hMain, oscuro);
        HWND btns[] = { g_hBtnDescargar, g_hBtnOpciones, g_hBtnCancelar,
                        g_hBtnAbrirArchivo, g_hBtnAbrirCarpeta, g_hBtnDescargarMas };
        for (HWND h : btns) {
            if (!h) continue;
            // Sin tema visual en oscuro, para que WM_CTLCOLORBTN pinte el
            // botón oscuro; con tema en claro, se restaura el estilo normal.
            if (oscuro) SetWindowTheme(h, L"", L"");
            else SetWindowTheme(h, NULL, NULL);
        }
        InvalidateRect(g_hMain, nullptr, TRUE);
    }
    if (g_hCfgVentana) {
        SetClassLongPtrA(g_hCfgVentana, GCLP_HBRBACKGROUND, (LONG_PTR)g_brFondo);
        AplicarModoOscuroTitulo(g_hCfgVentana, oscuro);
        HWND combos[] = { g_hCfgCombo, g_hCfgComboIdioma, g_hCfgComboTema };
        for (HWND h : combos) {
            if (!h) continue;
            if (oscuro) SetWindowTheme(h, L"", L"");
            else SetWindowTheme(h, NULL, NULL);
        }
        HWND btns[] = { g_hCfgBtnExaminar, g_hCfgBtnYtDlp, g_hCfgBtnFfmpeg, g_hCfgBtnAceptar, g_hCfgBtnCancelar,
                        g_hCfgBtnDonar, g_hCfgBtnActualizar };
        for (HWND h : btns) {
            if (!h) continue;
            if (oscuro) SetWindowTheme(h, L"", L"");
            else SetWindowTheme(h, NULL, NULL);
        }
        InvalidateRect(g_hCfgVentana, nullptr, TRUE);
    }
}

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

// Carpeta donde está este .exe (sin la barra final).
static std::string CarpetaExe() {
    char ruta[MAX_PATH];
    GetModuleFileNameA(nullptr, ruta, MAX_PATH);
    std::string s = ruta;
    size_t p = s.find_last_of("\\/");
    if (p != std::string::npos) s = s.substr(0, p);
    return s;
}

static std::string RutaIni() {
    return CarpetaExe() + "\\Downyt.ini";
}

// Ruta que se usa de verdad para cada dependencia: la elegida en
// Opciones si hay una, o la de junto a Downyt.exe si está vacía.
static std::string RutaYtDlp() {
    return g_rutaYtDlp.empty() ? CarpetaExe() + "\\yt-dlp.exe" : g_rutaYtDlp;
}
static std::string RutaFfmpeg() {
    return g_rutaFfmpeg.empty() ? CarpetaExe() + "\\ffmpeg.exe" : g_rutaFfmpeg;
}
static std::string CarpetaDe(const std::string& ruta) {
    size_t p = ruta.find_last_of("\\/");
    return p == std::string::npos ? CarpetaExe() : ruta.substr(0, p);
}

static bool ExisteArchivo(const std::string& ruta) {
    DWORD a = GetFileAttributesA(ruta.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// Carpeta Música del usuario (para el valor por defecto).
static std::string CarpetaMusica() {
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Music, 0, nullptr, &p)) && p) {
        char buf[MAX_PATH];
        WideCharToMultiByte(CP_ACP, 0, p, -1, buf, MAX_PATH, nullptr, nullptr);
        CoTaskMemFree(p);
        return std::string(buf);
    }
    return CarpetaExe();
}

static void CargarConfig() {
    char buf[MAX_PATH] = {0};
    GetPrivateProfileStringA("Config", "Carpeta", "", buf, MAX_PATH, RutaIni().c_str());
    // Por defecto: carpeta Música con una subcarpeta llamada como el programa.
    g_carpeta = buf[0] ? buf : CarpetaMusica() + "\\Downyt";
    g_calidad = GetPrivateProfileIntA("Config", "Calidad", 192, RutaIni().c_str());
    if (g_calidad != 128 && g_calidad != 192 && g_calidad != 256 && g_calidad != 320)
        g_calidad = 192;
    char idioma[16] = {0};
    GetPrivateProfileStringA("Config", "Idioma", "", idioma, 16, RutaIni().c_str());
    if (strcmp(idioma, "es") == 0 || strcmp(idioma, "en") == 0 ||
        strcmp(idioma, "fr") == 0 || strcmp(idioma, "de") == 0 ||
        strcmp(idioma, "ar") == 0 || strcmp(idioma, "zh") == 0 ||
        strcmp(idioma, "pt") == 0 || strcmp(idioma, "system") == 0)
        g_idioma = idioma;
    else
        g_idioma = "system";
    g_T = TextosParaIdioma(IdiomaEfectivo(g_idioma));
    char tema[16] = {0};
    GetPrivateProfileStringA("Config", "Tema", "", tema, 16, RutaIni().c_str());
    if (strcmp(tema, "light") == 0 || strcmp(tema, "dark") == 0)
        g_tema = tema;
    else
        g_tema = "system";
    char rutaDep[MAX_PATH] = {0};
    GetPrivateProfileStringA("Config", "YtDlp", "", rutaDep, MAX_PATH, RutaIni().c_str());
    g_rutaYtDlp = rutaDep;
    rutaDep[0] = 0;
    GetPrivateProfileStringA("Config", "Ffmpeg", "", rutaDep, MAX_PATH, RutaIni().c_str());
    g_rutaFfmpeg = rutaDep;
}

static void GuardarConfig() {
    WritePrivateProfileStringA("Config", "Carpeta", g_carpeta.c_str(), RutaIni().c_str());
    WritePrivateProfileStringA("Config", "Calidad", std::to_string(g_calidad).c_str(), RutaIni().c_str());
    WritePrivateProfileStringA("Config", "Idioma", g_idioma.c_str(), RutaIni().c_str());
    WritePrivateProfileStringA("Config", "Tema", g_tema.c_str(), RutaIni().c_str());
    WritePrivateProfileStringA("Config", "YtDlp", g_rutaYtDlp.c_str(), RutaIni().c_str());
    WritePrivateProfileStringA("Config", "Ffmpeg", g_rutaFfmpeg.c_str(), RutaIni().c_str());
}

// Crea la carpeta (y las carpetas padre si hacen falta).
static void CrearCarpetaSiFalta(const std::string& carpeta) {
    SHCreateDirectoryExA(nullptr, carpeta.c_str(), nullptr);
}

// Borra una carpeta con todo su contenido.
static void BorrarCarpetaRecursiva(const std::string& carpeta) {
    std::string patron = carpeta + "\\*";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(patron.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
            std::string ruta = carpeta + "\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                BorrarCarpetaRecursiva(ruta);
            else
                DeleteFileA(ruta.c_str());
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(carpeta.c_str());
}

// Quita espacios al principio y al final.
static std::string Recortar(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && isspace((unsigned char)s[a])) a++;
    size_t b = s.size();
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

// Divide un texto en palabras separadas por espacios (para pegar
// varios enlaces a la vez en el cuadro de enlace).
static std::vector<std::string> DividirEnlaces(const std::string& s) {
    std::vector<std::string> v;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && isspace((unsigned char)s[i])) i++;
        size_t j = i;
        while (j < s.size() && !isspace((unsigned char)s[j])) j++;
        if (j > i) v.push_back(s.substr(i, j - i));
        i = j;
    }
    return v;
}

// Al pegar en el cuadro de enlace, los saltos de línea se convierten
// en espacios: así varios enlaces pegados uno por línea funcionan igual
// que separados por espacios. El cuadro es de una sola línea y si no
// se perderían todos menos el primero.
static LRESULT CALLBACK SubclaseEditUrl(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                        UINT_PTR, DWORD_PTR) {
    if (msg == WM_PASTE) {
        std::string texto;
        if (OpenClipboard(hWnd)) {
            HANDLE h = GetClipboardData(CF_UNICODETEXT);
            if (h) {
                wchar_t* w = (wchar_t*)GlobalLock(h);
                if (w) {
                    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
                    if (n > 0) {
                        std::string u((size_t)n, '\0');
                        WideCharToMultiByte(CP_UTF8, 0, w, -1, &u[0], n, nullptr, nullptr);
                        if (!u.empty() && u.back() == '\0') u.pop_back();
                        texto = u;
                    }
                    GlobalUnlock(h);
                }
            } else {
                h = GetClipboardData(CF_TEXT);
                if (h) {
                    char* a = (char*)GlobalLock(h);
                    if (a) { texto = a; GlobalUnlock(h); }
                }
            }
            CloseClipboard();
        }
        if (!texto.empty()) {
            std::string limpio;
            bool enEspacio = true;  // quita espacios del principio
            for (char c : texto) {
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                    if (!enEspacio) { limpio += ' '; enEspacio = true; }
                } else {
                    limpio += c;
                    enEspacio = false;
                }
            }
            if (!limpio.empty() && limpio.back() == ' ') limpio.pop_back();
            if (!limpio.empty())
                SendMessageA(hWnd, EM_REPLACESEL, TRUE, (LPARAM)limpio.c_str());
        }
        return 0;
    }
    return DefSubclassProc(hWnd, msg, wParam, lParam);
}

// ¿Qué tipo de descarga es este enlace? Una lista lleva "list=",
// un canal lleva /@, /channel/, /user/ o /c/; lo demás es un video suelto.
static TipoDescarga TipoDeEnlace(const std::string& url) {
    std::string baja = url;
    for (char& c : baja) c = (char)tolower((unsigned char)c);
    if (baja.find("list=") != std::string::npos) return T_LISTA;
    if (baja.find("/@") != std::string::npos || baja.find("/channel/") != std::string::npos ||
        baja.find("/user/") != std::string::npos || baja.find("/c/") != std::string::npos)
        return T_CANAL;
    return T_VIDEO;
}

// Saca el identificador del video de un enlace de YouTube
// (watch?v=..., youtu.be/..., /shorts/..., /live/..., /embed/...).
// Es el último recurso para decir qué video se está bajando cuando
// no se conoce su título.
static std::string ExtraerIdVideo(const std::string& url) {
    const char* marcas[] = { "v=", "youtu.be/", "/shorts/", "/live/", "/embed/", "/v/" };
    for (const char* m : marcas) {
        size_t p = url.find(m);
        if (p == std::string::npos) continue;
        size_t a = p + strlen(m);
        size_t b = a;
        while (b < url.size() && url[b] != '&' && url[b] != '?' && url[b] != '#' && url[b] != '/') b++;
        if (b > a) return url.substr(a, b - a);
    }
    return "";
}

// Saca el título de una ruta de archivo: nombre sin carpeta ni extensión.
static std::string TituloDeRuta(const std::string& ruta) {
    size_t p = ruta.find_last_of("\\/");
    std::string base = p == std::string::npos ? ruta : ruta.substr(p + 1);
    size_t q = base.find_last_of('.');
    if (q != std::string::npos) base = base.substr(0, q);
    return base;
}

// Envía un aviso de progreso a la ventana principal (copia el texto).
static void PostProgreso(int porcentaje, const std::string& texto) {
    if (!g_hMain) return;
    char* copia = _strdup(texto.c_str());
    PostMessageA(g_hMain, WM_APP_PROGRESO, (WPARAM)porcentaje, (LPARAM)copia);
}

// Envía el aviso de fin del trabajo a la ventana principal.
static void PostFin(bool exito, const std::string& texto) {
    if (!g_hMain) return;
    char* copia = _strdup(texto.c_str());
    PostMessageA(g_hMain, WM_APP_FIN, (WPARAM)(exito ? 1 : 0), (LPARAM)copia);
}

// Convierte texto UTF-8 a UTF-16 para mostrarlo con las funciones W
// de Windows. Así los textos en francés, alemán, árabe y chino se ven
// bien en cualquier Windows, incluido Windows 7.
static std::wstring Utf8AWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}

// Pone el título de la ventana principal: solo "Downyt" cuando no hay
// nada en curso, y "Downyt - <texto> - <porcentaje>%" mientras descarga.
// El progreso solo se ve en el título. El 0% no se muestra: al empezar
// no dice nada del video todavía.
static void ActualizarTitulo(int porcentaje, const std::string& texto = "") {
    if (!g_hMain) return;
    std::string t = "Downyt";
    if (!texto.empty()) {
        t += " - " + texto;
        if (porcentaje > 0) {
            char buf[16];
            snprintf(buf, sizeof(buf), " - %d%%", porcentaje);
            t += buf;
        }
    }
    SetWindowTextW(g_hMain, Utf8AWide(t).c_str());
}

// ---------------------------------------------------------------------------
// Descarga de archivos con progreso (para yt-dlp y ffmpeg)
// ---------------------------------------------------------------------------

// Recibe los avisos de progreso de URLDownloadToFile y los reenvía a la ventana.
class CallbackDescarga : public IBindStatusCallback {
    LONG ref = 1;
    std::string etiqueta;
public:
    explicit CallbackDescarga(const std::string& e) : etiqueta(e) {}

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (riid == IID_IUnknown || riid == IID_IBindStatusCallback) {
            *ppv = static_cast<IBindStatusCallback*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOTIMPL;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&ref); }
    STDMETHODIMP_(ULONG) Release() override {
        LONG r = InterlockedDecrement(&ref);
        if (r == 0) delete this;
        return r;
    }
    STDMETHODIMP OnStartBinding(DWORD, IBinding*) override { return S_OK; }
    STDMETHODIMP GetPriority(LONG*) override { return E_NOTIMPL; }
    STDMETHODIMP OnLowResource(DWORD) override { return S_OK; }
    STDMETHODIMP OnProgress(ULONG ulProgress, ULONG ulProgressMax, ULONG, LPCWSTR) override {
        if (g_cancelar) return E_ABORT;
        if (ulProgressMax > 0) {
            int pct = (int)((ulProgress * 100) / ulProgressMax);
            // Solo la etiqueta: el porcentaje lo añade el título una vez.
            PostProgreso(pct, etiqueta);
        }
        return S_OK;
    }
    STDMETHODIMP OnStopBinding(HRESULT, LPCWSTR) override { return S_OK; }
    STDMETHODIMP GetBindInfo(DWORD*, BINDINFO*) override { return E_NOTIMPL; }
    STDMETHODIMP OnDataAvailable(DWORD, DWORD, FORMATETC*, STGMEDIUM*) override { return S_OK; }
    STDMETHODIMP OnObjectAvailable(REFIID, IUnknown*) override { return S_OK; }
};

// Descarga un archivo de internet. Devuelve true si se descargó bien.
static bool DescargarArchivo(const char* url, const std::string& destino, const std::string& etiqueta) {
    CallbackDescarga* cb = new CallbackDescarga(etiqueta);
    HRESULT hr = URLDownloadToFileA(nullptr, url, destino.c_str(), 0, cb);
    cb->Release();
    return SUCCEEDED(hr) && ExisteArchivo(destino);
}

// Ejecuta un comando sin mostrar ventana y espera a que termine.
// Devuelve el código de salida, o -1 si no se pudo ejecutar.
static int EjecutarOculto(const std::string& comando) {
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    char* cmd = _strdup(comando.c_str());
    BOOL ok = CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    free(cmd);
    if (!ok) return -1;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD codigo = 0;
    GetExitCodeProcess(pi.hProcess, &codigo);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return (int)codigo;
}

// ¿El ejecutable existe, no está vacío y responde a su argumento de
// versión? Devuelve 0 = bien, 1 = falta, 2 = roto. Así, si yt-dlp o
// ffmpeg se estropean (archivo vacío o que no arranca), el programa
// ofrece descargarlos de nuevo en vez de fallar sin más.
static int EstadoDependencia(const std::string& ruta, const std::string& argVersion) {
    if (!ExisteArchivo(ruta)) return 1;
    WIN32_FILE_ATTRIBUTE_DATA fd;
    if (!GetFileAttributesExA(ruta.c_str(), GetFileExInfoStandard, &fd)) return 1;
    ULARGE_INTEGER tam;
    tam.LowPart = fd.nFileSizeLow;
    tam.HighPart = fd.nFileSizeHigh;
    if (tam.QuadPart == 0) return 2;
    std::string comando = "\"" + ruta + "\" " + argVersion;
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    char* cmd = _strdup(comando.c_str());
    BOOL ok = CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    free(cmd);
    if (!ok) return 2;
    DWORD espera = WaitForSingleObject(pi.hProcess, 20000);
    DWORD codigo = 1;
    if (espera == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
    } else {
        GetExitCodeProcess(pi.hProcess, &codigo);
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return codigo == 0 ? 0 : 2;
}

// Descarga ffmpeg (zip de gyan.dev), extrae ffmpeg.exe junto a este .exe y limpia.
static bool DescargarFfmpeg(const std::string& exeDir) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    std::string carpetaTmp = std::string(tmp) + "ffmpeg_descarga";
    std::string zip = std::string(tmp) + "ffmpeg-release-essentials.zip";
    std::string destino = RutaFfmpeg();

    BorrarCarpetaRecursiva(carpetaTmp);
    DeleteFileA(zip.c_str());

    PostProgreso(-1, g_T->descargandoFfmpeg);
    if (!DescargarArchivo(URL_FFMPEG_ZIP, zip, g_T->descargandoFfmpeg)) {
        DeleteFileA(zip.c_str());
        return false;
    }
    if (g_cancelar) { DeleteFileA(zip.c_str()); return false; }

    PostProgreso(-1, g_T->extrayendoFfmpeg);
    // Expand-Archive extrae el zip; luego se busca ffmpeg.exe dentro y se copia.
    std::string ps =
        "powershell -NoProfile -ExecutionPolicy Bypass -Command \""
        "Expand-Archive -LiteralPath '" + zip + "' -DestinationPath '" + carpetaTmp + "' -Force; "
        "$f = Get-ChildItem -Path '" + carpetaTmp + "' -Recurse -Filter ffmpeg.exe | Select-Object -First 1; "
        "if ($f) { Copy-Item $f.FullName -Destination '" + destino + "' -Force }\"";
    EjecutarOculto(ps);

    bool ok = ExisteArchivo(destino);
    DeleteFileA(zip.c_str());
    BorrarCarpetaRecursiva(carpetaTmp);
    return ok;
}

// ---------------------------------------------------------------------------
// Ejecución de yt-dlp y lectura de su progreso
// ---------------------------------------------------------------------------

// Extrae el porcentaje de una línea como "[download]  45.2% of 3.45MiB".
// Devuelve -1 si no hay porcentaje.
static int ExtraerPorcentaje(const std::string& linea) {
    size_t p = linea.find('%');
    if (p == std::string::npos) return -1;
    size_t inicio = p;
    while (inicio > 0 && (isdigit((unsigned char)linea[inicio - 1]) || linea[inicio - 1] == '.'))
        inicio--;
    if (inicio == p) return -1;
    try {
        return (int)std::stod(linea.substr(inicio, p - inicio));
    } catch (...) {
        return -1;
    }
}

// Extrae el tamaño total de una línea como "[download]  45.2% of 3.45MiB".
// Devuelve -1 si no se sabe ("Unknown" o sin "of").
static long long ExtraerTamanoTotal(const std::string& linea) {
    size_t p = linea.find(" of ");
    if (p == std::string::npos) return -1;
    size_t a = p + 4;
    while (a < linea.size() && linea[a] == ' ') a++;
    if (a < linea.size() && linea[a] == '~') {
        a++;
        while (a < linea.size() && linea[a] == ' ') a++;
    }
    size_t b = a;
    while (b < linea.size() && (isdigit((unsigned char)linea[b]) || linea[b] == '.')) b++;
    if (b == a) return -1;
    double num = 0;
    try { num = std::stod(linea.substr(a, b - a)); } catch (...) { return -1; }
    std::string u = linea.substr(b);
    double mult = -1;
    if (u.rfind("KiB", 0) == 0) mult = 1024.0;
    else if (u.rfind("MiB", 0) == 0) mult = 1024.0 * 1024.0;
    else if (u.rfind("GiB", 0) == 0) mult = 1024.0 * 1024.0 * 1024.0;
    else if (u.rfind("KB", 0) == 0) mult = 1000.0;
    else if (u.rfind("MB", 0) == 0) mult = 1000.0 * 1000.0;
    else if (u.rfind("GB", 0) == 0) mult = 1000.0 * 1000.0 * 1000.0;
    else if (u.rfind("B", 0) == 0) mult = 1.0;
    if (mult < 0) return -1;
    return (long long)(num * mult);
}

// Extrae los números de "Downloading item X of Y". Devuelve true si los encontró.
static bool ExtraerElemento(const std::string& linea, int& x, int& y) {
    const char* marca = "Downloading item ";
    size_t p = linea.find(marca);
    if (p == std::string::npos) return false;
    size_t a = p + strlen(marca);
    size_t b = a;
    while (b < linea.size() && isdigit((unsigned char)linea[b])) b++;
    if (b == a) return false;
    size_t c = linea.find(" of ", b);
    if (c == std::string::npos) return false;
    size_t d = c + 4;
    size_t e = d;
    while (e < linea.size() && isdigit((unsigned char)linea[e])) e++;
    if (e == d) return false;
    try {
        x = std::stoi(linea.substr(a, b - a));
        y = std::stoi(linea.substr(d, e - d));
        return true;
    } catch (...) {
        return false;
    }
}

// ¿Esta línea es una ruta absoluta a un MP3? Es lo que imprime
// --print after_move:filepath: la ruta final, sin ningún prefijo.
static bool EsRutaMp3(const std::string& linea) {
    if (linea.empty() || linea[0] == '[') return false;
    if (linea.size() <= 4) return false;
    std::string baja = linea;
    for (char& c : baja) c = (char)tolower((unsigned char)c);
    if (baja.compare(baja.size() - 4, 4, ".mp3") != 0) return false;
    return linea.find(":\\") != std::string::npos ||
           linea.find(":/") != std::string::npos;
}

// Construye el texto de progreso a partir de lo que se sabe de la
// descarga actual: qué tipo es (video, lista, canal), su nombre y en
// qué número va. El nombre de la canción no se muestra, y nunca se
// antepone "varios videos": cada enlace dice qué es por su nombre.
static std::string ConstruirEstado() {
    char buf[1024];
    std::string base;
    if (g_tipoActual == T_LISTA) {
        if (g_itemY > 0 && g_itemX > 0) {
            if (!g_nombreLista.empty())
                snprintf(buf, sizeof(buf), g_T->fmtLista, g_nombreLista.c_str(),
                         g_itemX, g_itemY);
            else
                snprintf(buf, sizeof(buf), g_T->fmtListaSinNombre,
                         g_itemX, g_itemY);
            base = buf;
        } else if (!g_nombreLista.empty()) {
            base = g_T->descargandoLista;
            base += " " + g_nombreLista;
        } else {
            base = g_T->leyendoLista;
        }
    } else if (g_tipoActual == T_CANAL) {
        if (g_itemY > 0 && g_itemX > 0) {
            if (!g_nombreLista.empty())
                snprintf(buf, sizeof(buf), g_T->fmtCanal, g_nombreLista.c_str(),
                         g_itemX, g_itemY);
            else
                snprintf(buf, sizeof(buf), g_T->fmtCanalSinNombre,
                         g_itemX, g_itemY);
            base = buf;
        } else if (!g_nombreLista.empty()) {
            base = g_T->descargandoLista;
            base += " " + g_nombreLista;
        } else {
            base = g_T->leyendoLista;
        }
    } else {
        if (!g_tituloCancion.empty())
            snprintf(buf, sizeof(buf), g_T->fmtVideo, g_tituloCancion.c_str());
        else if (!g_idVideo.empty())
            snprintf(buf, sizeof(buf), g_T->fmtVideo, g_idVideo.c_str());
        else
            snprintf(buf, sizeof(buf), "%s", g_T->fmtDescargando);
        base = buf;
    }
    return base;
}

// Interpreta una línea de salida de yt-dlp y actualiza el progreso.
static void ProcesarLineaYtDlp(const std::string& linea) {
    if (EsRutaMp3(linea)) {
        // Ruta final del MP3 que yt-dlp acaba de escribir.
        g_archivoDescargado = linea;
        g_tituloCancion = TituloDeRuta(linea);
        size_t p = linea.find_last_of("\\/");
        if (p != std::string::npos) g_carpetaDescarga = linea.substr(0, p);
        PostProgreso(-1, ConstruirEstado());
        return;
    }
    if (linea.rfind("[download] Downloading item", 0) == 0) {
        g_multi = true;  // lista de reproducción o canal: varios archivos
        int x = 0, y = 0;
        if (ExtraerElemento(linea, x, y)) {
            g_itemX = x;
            g_itemY = y;
            g_tituloCancion.clear();  // la canción nueva aún no se sabe
            g_idVideo.clear();
            g_pctActual = -1;  // el video nuevo empieza desde cero: el
                               // hilo de progreso puede publicar otra vez
            g_totalBytes = -1;
            PostProgreso(-2, ConstruirEstado());
        } else {
            PostProgreso(-2, g_T->descargandoLista);
        }
        return;
    }
    if (linea.rfind("[download] Downloading playlist", 0) == 0) {
        g_multi = true;  // lista de reproducción o canal: varios archivos
        size_t ini = linea.find("Downloading playlist: ");
        if (ini != std::string::npos) {
            std::string nombre = Recortar(linea.substr(ini + strlen("Downloading playlist: ")));
            if (!nombre.empty()) g_nombreLista = nombre;
        }
        PostProgreso(-1, ConstruirEstado());
        return;
    }
    if (linea.rfind("[download] Destination: ", 0) == 0) {
        // Empieza a bajar un archivo: su nombre es el título de la canción.
        size_t ini = linea.find("Destination: ");
        if (ini != std::string::npos) {
            std::string ruta = Recortar(linea.substr(ini + strlen("Destination: ")));
            if (!ruta.empty()) {
                g_tituloCancion = TituloDeRuta(ruta);
                size_t p = ruta.find_last_of("\\/");
                if (p != std::string::npos) g_carpetaDescarga = ruta.substr(0, p);
            }
        }
        PostProgreso(-1, ConstruirEstado());
        return;
    }
    if (linea.rfind("[ExtractAudio] Destination: ", 0) == 0 ||
        linea.rfind("[ffmpeg] Destination: ", 0) == 0) {
        // Ruta del MP3 final (respaldo si no llega la línea de --print).
        size_t ini = linea.find("Destination: ");
        if (ini != std::string::npos) {
            std::string ruta = Recortar(linea.substr(ini + strlen("Destination: ")));
            if (!ruta.empty()) {
                g_archivoDescargado = ruta;
                g_tituloCancion = TituloDeRuta(ruta);
                size_t p = ruta.find_last_of("\\/");
                if (p != std::string::npos) g_carpetaDescarga = ruta.substr(0, p);
            }
        }
        PostProgreso(-1, ConstruirEstado());
        return;
    }
    if (linea.rfind("[download]", 0) == 0) {
        int pct = ExtraerPorcentaje(linea);
        long long tot = ExtraerTamanoTotal(linea);
        if (tot > 0) g_totalBytes = tot;
        if (pct >= 0) {
            g_pctActual = pct;
            PostProgreso(pct, ConstruirEstado());
        }
        return;
    }
    if (linea.rfind("[ExtractAudio]", 0) == 0) {
        PostProgreso(100, g_T->convirtiendo);
        return;
    }
    if (linea.rfind("[youtube:", 0) == 0) {
        // Extrayendo una lista o un canal ("[youtube:tab]..."): el
        // estado muestra que está leyendo la lista, no el enlace.
        PostProgreso(-1, ConstruirEstado());
        return;
    }
    if (linea.rfind("[youtube]", 0) == 0) {
        PostProgreso(-1, g_T->leyendoEnlace);
        return;
    }
}

// Busca el MP3 de la descarga en la carpeta de descargas: el más
// reciente escrito desde que empezó la descarga; si no hay ninguno,
// el MP3 más reciente de la carpeta. Es el último recurso para que
// "Abrir archivo" aparezca siempre en un video suelto.
static void AsegurarArchivoFinal() {
    if (g_multi) return;
    if (!g_archivoDescargado.empty() && ExisteArchivo(g_archivoDescargado)) return;
    ULARGE_INTEGER inicio;
    inicio.LowPart = g_inicioDescarga.dwLowDateTime;
    inicio.HighPart = g_inicioDescarga.dwHighDateTime;
    ULARGE_INTEGER limite = inicio;
    limite.QuadPart -= 20000000ULL;  // 2 segundos de margen hacia atrás
    std::string patron = g_carpeta + "\\*.mp3";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(patron.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string mejorReciente, mejorCualquiera;
    ULARGE_INTEGER tReciente = {0}, tCualquiera = {0};
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        ULARGE_INTEGER t;
        t.LowPart = fd.ftLastWriteTime.dwLowDateTime;
        t.HighPart = fd.ftLastWriteTime.dwHighDateTime;
        std::string ruta = g_carpeta + "\\" + fd.cFileName;
        if (t.QuadPart > tCualquiera.QuadPart) {
            tCualquiera = t;
            mejorCualquiera = ruta;
        }
        if (t.QuadPart >= limite.QuadPart && t.QuadPart > tReciente.QuadPart) {
            tReciente = t;
            mejorReciente = ruta;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (!mejorReciente.empty()) g_archivoDescargado = mejorReciente;
    else if (!mejorCualquiera.empty()) g_archivoDescargado = mejorCualquiera;
}

// Ejecuta yt-dlp solo para leer información, sin descargar nada, y
// devuelve las líneas de su salida. Se lee hasta que el proceso
// termina, así que da igual si su salida llega en directo o en bloque.
static bool CapturarYtDlp(const std::string& args, std::vector<std::string>& lineas) {
    std::string ytDlp = RutaYtDlp();
    std::string comando = "\"" + ytDlp + "\" " + args;
    SECURITY_ATTRIBUTES sa = {0};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hLeer = nullptr, hEscribir = nullptr;
    if (!CreatePipe(&hLeer, &hEscribir, &sa, 0)) return false;
    SetHandleInformation(hLeer, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hEscribir;
    si.hStdError = hEscribir;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    SetEnvironmentVariableA("PYTHONUNBUFFERED", "1");
    char* cmd = _strdup(comando.c_str());
    BOOL ok = CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    free(cmd);
    CloseHandle(hEscribir);
    if (!ok) { CloseHandle(hLeer); return false; }
    std::string resto;
    char buf[4096];
    DWORD leidos = 0;
    while (ReadFile(hLeer, buf, sizeof(buf) - 1, &leidos, nullptr) && leidos > 0) {
        buf[leidos] = '\0';
        for (DWORD i = 0; i < leidos; i++) if (buf[i] == '\r') buf[i] = '\n';
        resto += buf;
        size_t p;
        while ((p = resto.find('\n')) != std::string::npos) {
            std::string linea = Recortar(resto.substr(0, p));
            resto.erase(0, p + 1);
            if (!linea.empty()) lineas.push_back(linea);
        }
    }
    if (!resto.empty()) {
        std::string linea = Recortar(resto);
        if (!linea.empty()) lineas.push_back(linea);
    }
    CloseHandle(hLeer);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD codigo = 1;
    GetExitCodeProcess(pi.hProcess, &codigo);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return codigo == 0;
}

// Lee el título y el tamaño aproximado de cada video de un enlace,
// sin descargar nada. Si falla (enlace no válido, sin internet), la
// lista queda vacía y la descarga sigue con el estado de antes.
static std::vector<InfoVideo> ObtenerInfo(const std::string& url) {
    std::vector<InfoVideo> info;
    std::vector<std::string> lineas;
    std::string args = "--no-warnings --skip-download --yes-playlist"
        " -f bestaudio"
        " --print \"DOWNYT_INFO\t%(title)s\t%(filesize_approx)s\""
        " \"" + url + "\"";
    if (!CapturarYtDlp(args, lineas)) return info;
    const std::string marca = "DOWNYT_INFO\t";
    for (const std::string& l : lineas) {
        if (l.rfind(marca, 0) != 0) continue;
        std::string resto = l.substr(marca.size());
        // El tamaño es el último campo; el título es todo lo demás
        // (así no importa si el título trae un tabulador).
        size_t sep = resto.rfind('\t');
        if (sep == std::string::npos) continue;
        InfoVideo v;
        v.titulo = resto.substr(0, sep);
        std::string tam = resto.substr(sep + 1);
        v.tamano = -1;
        if (tam != "NA") {
            try { v.tamano = std::stoll(tam); } catch (...) { v.tamano = -1; }
        }
        if (!v.titulo.empty()) info.push_back(v);
    }
    return info;
}

// Ejecuta yt-dlp para descargar el audio y convertirlo a MP3.
// Devuelve true si yt-dlp terminó sin errores.
static bool EjecutarYtDlp(const std::string& url) {
    std::string exeDir = CarpetaExe();
    std::string ytDlp = RutaYtDlp();

    // Estado de este enlace: tipo, nombre, canción, elemento y carpeta.
    g_tipoActual = TipoDeEnlace(url);
    g_nombreLista.clear();
    g_tituloCancion.clear();
    g_itemX = 0;
    g_itemY = 0;
    g_pctActual = -1;
    g_totalBytes = -1;
    g_carpetaDescarga = g_carpeta;
    g_infoVideos.clear();
    // Lee los títulos y tamaños antes de bajar (sin descargar nada):
    // así el estado ya sabe la canción y el total, y el hilo de
    // progreso puede calcular el porcentaje mirando el archivo .part
    // aunque la salida de yt-dlp llegue tarde.
    g_infoVideos = ObtenerInfo(url);
    if (!g_infoVideos.empty()) {
        g_tituloCancion = g_infoVideos[0].titulo;
        g_itemY = (int)g_infoVideos.size();
        if (g_tipoActual == T_VIDEO)
            PostProgreso(-1, ConstruirEstado());
    }
    // Plantilla de salida: las listas y los canales se guardan en una
    // subcarpeta con su nombre dentro de la carpeta de descargas; los
    // videos sueltos van directos a la carpeta de descargas.
    std::string plantilla;
    if (g_tipoActual == T_LISTA)
        plantilla = g_carpeta + "\\%(playlist_title)s\\%(title)s.%(ext)s";
    else if (g_tipoActual == T_CANAL)
        plantilla = g_carpeta + "\\%(uploader)s\\%(title)s.%(ext)s";
    else
        plantilla = g_carpeta + "\\%(title)s.%(ext)s";

    std::string comando = "\"" + ytDlp + "\""
        " --newline --progress --no-warnings"
        " --extract-audio --audio-format mp3"
        " --audio-quality " + std::to_string(g_calidad) +
        " --yes-playlist --concurrent-fragments 4"
        " --print after_move:filepath"
        " --ffmpeg-location \"" + CarpetaDe(RutaFfmpeg()) + "\""
        " -o \"" + plantilla + "\""
        " \"" + url + "\"";

    // Tubería para leer la salida de yt-dlp sin mostrar consola.
    SECURITY_ATTRIBUTES sa = {0};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hLeer = nullptr, hEscribir = nullptr;
    if (!CreatePipe(&hLeer, &hEscribir, &sa, 0)) return false;
    SetHandleInformation(hLeer, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hEscribir;
    si.hStdError = hEscribir;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    // yt-dlp es un programa de Python y, cuando su salida va a una
    // tubería en vez de a una consola, Python guarda la salida en un
    // búfer y solo la suelta a ratos: en un video suelto no llegaba
    // nada hasta que terminaba, así que el estado se quedaba en
    // "Empezando la descarga..." y el porcentaje en 0%. Con
    // PYTHONUNBUFFERED=1 (que hereda el proceso hijo) cada línea
    // llega en directo.
    SetEnvironmentVariableA("PYTHONUNBUFFERED", "1");
    char* cmd = _strdup(comando.c_str());
    BOOL ok = CreateProcessA(nullptr, cmd, nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    free(cmd);
    CloseHandle(hEscribir);
    if (!ok) {
        CloseHandle(hLeer);
        return false;
    }
    g_hHijo = pi.hProcess;

    // Lee la salida línea a línea mientras yt-dlp trabaja.
    std::string resto;
    char buf[4096];
    DWORD leidos = 0;
    std::string ultimoError;
    while (ReadFile(hLeer, buf, sizeof(buf) - 1, &leidos, nullptr) && leidos > 0) {
        buf[leidos] = '\0';
        // yt-dlp también separa sus líneas de progreso con '\r':
        // se tratan como saltos de línea para procesarlas en directo.
        for (DWORD i = 0; i < leidos; i++) if (buf[i] == '\r') buf[i] = '\n';
        resto += buf;
        size_t p;
        while ((p = resto.find('\n')) != std::string::npos) {
            std::string linea = Recortar(resto.substr(0, p));
            resto.erase(0, p + 1);
            if (linea.empty()) continue;
            if (linea.rfind("[ERROR]", 0) == 0) ultimoError = linea;
            ProcesarLineaYtDlp(linea);
            if (g_cancelar) break;
        }
        // Si lo que queda sin terminar ya es una línea de progreso
        // ("[download] 45.2%..."), se procesa en directo sin esperar
        // al salto de línea, para que el porcentaje se mueva ya.
        if (!g_cancelar && resto.find("[download]") != std::string::npos &&
            resto.find('%') != std::string::npos) {
            ProcesarLineaYtDlp(Recortar(resto));
        }
        if (g_cancelar) break;
    }
    // Procesa lo que quedó sin salto de línea.
    if (!resto.empty()) {
        std::string linea = Recortar(resto);
        if (!linea.empty()) {
            if (linea.rfind("[ERROR]", 0) == 0) ultimoError = linea;
            ProcesarLineaYtDlp(linea);
        }
    }
    CloseHandle(hLeer);

    if (g_cancelar) {
        if (g_hHijo) TerminateProcess(g_hHijo, 1);
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD codigo = 1;
    GetExitCodeProcess(pi.hProcess, &codigo);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    g_hHijo = nullptr;

    if (g_cancelar) return false;
    if (codigo != 0 && !ultimoError.empty()) {
        PostProgreso(-1, ultimoError);
        return false;
    }
    return codigo == 0;
}

// ---------------------------------------------------------------------------
// Hilo de trabajo: descarga dependencias si faltan y luego convierte
// ---------------------------------------------------------------------------

struct DatosTrabajo {
    std::vector<std::string> enlaces;  // cola: uno o varios enlaces
    bool descargarYtDlp = false;
    bool descargarFfmpeg = false;
};

// ---------------------------------------------------------------------------
// Hilo de progreso por archivo: vigila el .part que está bajando yt-dlp
// ---------------------------------------------------------------------------

// La carpeta de descargas y cada subcarpeta directa (donde bajan las
// listas y los canales).
static std::vector<std::string> CarpetasDescarga() {
    std::vector<std::string> carpetas;
    carpetas.push_back(g_carpeta);
    std::string patron = g_carpeta + "\\*";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(patron.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                strcmp(fd.cFileName, ".") != 0 && strcmp(fd.cFileName, "..") != 0)
                carpetas.push_back(g_carpeta + "\\" + fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return carpetas;
}

// Devuelve el archivo .part más reciente (el que se está bajando
// ahora) y su tamaño, y la carpeta donde está, para sacar de ahí el
// nombre de la lista o del canal.
static bool ParteActual(std::string& ruta, unsigned long long& tam, std::string& carpeta) {
    ULARGE_INTEGER mejor = {0};
    bool hay = false;
    for (const std::string& c : CarpetasDescarga()) {
        std::string patron = c + "\\*.part";
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(patron.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            ULARGE_INTEGER t;
            t.LowPart = fd.ftLastWriteTime.dwLowDateTime;
            t.HighPart = fd.ftLastWriteTime.dwHighDateTime;
            if (!hay || t.QuadPart > mejor.QuadPart) {
                mejor = t;
                ruta = c + "\\" + fd.cFileName;
                carpeta = c;
                ULARGE_INTEGER s;
                s.LowPart = fd.nFileSizeLow;
                s.HighPart = fd.nFileSizeHigh;
                tam = s.QuadPart;
                hay = true;
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return hay;
}

// Cuenta los MP3 de la carpeta de descargas (y sus subcarpetas
// directas) modificados desde un momento dado: son los videos de
// este enlace que ya terminaron de bajar y convertir.
static int ContarMp3Desde(const FILETIME& desde) {
    ULARGE_INTEGER limite;
    limite.LowPart = desde.dwLowDateTime;
    limite.HighPart = desde.dwHighDateTime;
    int n = 0;
    for (const std::string& c : CarpetasDescarga()) {
        std::string patron = c + "\\*.mp3";
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(patron.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            ULARGE_INTEGER t;
            t.LowPart = fd.ftLastWriteTime.dwLowDateTime;
            t.HighPart = fd.ftLastWriteTime.dwHighDateTime;
            if (t.QuadPart >= limite.QuadPart) n++;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return n;
}

// Publica el progreso real aunque la salida de yt-dlp llegue tarde:
// cada 100 ms mira el tamaño del archivo .part que está bajando y lo
// compara con el tamaño total leído antes de bajar. Solo publica si
// el porcentaje sube, para no pelearse con el lector de la salida
// de yt-dlp cuando esa sí llega en directo. Cuando el .part
// desaparece y el MP3 aún no está, es que ffmpeg está convirtiendo.
static DWORD WINAPI HiloPoller(LPVOID) {
    int ultimoEnlace = -1;
    int ultimoIdx = -1;
    bool vioPart = false;
    while (g_pollerActivo && !g_cancelar) {
        if (g_enDescarga && (!g_infoVideos.empty() || g_totalBytes > 0)) {
            int idx = 0;
            if (!g_infoVideos.empty()) {
                idx = ContarMp3Desde(g_inicioEnlace); // video en curso (0 = primero)
                if (idx < 0) idx = 0;
                if (idx >= (int)g_infoVideos.size()) idx = (int)g_infoVideos.size() - 1;
            }
            if (g_enlaceActual != ultimoEnlace || idx != ultimoIdx) {
                ultimoEnlace = g_enlaceActual;
                ultimoIdx = idx;
                vioPart = false;
            }
            std::string rutaPart, carpetaPart;
            unsigned long long tamPart = 0;
            if (ParteActual(rutaPart, tamPart, carpetaPart)) {
                vioPart = true;
                if (g_nombreLista.empty() && carpetaPart != g_carpeta) {
                    size_t p = carpetaPart.find_last_of("\\/");
                    if (p != std::string::npos && p + 1 < carpetaPart.size())
                        g_nombreLista = carpetaPart.substr(p + 1);
                }
                long long total = -1;
                if (!g_infoVideos.empty()) {
                    g_itemX = idx + 1;
                    if (g_itemY <= 0) g_itemY = (int)g_infoVideos.size();
                    g_tituloCancion = g_infoVideos[idx].titulo;
                    total = g_infoVideos[idx].tamano;
                }
                if (total <= 0) total = g_totalBytes;
                if (total > 0) {
                    int pct = (int)(tamPart * 100ULL / (unsigned long long)total);
                    if (pct > 100) pct = 100;
                    if (pct > g_pctActual) {
                        g_pctActual = pct;
                        PostProgreso(pct, ConstruirEstado());
                    }
                }
            } else if (vioPart && g_pctActual < 100) {
                // Ya bajó del todo y ffmpeg está convirtiendo a MP3.
                g_pctActual = 100;
                PostProgreso(100, g_T->convirtiendo);
            }
        }
        Sleep(100);
    }
    return 0;
}

static DWORD WINAPI HiloTrabajo(LPVOID param) {
    DatosTrabajo* d = (DatosTrabajo*)param;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    std::string exeDir = CarpetaExe();

    if (d->descargarYtDlp) {
        PostProgreso(-1, g_T->descargandoYtDlp);
        if (!DescargarArchivo(URL_YTDLP, RutaYtDlp(), g_T->descargandoYtDlp)) {
            PostFin(false, g_T->errorYtDlp);
            delete d; CoUninitialize();
            return 1;
        }
        PostProgreso(-1, g_T->ytDlpDescargado);
    }
    if (g_cancelar) {
        PostFin(false, g_T->cancelado);
        delete d; CoUninitialize();
        return 1;
    }
    if (d->descargarFfmpeg) {
        if (!DescargarFfmpeg(exeDir)) {
            PostFin(false, g_T->errorFfmpeg);
            delete d; CoUninitialize();
            return 1;
        }
        PostProgreso(-1, g_T->ffmpegDescargado);
    }
    if (g_cancelar) {
        PostFin(false, g_T->cancelado);
        delete d; CoUninitialize();
        return 1;
    }

    CrearCarpetaSiFalta(g_carpeta);
    GetSystemTimeAsFileTime(&g_inicioDescarga);
    g_totalEnlaces = (int)d->enlaces.size();
    g_enlaceActual = 0;
    int exitos = 0;
    // Hilo de progreso por archivo: vive mientras dure la cola.
    g_pollerActivo = true;
    g_hPoller = CreateThread(nullptr, 0, HiloPoller, nullptr, 0, nullptr);
    // Cola: se descargan los enlaces uno tras otro. Si uno falla, se
    // sigue con el siguiente; al final basta con que uno haya salido
    // bien para mostrar la pantalla de terminado.
    for (size_t i = 0; i < d->enlaces.size(); i++) {
        if (g_cancelar) break;
        g_enlaceActual = (int)i + 1;
        g_archivoDescargado.clear();
        g_multi = g_totalEnlaces > 1;
        GetSystemTimeAsFileTime(&g_inicioEnlace);
        g_infoVideos.clear();
        g_tipoActual = TipoDeEnlace(d->enlaces[i]);
        g_nombreLista.clear();
        g_tituloCancion.clear();
        g_idVideo = ExtraerIdVideo(d->enlaces[i]);
        g_itemX = 0;
        g_itemY = 0;
        PostProgreso(-2, ConstruirEstado());
        g_enDescarga = true;
        if (EjecutarYtDlp(d->enlaces[i])) exitos++;
        else if (!g_cancelar) PostProgreso(-1, g_T->errorDescarga);
        g_enDescarga = false;
        if (g_cancelar) break;
    }
    g_enDescarga = false;
    if (g_hPoller) {
        g_pollerActivo = false;
        WaitForSingleObject(g_hPoller, 3000);
        CloseHandle(g_hPoller);
        g_hPoller = nullptr;
    }
    if (g_cancelar) {
        PostFin(false, g_T->cancelado);
    } else if (exitos > 0) {
        if (g_totalEnlaces == 1 && !g_multi) {
            // Si no se capturó la ruta del MP3, se busca en la carpeta.
            AsegurarArchivoFinal();
        } else {
            g_archivoDescargado.clear();
        }
        char buf[1024];
        snprintf(buf, sizeof(buf), g_T->fmtListo,
                 (g_totalEnlaces == 1 && !g_carpetaDescarga.empty())
                     ? g_carpetaDescarga.c_str() : g_carpeta.c_str());
        PostFin(true, buf);
    } else {
        PostFin(false, g_T->errorDescarga);
    }

    delete d;
    CoUninitialize();
    return 0;
}

// ---------------------------------------------------------------------------
// Ventana de configuración
// ---------------------------------------------------------------------------

static HWND g_hCfgTxtCarpeta = nullptr;
static HWND g_hCfgEdit = nullptr;
static HWND g_hCfgTxtCalidad = nullptr;
static HWND g_hCfgTxtIdioma = nullptr;
static HWND g_hCfgTxtTema = nullptr;
static HWND g_hCfgTxtYtDlp = nullptr;
static HWND g_hCfgEditYtDlp = nullptr;
static HWND g_hCfgTxtFfmpeg = nullptr;
static HWND g_hCfgEditFfmpeg = nullptr;
static const char* CALIDADES[] = { "128", "192", "256", "320" };

static void AplicarFuente(HWND h) {
    SendMessageA(h, WM_SETFONT, (WPARAM)(g_fuente ? g_fuente : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
}

// Reconstruye las opciones del selector de tema en el idioma actual.
static void ReconstruirComboTema() {
    if (!g_hCfgComboTema) return;
    SendMessageA(g_hCfgComboTema, CB_RESETCONTENT, 0, 0);
    SendMessageW(g_hCfgComboTema, CB_ADDSTRING, 0, (LPARAM)Utf8AWide(g_T->temaSistema).c_str());
    SendMessageW(g_hCfgComboTema, CB_ADDSTRING, 0, (LPARAM)Utf8AWide(g_T->temaClaro).c_str());
    SendMessageW(g_hCfgComboTema, CB_ADDSTRING, 0, (LPARAM)Utf8AWide(g_T->temaOscuro).c_str());
    int sel = 0;
    if (g_tema == "light") sel = 1;
    else if (g_tema == "dark") sel = 2;
    SendMessageA(g_hCfgComboTema, CB_SETCURSEL, sel, 0);
}

// Aplica el idioma actual a todos los textos de la ventana principal
// y de la ventana de configuración (si está abierta).
static int IndiceIdioma(const std::string& codigo);
static bool g_reconstruyendoIdioma = false;
static void AplicarIdioma() {
    g_T = TextosParaIdioma(IdiomaEfectivo(g_idioma));
    if (g_hMain) {
        if (g_hTxtTitulo) SetWindowTextW(g_hTxtTitulo, Utf8AWide(g_T->titulo).c_str());
        SetWindowTextW(g_hTxtEnlace, Utf8AWide(g_T->etiquetaEnlace).c_str());
        SetWindowTextW(g_hBtnDescargar, Utf8AWide(g_T->btnDescargar).c_str());
        SetWindowTextW(g_hBtnOpciones, Utf8AWide(g_T->btnOpciones).c_str());
        SetWindowTextW(g_hBtnCancelar, Utf8AWide(g_T->btnCancelar).c_str());
        if (g_hBtnAbrirArchivo) SetWindowTextW(g_hBtnAbrirArchivo, Utf8AWide(g_T->btnAbrirArchivo).c_str());
        if (g_hBtnAbrirCarpeta) SetWindowTextW(g_hBtnAbrirCarpeta, Utf8AWide(g_T->btnAbrirCarpeta).c_str());
        if (g_hBtnDescargarMas) SetWindowTextW(g_hBtnDescargarMas, Utf8AWide(g_T->btnDescargarMas).c_str());
        if (!g_hHilo) ActualizarTitulo(-1);
    }
    if (g_hCfgVentana) {
        SetWindowTextW(g_hCfgVentana, Utf8AWide(g_T->tituloConfig).c_str());
        SetWindowTextW(g_hCfgTxtCarpeta, Utf8AWide(g_T->etiquetaCarpeta).c_str());
        SetWindowTextW(g_hCfgBtnExaminar, Utf8AWide(g_T->btnExaminar).c_str());
        SetWindowTextW(g_hCfgTxtCalidad, Utf8AWide(g_T->etiquetaCalidad).c_str());
        SetWindowTextW(g_hCfgTxtIdioma, Utf8AWide(g_T->etiquetaIdioma).c_str());
        SetWindowTextW(g_hCfgTxtTema, Utf8AWide(g_T->etiquetaTema).c_str());
        if (g_hCfgTxtYtDlp) SetWindowTextW(g_hCfgTxtYtDlp, Utf8AWide(g_T->etiquetaYtDlp).c_str());
        if (g_hCfgTxtFfmpeg) SetWindowTextW(g_hCfgTxtFfmpeg, Utf8AWide(g_T->etiquetaFfmpeg).c_str());
        if (g_hCfgBtnYtDlp) SetWindowTextW(g_hCfgBtnYtDlp, Utf8AWide(g_T->btnExaminar).c_str());
        if (g_hCfgBtnFfmpeg) SetWindowTextW(g_hCfgBtnFfmpeg, Utf8AWide(g_T->btnExaminar).c_str());
        SetWindowTextW(g_hCfgBtnDonar, Utf8AWide(g_T->btnDonar).c_str());
        SetWindowTextW(g_hCfgBtnActualizar, Utf8AWide(g_T->btnActualizar).c_str());
        SetWindowTextW(g_hCfgBtnAceptar, Utf8AWide(g_T->btnAceptar).c_str());
        SetWindowTextW(g_hCfgBtnCancelar, Utf8AWide(g_T->btnCancelar).c_str());
        if (g_hCfgBtnAcerca) SetWindowTextW(g_hCfgBtnAcerca, Utf8AWide(g_T->btnAcerca).c_str());
        if (g_hCfgBtnReportar) SetWindowTextW(g_hCfgBtnReportar, Utf8AWide(g_T->btnReportar).c_str());
        ReconstruirComboTema();
        if (g_hCfgComboIdioma && !g_reconstruyendoIdioma) {
            g_reconstruyendoIdioma = true;
            int sel = IndiceIdioma(g_idioma);
            SendMessageA(g_hCfgComboIdioma, CB_RESETCONTENT, 0, 0);
            const char* nombres[] = { g_T->idiomaSistema, "Deutsch", "English", "Español",
                                      "Français", "Português", "العربية", "中文" };
            for (int i = 0; i < 8; i++)
                SendMessageW(g_hCfgComboIdioma, CB_ADDSTRING, 0,
                             (LPARAM)Utf8AWide(nombres[i]).c_str());
            SendMessageA(g_hCfgComboIdioma, CB_SETCURSEL, sel, 0);
            g_reconstruyendoIdioma = false;
        }
    }
}

// Compara dos versiones "a.b.c": devuelve -1, 0 o 1.
static int CompararVersiones(const std::string& a, const std::string& b) {
    auto partes = [](const std::string& v) {
        std::vector<int> n;
        size_t i = 0;
        while (i < v.size()) {
            if (!isdigit((unsigned char)v[i])) { i++; continue; }
            size_t j = i;
            while (j < v.size() && isdigit((unsigned char)v[j])) j++;
            n.push_back(atoi(v.substr(i, j - i).c_str()));
            i = j;
        }
        return n;
    };
    std::vector<int> pa = partes(a), pb = partes(b);
    size_t n = pa.size() > pb.size() ? pa.size() : pb.size();
    for (size_t i = 0; i < n; i++) {
        int va = i < pa.size() ? pa[i] : 0;
        int vb = i < pb.size() ? pb[i] : 0;
        if (va < vb) return -1;
        if (va > vb) return 1;
    }
    return 0;
}

// Actualizaciones: el programa comprueba solo si hay una versión nueva
// al arrancar (en segundo plano, sin molestar si no la hay ni si falla),
// y el botón de Opciones hace la misma comprobación. Si la hay, la
// descarga y la instala solo: baja el exe nuevo, escribe un script que
// espera a que este exe se cierre, lo reemplaza y vuelve a abrir Downyt
// con la versión nueva. Si la descarga falla, ofrece abrir la página
// de descarga, como antes.

enum ResultadoActualizacion { ACT_ERROR, ACT_SIN_NOVEDAD, ACT_HAY_NUEVA };

struct DatosActualizacion {
    std::string etiqueta;
    std::string url;
};

// Busca en el JSON el enlace de descarga de un recurso, a partir de una
// posición. Devuelve "" si no lo encuentra.
static std::string BuscarEnlaceDescarga(const std::string& contenido, size_t desde) {
    size_t u = contenido.find("\"browser_download_url\"", desde);
    if (u == std::string::npos) return "";
    size_t c = contenido.find('"', u + 22);
    size_t d = c == std::string::npos ? std::string::npos : contenido.find('"', c + 1);
    if (c == std::string::npos || d == std::string::npos) return "";
    return contenido.substr(c + 1, d - c - 1);
}


// Descarga un archivo con WinINet, sin caché: URLDownloadToFile puede
// fallar con los enlaces de GitHub, que redirigen a otro servidor.
static DWORD g_errorDescarga = 0;
static DWORD g_estadoDescarga = 0;
static bool DescargarArchivoHttp(const std::string& url, const std::string& destino) {
    g_errorDescarga = 0; g_estadoDescarga = 0;
    HINTERNET sesion = InternetOpenA("Downyt", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
    if (!sesion) { g_errorDescarga = GetLastError(); return false; }
    HINTERNET h = InternetOpenUrlA(sesion, url.c_str(), nullptr, 0,
        INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE, 0);
    if (!h) { g_errorDescarga = GetLastError(); InternetCloseHandle(sesion); return false; }
    DWORD estado = 0, tamEstado = sizeof(estado);
    HttpQueryInfoA(h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &estado, &tamEstado, nullptr);
    g_estadoDescarga = estado;
    if (estado != 200) { InternetCloseHandle(h); InternetCloseHandle(sesion); return false; }
    FILE* f = fopen(destino.c_str(), "wb");
    if (!f) { g_errorDescarga = GetLastError(); InternetCloseHandle(h); InternetCloseHandle(sesion); return false; }
    char buf[16384]; DWORD leidos = 0; bool ok = true;
    while (InternetReadFile(h, buf, sizeof(buf), &leidos) && leidos > 0) {
        if (fwrite(buf, 1, leidos, f) != leidos) { ok = false; break; }
    }
    fclose(f);
    InternetCloseHandle(h); InternetCloseHandle(sesion);
    if (!ok) DeleteFileA(destino.c_str());
    return ok;
}

// Pregunta a la API de GitHub cuál es la última versión y la compara
// con la de este exe. Sin interfaz: solo devuelve el resultado y, si
// hay una nueva, su etiqueta y su enlace de descarga.
static ResultadoActualizacion ConsultarActualizacion(std::string& etiqueta, std::string& urlDescarga) {
    etiqueta.clear();
    urlDescarga.clear();
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    std::string json = std::string(tmp) + "downyt_update.json";
    DeleteFileA(json.c_str());
    if (!DescargarArchivoHttp(URL_API_ACTUALIZACIONES, json) || !ExisteArchivo(json)) return ACT_ERROR;
    FILE* f = fopen(json.c_str(), "rb");
    std::string contenido;
    if (f) {
        char b[4096];
        size_t n;
        while ((n = fread(b, 1, sizeof(b), f)) > 0) contenido.append(b, n);
        fclose(f);
    }
    DeleteFileA(json.c_str());
    // Lee el JSON y busca "tag_name": "vX.Y.Z".
    size_t p = contenido.find("\"tag_name\"");
    if (p == std::string::npos) return ACT_ERROR;
    size_t a = contenido.find('"', p + 10);
    size_t b = a == std::string::npos ? std::string::npos : contenido.find('"', a + 1);
    if (a == std::string::npos || b == std::string::npos) return ACT_ERROR;
    etiqueta = contenido.substr(a + 1, b - a - 1);
    if (etiqueta.empty()) return ACT_ERROR;
    // Enlace de descarga del recurso "Downyt.exe"; si no se encuentra
    // por nombre, se toma el primer enlace de descarga del JSON (nuestras
    // versiones solo tienen un recurso).
    size_t n = contenido.find("\"name\": \"Downyt.exe\"");
    if (n == std::string::npos) n = contenido.find("\"name\":\"Downyt.exe\"");
    if (n != std::string::npos) urlDescarga = BuscarEnlaceDescarga(contenido, n);
    if (urlDescarga.empty()) urlDescarga = BuscarEnlaceDescarga(contenido, 0);
    if (CompararVersiones(etiqueta, VERSION_APP) > 0) return ACT_HAY_NUEVA;
    return ACT_SIN_NOVEDAD;
}

// Descarga la versión nueva y prepara su instalación: baja el exe a
// Downyt.new.exe junto al exe actual y escribe un script que espera a
// que este exe se cierre, lo reemplaza, abre el nuevo y se borra solo.
// Después de avisar, cierra este Downyt para que el script pueda actuar.
// Si no hay enlace de descarga, abre la página de descarga, como antes.
static void InstalarActualizacion(HWND hWnd, const std::string& etiqueta, const std::string& urlDescarga) {
    (void)etiqueta;
    if (g_hHilo) {
        MessageBoxW(hWnd, Utf8AWide(g_T->actualizacionEnDescarga).c_str(), Utf8AWide(g_T->tituloActualizacion).c_str(),
                    MB_OK | MB_ICONWARNING);
        return;
    }
    if (urlDescarga.empty()) {
        ShellExecuteA(hWnd, "open", URL_LANZAMIENTOS, nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }
    char rutaExe[MAX_PATH];
    GetModuleFileNameA(nullptr, rutaExe, MAX_PATH);
    std::string exe = rutaExe;
    size_t sep = exe.find_last_of("\\/");
    std::string carpeta = (sep == std::string::npos) ? "." : exe.substr(0, sep);
    std::string nuevo = carpeta + "\\Downyt.new.exe";
    std::string bat = carpeta + "\\DownytUpdate.bat";
    ActualizarTitulo(-1, g_T->descargandoActualizacion);
    if (g_hMain) UpdateWindow(g_hMain);
    DeleteFileA(nuevo.c_str());
    if (!DescargarArchivoHttp(urlDescarga, nuevo) || !ExisteArchivo(nuevo)) {
        if (MessageBoxW(hWnd, Utf8AWide(g_T->errorDescargaActualizacion).c_str(), Utf8AWide(g_T->tituloActualizacion).c_str(),
                        MB_YESNO | MB_ICONWARNING) == IDYES)
            ShellExecuteA(hWnd, "open", URL_LANZAMIENTOS, nullptr, nullptr, SW_SHOWNORMAL);
        ActualizarTitulo(-1);
        return;
    }
    FILE* f = fopen(bat.c_str(), "w");
    if (!f) {
        if (MessageBoxW(hWnd, Utf8AWide(g_T->errorDescargaActualizacion).c_str(), Utf8AWide(g_T->tituloActualizacion).c_str(),
                        MB_YESNO | MB_ICONWARNING) == IDYES)
            ShellExecuteA(hWnd, "open", URL_LANZAMIENTOS, nullptr, nullptr, SW_SHOWNORMAL);
        ActualizarTitulo(-1);
        return;
    }
    fprintf(f, "@echo off\n");
    fprintf(f, "for /l %%%%i in (1,1,30) do (\n");
    fprintf(f, "  timeout /t 1 /nobreak >nul\n");
    fprintf(f, "  move /y \"%s\" \"%s\" >nul 2>&1\n", nuevo.c_str(), exe.c_str());
    fprintf(f, "  if not errorlevel 1 goto listo\n");
    fprintf(f, ")\n");
    fprintf(f, "del \"%s\" >nul 2>&1\n", nuevo.c_str());
    fprintf(f, "(goto) 2>nul & del \"%%~f0\"\n");
    fprintf(f, "exit /b 1\n");
    fprintf(f, ":listo\n");
    fprintf(f, "start \"\" \"%s\"\n", exe.c_str());
    fprintf(f, "(goto) 2>nul & del \"%%~f0\"\n");
    fclose(f);
    MessageBoxW(hWnd, Utf8AWide(g_T->actualizacionLista).c_str(), Utf8AWide(g_T->tituloActualizacion).c_str(),
                MB_OK | MB_ICONINFORMATION);
    ShellExecuteA(hWnd, "open", bat.c_str(), nullptr, nullptr, SW_HIDE);
    DestroyWindow(hWnd);
}

// Botón de Opciones: comprueba si hay una versión nueva y, si la hay,
// pregunta si se descarga e instala. Si el repositorio no existe
// todavía, la API devuelve 404 y se avisa de que no se pudo comprobar,
// sin fallar.
static void ComprobarActualizaciones(HWND hWnd) {
    std::string etiqueta, url;
    ResultadoActualizacion r = ConsultarActualizacion(etiqueta, url);
    if (r == ACT_ERROR) {
        MessageBoxW(hWnd, Utf8AWide(g_T->errorActualizacion).c_str(), Utf8AWide(g_T->tituloActualizacion).c_str(),
                    MB_OK | MB_ICONWARNING);
        return;
    }
    if (r == ACT_SIN_NOVEDAD) {
        MessageBoxW(hWnd, Utf8AWide(g_T->sinActualizacion).c_str(), Utf8AWide(g_T->tituloActualizacion).c_str(),
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    char buf[512];
    snprintf(buf, sizeof(buf), g_T->hayActualizacion, etiqueta.c_str());
    if (MessageBoxW(hWnd, Utf8AWide(buf).c_str(), Utf8AWide(g_T->tituloActualizacion).c_str(),
                    MB_YESNO | MB_ICONQUESTION) == IDYES)
        InstalarActualizacion(hWnd, etiqueta, url);
}

// Hilo de la comprobación al arrancar: si hay una versión nueva, avisa
// a la ventana principal; si no la hay o falla, no hace nada.
static DWORD WINAPI HiloComprobarActualizacion(LPVOID p) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HWND hWnd = (HWND)p;
    std::string etiqueta, url;
    if (ConsultarActualizacion(etiqueta, url) == ACT_HAY_NUEVA && IsWindow(hWnd)) {
        DatosActualizacion* d = new DatosActualizacion{ etiqueta, url };
        if (!PostMessageA(hWnd, WM_APP_ACTUALIZACION, 0, (LPARAM)d))
            delete d;
    }
    CoUninitialize();
    return 0;
}

// Índice del idioma en el selector de Opciones: 0 es, 1 en, 2 fr,
// 3 de, 4 ar, 5 zh.
static int IndiceIdioma(const std::string& codigo) {
    if (codigo == "de") return 1;
    if (codigo == "en") return 2;
    if (codigo == "es") return 3;
    if (codigo == "fr") return 4;
    if (codigo == "pt") return 5;
    if (codigo == "ar") return 6;
    if (codigo == "zh") return 7;
    return 0;
}

static std::string CodigoIdioma(int indice) {
    switch (indice) {
        case 1: return "de";
        case 2: return "en";
        case 3: return "es";
        case 4: return "fr";
        case 5: return "pt";
        case 6: return "ar";
        case 7: return "zh";
        default: return "system";
    }
}

static LRESULT CALLBACK ProcConfig(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hCfgVentana = hWnd;
        g_hCfgTxtCarpeta = CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE, 12, 12, 380, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgEdit = CreateWindowExA(0, "EDIT", g_carpeta.c_str(),
            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 12, 30, 292, 26, hWnd,
            (HMENU)ID_CFG_EDIT_CARPETA, g_hInst, nullptr);
        g_hCfgBtnExaminar = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 312, 30, 92, 26, hWnd,
            (HMENU)ID_CFG_BTN_EXAMINAR, g_hInst, nullptr);
        g_hCfgTxtCalidad = CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE, 12, 66, 200, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgCombo = CreateWindowExA(0, "COMBOBOX", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 12, 84, 140, 90, hWnd,
            (HMENU)ID_CFG_COMBO_CALIDAD, g_hInst, nullptr);
        g_hCfgTxtIdioma = CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE, 12, 120, 200, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgComboIdioma = CreateWindowExA(0, "COMBOBOX", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 12, 138, 180, 90, hWnd,
            (HMENU)ID_CFG_COMBO_IDIOMA, g_hInst, nullptr);
        g_hCfgTxtTema = CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE, 12, 174, 200, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgComboTema = CreateWindowExA(0, "COMBOBOX", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 12, 192, 180, 90, hWnd,
            (HMENU)ID_CFG_COMBO_TEMA, g_hInst, nullptr);
        g_hCfgTxtYtDlp = CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE, 12, 228, 380, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgEditYtDlp = CreateWindowExA(0, "EDIT", g_rutaYtDlp.c_str(),
            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 12, 246, 292, 26, hWnd,
            (HMENU)ID_CFG_EDIT_YTDLP, g_hInst, nullptr);
        g_hCfgBtnYtDlp = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 312, 246, 92, 26, hWnd,
            (HMENU)ID_CFG_BTN_YTDLP, g_hInst, nullptr);
        g_hCfgTxtFfmpeg = CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE, 12, 282, 380, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgEditFfmpeg = CreateWindowExA(0, "EDIT", g_rutaFfmpeg.c_str(),
            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 12, 300, 292, 26, hWnd,
            (HMENU)ID_CFG_EDIT_FFMPEG, g_hInst, nullptr);
        g_hCfgBtnFfmpeg = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 312, 300, 92, 26, hWnd,
            (HMENU)ID_CFG_BTN_FFMPEG, g_hInst, nullptr);
        g_hCfgBtnDonar = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 12, 336, 220, 30, hWnd,
            (HMENU)ID_CFG_BTN_DONAR, g_hInst, nullptr);
        g_hCfgBtnActualizar = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 240, 336, 164, 30, hWnd,
            (HMENU)ID_CFG_BTN_ACTUALIZAR, g_hInst, nullptr);
        g_hCfgBtnAcerca = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 12, 420, 120, 30, hWnd,
            (HMENU)ID_CFG_BTN_ACERCA, g_hInst, nullptr);
        g_hCfgBtnReportar = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 140, 420, 180, 30, hWnd,
            (HMENU)ID_CFG_BTN_REPORTAR, g_hInst, nullptr);
        g_hCfgBtnAceptar = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | BS_DEFPUSHBUTTON, 212, 380, 92, 30, hWnd,
            (HMENU)ID_CFG_BTN_ACEPTAR, g_hInst, nullptr);
        g_hCfgBtnCancelar = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 312, 380, 92, 30, hWnd,
            (HMENU)ID_CFG_BTN_CANCELAR, g_hInst, nullptr);
        AplicarFuente(g_hCfgTxtCarpeta);
        AplicarFuente(g_hCfgEdit);
        AplicarFuente(g_hCfgBtnExaminar);
        AplicarFuente(g_hCfgTxtCalidad);
        AplicarFuente(g_hCfgCombo);
        AplicarFuente(g_hCfgTxtIdioma);
        AplicarFuente(g_hCfgComboIdioma);
        AplicarFuente(g_hCfgTxtTema);
        AplicarFuente(g_hCfgComboTema);
        AplicarFuente(g_hCfgTxtYtDlp);
        AplicarFuente(g_hCfgEditYtDlp);
        AplicarFuente(g_hCfgBtnYtDlp);
        AplicarFuente(g_hCfgTxtFfmpeg);
        AplicarFuente(g_hCfgEditFfmpeg);
        AplicarFuente(g_hCfgBtnFfmpeg);
        AplicarFuente(g_hCfgBtnDonar);
        AplicarFuente(g_hCfgBtnActualizar);
        AplicarFuente(g_hCfgBtnAcerca);
        AplicarFuente(g_hCfgBtnReportar);
        AplicarFuente(g_hCfgBtnAceptar);
        AplicarFuente(g_hCfgBtnCancelar);
        for (int i = 0; i < 4; i++) {
            SendMessageA(g_hCfgCombo, CB_ADDSTRING, 0, (LPARAM)CALIDADES[i]);
            if (atoi(CALIDADES[i]) == g_calidad)
                SendMessageA(g_hCfgCombo, CB_SETCURSEL, i, 0);
        }
        const char* nombresIdioma[] = { g_T->idiomaSistema, "Deutsch", "English", "Español",
                                        "Français", "Português", "العربية", "中文" };
        for (int i = 0; i < 8; i++)
            SendMessageW(g_hCfgComboIdioma, CB_ADDSTRING, 0,
                         (LPARAM)Utf8AWide(nombresIdioma[i]).c_str());
        SendMessageA(g_hCfgComboIdioma, CB_SETCURSEL, IndiceIdioma(g_idioma), 0);
        ReconstruirComboTema();
        AplicarIdioma();
        AplicarTema();
        return 0;
    }
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wParam;
        RECT r;
        GetClientRect(hWnd, &r);
        FillRect(hdc, &r, g_brFondo ? g_brFondo : (HBRUSH)(COLOR_BTNFACE + 1));
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:
        return (LRESULT)TemaColorControl(msg, wParam);
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == ID_CFG_BTN_EXAMINAR) {
            BROWSEINFOW bi = {0};
            bi.hwndOwner = hWnd;
            std::wstring titulo = Utf8AWide(g_T->tituloExaminar);
            bi.lpszTitle = titulo.c_str();
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
            if (pidl) {
                wchar_t rutaW[MAX_PATH];
                if (SHGetPathFromIDListW(pidl, rutaW)) {
                    char ruta[MAX_PATH] = {0};
                    WideCharToMultiByte(CP_ACP, 0, rutaW, -1, ruta, MAX_PATH, nullptr, nullptr);
                    SetWindowTextA(g_hCfgEdit, ruta);
                }
                CoTaskMemFree(pidl);
            }
        } else if (id == ID_CFG_BTN_YTDLP || id == ID_CFG_BTN_FFMPEG) {
            bool esYt = id == ID_CFG_BTN_YTDLP;
            wchar_t rutaW[MAX_PATH] = {0};
            OPENFILENAMEW ofn = {0};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hWnd;
            ofn.lpstrFilter = esYt ? L"yt-dlp.exe\0yt-dlp.exe\0*.exe\0*.exe\0" : L"ffmpeg.exe\0ffmpeg.exe\0*.exe\0*.exe\0";
            ofn.lpstrFile = rutaW;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&ofn)) {
                char ruta[MAX_PATH] = {0};
                WideCharToMultiByte(CP_ACP, 0, rutaW, -1, ruta, MAX_PATH, nullptr, nullptr);
                SetWindowTextA(esYt ? g_hCfgEditYtDlp : g_hCfgEditFfmpeg, ruta);
            }
        } else if (id == ID_CFG_BTN_ACEPTAR) {
            char carpeta[MAX_PATH];
            GetWindowTextA(g_hCfgEdit, carpeta, MAX_PATH);
            std::string c = Recortar(carpeta);
            if (!c.empty()) g_carpeta = c;
            char rutaDep[MAX_PATH];
            GetWindowTextA(g_hCfgEditYtDlp, rutaDep, MAX_PATH);
            g_rutaYtDlp = Recortar(rutaDep);
            GetWindowTextA(g_hCfgEditFfmpeg, rutaDep, MAX_PATH);
            g_rutaFfmpeg = Recortar(rutaDep);
            int sel = (int)SendMessageA(g_hCfgCombo, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && sel < 4) g_calidad = atoi(CALIDADES[sel]);
            int selIdioma = (int)SendMessageA(g_hCfgComboIdioma, CB_GETCURSEL, 0, 0);
            g_idioma = CodigoIdioma(selIdioma);
            int selTema = (int)SendMessageA(g_hCfgComboTema, CB_GETCURSEL, 0, 0);
            if (selTema == 0) g_tema = "system";
            else if (selTema == 1) g_tema = "light";
            else if (selTema == 2) g_tema = "dark";
            GuardarConfig();
            AplicarIdioma();
            AplicarTema();
            DestroyWindow(hWnd);
        } else if (id == ID_CFG_BTN_CANCELAR) {
            DestroyWindow(hWnd);
        } else if (id == ID_CFG_BTN_DONAR) {
            ShellExecuteA(hWnd, "open", URL_DONAR, nullptr, nullptr, SW_SHOWNORMAL);
        } else if (id == ID_CFG_BTN_ACTUALIZAR) {
            ComprobarActualizaciones(hWnd);
        } else if (id == ID_CFG_BTN_ACERCA) {
            char buf[1024];
            snprintf(buf, sizeof(buf), g_T->fmtAcerca, VERSION_APP);
            MessageBoxW(hWnd, Utf8AWide(buf).c_str(), Utf8AWide(g_T->tituloAcerca).c_str(),
                        MB_OK | MB_ICONINFORMATION);
        } else if (id == ID_CFG_BTN_REPORTAR) {
            ShellExecuteA(hWnd, "open", URL_REPORTAR, nullptr, nullptr, SW_SHOWNORMAL);
        } else if (id == ID_CFG_COMBO_IDIOMA && HIWORD(wParam) == CBN_SELCHANGE && !g_reconstruyendoIdioma) {
            // Cambio inmediato de idioma: se aplica y se guarda al momento.
            int selIdioma = (int)SendMessageA(g_hCfgComboIdioma, CB_GETCURSEL, 0, 0);
            g_idioma = CodigoIdioma(selIdioma);
            GuardarConfig();
            AplicarIdioma();
        } else if (id == ID_CFG_COMBO_TEMA && HIWORD(wParam) == CBN_SELCHANGE) {
            // Cambio inmediato de tema: se aplica y se guarda al momento.
            int selTema = (int)SendMessageA(g_hCfgComboTema, CB_GETCURSEL, 0, 0);
            if (selTema == 0) g_tema = "system";
            else if (selTema == 1) g_tema = "light";
            else if (selTema == 2) g_tema = "dark";
            GuardarConfig();
            AplicarTema();
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hWnd);
        return 0;
    case WM_DESTROY:
        g_hCfgVentana = nullptr;
        return 0;
    }
    return DefWindowProcA(hWnd, msg, wParam, lParam);
}

// Abre la ventana de configuración de forma modal.
static void MostrarConfiguracion() {
    int ancho = 420, alto = 498;
    RECT r;
    GetWindowRect(g_hMain, &r);
    int x = r.left + ((r.right - r.left) - ancho) / 2;
    int y = r.top + ((r.bottom - r.top) - alto) / 2;
    HWND hCfg = CreateWindowExA(WS_EX_DLGMODALFRAME, "VentanaConfig", "",
        WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, ancho, alto,
        g_hMain, nullptr, g_hInst, nullptr);
    if (!hCfg) return;
    g_hCfgVentana = hCfg;
    ShowWindow(hCfg, SW_SHOW);
    UpdateWindow(hCfg);
    EnableWindow(g_hMain, FALSE);
    SetFocus(g_hCfgEdit);
    MSG msg;
    while (IsWindow(hCfg) && GetMessageA(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageA(hCfg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
    EnableWindow(g_hMain, TRUE);
    SetFocus(g_hMain);
}

// ---------------------------------------------------------------------------
// Ventana principal
// ---------------------------------------------------------------------------

// Pone el botón predeterminado (el que responde a Enter): Descargar en la
// pantalla de entrada, Descargar más en la pantalla de terminado.
static void PonerBotonPredeterminado(HWND hNuevo) {
    HWND botones[] = { g_hBtnDescargar, g_hBtnDescargarMas };
    for (HWND h : botones) {
        if (!h) continue;
        LONG s = GetWindowLongA(h, GWL_STYLE);
        if (h == hNuevo) s |= BS_DEFPUSHBUTTON;
        else s &= ~BS_DEFPUSHBUTTON;
        SetWindowLongA(h, GWL_STYLE, s);
        SetWindowPos(h, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}

// Pantalla de entrada: controles para pegar el enlace y descargar.
// Los botones de después de la descarga quedan ocultos.
static void MostrarEstadoEntrada() {
    g_terminado = false;
    SetWindowPos(g_hMain, nullptr, 0, 0, ANCHO_VENTANA, ALTO_VENTANA_ENTRADA,
                 SWP_NOMOVE | SWP_NOZORDER);
    ShowWindow(g_hTxtEnlace, SW_SHOW);
    ShowWindow(g_hEditUrl, SW_SHOW);
    ShowWindow(g_hBtnDescargar, SW_SHOW);
    ShowWindow(g_hBtnOpciones, SW_SHOW);
    ShowWindow(g_hBtnCancelar, SW_SHOW);
    SetWindowPos(g_hTxtEnlace, nullptr, 12, 44, 500, 16, SWP_NOZORDER);
    SetWindowPos(g_hEditUrl, nullptr, 12, 62, 500, 26, SWP_NOZORDER);
    SetWindowPos(g_hBtnDescargar, nullptr, 78, 98, 116, 32, SWP_NOZORDER);
    SetWindowPos(g_hBtnOpciones, nullptr, 204, 98, 116, 32, SWP_NOZORDER);
    SetWindowPos(g_hBtnCancelar, nullptr, 330, 98, 116, 32, SWP_NOZORDER);
    ShowWindow(g_hBtnAbrirArchivo, SW_HIDE);
    ShowWindow(g_hBtnAbrirCarpeta, SW_HIDE);
    ShowWindow(g_hBtnDescargarMas, SW_HIDE);
    EnableWindow(g_hBtnDescargar, TRUE);
    EnableWindow(g_hBtnOpciones, TRUE);
    EnableWindow(g_hBtnCancelar, FALSE);
    SetWindowTextA(g_hEditUrl, "");
    g_pctTitulo = -1;
    ActualizarTitulo(-1);
    PonerBotonPredeterminado(g_hBtnDescargar);
    SetFocus(g_hEditUrl);
}

// Pantalla de terminado: solo quedan las opciones de después de la
// descarga. Los controles de entrada se ocultan con SW_HIDE, así que
// tampoco se puede llegar a ellos con Tab.
static void MostrarEstadoTerminado() {
    g_terminado = true;
    ShowWindow(g_hTxtEnlace, SW_HIDE);
    ShowWindow(g_hEditUrl, SW_HIDE);
    ShowWindow(g_hBtnDescargar, SW_HIDE);
    ShowWindow(g_hBtnOpciones, SW_HIDE);
    ShowWindow(g_hBtnCancelar, SW_HIDE);
    // Centrar los botones para que la ventana pequeña quede ordenada
    // y no vacía.
    bool archivo = !g_multi && !g_archivoDescargado.empty() &&
                   ExisteArchivo(g_archivoDescargado);
    int n = archivo ? 3 : 2;
    int anchoBtn = 160, hueco = 8;
    int total = n * anchoBtn + (n - 1) * hueco;
    int x = 12 + (500 - total) / 2;
    int y = 48;
    if (archivo) {
        ShowWindow(g_hBtnAbrirArchivo, SW_SHOW);
        EnableWindow(g_hBtnAbrirArchivo, TRUE);
        SetWindowPos(g_hBtnAbrirArchivo, nullptr, x, y, anchoBtn, 32, SWP_NOZORDER);
        x += anchoBtn + hueco;
    } else {
        ShowWindow(g_hBtnAbrirArchivo, SW_HIDE);
    }
    ShowWindow(g_hBtnAbrirCarpeta, SW_SHOW);
    EnableWindow(g_hBtnAbrirCarpeta, TRUE);
    SetWindowPos(g_hBtnAbrirCarpeta, nullptr, x, y, anchoBtn, 32, SWP_NOZORDER);
    x += anchoBtn + hueco;
    ShowWindow(g_hBtnDescargarMas, SW_SHOW);
    EnableWindow(g_hBtnDescargarMas, TRUE);
    SetWindowPos(g_hBtnDescargarMas, nullptr, x, y, anchoBtn, 32, SWP_NOZORDER);
    SetWindowPos(g_hMain, nullptr, 0, 0, ANCHO_VENTANA, ALTO_VENTANA_FIN,
                 SWP_NOMOVE | SWP_NOZORDER);
    PonerBotonPredeterminado(g_hBtnDescargarMas);
    SetFocus(archivo ? g_hBtnAbrirArchivo : g_hBtnAbrirCarpeta);
}

// Carpeta que se abre con "Abrir carpeta": la carpeta real de la
// descarga (la subcarpeta de la lista o del canal, si la hubo).
static std::string CarpetaParaAbrir() {
    return g_carpetaDescarga.empty() ? g_carpeta : g_carpetaDescarga;
}


// Pregunta cuando falta yt-dlp o ffmpeg: Sí (descargar), No, o
// Examinar... para elegir una copia que ya esté en el PC.
// Devuelve 1 = descargar, 0 = no, 2 = eligió una copia que funciona.
static int g_respuestaDep = 0;
static bool g_depEsYt = true;
static const char* g_depMsg = "";
static const char* g_depTit = "";
static LRESULT CALLBACK ProcDep(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        HWND txt = CreateWindowExW(0, L"STATIC", Utf8AWide(g_depMsg).c_str(),
            WS_CHILD | WS_VISIBLE, 12, 12, 356, 40, hWnd, nullptr, g_hInst, nullptr);
        HWND bSi = CreateWindowExW(0, L"BUTTON", Utf8AWide(g_T->btnSi).c_str(),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | BS_DEFPUSHBUTTON, 12, 62, 92, 30, hWnd,
            (HMENU)1, g_hInst, nullptr);
        HWND bNo = CreateWindowExW(0, L"BUTTON", Utf8AWide(g_T->btnNo).c_str(),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 112, 62, 92, 30, hWnd,
            (HMENU)2, g_hInst, nullptr);
        HWND bEx = CreateWindowExW(0, L"BUTTON", Utf8AWide(g_T->btnExaminar).c_str(),
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 212, 62, 120, 30, hWnd,
            (HMENU)3, g_hInst, nullptr);
        AplicarFuente(txt); AplicarFuente(bSi); AplicarFuente(bNo); AplicarFuente(bEx);
        SetFocus(bSi);
        return 0;
    }
    case WM_ERASEBKGND: {
        RECT r; GetClientRect(hWnd, &r);
        FillRect((HDC)wParam, &r, g_brFondo ? g_brFondo : (HBRUSH)(COLOR_BTNFACE + 1));
        return 1;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN:
        return (LRESULT)TemaColorControl(msg, wParam);
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == 1) { g_respuestaDep = 1; DestroyWindow(hWnd); }
        else if (id == 2) { g_respuestaDep = 0; DestroyWindow(hWnd); }
        else if (id == 3) {
            wchar_t rutaW[MAX_PATH] = {0};
            OPENFILENAMEW ofn = {0};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hWnd;
            ofn.lpstrFilter = g_depEsYt ? L"yt-dlp.exe\0yt-dlp.exe\0*.exe\0*.exe\0" : L"ffmpeg.exe\0ffmpeg.exe\0*.exe\0*.exe\0";
            ofn.lpstrFile = rutaW;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&ofn)) {
                char ruta[MAX_PATH] = {0};
                WideCharToMultiByte(CP_ACP, 0, rutaW, -1, ruta, MAX_PATH, nullptr, nullptr);
                if (g_depEsYt) g_rutaYtDlp = ruta; else g_rutaFfmpeg = ruta;
                GuardarConfig();
                int estado = EstadoDependencia(g_depEsYt ? RutaYtDlp() : RutaFfmpeg(),
                                               g_depEsYt ? "--version" : "-version");
                if (estado == 0) { g_respuestaDep = 2; DestroyWindow(hWnd); }
            }
        }
        return 0;
    }
    case WM_CLOSE: g_respuestaDep = 0; DestroyWindow(hWnd); return 0;
    }
    return DefWindowProcA(hWnd, msg, wParam, lParam);
}
static int PreguntarDependencia(bool esYt, const char* msg, const char* tit) {
    static bool registrada = false;
    if (!registrada) {
        WNDCLASSA wc = {0};
        wc.lpfnWndProc = ProcDep;
        wc.hInstance = g_hInst;
        wc.lpszClassName = "VentanaDep";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        RegisterClassA(&wc);
        registrada = true;
    }
    g_depEsYt = esYt; g_depMsg = msg; g_depTit = tit; g_respuestaDep = 0;
    RECT r; GetWindowRect(g_hMain, &r);
    int ancho = 380, alto = 140;
    int x = r.left + ((r.right - r.left) - ancho) / 2;
    int y = r.top + ((r.bottom - r.top) - alto) / 2;
    HWND h = CreateWindowExW(WS_EX_DLGMODALFRAME, L"VentanaDep", Utf8AWide(tit).c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, ancho, alto, g_hMain, nullptr, g_hInst, nullptr);
    if (!h) return 0;
    ShowWindow(h, SW_SHOW); UpdateWindow(h);
    EnableWindow(g_hMain, FALSE);
    MSG m;
    while (IsWindow(h) && GetMessageA(&m, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageA(h, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
    }
    EnableWindow(g_hMain, TRUE);
    SetFocus(g_hMain);
    return g_respuestaDep;
}

static void AlPulsarDescargar() {
    if (g_hHilo) return;  // ya hay una descarga en curso
    char texto[8192];
    GetWindowTextA(g_hEditUrl, texto, 8192);
    std::string t = Recortar(texto);
    // Por si un salto de línea llegó por otro camino, se vuelve espacio.
    for (char& c : t) if (c == '\r' || c == '\n' || c == '\t') c = ' ';
    if (t.empty()) {
        MessageBoxW(g_hMain, Utf8AWide(g_T->faltaEnlace).c_str(), Utf8AWide(g_T->tituloFaltaEnlace).c_str(),
                    MB_OK | MB_ICONWARNING);
        return;
    }
    // Varios enlaces separados por espacios: se descargan uno tras otro.
    std::vector<std::string> enlaces;
    for (const std::string& e : DividirEnlaces(t)) {
        std::string baja = e;
        for (char& c : baja) c = (char)tolower((unsigned char)c);
        if (baja.rfind("http", 0) == 0 || baja.find("youtube") != std::string::npos ||
            baja.find("youtu.be") != std::string::npos)
            enlaces.push_back(e);
    }
    if (enlaces.empty()) {
        MessageBoxW(g_hMain, Utf8AWide(g_T->faltaEnlace).c_str(), Utf8AWide(g_T->tituloFaltaEnlace).c_str(),
                    MB_OK | MB_ICONWARNING);
        return;
    }
    std::string exeDir = CarpetaExe();
    // No basta con que el archivo exista: se comprueba que funcione.
    int estadoYt = EstadoDependencia(RutaYtDlp(), "--version");
    int estadoFf = EstadoDependencia(RutaFfmpeg(), "-version");
    bool faltaYt = estadoYt != 0;
    bool faltaFf = estadoFf != 0;
    if (faltaYt) {
        const char* msg = estadoYt == 1 ? g_T->faltaYtDlp : g_T->rotoYtDlp;
        const char* tit = estadoYt == 1 ? g_T->tituloFaltaYtDlp : g_T->tituloRotoYtDlp;
        int r = PreguntarDependencia(true, msg, tit);
        if (r == 0) return;
        if (r == 2) faltaYt = false;
    }
    if (faltaFf) {
        const char* msg = estadoFf == 1 ? g_T->faltaFfmpeg : g_T->rotoFfmpeg;
        const char* tit = estadoFf == 1 ? g_T->tituloFaltaFfmpeg : g_T->tituloRotoFfmpeg;
        int r = PreguntarDependencia(false, msg, tit);
        if (r == 0) return;
        if (r == 2) faltaFf = false;
    }

    DatosTrabajo* d = new DatosTrabajo();
    d->enlaces = enlaces;
    d->descargarYtDlp = faltaYt;
    d->descargarFfmpeg = faltaFf;
    g_cancelar = false;
    g_multi = false;
    g_archivoDescargado.clear();
    EnableWindow(g_hBtnDescargar, FALSE);
    EnableWindow(g_hBtnOpciones, FALSE);
    EnableWindow(g_hBtnCancelar, TRUE);
    ActualizarTitulo(-1, g_T->empezando);
    g_hHilo = CreateThread(nullptr, 0, HiloTrabajo, d, 0, nullptr);
}

static LRESULT CALLBACK ProcPrincipal(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hMain = hWnd;
        // Título grande de la ventana, en negrita.
        g_hTxtTitulo = CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE, 12, 10, 500, 22, hWnd, (HMENU)ID_TXT_TITULO, g_hInst, nullptr);
        CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ, 12, 36, 500, 2, hWnd,
            (HMENU)ID_SEPARADOR, g_hInst, nullptr);
        g_hTxtEnlace = CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE, 12, 44, 500, 16, hWnd, (HMENU)ID_TXT_ENLACE, g_hInst, nullptr);
        g_hEditUrl = CreateWindowExA(0, "EDIT", "",
            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
            12, 62, 500, 26, hWnd, (HMENU)ID_EDIT_URL, g_hInst, nullptr);
        // Al pegar, los saltos de línea se vuelven espacios (ver SubclaseEditUrl).
        SetWindowSubclass(g_hEditUrl, SubclaseEditUrl, 0, 0);
        // Fila de botones centrada, los tres del mismo tamaño.
        g_hBtnDescargar = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | BS_DEFPUSHBUTTON,
            78, 98, 116, 32, hWnd, (HMENU)ID_BTN_DESCARGAR, g_hInst, nullptr);
        g_hBtnOpciones = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            204, 98, 116, 32, hWnd, (HMENU)ID_BTN_OPCIONES, g_hInst, nullptr);
        g_hBtnCancelar = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | WS_DISABLED,
            330, 98, 116, 32, hWnd, (HMENU)ID_BTN_CANCELAR, g_hInst, nullptr);
        // Botones de después de la descarga: empiezan ocultos y solo se
        // muestran cuando una descarga termina bien. Se crean después de
        // los de entrada para que el recorrido de Tab sea: enlace,
        // Descargar, Opciones, Cancelar, Abrir archivo, Abrir carpeta,
        // Descargar más.
        g_hBtnAbrirArchivo = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON | WS_DISABLED,
            12, 230, 160, 32, hWnd, (HMENU)ID_BTN_ABRIR_ARCHIVO, g_hInst, nullptr);
        g_hBtnAbrirCarpeta = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON | WS_DISABLED,
            180, 230, 160, 32, hWnd, (HMENU)ID_BTN_ABRIR_CARPETA, g_hInst, nullptr);
        g_hBtnDescargarMas = CreateWindowExA(0, "BUTTON", "",
            WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON | WS_DISABLED,
            348, 230, 160, 32, hWnd, (HMENU)ID_BTN_DESCARGAR_MAS, g_hInst, nullptr);
        SendMessageA(g_hTxtTitulo, WM_SETFONT, (WPARAM)g_fuenteTitulo, TRUE);
        AplicarFuente(g_hTxtEnlace);
        AplicarFuente(g_hEditUrl);
        AplicarFuente(g_hBtnDescargar);
        AplicarFuente(g_hBtnOpciones);
        AplicarFuente(g_hBtnCancelar);
        AplicarFuente(g_hBtnAbrirArchivo);
        AplicarFuente(g_hBtnAbrirCarpeta);
        AplicarFuente(g_hBtnDescargarMas);
        AplicarIdioma();
        AplicarTema();
        SetFocus(g_hEditUrl);
        return 0;
    }
    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wParam;
        RECT r;
        GetClientRect(hWnd, &r);
        FillRect(hdc, &r, g_brFondo ? g_brFondo : (HBRUSH)(COLOR_BTNFACE + 1));
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:
        return (LRESULT)TemaColorControl(msg, wParam);
    case WM_SETTINGCHANGE: {
        // Windows cambió el tema del sistema: si el programa sigue el
        // sistema, se vuelve a aplicar el tema.
        if (g_tema == "system" && lParam) {
            if (strcmp((const char*)lParam, "ImmersiveColorSet") == 0)
                AplicarTema();
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == ID_BTN_DESCARGAR) AlPulsarDescargar();
        else if (id == ID_BTN_CANCELAR) {
            g_cancelar = true;
            if (g_hHijo) TerminateProcess(g_hHijo, 1);
            ActualizarTitulo(-1, g_T->cancelando);
            EnableWindow(g_hBtnCancelar, FALSE);
        } else if (id == ID_BTN_OPCIONES) {
            MostrarConfiguracion();
        } else if (id == ID_BTN_ABRIR_ARCHIVO) {
            // Abre el MP3 con el programa por defecto. Si no se conoce el
            // archivo, se abre la carpeta de descargas.
            if (!g_archivoDescargado.empty() && ExisteArchivo(g_archivoDescargado))
                ShellExecuteA(hWnd, "open", g_archivoDescargado.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            else
                ShellExecuteA(hWnd, "open", CarpetaParaAbrir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        } else if (id == ID_BTN_ABRIR_CARPETA) {
            ShellExecuteA(hWnd, "open", CarpetaParaAbrir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        } else if (id == ID_BTN_DESCARGAR_MAS) {
            // Vuelve la pantalla de entrada: limpia el enlace, oculta los
            // tres botones de después de la descarga y devuelve el foco
            // al enlace.
            g_archivoDescargado.clear();
            g_multi = false;
            MostrarEstadoEntrada();
        }
        return 0;
    }
    case WM_APP_PROGRESO: {
        int pct = (int)wParam;
        char* texto = (char*)lParam;
        if (pct >= 0 && pct <= 100) {
            // Porcentaje nuevo: se guarda y se muestra.
            g_pctTitulo = pct;
            ActualizarTitulo(pct, texto ? texto : "");
        } else if (pct == -2) {
            // Empieza un video nuevo: se olvida el porcentaje anterior.
            g_pctTitulo = -1;
            ActualizarTitulo(-1, texto ? texto : "");
        } else if (texto) {
            // Solo cambió el texto: el porcentaje se mantiene, para que
            // no desaparezca cada vez que yt-dlp escribe otra línea.
            ActualizarTitulo(g_pctTitulo, texto);
        }
        if (texto) free(texto);
        return 0;
    }
    case WM_APP_FIN: {
        bool exito = (wParam != 0);
        char* texto = (char*)lParam;
        g_pctTitulo = -1;
        ActualizarTitulo(-1);
        if (texto) {
            // Si falló, se avisa con un cuadro de diálogo: ya no hay
            // cuadro de estado donde mostrar el error.
            if (!exito && strcmp(texto, g_T->cancelado) != 0)
                MessageBoxW(hWnd, Utf8AWide(texto).c_str(), Utf8AWide("Downyt").c_str(),
                            MB_OK | MB_ICONWARNING);
            free(texto);
        }
        if (exito) {
            // Descarga terminada bien: solo quedan las opciones.
            MostrarEstadoTerminado();
        } else {
            EnableWindow(g_hBtnDescargar, TRUE);
            EnableWindow(g_hBtnOpciones, TRUE);
            EnableWindow(g_hBtnCancelar, FALSE);
        }
        if (g_hHilo) { CloseHandle(g_hHilo); g_hHilo = nullptr; }
        return 0;
    }
    case WM_APP_ACTUALIZACION: {
        // La comprobación al arrancar encontró una versión nueva.
        DatosActualizacion* d = (DatosActualizacion*)lParam;
        if (!d) return 0;
        if (g_hHilo) { delete d; return 0; }  // Descarga en curso: se ofrece en el próximo arranque.
        char buf[512];
        snprintf(buf, sizeof(buf), g_T->hayActualizacion, d->etiqueta.c_str());
        int r = MessageBoxW(hWnd, Utf8AWide(buf).c_str(), Utf8AWide(g_T->tituloActualizacion).c_str(),
                            MB_YESNO | MB_ICONQUESTION);
        std::string etiqueta = d->etiqueta, url = d->url;
        delete d;
        if (r == IDYES) InstalarActualizacion(hWnd, etiqueta, url);
        return 0;
    }
    case WM_CLOSE: {
        if (g_hHilo) {
            // Hay una descarga en curso: avisar antes de cerrar.
            int r = MessageBoxW(hWnd, Utf8AWide(g_T->cerrarPregunta).c_str(), Utf8AWide(g_T->cerrarTitulo).c_str(),
                                MB_YESNO | MB_ICONWARNING);
            if (r != IDYES) return 0;
            g_cancelar = true;
            if (g_hHijo) TerminateProcess(g_hHijo, 1);
        }
        DestroyWindow(hWnd);
        return 0;
    }
    case WM_DESTROY:
        g_cancelar = true;
        if (g_hHijo) TerminateProcess(g_hHijo, 1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hWnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// Punto de entrada
// ---------------------------------------------------------------------------

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    g_hInst = hInstance;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    INITCOMMONCONTROLSEX ice = { sizeof(ice), ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&ice);
    CargarConfig();

    // Fuentes: Segoe UI, la fuente normal de Windows, en vez de la
    // fuente vieja por defecto (MS Sans Serif).
    g_fuente = CreateFontA(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
    g_fuenteTitulo = CreateFontA(-16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");

    WNDCLASSEXA wc = {0};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = ProcPrincipal;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = "VentanaPrincipal";
    RegisterClassExA(&wc);

    WNDCLASSEXA wc2 = {0};
    wc2.cbSize = sizeof(wc2);
    wc2.lpfnWndProc = ProcConfig;
    wc2.hInstance = hInstance;
    wc2.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc2.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc2.lpszClassName = "VentanaConfig";
    RegisterClassExA(&wc2);

    int ancho = ANCHO_VENTANA, alto = ALTO_VENTANA_ENTRADA;
    int x = (GetSystemMetrics(SM_CXSCREEN) - ancho) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - alto) / 2;
    g_hMain = CreateWindowExA(0, "VentanaPrincipal", g_T->titulo,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        x, y, ancho, alto, nullptr, nullptr, hInstance, nullptr);
    if (!g_hMain) return 1;
    ShowWindow(g_hMain, nCmdShow);
    UpdateWindow(g_hMain);

    // Comprueba si hay una versión nueva al arrancar, en segundo plano.
    HANDLE hHiloAct = CreateThread(nullptr, 0, HiloComprobarActualizacion, g_hMain, 0, nullptr);
    if (hHiloAct) CloseHandle(hHiloAct);

    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        // Enter en el cuadro de enlace descarga directamente (por si el
        // botón predeterminado no lo recoge, que no sea por eso).
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN &&
            GetFocus() == g_hEditUrl && !g_hHilo && !g_terminado) {
            AlPulsarDescargar();
            continue;
        }
        if (!IsDialogMessageA(g_hMain, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
    CoUninitialize();
    return (int)msg.wParam;
}
