[Español](README.md) · [English](README.en.md) · [Português](README.pt.md) · [Français](README.fr.md) · Deutsch · [العربية](README.ar.md) · [中文](README.zh.md)

# Downyt

Ein kleines Windows-Programm, das den Ton von YouTube-Videos
herunterlädt und in MP3 umwandelt. Es funktioniert mit einzelnen
Videos, Wiedergabelisten und ganzen Kanälen.

## Verwendung

1. Kopiere `Downyt.exe` in einen beliebigen Ordner.
2. Öffne es mit einem Doppelklick.
3. Füge den YouTube-Link in das Textfeld ein. Du kannst auch mehrere
   Links einfügen, durch Leerzeichen getrennt oder einen pro Zeile:
   Jeder Zeilenumbruch wird automatisch zu einem Leerzeichen, und sie
   werden nacheinander heruntergeladen.
4. Klicke auf **Herunterladen** (oder drücke **Enter** im Linkfeld).
5. Die MP3 wird im Download-Ordner gespeichert (standardmäßig der
   Musik-Ordner von Windows mit einem Unterordner namens **Downyt**).
6. Wenn es fertig ist, ändert sich der Bildschirm: Das Linkfeld und
   die Schaltflächen Herunterladen, Optionen und Abbrechen
   verschwinden, und nur drei Schaltflächen bleiben: **Datei öffnen**
   (öffnet die MP3 mit dem Standardprogramm), **Ordner öffnen**
   (öffnet den Download-Ordner) und **Weiter herunterladen** (geht
   zurück zum Eingabebildschirm für einen weiteren Download). Bei
   einer Wiedergabeliste oder einem Kanal gibt es keine Schaltfläche
   **Datei öffnen**, weil es mehrere Dateien sind: nur **Ordner
   öffnen** und **Weiter herunterladen**. Achtung: Ein Videolink, der
   `&list=` enthält, zählt als Wiedergabeliste. Für ein einzelnes
   Video nimm also einen Link ohne `&list=`.

## Fortschritt im Titel

Es gibt kein Statusfeld: Der Fortschritt wird nur im Fenstertitel
angezeigt, der immer sagt, welches Video gerade heruntergeladen
wird, bei welcher Nummer es ist und wie viel Prozent es sind. Der
Titel zeigt nie die Version an.

- Einzelnes Video: "Downyt - Video wird heruntergeladen: Titel des Songs - 45 %".
- Wiedergabeliste: "Downyt - Wiedergabeliste wird heruntergeladen
  Name der Liste: Video 3 von 24 - 45 %".
- Kanal: "Downyt - Kanal wird heruntergeladen Name des Kanals:
  Video 3 von 24 - 45 %".

Wenn etwas fehlschlägt, sagt ein Meldungsfenster, was passiert ist.

Das Programm liest Titel und Größe jedes Videos, bevor es
heruntergeladen wird, und schaut während des Downloads auf die Größe
der Datei, die gerade heruntergeladen wird, um den echten Prozentsatz
zu berechnen. Es lädt die Teile des Audios parallel herunter.

## Unterordner

Wenn du eine Wiedergabeliste, einen Künstler oder einen Kanal
herunterlädst, werden die Dateien in einem Unterordner mit seinem
Namen im Download-Ordner gespeichert. Einzelne Videos kommen direkt
in den Download-Ordner.

## Tastatur- und NVDA-Nutzung

Das ganze Fenster kann nur mit der Tastatur benutzt werden:

- **Tab** geht die Steuerelemente der Reihe nach durch: Link,
  **Herunterladen**, **Optionen**, **Abbrechen** und nach einem
  Download **Datei öffnen**, **Ordner öffnen** und **Weiter
  herunterladen**. **Umschalt+Tab** geht in denselben
  Steuerelementen zurück. Wenn ein Download fertig ist, sind die
  Eingabesteuerelemente wirklich ausgeblendet (nicht nur
  deaktiviert), sodass Tab nicht durch sie geht: Es geht nur durch
  die drei Schaltflächen nach dem Download.
- **Enter** im Linkfeld startet den Download direkt.
- Der Fenstertitel zeigt den Fortschritt während des Downloads: was
  heruntergeladen wird, bei welcher Nummer es ist und den Prozentsatz
  (zum Beispiel: "Downyt - Video wird heruntergeladen: Titel des
  Songs - 45 %").
- Das Optionen-Fenster lässt sich auch mit Tab durchgehen: Ordner,
  **Durchsuchen...**, Qualität, Sprache, Design, **Spenden, um die
  Entwicklung zu unterstützen**, **Nach Updates suchen**, **Über**,
  **Problem melden**, **OK** und **Abbrechen**.
- Die Ja/Nein-Fragen (yt-dlp oder ffmpeg fehlt, Schließen bei
  laufenden Downloads) sind normale Meldungsfenster, die NVDA gut
  vorliest.

## Sprache

Beim ersten Start folgt das Programm der Windows-Sprache: Spanisch,
Englisch, Französisch, Deutsch, Arabisch, Chinesisch oder
Portugiesisch. Unter **Optionen** gibt es eine Sprachauswahl
(**Español**, **English**, **Français**, **Deutsch**, **العربية**,
**中文**, **Português**), die sofort angewendet und gespeichert wird.
Alle Texte im Fenster, die Meldungen und die Abfragen gibt es in
allen sieben Sprachen.

## Erster Start: benötigte Programme

Das Programm braucht zwei Dateien neben der `.exe`, um zu
funktionieren:

- `yt-dlp.exe` — lädt den Ton von YouTube herunter.
- `ffmpeg.exe` — wandelt den Ton in MP3 um.

Wenn eine davon beim Klicken auf **Herunterladen** fehlt, fragt das
Programm, ob du sie jetzt herunterladen willst. Sag ja, und es lädt
sie selbst herunter:

- yt-dlp wird von seiner offiziellen GitHub-Seite heruntergeladen.
- ffmpeg wird von gyan.dev heruntergeladen (Version „essentials")
  und selbst entpackt.

Wenn eine der beiden kaputt ist (leere Datei oder eine, die nicht
startet), erkennt das Programm es vor dem Download und bietet an,
sie erneut herunterzuladen. Sonst muss nichts installiert werden.

## Updates und Spenden

Unter **Optionen** gibt es vier weitere Schaltflächen:

- **Nach Updates suchen**: prüft, ob es eine neue Version auf GitHub
  gibt (Repository Nadayy/Downyt). Wenn es eine gibt, fragt es, ob
  du sie herunterladen und installieren willst: Es lädt sie herunter,
  schließt Downyt, installiert sie und öffnet es mit der neuen
  Version wieder. Wenn es keine Verbindung gibt oder das Repository
  noch nicht existiert, meldet es, dass die Prüfung nicht möglich
  war. Downyt prüft beim Start auch selbst, ob es eine neue Version
  gibt, und fragt, ob du sie herunterladen und installieren willst,
  wenn es eine gibt.
- **Spenden, um die Entwicklung zu unterstützen**: Wenn dir Downyt gefällt, kannst du mir auf Ko-fi einen Kaffee spendieren (ko-fi.com/naday).
- **Über**: zeigt die Downyt-Version und eine kurze Beschreibung.
- **Problem melden**: öffnet die GitHub-Seite, auf der Probleme
  gemeldet werden können (dafür braucht man ein GitHub-Konto).

## Helles und dunkles Design

Unter **Optionen** gibt es eine **Design**-Auswahl mit drei
Möglichkeiten:

- **System** (Standard): folgt dem Windows-Design (hell oder dunkel
  je nach Windows-Einstellung).
- **Hell**: immer hell.
- **Dunkel**: immer dunkel.

Es wird sofort angewendet und gespeichert. Im dunklen Modus werden
Fenster, Texte, Felder, Schaltflächen und das Optionen-Fenster
dunkel, auch die Titelleiste unter Windows 10 und 11. Wenn du das
Windows-Design änderst, während das Programm offen ist und auf
**System** steht, ändert sich das Programm mit. Normale
Windows-Meldungsfenster (Ja/Nein-Fragen) folgen dem Systemaussehen,
nicht dem Design des Programms.

## Aussehen

Das Fenster hat einen fetten Titel, gleich große Schaltflächen in
einer zentrierten Reihe und überall gleiche Abstände. Es benutzt die
Schrift Segoe UI und die modernen Windows-Steuerelemente.

## Einstellungen

Die Schaltfläche **Optionen** öffnet ein Fenster mit acht Dingen:

- **Download-Ordner**: wo die MP3s gespeichert werden. Klicke auf
  **Durchsuchen...**, um einen anderen Ordner zu wählen.
- **MP3-Qualität**: 128, 192, 256 oder 320 kbps (Standard 192).
- **Sprache**: Español, English, Français, Deutsch, العربية, 中文
  oder Português (wird sofort angewendet).
- **Design**: System, Hell oder Dunkel (wird sofort angewendet).
- **Spenden, um die Entwicklung zu unterstützen**: Wenn dir Downyt gefällt, kannst du mir auf Ko-fi einen Kaffee spendieren.
- **Nach Updates suchen**: prüft, ob es eine neue Version gibt, und fragt, wenn es eine gibt, ob du sie herunterladen und installieren willst.
- **Über**: zeigt die Downyt-Version und eine kurze Beschreibung.
- **Problem melden**: öffnet die GitHub-Seite, auf der Probleme gemeldet werden können.

Die Einstellungen werden in der Datei `Downyt.ini` neben der `.exe`
gespeichert.

## Abbrechen und Schließen

- Die Schaltfläche **Abbrechen** stoppt den laufenden Download.
- Wenn du versuchst, das Programm zu schließen (mit dem X oder
  Alt+F4), während ein Download läuft, fragt es: „Es laufen
  Downloads. Möchtest du sie abbrechen und das Programm schließen?"
  Wenn du ja sagst, bricht es den Download ab und schließt; wenn du
  nein sagst, bleibt das Programm offen und der Download läuft weiter.

## Hinweise

- Bei einer Wiedergabeliste oder einem Kanal werden alle Videos
  heruntergeladen, eines nach dem anderen. Der Fenstertitel zeigt den
  Fortschritt jedes Videos.
- Die MP3 heißt wie der Videotitel.
- **Datei öffnen** erscheint bei einem einzelnen Video immer: Das
  Programm fragt yt-dlp nach dem endgültigen MP3-Pfad und sucht, wenn
  das fehlschlägt, die neueste MP3 im Download-Ordner.
- Das Programm ist eine einzige `.exe` und braucht keine Installation.

## Wie es gemacht wurde

Eine einzige Datei `Downyt.cpp` in C++17, nur mit der Windows-API
(Win32). Sie wird für 64-Bit-Windows kompiliert mit:

```
x86_64-w64-mingw32-g++ -std=c++17 -O2 -mwindows -static-libgcc -static-libstdc++ \
    -o Downyt.exe Downyt.cpp \
    -lurlmon -lole32 -lshell32 -lcomdlg32 -lcomctl32 -lshlwapi -luuid -luxtheme
```
