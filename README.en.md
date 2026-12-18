[Español](README.md) · English · [Português](README.pt.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [العربية](README.ar.md) · [中文](README.zh.md)

# Downyt

A small Windows program that downloads the audio of YouTube videos
and converts it to MP3. It works with single videos, playlists and
whole channels.

## How to use

1. Copy `Downyt.exe` to any folder.
2. Open it with a double click.
3. Paste the YouTube link in the text field. You can also paste
   several links separated by spaces or one per line: each line break
   automatically becomes a space, and they download one after another.
4. Press **Download** (or press **Enter** in the link field).
5. The MP3 is saved in the download folder (by default, the Windows
   Music folder with a subfolder called **Downyt**).
6. When it finishes, the screen changes: the link field, the
   Download, Options and Cancel buttons disappear, and only three
   buttons remain: **Open file** (opens the MP3 with the default
   program), **Open folder** (opens the download folder) and
   **Download more** (goes back to the input screen for another
   download). With a playlist or a channel there is no **Open file**,
   because there are several files: only **Open folder** and
   **Download more**. Note: a video link that contains `&list=`
   counts as a playlist, so for a single video use a link without
   `&list=`.

## Progress in the title

There is no status box: progress is only shown in the window title,
which always says which video is downloading, which number it is and
the real percentage. The title never shows the version.

- Single video: "Downyt - Downloading video: Song title - 45%".
- Playlist: "Downyt - Downloading playlist Playlist name: video 3 of 24 - 45%".
- Channel: "Downyt - Downloading channel Channel name: video 3 of 24 - 45%".

If something fails, a message box says what happened.

The program reads each video's title and size before downloading
it, and while downloading it watches the size of the file being
downloaded to work out the real percentage. It downloads the audio
chunks in parallel.

## Subfolders

When you download a playlist, an artist or a channel, the files are
saved in a subfolder named after it inside the download folder.
Single videos go directly into the download folder.

## Keyboard and NVDA use

The whole window can be used with the keyboard only:

- **Tab** moves through the controls in order: link, **Download**,
  **Options**, **Cancel** and, after a download, **Open file**,
  **Open folder** and **Download more**. **Shift+Tab** goes back
  through the same controls. When a download finishes, the input
  controls are really hidden (not just disabled), so Tab does not go
  through them: it only moves through the three after-download buttons.
- **Enter** in the link field starts the download directly.
- The window title shows the progress while downloading: what is
  downloading, which number it is and the percentage (for example:
  "Downyt - Downloading video: Song title - 45%").
- The Options window is also Tab navigable: folder, **Browse...**,
  quality, language, theme, yt-dlp path, ffmpeg path, **Donate to support development**,
  **Check for updates**, **About**, **Report a problem**,
  **OK** and **Cancel**.
- The yes/no questions (missing yt-dlp or ffmpeg, closing with
  downloads in progress) are standard message boxes, which NVDA
  reads fine.

## Language

On first run, the program follows the Windows language: Spanish,
English, French, German, Arabic, Chinese or Portuguese. In **Options**
there is a language picker (**System language**, **Deutsch**, **English**, **Español**,
**Français**, **Português**, **العربية**, **中文**) that applies
immediately and is saved. Every text in the window, the messages and
the prompts exists in all seven languages.

## First run: programs it needs

The program needs two files next to the `.exe` to work:

- `yt-dlp.exe` — downloads the audio from YouTube.
- `ffmpeg.exe` — converts the audio to MP3.

If either is missing when you press **Download**, the program asks
whether to download it now, with **Yes**, **No** and **Browse...**
options. Browse lets you pick a copy you already have on your PC.
Say yes and it downloads it by itself:

- yt-dlp is downloaded from its official GitHub page.
- ffmpeg is downloaded from gyan.dev ("essentials" build) and
  extracted by itself.

If either one breaks (empty file or one that will not start), the
program detects it before downloading and offers to download it
again. Nothing else needs to be installed.

## Updates and donations

In **Options** there are four more buttons:

- **Check for updates**: checks whether a new version is available
  on GitHub (Nadayy/Downyt repository). If there is one, it asks
  whether to download and install it: it downloads it, closes Downyt,
  installs it and reopens it with the new version. If there is no
  connection or the repository does not exist yet, it says the check
  could not be done. Downyt also checks for a new version on its own
  when it starts, and asks whether to download and install it if
  there is one.
- **Donate to support development**: if you like Downyt, you can buy me a coffee on Ko-fi (ko-fi.com/naday).
- **About**: shows the Downyt version and a short description.
- **Report a problem**: opens the GitHub page where problems can be
  reported (a GitHub account is needed).

## Light and dark theme

In **Options** there is a **Theme** picker with three choices:

- **System** (default): follows the Windows theme (light or dark
  according to the Windows setting).
- **Light**: always light.
- **Dark**: always dark.

It applies immediately and is saved. In dark mode, the window, the
texts, the text fields, the buttons and the Options window all go
dark, including the title bar on Windows 10 and 11. If
you change the Windows theme while the program is open and it is set
to **System**, the program follows it. Standard Windows message boxes
(yes/no questions) follow the system look, not the app theme.

## Look

The window has a bold title, same-size buttons in a centered row, and
equal margins everywhere. It uses the Segoe UI font and the modern
Windows controls.

## Settings

The **Options** button opens a window with eight things:

- **Download folder**: where the MP3s are saved. Press **Browse...**
  to pick another folder.
- **MP3 quality**: 128, 192, 256 or 320 kbps (192 by default).
- **Language**: System language, Deutsch, English, Español,
  Français, Português, العربية or 中文 (applies immediately).
- **yt-dlp.exe path** and **ffmpeg.exe path**: browse for copies you
  already have on your PC, or leave them empty to use the copies
  next to Downyt.exe.
- **Theme**: System, Light or Dark (applies immediately).
- **Donate to support development**: if you like Downyt, you can buy me a coffee on Ko-fi.
- **Check for updates**: checks whether a new version is available and, if there is one, asks whether to download and install it.
- **About**: shows the Downyt version and a short description.
- **Report a problem**: opens the GitHub page where problems can be reported.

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
  The window title shows the progress of each video.
- The MP3 is named after the video title.
- **Open file** always shows for a single video: the program asks
  yt-dlp for the final MP3 path and, if that failed, looks for the
  newest MP3 in the download folder.
- The program is a single `.exe` and needs no installation.

## How it was made

A single `Downyt.cpp` file in C++17, using only the Windows API
(Win32). It compiles for 64-bit Windows with:

```
x86_64-w64-mingw32-g++ -std=c++17 -O2 -mwindows -static-libgcc -static-libstdc++ \
    -o Downyt.exe Downyt.cpp \
    -lurlmon -lole32 -lshell32 -lcomdlg32 -lcomctl32 -lshlwapi -luuid -luxtheme
```
