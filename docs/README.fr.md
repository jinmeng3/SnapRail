<div align="center">

<img src="../pics/snaprail.png" width="96" alt="icône de SnapRail">

# SnapRail

**Un outil de capture d'écran et d'épinglage minuscule et rapide, dont le cœur est écrit en assembleur**

[![English](https://img.shields.io/badge/English-eaeef2?style=flat-square)](README.en.md) [![简体中文](https://img.shields.io/badge/%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-eaeef2?style=flat-square)](README.zh-CN.md) [![繁體中文](https://img.shields.io/badge/%E7%B9%81%E9%AB%94%E4%B8%AD%E6%96%87-eaeef2?style=flat-square)](README.zh-TW.md) [![日本語](https://img.shields.io/badge/%E6%97%A5%E6%9C%AC%E8%AA%9E-eaeef2?style=flat-square)](README.ja.md) [![한국어](https://img.shields.io/badge/%ED%95%9C%EA%B5%AD%EC%96%B4-eaeef2?style=flat-square)](README.ko.md) [![Français](https://img.shields.io/badge/Fran%C3%A7ais-1677e5?style=flat-square)](README.fr.md) [![Deutsch](https://img.shields.io/badge/Deutsch-eaeef2?style=flat-square)](README.de.md) [![Español](https://img.shields.io/badge/Espa%C3%B1ol-eaeef2?style=flat-square)](README.es.md)

[![version](https://img.shields.io/github/v/tag/jinmeng3/SnapRail?sort=date&label=version&style=flat-square&color=1677e5)](https://github.com/jinmeng3/SnapRail/releases) [![système](https://img.shields.io/badge/syst%C3%A8me-Windows%2010%20%2F%2011-3b82f6?style=flat-square)](#télécharger) [![licence](https://img.shields.io/badge/licence-MIT-3b82f6?style=flat-square)](../LICENSE)

[**Télécharger**](#télécharger) | [Raccourcis par défaut](#raccourcis-par-défaut) | [Questions fréquentes](#questions-fréquentes)

<img src="../pics/demo-edit.png" alt="Sélectionnez une zone et dessinez-y directement des cercles, des flèches, du texte et des numéros" width="66%">
<br>
<img src="../pics/demo-select.png" alt="Avant la capture, la fenêtre ou le contrôle sous la souris est repéré pour vous ; la loupe montre les pixels et les couleurs" width="32.5%"> <img src="../pics/demo-pin.png" alt="Épinglez une capture ou du texte à l'écran ; la molette zoome" width="32.5%">
<br>
<img src="../pics/demo-ocr.png" alt="Lire le texte de la sélection ; un tableau garde ses colonnes" width="66%">
<br>
<img src="../pics/demo-long.png" alt="Faites défiler une page : elle devient une seule longue capture" width="66%">

</div>

## Points forts

- **Rapide** : appuyez sur F1 et la capture est là, plus vite qu'avec 99 % des outils de capture
- **Léger** : environ 320 Ko, rien d'autre à installer ; le cœur de la capture et du dessin est écrit en assembleur
- **Épingles** : épinglez une capture au-dessus de toutes les fenêtres pour la garder sous les yeux pendant que vous travaillez
- **Complet** : captures, épingles, flèches, texte, mosaïque, projecteur, loupe : tout y est
- **Reconnaissance de texte** : lit le texte d'une capture, tableaux compris ; un module facultatif qui fonctionne entièrement sur votre ordinateur
- **Captures défilantes** : faites défiler une page, elle est assemblée au fur et à mesure
- **Propre** : sans publicité, open source, sans journaux, sans collecte de données
- **Multilingue** : 8 langues ; suit celle de Windows, sauf si vous en choisissez une

## Télécharger

Téléchargez les fichiers disponibles sur [Releases](https://github.com/jinmeng3/SnapRail/releases/latest) : l’installeur Windows, un paquet portable QR seul, les paquets portables OCR + traduction + FormulaNet pour CPU, AVX2 et Vulkan, ainsi que l’archive du module OCR seul. Tous les paquets portables incluent l’aperçu natif MicroTeX.

> [!TIP]
> L'icône se trouve à droite de la barre des tâches ; si vous ne la voyez pas, cliquez sur la petite flèche. Pour la garder visible, cherchez « Autres icônes de la barre d'état système » dans les paramètres de Windows et activez SnapRail.

## Raccourcis par défaut

| Touche | Action |
| --- | --- |
| **F1** | Capturer |
| **Shift+F1** | Capture rapide : l'écran où se trouve la souris, directement dans un fichier (dossier à choisir dans les préférences) |
| **F3** | Épingler à l'écran l'image ou le texte copié |
| **Shift+F3** | Masquer / afficher toutes les épingles |
| **F4** | Capturer et lire le texte (avec le module de reconnaissance de texte) |
| **Shift+F4** | Capturer et copier le texte |
| **Enter** | Copier la capture |
| **Ctrl+S** | Enregistrer la capture |
| **Ctrl+T** | Épingler la capture à l'écran |
| **Clic du milieu** | Épingler la capture à l'écran |
| **Ctrl+O** | Reconnaître le texte de la sélection |
| **Ctrl+Shift+C** | Copier le texte de la sélection |
| **Ctrl+L** | Capture défilante : faites défiler, elle s'assemble |
| **Esc** | Annuler la capture |
| **Flèches**, **W A S D** | Déplacer le curseur ou la sélection d'un pixel ; de dix avec Shift |
| **Molette** | Pendant la capture : choisir une fenêtre plus grande ou plus petite ; sur une épingle : zoomer |
| **Double-clic** | Fermer une épingle |

## Questions fréquentes

**Quelle est sa taille ?**

Minuscule : moins de 1 Mo.

**Pourquoi est-il si rapide ?**

Les parties qui doivent aller vite (capture, composition, dessin et écran de capture) sont écrites en assembleur x86-64, le reste en C, sans bibliothèque d'exécution C. La capture est lue directement depuis la carte graphique et confiée à Windows pour être composée sur le GPU, ce qui est bien plus rapide que les méthodes de capture habituelles de Windows.

**Et par rapport aux autres outils ?**

| Outil | Téléchargement | Mémoire au repos | Délai après le raccourci |
| --- | --- | --- | --- |
| **SnapRail** | 0,4 Mo | 11 Mo | 12 ms |
| Snipaste 2.11.3 | 19 Mo | 50 Mo | 121 ms |
| PixPin 3.6.6 | 66 Mo | 31 Mo | 142 ms |
| Greenshot 1.3.328 | 4 Mo | 16 Mo | 252 ms |
| Flameshot 15.0.0 | 18 Mo | 6 Mo | non mesuré |
| ShareX 22.4.0 | 139 Mo | 58 Mo | non mesuré |

<sub>Test informel, à titre indicatif seulement.</sub>

**Comment récupérer le texte d'une capture ?**

Sélectionnez une zone et cliquez sur le bouton de texte (Ctrl+O) : le texte apparaît dans un panneau à côté de la sélection, où vous pouvez le sélectionner, le modifier et le copier. Un tableau garde ses colonnes et se colle dans un tableur cellule par cellule, ou en Markdown si vous préférez. Ctrl+Shift+C copie le texte directement. Le module OCR utilise le détecteur PP-OCRv6 tiny GGUF et le modèle tiny GGUF avec CrispEmbed/GGML ; le traitement reste local. L’onglet OCR des préférences propose Auto, Vulkan, AVX2 et CPU. Auto essaie Vulkan, AVX2 puis le CPU générique ; les backends accélérés reviennent au CPU s’ils sont indisponibles ou échouent. Le module ajoute environ 81 Mo seul, ou 21 Mo si le module Formules est déjà installé. Installez-le depuis les préférences, l’installeur ou la version portable avec OCR.

**Comment faire une capture défilante ?**

Sélectionnez la zone, cliquez sur le bouton de capture défilante (Ctrl+L) et faites défiler la page vous-même. SnapRail assemble ce qui défile, et une bande à côté de la zone montre le résultat. Enter copie et Esc annule ; vous pouvez aussi enregistrer, épingler ou lire le texte.

**Où sont enregistrées les captures ?**

Ctrl+S ouvre la fenêtre d'enregistrement dans le dernier dossier utilisé ; la première fois, ou si ce dossier n'existe plus, dans le dossier d'enregistrement par défaut si vous l'avez changé, sinon dans Images. Les captures rapides (Shift+F1) vont directement dans le dossier d'enregistrement par défaut : le bureau, tant que vous ne le changez pas dans l'onglet Capture des préférences. Cochez-y « Enregistrer aussi chaque capture dans un fichier » : chaque capture copiée ou épinglée est alors aussi enregistrée dans ce dossier. Dans le même onglet, « Format du nom » permet de choisir comment les fichiers sont nommés, parmi quelques modèles avec la date et l'heure.

**Et si les raccourcis gênent un jeu ?**

Dans l'onglet Raccourcis des préférences, cochez « Laisser les raccourcis aux applis plein écran (jeux…) » : tant qu'un programme qui occupe tout l'écran est au premier plan, SnapRail libère ses raccourcis et les touches vont à ce programme ; il les reprend quand vous passez à autre chose. Les programmes qui ne tournent pas en plein écran peuvent être ajoutés sous « Laisser les raccourcis à » : cliquez sur « Gérer », puis sur « Nouveau » pour taper un nom de fichier comme `game.exe`, ou sur « Parcourir » pour choisir le programme.

**Combien de mémoire utilise-t-il ?**

Environ 50 Mo la plupart du temps, presque entièrement pris par le pilote graphique, et un peu plus juste après une capture. Pour en utiliser moins, choisissez « Économe » dans l'onglet Capture des préférences : environ 2 Mo, avec des captures plus lentes.

**Que laisse-t-il sur mon ordinateur ?**

Il ne demande pas de droits d'administrateur et ne touche pas au registre. Modifier un réglage, ou enregistrer avec la fenêtre d'enregistrement (qui retient le dossier), crée un fichier de réglages ; supprimez-le pour revenir aux valeurs par défaut.

**Comment changer de langue ?**

SnapRail suit la langue de Windows. Pour en utiliser une autre, ouvrez les préférences depuis l'icône de la zone de notification et choisissez-la dans Langue.

**Comment le mettre à jour ?**

Une fois par jour, SnapRail demande à GitHub s'il existe une version plus récente. Si oui, une notification apparaît en bas à droite, et un clic suffit pour mettre à jour. Seul le numéro de version est vérifié, rien n'est envoyé ; vous pouvez désactiver cela dans les préférences. Les versions portables ne recherchent pas les mises à jour : téléchargez la nouvelle depuis [Releases](https://github.com/jinmeng3/SnapRail/releases/latest).

**Comment le désinstaller ?**

Cliquez sur « Désinstaller SnapRail » dans le dossier SnapRail du menu Démarrer. Le programme, ses réglages et ses raccourcis sont supprimés.

**Y a-t-il une ligne de commande ?**

Oui. Lancez `SnapRail help` pour la découvrir.

## Préférences

<img src="../pics/ui/fr.png" alt="Les six onglets des préférences, la liste des raccourcis et l'installeur">

## Le compiler soi-même

Installez [w64devkit](https://github.com/skeeto/w64devkit) (ou un autre MinGW-w64), ajoutez son dossier `bin` au PATH et lancez `build.bat` ; les programmes apparaissent dans le dossier `build`. Les sources sont dans `src` : les parties rapides sont des fichiers assembleur (`.S`), assemblés par gcc avec l'assembleur GNU, le reste est en C (`.c`). Aucune bibliothèque d'exécution C n'est liée, seulement les bibliothèques système fournies avec Windows.

## Licence

[AGPL-3.0](../LICENSE-AGPL-3.0)

## Logiciels libres tiers

SnapRail lui-même n'utilise que les bibliothèques système de Windows. Le module facultatif de reconnaissance de texte est le travail d'autres personnes, redistribué tel quel avec leurs licences ou des liens vers celles-ci (dans le dossier `ocr` du module et sur la [page des Releases](https://github.com/jinmeng3/SnapRail/releases/latest)) :

- Moteur [CrispEmbed](https://github.com/CrispStrobe/CrispEmbed), licence MIT ; les mentions CrispEmbed, GGML et composants figurent dans le module OCR
- Modèles PP-OCRv6 de [PaddleOCR](https://github.com/PaddlePaddle/PaddleOCR), Copyright (c) PaddlePaddle Authors, licence Apache 2.0 ; leur version GGUF est fournie par CrispEmbed
- Runtime [Microsoft Visual C++](https://learn.microsoft.com/cpp/windows/redistributing-visual-cpp-files) 14.51.36247 requis par CrispEmbed/ggml (`msvcp140.dll`, `msvcp140_1.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`), Copyright (c) Microsoft Corporation, redistribué selon les [conditions de licence](https://visualstudio.microsoft.com/license-terms/) de Microsoft
