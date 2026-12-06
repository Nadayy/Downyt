// Downyt.cpp
// Downyt: descargador de YouTube a MP3 para Windows.
// Interfaz en español e inglés, API Win32, C++17. Sin librerías externas.
// Usa yt-dlp.exe y ffmpeg.exe que deben estar junto a este .exe
// (si faltan o están rotos, el programa ofrece descargarlos de nuevo).
// Uso con teclado y NVDA: Tab recorre enlace, Descargar, Opciones,
// Cancelar y el cuadro de estado. El cuadro de estado es de una sola
// línea para que Tab y Mayús+Tab pasen por él como por cualquier otro control.
// El título de la ventana muestra el porcentaje mientras descarga y
// la versión del programa cuando no hay nada en curso.
// El estado en directo no depende solo de la salida de yt-dlp: antes
// de bajar, el programa lee el título y el tamaño de cada video, y un
// hilo aparte mira el tamaño del archivo .part que está bajando para
// calcular el porcentaje real, aunque la salida de yt-dlp llegue
// tarde por el búfer de Python.
// La descarga usa --concurrent-fragments 4: baja los trozos del
// audio en paralelo.
// Al terminar una descarga, los controles de entrada desaparecen y
// solo quedan el estado y las opciones: Abrir archivo, Abrir carpeta
// y Descargar más. "Descargar más" devuelve la pantalla de entrada.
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
#include <shlobj.h>
#include <shellapi.h>
#include <knownfolders.h>
#include <shlwapi.h>
#include <urlmon.h>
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
#define ID_BARRA         105
#define ID_TXT_ESTADO    106
#define ID_TXT_ENLACE    107
#define ID_TXT_ESTADO_ETIQ 108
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

// Mensajes propios entre el hilo de trabajo y la ventana principal.
#define WM_APP_PROGRESO (WM_APP + 1)  // wParam = porcentaje (-1 = sin cambio), lParam = char* (hay que liberarlo con free)
#define WM_APP_FIN      (WM_APP + 2)  // wParam = 1 éxito / 0 error, lParam = char* mensaje (hay que liberarlo con free)

static const char* VERSION_APP = "1.0.3";
static const char* URL_YTDLP = "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe";
static const char* URL_FFMPEG_ZIP = "https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip";
static const char* URL_API_ACTUALIZACIONES = "https://api.github.com/repos/Nadayy/Downyt/releases/latest";
static const char* URL_LANZAMIENTOS = "https://github.com/Nadayy/Downyt/releases/latest";
static const char* URL_DONAR = "https://ko-fi.com/naday";

// Tamaño de la ventana principal: grande con los controles de entrada,
// pequeña cuando solo quedan el estado y las opciones de después.
static const int ANCHO_VENTANA = 540;
static const int ALTO_VENTANA_ENTRADA = 315;
static const int ALTO_VENTANA_FIN = 185;

static HINSTANCE g_hInst = nullptr;
static HWND g_hMain = nullptr;
static HWND g_hTxtTitulo = nullptr;
static HWND g_hTxtEnlace = nullptr;
static HWND g_hEditUrl = nullptr;
static HWND g_hBtnDescargar = nullptr;
static HWND g_hBtnCancelar = nullptr;
static HWND g_hBtnOpciones = nullptr;
static HWND g_hBarra = nullptr;
static HWND g_hTxtEstadoEtiq = nullptr;
static HWND g_hEstado = nullptr;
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
static int g_itemX = 0, g_itemY = 0;  // elemento actual de la lista/canal
static int g_enlaceActual = 0;        // enlace actual de la cola
static int g_totalEnlaces = 0;        // enlaces en total
static int g_pctActual = -1;          // último porcentaje visto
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
static std::string g_idioma = "es";   // "es" o "en"
static std::string g_tema = "system"; // "system" | "light" | "dark"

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
    const char* titulo;
    const char* etiquetaEnlace;
    const char* btnDescargar;
    const char* btnOpciones;
    const char* btnCancelar;
    const char* btnAbrirArchivo;
    const char* btnAbrirCarpeta;
    const char* btnDescargarMas;
    const char* etiquetaEstado;
    const char* fmtEstadoInicial;   // "Carpeta: %s  |  Calidad: %d kbps"
    const char* empezando;
    const char* empezandoDescarga;
    const char* descargandoYtDlp;
    const char* descargandoFfmpeg;
    const char* extrayendoFfmpeg;
    const char* ytDlpDescargado;
    const char* ffmpegDescargado;
    const char* fmtDescargando;     // "Descargando... %d%%"
    const char* fmtElemento;        // "Descargando elemento %d de %d..."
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
    const char* hayActualizacion;   // "Hay una versión nueva: %s. ¿Abrir la página de descarga?"
    const char* tituloActualizacion;
    const char* sinActualizacion;
    const char* errorActualizacion;
    const char* fmtVideo;           // "Descargando video: %s - %d%%"
    const char* fmtLista;           // "Descargando lista de reproducción %s: %d de %d - %s (quedan %d)"
    const char* fmtCanal;           // "Descargando canal %s: %d de %d - %s (quedan %d)"
    const char* fmtVarios;          // "Varios videos, enlace %d de %d: %s"
    const char* fmtListaSinNombre;  // "Descargando lista de reproducción: %d de %d, quedan %d"
    const char* fmtCanalSinNombre;  // "Descargando canal: %d de %d, quedan %d"
    const char* fmtListaSinCancion; // "Descargando lista de reproducción %s: %d de %d (quedan %d)"
    const char* fmtCanalSinCancion; // "Descargando canal %s: %d de %d (quedan %d)"
};

static const Textos TEXTOS_ES = {
    "Downyt 1.0.3",
    "Enlace de YouTube:",
    "Descargar",
    "Opciones",
    "Cancelar",
    "Abrir archivo",
    "Abrir carpeta",
    "Descargar m\xE1s",
    "Estado:",
    "Carpeta: %s  |  Calidad: %d kbps",
    "Empezando...",
    "Empezando la descarga...",
    "Descargando yt-dlp...",
    "Descargando ffmpeg...",
    "Extrayendo ffmpeg...",
    "yt-dlp descargado.",
    "ffmpeg descargado.",
    "Descargando... %d%%",
    "Descargando elemento %d de %d...",
    "Descargando lista...",
    "Leyendo la lista de reproducci\xF3n...",
    "Convirtiendo a MP3...",
    "Leyendo el enlace de YouTube...",
    "\xA1Listo! El MP3 est\xE1 en: %s",
    "Cancelado.",
    "Cancelando...",
    "Error al descargar. Revisa el enlace e int\xE9ntalo de nuevo.",
    "No se pudo descargar yt-dlp. Revisa tu conexi\xF3n a internet.",
    "No se pudo descargar ffmpeg. Revisa tu conexi\xF3n a internet.",
    "Pega un enlace de YouTube primero.",
    "Falta el enlace",
    "Falta yt-dlp. \xBF" "Descargarlo ahora?",
    "Falta yt-dlp",
    "Falta ffmpeg. \xBF" "Descargarlo ahora?",
    "Falta ffmpeg",
    "Configuraci\xF3n",
    "Carpeta de descargas:",
    "Examinar...",
    "Calidad MP3 (kbps):",
    "Aceptar",
    "Idioma:",
    "Tema:",
    "Sistema",
    "Claro",
    "Oscuro",
    "Elige la carpeta donde se guardar\xE1n los MP3:",
    "Hay descargas en curso. \xBF" "Deseas cancelarlas y cerrar el programa?",
    "Descargas en curso",
    "Donar para apoyar el desarrollo",
    "Buscar actualizaciones",
    "yt-dlp est\xE1 roto o no funciona. \xBF" "Descargarlo de nuevo?",
    "yt-dlp roto",
    "ffmpeg est\xE1 roto o no funciona. \xBF" "Descargarlo de nuevo?",
    "ffmpeg roto",
    "Buscando actualizaciones...",
    "Hay una versi\xF3n nueva: %s. \xBF" "Abrir la p\xE1gina de descarga?",
    "Actualizaci\xF3n disponible",
    "Ya tienes la versi\xF3n m\xE1s reciente.",
    "No se pudo comprobar si hay actualizaciones. Revisa tu conexi\xF3n a internet.",
    "Descargando video: %s - %d%%",
    "Descargando lista de reproducci\xF3n %s: %d de %d - %s (quedan %d)",
    "Descargando canal %s: %d de %d - %s (quedan %d)",
    "Varios videos, enlace %d de %d: %s",
    "Descargando lista de reproducci\xF3n: %d de %d, quedan %d",
    "Descargando canal: %d de %d, quedan %d",
    "Descargando lista de reproducci\xF3n %s: %d de %d (quedan %d)",
    "Descargando canal %s: %d de %d (quedan %d)"
};

static const Textos TEXTOS_EN = {
    "Downyt 1.0.3",
    "YouTube link:",
    "Download",
    "Options",
    "Cancel",
    "Open file",
    "Open folder",
    "Download more",
    "Status:",
    "Folder: %s  |  Quality: %d kbps",
    "Starting...",
    "Starting the download...",
    "Downloading yt-dlp...",
    "Downloading ffmpeg...",
    "Extracting ffmpeg...",
    "yt-dlp downloaded.",
    "ffmpeg downloaded.",
    "Downloading... %d%%",
    "Downloading item %d of %d...",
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
    "A new version is available: %s. Open the download page?",
    "Update available",
    "You already have the latest version.",
    "Could not check for updates. Check your internet connection.",
    "Downloading video: %s - %d%%",
    "Downloading playlist %s: %d of %d - %s (%d left)",
    "Downloading channel %s: %d of %d - %s (%d left)",
    "Several videos, link %d of %d: %s",
    "Downloading playlist: %d of %d, %d left",
    "Downloading channel: %d of %d, %d left",
    "Downloading playlist %s: %d of %d (%d left)",
    "Downloading channel %s: %d of %d (%d left)"
};

static const Textos* g_T = &TEXTOS_ES;

// Idioma del sistema: español si el idioma de la interfaz de Windows es español.
static std::string DetectarIdiomaSistema() {
    LANGID id = GetUserDefaultUILanguage();
    return PRIMARYLANGID(id) == LANG_SPANISH ? "es" : "en";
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
        if (g_hBarra) {
            SendMessageA(g_hBarra, PBM_SETBARCOLOR, 0,
                         oscuro ? RGB(0x4D, 0xA3, 0xFF) : RGB(0x00, 0x78, 0xD4));
            SendMessageA(g_hBarra, PBM_SETBKCOLOR, 0,
                         oscuro ? RGB(0x2D, 0x2D, 0x2D) : RGB(0xE6, 0xE6, 0xE6));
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
        HWND btns[] = { g_hCfgBtnExaminar, g_hCfgBtnAceptar, g_hCfgBtnCancelar,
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
    char idioma[8] = {0};
    GetPrivateProfileStringA("Config", "Idioma", "", idioma, 8, RutaIni().c_str());
    if (strcmp(idioma, "es") == 0 || strcmp(idioma, "en") == 0)
        g_idioma = idioma;
    else
        g_idioma = DetectarIdiomaSistema();
    g_T = (g_idioma == "en") ? &TEXTOS_EN : &TEXTOS_ES;
    char tema[16] = {0};
    GetPrivateProfileStringA("Config", "Tema", "", tema, 16, RutaIni().c_str());
    if (strcmp(tema, "light") == 0 || strcmp(tema, "dark") == 0)
        g_tema = tema;
    else
        g_tema = "system";
}

static void GuardarConfig() {
    WritePrivateProfileStringA("Config", "Carpeta", g_carpeta.c_str(), RutaIni().c_str());
    WritePrivateProfileStringA("Config", "Calidad", std::to_string(g_calidad).c_str(), RutaIni().c_str());
    WritePrivateProfileStringA("Config", "Idioma", g_idioma.c_str(), RutaIni().c_str());
    WritePrivateProfileStringA("Config", "Tema", g_tema.c_str(), RutaIni().c_str());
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

// Texto de estado inicial (carpeta y calidad) en el idioma actual.
static void ActualizarEstadoInicial() {
    if (!g_hEstado) return;
    char buf[1024];
    snprintf(buf, sizeof(buf), g_T->fmtEstadoInicial, g_carpeta.c_str(), g_calidad);
    SetWindowTextA(g_hEstado, buf);
}

// Pone el título de la ventana principal, con el porcentaje si está descargando.
static void ActualizarTitulo(int porcentaje) {
    if (!g_hMain) return;
    if (porcentaje >= 0) {
        char buf[256];
        snprintf(buf, sizeof(buf), "%s - %d%%", g_T->titulo, porcentaje);
        SetWindowTextA(g_hMain, buf);
    } else {
        SetWindowTextA(g_hMain, g_T->titulo);
    }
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
            PostProgreso(pct, etiqueta + " " + std::to_string(pct) + "%");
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
    std::string destino = exeDir + "\\ffmpeg.exe";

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

// Construye el texto de estado en directo a partir de lo que se sabe
// de la descarga actual: qué tipo es (video, lista, canal), su nombre,
// la canción que suena ahora, en qué número va y cuántas quedan.
// Si hay varios enlaces pegados, delante va "Varios videos, enlace X de Y".
static std::string ConstruirEstado() {
    char buf[1024];
    std::string base;
    if (g_tipoActual == T_LISTA) {
        if (g_itemY > 0) {
            if (!g_nombreLista.empty() && !g_tituloCancion.empty())
                snprintf(buf, sizeof(buf), g_T->fmtLista, g_nombreLista.c_str(),
                         g_itemX, g_itemY, g_tituloCancion.c_str(), g_itemY - g_itemX);
            else if (!g_nombreLista.empty())
                snprintf(buf, sizeof(buf), g_T->fmtListaSinCancion, g_nombreLista.c_str(),
                         g_itemX, g_itemY, g_itemY - g_itemX);
            else
                snprintf(buf, sizeof(buf), g_T->fmtListaSinNombre,
                         g_itemX, g_itemY, g_itemY - g_itemX);
            base = buf;
        } else if (!g_nombreLista.empty()) {
            base = g_T->descargandoLista;
            base += " " + g_nombreLista;
        } else {
            base = g_T->leyendoLista;
        }
    } else if (g_tipoActual == T_CANAL) {
        if (g_itemY > 0) {
            if (!g_nombreLista.empty() && !g_tituloCancion.empty())
                snprintf(buf, sizeof(buf), g_T->fmtCanal, g_nombreLista.c_str(),
                         g_itemX, g_itemY, g_tituloCancion.c_str(), g_itemY - g_itemX);
            else if (!g_nombreLista.empty())
                snprintf(buf, sizeof(buf), g_T->fmtCanalSinCancion, g_nombreLista.c_str(),
                         g_itemX, g_itemY, g_itemY - g_itemX);
            else
                snprintf(buf, sizeof(buf), g_T->fmtCanalSinNombre,
                         g_itemX, g_itemY, g_itemY - g_itemX);
            base = buf;
        } else if (!g_nombreLista.empty()) {
            base = g_T->descargandoLista;
            base += " " + g_nombreLista;
        } else {
            base = g_T->leyendoLista;
        }
    } else {
        if (!g_tituloCancion.empty() && g_pctActual >= 0)
            snprintf(buf, sizeof(buf), g_T->fmtVideo, g_tituloCancion.c_str(), g_pctActual);
        else if (g_pctActual >= 0)
            snprintf(buf, sizeof(buf), g_T->fmtDescargando, g_pctActual);
        else
            snprintf(buf, sizeof(buf), "%s", g_T->empezandoDescarga);
        base = buf;
    }
    if (g_totalEnlaces > 1) {
        char pref[1200];
        snprintf(pref, sizeof(pref), g_T->fmtVarios,
                 g_enlaceActual, g_totalEnlaces, base.c_str());
        return pref;
    }
    return base;
}

// Interpreta una línea de salida de yt-dlp y actualiza la barra y el estado.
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
            PostProgreso(-1, ConstruirEstado());
        } else {
            PostProgreso(-1, g_T->descargandoLista);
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
    std::string ytDlp = CarpetaExe() + "\\yt-dlp.exe";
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
    std::string ytDlp = exeDir + "\\yt-dlp.exe";

    // Estado de este enlace: tipo, nombre, canción, elemento y carpeta.
    g_tipoActual = TipoDeEnlace(url);
    g_nombreLista.clear();
    g_tituloCancion.clear();
    g_itemX = 0;
    g_itemY = 0;
    g_pctActual = -1;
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
        " --newline --no-warnings"
        " --extract-audio --audio-format mp3"
        " --audio-quality " + std::to_string(g_calidad) +
        " --yes-playlist --concurrent-fragments 4"
        " --print after_move:filepath"
        " --ffmpeg-location \"" + exeDir + "\""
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
        if (g_enDescarga && !g_infoVideos.empty()) {
            int idx = ContarMp3Desde(g_inicioEnlace); // video en curso (0 = primero)
            if (idx < 0) idx = 0;
            if (idx >= (int)g_infoVideos.size()) idx = (int)g_infoVideos.size() - 1;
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
                g_itemX = idx + 1;
                if (g_itemY <= 0) g_itemY = (int)g_infoVideos.size();
                g_tituloCancion = g_infoVideos[idx].titulo;
                long long total = g_infoVideos[idx].tamano;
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
        if (!DescargarArchivo(URL_YTDLP, exeDir + "\\yt-dlp.exe", g_T->descargandoYtDlp)) {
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
        PostProgreso(0, g_T->empezandoDescarga);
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
static const char* CALIDADES[] = { "128", "192", "256", "320" };

static void AplicarFuente(HWND h) {
    SendMessageA(h, WM_SETFONT, (WPARAM)(g_fuente ? g_fuente : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
}

// Reconstruye las opciones del selector de tema en el idioma actual.
static void ReconstruirComboTema() {
    if (!g_hCfgComboTema) return;
    SendMessageA(g_hCfgComboTema, CB_RESETCONTENT, 0, 0);
    SendMessageA(g_hCfgComboTema, CB_ADDSTRING, 0, (LPARAM)g_T->temaSistema);
    SendMessageA(g_hCfgComboTema, CB_ADDSTRING, 0, (LPARAM)g_T->temaClaro);
    SendMessageA(g_hCfgComboTema, CB_ADDSTRING, 0, (LPARAM)g_T->temaOscuro);
    int sel = 0;
    if (g_tema == "light") sel = 1;
    else if (g_tema == "dark") sel = 2;
    SendMessageA(g_hCfgComboTema, CB_SETCURSEL, sel, 0);
}

// Aplica el idioma actual a todos los textos de la ventana principal
// y de la ventana de configuración (si está abierta).
static void AplicarIdioma() {
    g_T = (g_idioma == "en") ? &TEXTOS_EN : &TEXTOS_ES;
    if (g_hMain) {
        SetWindowTextA(g_hMain, g_T->titulo);
        if (g_hTxtTitulo) SetWindowTextA(g_hTxtTitulo, g_T->titulo);
        SetWindowTextA(g_hTxtEnlace, g_T->etiquetaEnlace);
        SetWindowTextA(g_hBtnDescargar, g_T->btnDescargar);
        SetWindowTextA(g_hBtnOpciones, g_T->btnOpciones);
        SetWindowTextA(g_hBtnCancelar, g_T->btnCancelar);
        SetWindowTextA(g_hTxtEstadoEtiq, g_T->etiquetaEstado);
        if (g_hBtnAbrirArchivo) SetWindowTextA(g_hBtnAbrirArchivo, g_T->btnAbrirArchivo);
        if (g_hBtnAbrirCarpeta) SetWindowTextA(g_hBtnAbrirCarpeta, g_T->btnAbrirCarpeta);
        if (g_hBtnDescargarMas) SetWindowTextA(g_hBtnDescargarMas, g_T->btnDescargarMas);
        if (!g_hHilo) ActualizarEstadoInicial();
    }
    if (g_hCfgVentana) {
        SetWindowTextA(g_hCfgVentana, g_T->tituloConfig);
        SetWindowTextA(g_hCfgTxtCarpeta, g_T->etiquetaCarpeta);
        SetWindowTextA(g_hCfgBtnExaminar, g_T->btnExaminar);
        SetWindowTextA(g_hCfgTxtCalidad, g_T->etiquetaCalidad);
        SetWindowTextA(g_hCfgTxtIdioma, g_T->etiquetaIdioma);
        SetWindowTextA(g_hCfgTxtTema, g_T->etiquetaTema);
        SetWindowTextA(g_hCfgBtnDonar, g_T->btnDonar);
        SetWindowTextA(g_hCfgBtnActualizar, g_T->btnActualizar);
        SetWindowTextA(g_hCfgBtnAceptar, g_T->btnAceptar);
        SetWindowTextA(g_hCfgBtnCancelar, g_T->btnCancelar);
        ReconstruirComboTema();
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

// Busca actualizaciones en GitHub (botón de Opciones). Síncrono: la
// respuesta de la API es pequeña y la ventana de opciones espera.
// Si el repositorio no existe todavía, la API devuelve 404 y se avisa
// de que no se pudo comprobar, sin fallar.
static void ComprobarActualizaciones(HWND hWnd) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    std::string json = std::string(tmp) + "downyt_update.json";
    DeleteFileA(json.c_str());
    HRESULT hr = URLDownloadToFileA(nullptr, URL_API_ACTUALIZACIONES, json.c_str(), 0, nullptr);
    if (FAILED(hr) || !ExisteArchivo(json)) {
        MessageBoxA(hWnd, g_T->errorActualizacion, g_T->tituloActualizacion,
                    MB_OK | MB_ICONWARNING);
        return;
    }
    // Lee el JSON y busca "tag_name": "vX.Y.Z".
    FILE* f = fopen(json.c_str(), "rb");
    std::string contenido;
    if (f) {
        char b[4096];
        size_t n;
        while ((n = fread(b, 1, sizeof(b), f)) > 0) contenido.append(b, n);
        fclose(f);
    }
    DeleteFileA(json.c_str());
    std::string etiqueta;
    size_t p = contenido.find("\"tag_name\"");
    if (p != std::string::npos) {
        size_t a = contenido.find('"', p + 10);
        size_t b = a == std::string::npos ? std::string::npos : contenido.find('"', a + 1);
        if (a != std::string::npos && b != std::string::npos)
            etiqueta = contenido.substr(a + 1, b - a - 1);
    }
    if (etiqueta.empty()) {
        MessageBoxA(hWnd, g_T->errorActualizacion, g_T->tituloActualizacion,
                    MB_OK | MB_ICONWARNING);
        return;
    }
    if (CompararVersiones(etiqueta, VERSION_APP) > 0) {
        char buf[512];
        snprintf(buf, sizeof(buf), g_T->hayActualizacion, etiqueta.c_str());
        if (MessageBoxA(hWnd, buf, g_T->tituloActualizacion,
                        MB_YESNO | MB_ICONQUESTION) == IDYES)
            ShellExecuteA(hWnd, "open", URL_LANZAMIENTOS, nullptr, nullptr, SW_SHOWNORMAL);
    } else {
        MessageBoxA(hWnd, g_T->sinActualizacion, g_T->tituloActualizacion,
                    MB_OK | MB_ICONINFORMATION);
    }
}

static LRESULT CALLBACK ProcConfig(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hCfgVentana = hWnd;
        g_hCfgTxtCarpeta = CreateWindowExA(0, "STATIC", g_T->etiquetaCarpeta,
            WS_CHILD | WS_VISIBLE, 12, 12, 380, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgEdit = CreateWindowExA(0, "EDIT", g_carpeta.c_str(),
            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 12, 30, 292, 26, hWnd,
            (HMENU)ID_CFG_EDIT_CARPETA, g_hInst, nullptr);
        g_hCfgBtnExaminar = CreateWindowExA(0, "BUTTON", g_T->btnExaminar,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 312, 30, 92, 26, hWnd,
            (HMENU)ID_CFG_BTN_EXAMINAR, g_hInst, nullptr);
        g_hCfgTxtCalidad = CreateWindowExA(0, "STATIC", g_T->etiquetaCalidad,
            WS_CHILD | WS_VISIBLE, 12, 66, 200, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgCombo = CreateWindowExA(0, "COMBOBOX", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 12, 84, 140, 90, hWnd,
            (HMENU)ID_CFG_COMBO_CALIDAD, g_hInst, nullptr);
        g_hCfgTxtIdioma = CreateWindowExA(0, "STATIC", g_T->etiquetaIdioma,
            WS_CHILD | WS_VISIBLE, 12, 120, 200, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgComboIdioma = CreateWindowExA(0, "COMBOBOX", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 12, 138, 180, 90, hWnd,
            (HMENU)ID_CFG_COMBO_IDIOMA, g_hInst, nullptr);
        g_hCfgTxtTema = CreateWindowExA(0, "STATIC", g_T->etiquetaTema,
            WS_CHILD | WS_VISIBLE, 12, 174, 200, 16, hWnd, nullptr, g_hInst, nullptr);
        g_hCfgComboTema = CreateWindowExA(0, "COMBOBOX", "",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 12, 192, 180, 90, hWnd,
            (HMENU)ID_CFG_COMBO_TEMA, g_hInst, nullptr);
        g_hCfgBtnDonar = CreateWindowExA(0, "BUTTON", g_T->btnDonar,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 12, 228, 220, 30, hWnd,
            (HMENU)ID_CFG_BTN_DONAR, g_hInst, nullptr);
        g_hCfgBtnActualizar = CreateWindowExA(0, "BUTTON", g_T->btnActualizar,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 240, 228, 164, 30, hWnd,
            (HMENU)ID_CFG_BTN_ACTUALIZAR, g_hInst, nullptr);
        g_hCfgBtnAceptar = CreateWindowExA(0, "BUTTON", g_T->btnAceptar,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | BS_DEFPUSHBUTTON, 212, 272, 92, 30, hWnd,
            (HMENU)ID_CFG_BTN_ACEPTAR, g_hInst, nullptr);
        g_hCfgBtnCancelar = CreateWindowExA(0, "BUTTON", g_T->btnCancelar,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 312, 272, 92, 30, hWnd,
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
        AplicarFuente(g_hCfgBtnDonar);
        AplicarFuente(g_hCfgBtnActualizar);
        AplicarFuente(g_hCfgBtnAceptar);
        AplicarFuente(g_hCfgBtnCancelar);
        for (int i = 0; i < 4; i++) {
            SendMessageA(g_hCfgCombo, CB_ADDSTRING, 0, (LPARAM)CALIDADES[i]);
            if (atoi(CALIDADES[i]) == g_calidad)
                SendMessageA(g_hCfgCombo, CB_SETCURSEL, i, 0);
        }
        SendMessageA(g_hCfgComboIdioma, CB_ADDSTRING, 0, (LPARAM)"Espa\xF1ol");
        SendMessageA(g_hCfgComboIdioma, CB_ADDSTRING, 0, (LPARAM)"English");
        SendMessageA(g_hCfgComboIdioma, CB_SETCURSEL, g_idioma == "en" ? 1 : 0, 0);
        ReconstruirComboTema();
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
            BROWSEINFOA bi = {0};
            bi.hwndOwner = hWnd;
            bi.lpszTitle = g_T->tituloExaminar;
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
            if (pidl) {
                char ruta[MAX_PATH];
                if (SHGetPathFromIDListA(pidl, ruta))
                    SetWindowTextA(g_hCfgEdit, ruta);
                CoTaskMemFree(pidl);
            }
        } else if (id == ID_CFG_BTN_ACEPTAR) {
            char carpeta[MAX_PATH];
            GetWindowTextA(g_hCfgEdit, carpeta, MAX_PATH);
            std::string c = Recortar(carpeta);
            if (!c.empty()) g_carpeta = c;
            int sel = (int)SendMessageA(g_hCfgCombo, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && sel < 4) g_calidad = atoi(CALIDADES[sel]);
            int selIdioma = (int)SendMessageA(g_hCfgComboIdioma, CB_GETCURSEL, 0, 0);
            if (selIdioma == 0) g_idioma = "es";
            else if (selIdioma == 1) g_idioma = "en";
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
        } else if (id == ID_CFG_COMBO_IDIOMA && HIWORD(wParam) == CBN_SELCHANGE) {
            // Cambio inmediato de idioma: se aplica y se guarda al momento.
            int selIdioma = (int)SendMessageA(g_hCfgComboIdioma, CB_GETCURSEL, 0, 0);
            if (selIdioma == 0) g_idioma = "es";
            else if (selIdioma == 1) g_idioma = "en";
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
    int ancho = 420, alto = 350;
    RECT r;
    GetWindowRect(g_hMain, &r);
    int x = r.left + ((r.right - r.left) - ancho) / 2;
    int y = r.top + ((r.bottom - r.top) - alto) / 2;
    HWND hCfg = CreateWindowExA(WS_EX_DLGMODALFRAME, "VentanaConfig", g_T->tituloConfig,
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
    // Refresca el texto de estado con los valores nuevos.
    ActualizarEstadoInicial();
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
    ShowWindow(g_hBarra, SW_SHOW);
    SetWindowPos(g_hTxtEnlace, nullptr, 12, 44, 500, 16, SWP_NOZORDER);
    SetWindowPos(g_hEditUrl, nullptr, 12, 62, 500, 26, SWP_NOZORDER);
    SetWindowPos(g_hBtnDescargar, nullptr, 78, 98, 116, 32, SWP_NOZORDER);
    SetWindowPos(g_hBtnOpciones, nullptr, 204, 98, 116, 32, SWP_NOZORDER);
    SetWindowPos(g_hBtnCancelar, nullptr, 330, 98, 116, 32, SWP_NOZORDER);
    SetWindowPos(g_hBarra, nullptr, 12, 142, 500, 22, SWP_NOZORDER);
    SetWindowPos(g_hTxtEstadoEtiq, nullptr, 12, 172, 500, 16, SWP_NOZORDER);
    SetWindowPos(g_hEstado, nullptr, 12, 190, 500, 26, SWP_NOZORDER);
    ShowWindow(g_hBtnAbrirArchivo, SW_HIDE);
    ShowWindow(g_hBtnAbrirCarpeta, SW_HIDE);
    ShowWindow(g_hBtnDescargarMas, SW_HIDE);
    EnableWindow(g_hBtnDescargar, TRUE);
    EnableWindow(g_hBtnOpciones, TRUE);
    EnableWindow(g_hBtnCancelar, FALSE);
    SetWindowTextA(g_hEditUrl, "");
    SendMessageA(g_hBarra, PBM_SETPOS, 0, 0);
    ActualizarEstadoInicial();
    ActualizarTitulo(-1);
    PonerBotonPredeterminado(g_hBtnDescargar);
    SetFocus(g_hEditUrl);
}

// Pantalla de terminado: solo quedan el estado y las opciones de
// después de la descarga. Los controles de entrada se ocultan con
// SW_HIDE, así que tampoco se puede llegar a ellos con Tab.
static void MostrarEstadoTerminado() {
    g_terminado = true;
    ShowWindow(g_hTxtEnlace, SW_HIDE);
    ShowWindow(g_hEditUrl, SW_HIDE);
    ShowWindow(g_hBtnDescargar, SW_HIDE);
    ShowWindow(g_hBtnOpciones, SW_HIDE);
    ShowWindow(g_hBtnCancelar, SW_HIDE);
    ShowWindow(g_hBarra, SW_HIDE);
    // Subir el estado y centrar los botones para que la ventana
    // pequeña quede ordenada y no vacía.
    SetWindowPos(g_hTxtEstadoEtiq, nullptr, 12, 48, 500, 16, SWP_NOZORDER);
    SetWindowPos(g_hEstado, nullptr, 12, 66, 500, 26, SWP_NOZORDER);
    bool archivo = !g_multi && !g_archivoDescargado.empty() &&
                   ExisteArchivo(g_archivoDescargado);
    int n = archivo ? 3 : 2;
    int anchoBtn = 160, hueco = 8;
    int total = n * anchoBtn + (n - 1) * hueco;
    int x = 12 + (500 - total) / 2;
    int y = 104;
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

static void AlPulsarDescargar() {
    if (g_hHilo) return;  // ya hay una descarga en curso
    char texto[8192];
    GetWindowTextA(g_hEditUrl, texto, 8192);
    std::string t = Recortar(texto);
    if (t.empty()) {
        MessageBoxA(g_hMain, g_T->faltaEnlace, g_T->tituloFaltaEnlace,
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
        MessageBoxA(g_hMain, g_T->faltaEnlace, g_T->tituloFaltaEnlace,
                    MB_OK | MB_ICONWARNING);
        return;
    }
    std::string exeDir = CarpetaExe();
    // No basta con que el archivo exista: se comprueba que funcione.
    int estadoYt = EstadoDependencia(exeDir + "\\yt-dlp.exe", "--version");
    int estadoFf = EstadoDependencia(exeDir + "\\ffmpeg.exe", "-version");
    bool faltaYt = estadoYt != 0;
    bool faltaFf = estadoFf != 0;
    if (faltaYt) {
        const char* msg = estadoYt == 1 ? g_T->faltaYtDlp : g_T->rotoYtDlp;
        const char* tit = estadoYt == 1 ? g_T->tituloFaltaYtDlp : g_T->tituloRotoYtDlp;
        if (MessageBoxA(g_hMain, msg, tit,
                        MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
    }
    if (faltaFf) {
        const char* msg = estadoFf == 1 ? g_T->faltaFfmpeg : g_T->rotoFfmpeg;
        const char* tit = estadoFf == 1 ? g_T->tituloFaltaFfmpeg : g_T->tituloRotoFfmpeg;
        if (MessageBoxA(g_hMain, msg, tit,
                        MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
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
    SendMessageA(g_hBarra, PBM_SETPOS, 0, 0);
    SetWindowTextA(g_hEstado, g_T->empezando);
    ActualizarTitulo(0);
    g_hHilo = CreateThread(nullptr, 0, HiloTrabajo, d, 0, nullptr);
}

static LRESULT CALLBACK ProcPrincipal(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hMain = hWnd;
        // Título grande de la ventana, en negrita.
        g_hTxtTitulo = CreateWindowExA(0, "STATIC", g_T->titulo,
            WS_CHILD | WS_VISIBLE, 12, 10, 500, 22, hWnd, (HMENU)ID_TXT_TITULO, g_hInst, nullptr);
        CreateWindowExA(0, "STATIC", "",
            WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ, 12, 36, 500, 2, hWnd,
            (HMENU)ID_SEPARADOR, g_hInst, nullptr);
        g_hTxtEnlace = CreateWindowExA(0, "STATIC", g_T->etiquetaEnlace,
            WS_CHILD | WS_VISIBLE, 12, 44, 500, 16, hWnd, (HMENU)ID_TXT_ENLACE, g_hInst, nullptr);
        g_hEditUrl = CreateWindowExA(0, "EDIT", "",
            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
            12, 62, 500, 26, hWnd, (HMENU)ID_EDIT_URL, g_hInst, nullptr);
        // Fila de botones centrada, los tres del mismo tamaño.
        g_hBtnDescargar = CreateWindowExA(0, "BUTTON", g_T->btnDescargar,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | BS_DEFPUSHBUTTON,
            78, 98, 116, 32, hWnd, (HMENU)ID_BTN_DESCARGAR, g_hInst, nullptr);
        g_hBtnOpciones = CreateWindowExA(0, "BUTTON", g_T->btnOpciones,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            204, 98, 116, 32, hWnd, (HMENU)ID_BTN_OPCIONES, g_hInst, nullptr);
        g_hBtnCancelar = CreateWindowExA(0, "BUTTON", g_T->btnCancelar,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | WS_DISABLED,
            330, 98, 116, 32, hWnd, (HMENU)ID_BTN_CANCELAR, g_hInst, nullptr);
        g_hBarra = CreateWindowExA(0, "msctls_progress32", "",
            WS_CHILD | WS_VISIBLE, 12, 142, 500, 22, hWnd, (HMENU)ID_BARRA, g_hInst, nullptr);
        SendMessageA(g_hBarra, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
        SendMessageA(g_hBarra, PBM_SETPOS, 0, 0);
        g_hTxtEstadoEtiq = CreateWindowExA(0, "STATIC", g_T->etiquetaEstado,
            WS_CHILD | WS_VISIBLE, 12, 172, 500, 16, hWnd, (HMENU)ID_TXT_ESTADO_ETIQ, g_hInst, nullptr);
        // Cuadro de estado de una sola línea: un cuadro multilínea se queda
        // con la tecla Tab (DLGC_WANTALLKEYS) y Tab/Mayús+Tab se atascan en él.
        // De una línea, Tab y Mayús+Tab pasan por él como por cualquier control.
        g_hEstado = CreateWindowExA(0, "EDIT", "",
            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_READONLY | ES_AUTOHSCROLL,
            12, 190, 500, 26, hWnd, (HMENU)ID_TXT_ESTADO, g_hInst, nullptr);
        // Botones de después de la descarga: empiezan ocultos y solo se
        // muestran cuando una descarga termina bien. Se crean después del
        // cuadro de estado para que el recorrido de Tab sea: enlace,
        // Descargar, Opciones, Cancelar, estado, Abrir archivo,
        // Abrir carpeta, Descargar más.
        g_hBtnAbrirArchivo = CreateWindowExA(0, "BUTTON", g_T->btnAbrirArchivo,
            WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON | WS_DISABLED,
            12, 230, 160, 32, hWnd, (HMENU)ID_BTN_ABRIR_ARCHIVO, g_hInst, nullptr);
        g_hBtnAbrirCarpeta = CreateWindowExA(0, "BUTTON", g_T->btnAbrirCarpeta,
            WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON | WS_DISABLED,
            180, 230, 160, 32, hWnd, (HMENU)ID_BTN_ABRIR_CARPETA, g_hInst, nullptr);
        g_hBtnDescargarMas = CreateWindowExA(0, "BUTTON", g_T->btnDescargarMas,
            WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON | WS_DISABLED,
            348, 230, 160, 32, hWnd, (HMENU)ID_BTN_DESCARGAR_MAS, g_hInst, nullptr);
        SendMessageA(g_hTxtTitulo, WM_SETFONT, (WPARAM)g_fuenteTitulo, TRUE);
        AplicarFuente(g_hTxtEnlace);
        AplicarFuente(g_hEditUrl);
        AplicarFuente(g_hBtnDescargar);
        AplicarFuente(g_hBtnOpciones);
        AplicarFuente(g_hBtnCancelar);
        AplicarFuente(g_hTxtEstadoEtiq);
        AplicarFuente(g_hEstado);
        AplicarFuente(g_hBtnAbrirArchivo);
        AplicarFuente(g_hBtnAbrirCarpeta);
        AplicarFuente(g_hBtnDescargarMas);
        ActualizarEstadoInicial();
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
            SetWindowTextA(g_hEstado, g_T->cancelando);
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
            SendMessageA(g_hBarra, PBM_SETPOS, pct, 0);
            ActualizarTitulo(pct);
        }
        if (texto) {
            SetWindowTextA(g_hEstado, texto);
            free(texto);
        }
        return 0;
    }
    case WM_APP_FIN: {
        bool exito = (wParam != 0);
        char* texto = (char*)lParam;
        SendMessageA(g_hBarra, PBM_SETPOS, exito ? 100 : 0, 0);
        ActualizarTitulo(-1);
        if (texto) {
            SetWindowTextA(g_hEstado, texto);
            free(texto);
        }
        if (exito) {
            // Descarga terminada bien: solo quedan el estado y las opciones.
            MostrarEstadoTerminado();
        } else {
            EnableWindow(g_hBtnDescargar, TRUE);
            EnableWindow(g_hBtnOpciones, TRUE);
            EnableWindow(g_hBtnCancelar, FALSE);
        }
        if (g_hHilo) { CloseHandle(g_hHilo); g_hHilo = nullptr; }
        return 0;
    }
    case WM_CLOSE: {
        if (g_hHilo) {
            // Hay una descarga en curso: avisar antes de cerrar.
            int r = MessageBoxA(hWnd, g_T->cerrarPregunta, g_T->cerrarTitulo,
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
