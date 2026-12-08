[Español](README.md) · [English](README.en.md) · [Português](README.pt.md) · Français · [Deutsch](README.de.md) · [العربية](README.ar.md) · [中文](README.zh.md)

# Downyt

Un petit programme Windows qui télécharge l'audio des vidéos YouTube
et le convertit en MP3. Il fonctionne avec des vidéos seules, des
listes de lecture et des chaînes entières.

## Comment l'utiliser

1. Copiez `Downyt.exe` dans n'importe quel dossier.
2. Ouvrez-le en double-cliquant dessus.
3. Collez le lien YouTube dans le champ de texte. Vous pouvez aussi
   coller plusieurs liens séparés par des espaces ou un par ligne :
   chaque saut de ligne devient automatiquement un espace, et ils se
   téléchargent l'un après l'autre.
4. Cliquez sur **Télécharger** (ou appuyez sur **Entrée** dans le
   champ du lien).
5. Le MP3 est enregistré dans le dossier de téléchargement (par
   défaut, le dossier Musique de Windows avec un sous-dossier appelé
   **Downyt**).
6. Quand c'est terminé, l'écran change : le lien et les boutons
   Télécharger, Options et Annuler disparaissent, et il ne reste que
   trois boutons : **Ouvrir le fichier** (ouvre le MP3 avec le
   programme par défaut), **Ouvrir le dossier** (ouvre le dossier de
   téléchargement) et **Télécharger plus** (revient à l'écran de
   départ pour un autre téléchargement). Avec une liste de lecture ou
   une chaîne, il n'y a pas de bouton **Ouvrir le fichier**, parce
   qu'il y a plusieurs fichiers : seulement **Ouvrir le dossier** et
   **Télécharger plus**. Attention : un lien vidéo qui contient
   `&list=` compte comme une liste de lecture, donc pour une seule
   vidéo, utilisez un lien sans `&list=`.

## Le progrès dans le titre

Il n'y a pas de zone d'état : le progrès ne s'affiche que dans le
titre de la fenêtre, qui indique toujours quelle vidéo est en cours
de téléchargement, à quel numéro elle en est et le pourcentage réel.
Le titre n'affiche jamais la version.

- Vidéo seule : "Downyt - Téléchargement de la vidéo : Nom de la chanson - 45 %".
- Liste de lecture : "Downyt - Téléchargement de la liste de lecture
  Nom de la liste : vidéo 3 sur 24 - 45 %".
- Chaîne : "Downyt - Téléchargement de la chaîne Nom de la chaîne :
  vidéo 3 sur 24 - 45 %".

Si quelque chose échoue, une boîte de message dit ce qui s'est passé.

Le programme lit le titre et la taille de chaque vidéo avant de la
télécharger, et pendant le téléchargement, il regarde la taille du
fichier en cours de téléchargement pour calculer le pourcentage réel.
Il télécharge les morceaux de l'audio en parallèle.

## Sous-dossiers

Quand vous téléchargez une liste de lecture, un artiste ou une
chaîne, les fichiers sont enregistrés dans un sous-dossier qui porte
son nom, dans le dossier de téléchargement. Les vidéos seules vont
directement dans le dossier de téléchargement.

## Utilisation au clavier et avec NVDA

Toute la fenêtre peut être utilisée uniquement au clavier :

- **Tab** parcourt les contrôles dans l'ordre : lien,
  **Télécharger**, **Options**, **Annuler** et, après un
  téléchargement, **Ouvrir le fichier**, **Ouvrir le dossier** et
  **Télécharger plus**. **Maj+Tab** revient en arrière dans les
  mêmes contrôles. Quand un téléchargement se termine, les contrôles
  de saisie sont vraiment cachés (pas seulement désactivés), donc
  Tab ne passe pas par eux : il ne parcourt que les trois boutons
  d'après-téléchargement.
- **Entrée** dans le champ du lien lance le téléchargement
  directement.
- Le titre de la fenêtre montre le progrès pendant le
  téléchargement : ce qui est en cours de téléchargement, à quel
  numéro il en est et le pourcentage (par exemple : "Downyt -
  Téléchargement de la vidéo : Nom de la chanson - 45 %").
- La fenêtre Options se parcourt aussi avec Tab : dossier,
  **Parcourir...**, qualité, langue, thème, **Faire un don pour
  soutenir le développement**, **Rechercher des mises à jour**,
  **À propos**, **Signaler un problème**, **OK** et **Annuler**.
- Les questions oui/non (yt-dlp ou ffmpeg manquant, fermeture avec
  des téléchargements en cours) sont des boîtes de message normales,
  que NVDA lit bien.

## Langue

Au premier lancement, le programme suit la langue de Windows :
espagnol, anglais, français, allemand, arabe, chinois ou portugais.
Dans **Options**, il y a un sélecteur de langue (**Español**,
**English**, **Français**, **Deutsch**, **العربية**, **中文**,
**Português**) qui s'applique immédiatement et qui est enregistré.
Tous les textes de la fenêtre, les messages et les invites existent
dans les sept langues.

## Premier lancement : les programmes nécessaires

Le programme a besoin de deux fichiers à côté du `.exe` pour
fonctionner :

- `yt-dlp.exe` — télécharge l'audio de YouTube.
- `ffmpeg.exe` — convertit l'audio en MP3.

Si l'un des deux manque quand vous cliquez sur **Télécharger**, le
programme demande si vous voulez le télécharger maintenant. Dites oui
et il le télécharge tout seul :

- yt-dlp est téléchargé depuis sa page officielle sur GitHub.
- ffmpeg est téléchargé depuis gyan.dev (version « essentials ») et
  extrait tout seul.

Si l'un des deux est cassé (fichier vide ou qui ne démarre pas), le
programme le détecte avant de télécharger et propose de le
télécharger à nouveau. Rien d'autre n'a besoin d'être installé.

## Mises à jour et dons

Dans **Options**, il y a quatre boutons de plus :

- **Rechercher des mises à jour** : vérifie s'il y a une nouvelle
  version sur GitHub (dépôt Nadayy/Downyt). S'il y en a une, il
  demande si vous voulez la télécharger et l'installer : il la
  télécharge, ferme Downyt, l'installe et le rouvre avec la nouvelle
  version. S'il n'y a pas de connexion ou si le dépôt n'existe pas
  encore, il dit que la vérification n'a pas pu se faire. Downyt
  vérifie aussi tout seul s'il y a une nouvelle version quand il
  s'ouvre et, s'il y en a une, demande si vous voulez la télécharger
  et l'installer.
- **Faire un don pour soutenir le développement** : si vous aimez Downyt, vous pouvez m'offrir un café sur Ko-fi (ko-fi.com/naday).
- **À propos** : montre la version de Downyt et une courte description.
- **Signaler un problème** : ouvre la page GitHub où les problèmes
  peuvent être signalés (il faut un compte GitHub).

## Thème clair et sombre

Dans **Options**, il y a un sélecteur de **Thème** avec trois choix :

- **Système** (par défaut) : suit le thème de Windows (clair ou
  sombre selon le réglage de Windows).
- **Clair** : toujours clair.
- **Sombre** : toujours sombre.

Il s'applique immédiatement et il est enregistré. En mode sombre, la
fenêtre, les textes, les champs, les boutons et la fenêtre Options
deviennent sombres, y compris la barre de titre sous Windows 10 et
11. Si vous changez le thème de Windows pendant que le programme est
ouvert et qu'il est réglé sur **Système**, le programme change avec
lui. Les boîtes de message normales de Windows (questions oui/non)
suivent l'aspect du système, pas le thème du programme.

## Apparence

La fenêtre a un titre en gras, des boutons de la même taille dans une
rangée centrée et des marges égales partout. Elle utilise la police
Segoe UI et les contrôles modernes de Windows.

## Paramètres

Le bouton **Options** ouvre une fenêtre avec huit éléments :

- **Dossier de téléchargement** : où les MP3 sont enregistrés.
  Cliquez sur **Parcourir...** pour choisir un autre dossier.
- **Qualité MP3** : 128, 192, 256 ou 320 kbps (192 par défaut).
- **Langue** : Español, English, Français, Deutsch, العربية, 中文
  ou Português (s'applique immédiatement).
- **Thème** : Système, Clair ou Sombre (s'applique immédiatement).
- **Faire un don pour soutenir le développement** : si vous aimez Downyt, vous pouvez m'offrir un café sur Ko-fi.
- **Rechercher des mises à jour** : vérifie s'il y a une nouvelle version et, s'il y en a une, demande si vous voulez la télécharger et l'installer.
- **À propos** : montre la version de Downyt et une courte description.
- **Signaler un problème** : ouvre la page GitHub où les problèmes peuvent être signalés.

Les réglages sont enregistrés dans le fichier `Downyt.ini`, à côté
du `.exe`.

## Annuler et fermer

- Le bouton **Annuler** arrête le téléchargement en cours.
- Si vous essayez de fermer le programme (avec le X ou Alt+F4)
  pendant un téléchargement, il demande : « Des téléchargements sont
  en cours. Voulez-vous les annuler et fermer le programme ? » Si
  vous dites oui, il annule le téléchargement et ferme ; si vous
  dites non, le programme reste ouvert et le téléchargement continue.

## Notes

- Avec une liste de lecture ou une chaîne, toutes les vidéos sont
  téléchargées, une par une. Le titre de la fenêtre montre le
  progrès de chaque vidéo.
- Le MP3 porte le nom du titre de la vidéo.
- **Ouvrir le fichier** apparaît toujours avec une seule vidéo : le
  programme demande à yt-dlp le chemin final du MP3 et, si cela
  échoue, cherche le MP3 le plus récent dans le dossier de
  téléchargement.
- Le programme est un seul `.exe` et n'a pas besoin d'installation.

## Comment il a été fait

Un seul fichier `Downyt.cpp` en C++17, qui utilise uniquement l'API
Windows (Win32). Il se compile pour Windows 64 bits avec :

```
x86_64-w64-mingw32-g++ -std=c++17 -O2 -mwindows -static-libgcc -static-libstdc++ \
    -o Downyt.exe Downyt.cpp \
    -lurlmon -lole32 -lshell32 -lcomdlg32 -lcomctl32 -lshlwapi -luuid -luxtheme
```
