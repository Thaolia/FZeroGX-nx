> English version: [README.md](README.md)

# FZeroGX-nx

![Le portage tournant sur une Switch : le menu d'accueil, le lanceur, les logos Nintendo et Sega, l'écran titre et le choix du mode](assets/demo.gif)

Portage natif Nintendo Switch (libnx, deko3d) de F-Zero GX, construit à partir de la
décompilation [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp) (branche
`port/portable-types`). Aucun émulateur : le C décompilé du jeu est compilé pour AArch64
au-dessus d'une couche plateforme de remplacement.

Ce dépôt ne contient ni code ni données du jeu. La décomp est un sous-module git dans
`third_party/`, utilisé en lecture seule. Les assets viennent uniquement du disque de l'utilisateur.

## État

Le portage fait tourner F-Zero GX sur une Nintendo Switch de série, à partir du disque de l'utilisateur, avec le code
du jeu lui-même compilé pour AArch64. Tout ce qui suit a été vu sur une console par le propriétaire (Ryujinx 1.1.1375
ne prouve que le démarrage, le rendu et les logs).

### Ce qui fonctionne

- **Launcher.** Un menu deko3d avant le jeu, dessiné comme une vraie interface (une fiche pour le disque, une pour la carte mémoire, une pour
  les joueurs, une liste de réglages dont la surbrillance glisse) : disque (un dossier extrait, ou une image `.iso` / `.gcm`), format d'image (16:9,
  4:3, 4:3 étiré), 60 ou 50 Hz, la carte mémoire (création, taille), l'échelle de l'EFB, le compteur de FPS, le son, les
  horloges, le saut d'images et les options de débogage. Il lance le jeu et reprend la main quand le jeu quitte ; maintenir
  moins pendant 3 secondes quitte.
- **Le jeu, du logo à la ligne d'arrivée.** Démarrage, écran titre, menu principal, Grand Prix, Practice, le garage avec
  les réglages de la machine et l'éditeur de machine personnalisée, les sélections de pilote et de circuit, les écrans de
  chargement, les courses (circuits joués sur la console : Mute City, Green Plant, Dragon Slope et Big Blue) et
  les résultats. Les fichiers sont lus sur le disque à l'exécution ; rien du jeu n'est stocké dans ce dépôt.
- **Image.** Le pipeline GX tourne sur deko3d : les ubershaders TEV et de sommets (spécialisés d'après les clés qu'un run
  journalise), le brouillard, les lignes et les points, le texturage indirect, le bump mapping, les copies vers texture et
  les copies de profondeur. Le 16:9 élargit la perspective à tout l'écran ; le 4:3 centre l'image ; le 4:3 étiré l'étire et
  fait lire au jeu sa propre option Wide Screen comme activée, donc le jeu dessine sa mise en page large.
- **Son.** Le mixeur AX du jeu (voix, effets, réverbérations AXFX) sort par l'audio de la console.
- **Commandes.** La manette GameCube sur les manettes de la Switch (voir Commandes plus bas), les sticks, les gâchettes, les vibrations.
- **Sauvegardes.** Une image de carte mémoire `.raw` de Dolphin sur la carte SD : le jeu lit et écrit ses sauvegardes
  (records, options, machines personnalisées) et le même fichier passe de Dolphin à la console.
- **Formats de disque.** Dossiers extraits et images `.iso` / `.gcm` ; RVZ, WIA et GCZ par l'outil disque. Chaque NRO fait tourner le disque
  d'une seule région, celle dont son code de jeu est issu : il y a un NRO USA (GFZE01) et un NRO PAL (GFZP01). La version PAL a fait tourner
  des courses et un Grand Prix sur console et est bien moins testée ; GFZJ01 n'a pas été essayé. Le lanceur
  marque un disque que le NRO ne peut pas lancer (« not for this NRO »), grise Start pour lui et dit quel NRO il faut.

### Performances

La course tient **60 images par seconde à l'échelle EFB 1 avec les horloges d'origine** (sans overclock), sur tous les
circuits que le propriétaire a joués : le jeu a ses 60 ticks par seconde et l'image est dessinée à la même cadence.
L'échelle EFB 1 est le réglage par défaut du launcher, avec le format 4:3 étiré et le saut d'images en auto (il ne saute le
dessin que lorsque la console prend du retard). L'échelle EFB 2 dessine quatre fois plus de pixels et est plus lente : 35 à
47 fps dans les passages les plus chargés d'une course. Quelques écrans restent sous 60 : les écrans de chargement, et
l'écran Machine Settings avec sa grille de 1 500 draws par image (environ 50 fps).

Résultats du probe : [docs/FINDINGS.fr.md](docs/FINDINGS.fr.md). Ce que la décomp doit changer :
[docs/DECOMP_REQUESTS.fr.md](docs/DECOMP_REQUESTS.fr.md). Conception : [docs/ARCHITECTURE.fr.md](docs/ARCHITECTURE.fr.md).

## Versions publiées

La page [Releases](https://github.com/Thaolia/FZeroGX-nx/releases) est alimentée par GitHub Actions (`.github/workflows/release.yml`,
lancé à la main) à partir du commit publié et de sa décomp épinglée. Une release contient un zip par région de disque :

| Disque | Archive | NRO sur la carte SD |
|---|---|---|
| USA (GFZE01) | `FZeroGX-nx_<tag>_usa.zip` | `switch/fzerogx/fzerogx.nro` |
| Europe (GFZP01) | `FZeroGX-nx_<tag>_pal.zip` | `switch/fzerogx_pal/fzerogx.nro` |

Chaque zip contient l'arborescence de carte SD, l'outil disque `tools/fzgx_disc.py` et les instructions, `README.txt` en anglais et
`LISEZMOI.txt` en français : copiez son dossier `switch` à la racine de la carte SD, ajoutez votre propre disque comme décrit dans
[Préparer le disque](#préparer-le-disque) (une image `.iso` ou `.gcm` dans `sdmc:/switch/fzerogx/` suffit), et lancez-le en mode
application (maintenir R en lançant un jeu). Les deux versions cohabitent : toutes deux lisent leur disque, leurs réglages et leur
journal dans `sdmc:/switch/fzerogx/` (créez ce dossier si vous n'installez que la version PAL), et chacune garde sa propre carte
mémoire (`MemoryCardA.USA.raw`, `MemoryCardA.EUR.raw`). Le disque choisi est un réglage commun aux deux : choisissez-le de nouveau
quand vous changez de version. Une release ne contient aucune donnée du jeu. Une prerelease n'a pas encore été lancée sur une console.

## Récupérer les sources

```sh
git clone --recurse-submodules git@github.com:Thaolia/FZeroGX-nx.git
# ou, dans un clone existant :
git submodule update --init
```

En plus de devkitPro (devkitA64, libnx, deko3d, uam), le build Switch demande `meson`, `ninja`, `bison`, `flex` et le module Python `mako` sur le PC (ainsi que `PyYAML` pour le build PAL) :
il compile aussi le compilateur de shaders `uam` (`third_party/uam`) pour la console, afin que le launcher puisse y compiler des shaders.

## Utilisation

```sh
make test        # tests host : intrinsics compat, cœur, threads et modules de l'OS, DVD, VI, GX, image de carte mémoire et API CARD, launcher, outil disque
make shaders     # shaders deko3d (uam), aussi construits par make nro
make spec-keys LOGS="fzerogx.log"  # clés TEV et XF loguées par un run : le prochain build du NRO les spécialise
make nro         # build Switch : $BUILD_DIR/nx/fzerogx.nro, à copier dans sdmc:/switch/
make check       # le sous-module de la décomp est intact et au commit épinglé
make probe       # probe LP64 de la décomp (~3 min), puis mise à jour de docs/DECOMP_REQUESTS*.md
make compile-game  # chaque fichier C de la décomp compilé avec le GCC de devkitA64, échecs triés par première erreur
make link-game     # analyse au niveau du link de ces objets : doublons, références non définies par propriétaire
make game-nro      # le NRO avec le jeu lié : $BUILD_DIR/nx/fzerogx_game.nro (il faut ton propre disque sur la SD)
make abi-check     # déclarations qui contredisent leur définition dans un autre fichier, triées par danger AArch64
make trace-nro TRACE_FUNCS="f g"  # le NRO du jeu avec les appels à f et g logués (avec trace_boot sur la SD)
make heapcheck-nro                # le NRO du jeu avec OSCheckHeap avant et après chaque opération de tas
```

Les arbres de build vont dans `BUILD_DIR` (par défaut `~/build/fzero-gx-port`). Sous WSL2, les
garder, ainsi qu'un checkout de la décomp utilisé pour le probe (`FZGX_DECOMP=...`), sur le système
de fichiers Linux : sur `/mnt/c` le travail est plusieurs fois plus lent.

### Shaders trouvés en jouant

Le NRO contient un shader compilé pour chaque état de dessin connu à sa construction. Un état qu'il ne connaît pas est dessiné par un shader
général, plus lent (l'image est la même), et le jeu le note dans `sdmc:/switch/fzerogx/shaders/`. La ligne Shaders du launcher indique alors
combien attendent : A les compile sur la console (de 2 à 35 secondes chacun, maintenir B arrête après celui en cours) et le jeu les utilise à
son prochain démarrage. Rien n'est à envoyer à personne, et aucun PC n'est nécessaire. Exécuté sur la console : dix shaders compilés en 1,4 à 5,6 secondes chacun.

### Préparer le disque

```sh
python3 -I src/tools/fzgx_disc.py info    "F-Zero GX (USA).iso"
python3 -I src/tools/fzgx_disc.py extract "F-Zero GX (USA).iso" ~/fzgx-disc/GFZE01
python3 -I src/tools/fzgx_disc.py convert-le ~/fzgx-disc/GFZE01
```

Les images RVZ, WIA et GCZ demandent `DolphinTool` de Dolphin (dans le `PATH`, ou
`FZGX_DOLPHINTOOL=/chemin`). Copier le résultat dans `sdmc:/switch/fzerogx/disc/GFZE01/`. Disque
pris en charge : GFZE01 (USA), et GFZP01 avec le NRO PAL ci-dessous (expérimental) ; GFZJ01 n'a pas été essayé.

Une image `.iso` ou `.gcm` peut aussi être posée directement dans `sdmc:/switch/fzerogx/` : la ligne Disc du lanceur
liste les dossiers et les images, et la ligne Debug options contient les interrupteurs pour traquer une faute (off, au
prochain lancement seulement, ou toujours). `fzgx_disc.py pack <dossier> <image.iso>` reconstruit une image depuis un dossier
extrait.

Un NRO PAL peut se ranger à côté de l'USA : `make game-nro FZGX_VERSION=GFZP01 BUILD_DIR=<un dossier à lui>
USA_GAME=<le dossier game d'un build GFZE01>` le construit ; copier `fzerogx_game.nro` en `sdmc:/switch/fzerogx_pal/fzerogx.nro`.
Son icône et son titre disent PAL. Chaque NRO lit d'abord les disques de `sdmc:/switch/fzerogx/`, puis ceux de son propre dossier, et
garde ses réglages, sauvegardes, logs et shaders dans `sdmc:/switch/fzerogx/` (les deux NRO partagent `config.ini` et le fichier log).

### Sauvegardes

Les sauvegardes sont une image de carte mémoire Dolphin, `sdmc:/switch/fzerogx/MemoryCardA.USA.raw`
(`.EUR.raw`, `.JAP.raw` pour les autres régions). La copier dans le dossier `GC` de Dolphin, ou
l'inverse, pour passer les sauvegardes de l'un à l'autre.

Une sauvegarde seule au format `.gci` (un fichier de carte, tel que l'exportent Dolphin et les outils
de dump) entre dans une image de carte avec l'outil hôte `make /chemin/du/build/tools/gci_import` (le
chemin BUILD_DIR du Makefile) : `gci_import --list card.raw` montre la carte, `gci_import --export card.raw NOM out.gci` sort un fichier en `.gci`, `gci_import card.raw
save.gci [--replace]` ajoute la sauvegarde (`--replace` écrase celle du même nom ; `--create MBITS`
crée une carte absente ; `--serial HEX16` donne à la carte le numéro de série sous lequel une sauvegarde a été écrite : F-ZERO GX juge « corrompue » une sauvegarde sur une carte qui en a un autre). Travailler sur une copie de la carte et la remettre sur la SD quand le jeu ne
tourne pas.

### Commandes

![Manette Switch vers manette GameCube](docs/controls.fr.svg)

Les boutons suivent leur étiquette imprimée : A, B, X et Y vers A, B, X et Y de la GameCube, ZR et ZL vers les gâchettes R et L, R vers Z, plus vers START, croix vers croix, stick gauche vers le
stick principal, stick droit vers le stick C. L ne sert pas, sauf au pilote CPU ci-dessous. Maintenir moins 3 secondes quitte, dans les menus comme en jeu.

**Pilote CPU** (Debug options, désactivé par défaut) : en course, L confie ta machine au pilote ordinateur du jeu, et L de nouveau te la rend, chaque joueur avec sa manette ; le choix vaut pour une course. `CPU PILOT` s'affiche en haut à gauche tant que l'ordinateur conduit. Il conduit au niveau le plus difficile du jeu (Master, Very Hard en mode histoire) ; les adversaires gardent le niveau choisi. Pour le jeu, c'est toi qui as couru : un record, un fantôme ou un déblocage obtenu par l'ordinateur va sur ta carte mémoire, par-dessus les tiens. Copie d'abord le fichier de la carte si tu tiens à tes temps. Indisponible en mode déterministe.

Deux à quatre joueurs : la ligne Controllers du launcher montre ce que tient chaque joueur et ouvre l'écran Manettes de la console, où chaque joueur reçoit une Pro Controller ou
une paire de Joy-Con (un Joy-Con seul n'est pas accepté). Exécuté sur la console à deux joueurs (une paire de Joy-Con et une Pro Controller). En mode portable, détacher d'abord les Joy-Con : l'écran de la console attribue les manettes détachées.

## Réseau

Deux joueurs, un sur chaque machine, sur un réseau local. C'est expérimental. La ligne **Online** du launcher vaut Off, Host ou Join.

1. Il faut des deux côtés exactement le même fichier NRO (prenez-le dans le même zip publié : une recompilation est refusée), le même
   disque (identifiant et révision) et, si l'un des deux a un script `auto_input`, le même fichier des deux côtés.
2. Sur la première console, choisissez **Online : Host**, puis **Start game** : l'écran affiche son adresse.
3. Sur la seconde, choisissez **Online : Join**, appuyez sur A pour saisir cette adresse (par exemple `192.168.0.10`), puis **Start game**.
4. L'hôte est le joueur 1 et l'invité le joueur 2. Choisissez VS. BATTLE dans le menu du jeu. Chaque écran montre son joueur en
   plein écran ; `online_one_view = 0` dans le `config.ini` de l'hôte rend aux deux l'écran partagé du jeu.

Le temps de la session, l'invité joue avec la carte mémoire, la fréquence, l'option Wide Screen et le réglage du son de l'hôte ; sa
propre carte n'est pas touchée. Rien n'est sauvegardé d'un côté ni de l'autre, et le pilote CPU est coupé. Les manettes traversent le
réseau avec un retard de 2 ticks (`online_delay`, de 1 à 10, dans le `config.ini` de l'hôte), et la machine la plus rapide attend la
plus lente. Si l'autre côté s'en va, le jeu continue seul. L'hôte écoute sur le port UDP 41990.

Essayé avec le disque USA seulement, le 2026-12-24 : une Switch qui héberge et Ryujinx 1.4.0 qui rejoint sur le même réseau. Une course
scriptée n'a montré aucune différence entre les deux. Une partie jouée à la main a tourné à pleine vitesse, mais 14 de ses 11 590
sommes de contrôle de la mémoire différaient entre les deux machines : l'état des pilotes était identique à chaque tick, et la cause n'a
pas été trouvée. Pas essayé : deux consoles, la version PAL, le jeu par Internet.

Deux joueurs qui ne sont pas sur le même réseau peuvent tous les deux rejoindre une **gateway** : `src/tools/gateway.py` (Python 3,
bibliothèque standard seulement) tient le rôle de l'hôte. Lancez-la sur une machine que les deux peuvent joindre, son port UDP ouvert,
avec l'image de carte mémoire à utiliser :

```sh
python3 src/tools/gateway.py --card MemoryCardA.USA.raw
```

Sur les deux consoles, choisissez **Online : Join** et saisissez son adresse ; la première arrivée est le joueur 1. Options : `--port`
(41990), `--delay` (4 ticks, un par image du jeu, de 1 à 10), `--split` (écran partagé), `--hz`, `--no-wide`, `--no-audio`, `--out`, `--plain`. Elle
enregistre chaque session dans `gateway-sessions/` : les manettes des deux joueurs à chaque tick (`inputs.csv`), les deux fichiers de
sommes de contrôle (`net_sum_p1.bin`, `net_sum_p2.bin`) et les ticks qui diffèrent (`differ.csv`). Elle n'a pas de mot de passe :
quiconque atteint son port et parle son protocole tant qu'une place est libre reçoit la carte. La seconde console doit avoir le même
NRO, le même disque et le même script que la première. Un NRO d'avant la gateway ne parle pas le même protocole et il est refusé.

Dans un terminal, la gateway affiche quatre vues, choisies avec 1 à 4 ou Tab : **Status** (l'adresse à saisir, chaque console, la
session), **Pads** (les deux manettes, en direct), **Sync** (les sommes comparées et différentes) et **Log**. q l'arrête (deux fois
pendant une session). `--plain` n'affiche que le journal, comme une sortie redirigée. Sous Windows, les vues demandent
`python -m pip install windows-curses`.

Essai par la gateway le 2026-12-27 : une Switch (joueur 1) et Ryujinx 1.4.0 (joueur 2), sur le même réseau que le PC qui la faisait
tourner, un joueur par écran. Aucune somme de contrôle n'a différé sur les 7 116 ticks que les deux ont, dans une course quittée avant
l'arrivée, le second joueur ne jouant presque pas. Pas essayé : deux consoles, le jeu par Internet, la version PAL.

## Licence

MIT pour le code de ce dépôt ([LICENSE](LICENSE)). Le jeu, son code et ses données ne sont pas
couverts ; le sous-module de la décomp a sa propre licence. Le texte du launcher est dessiné avec des bitmaps rendus depuis la police Lato (SIL Open
Font License 1.1, [assets/fonts/LICENSE-Lato.txt](assets/fonts/LICENSE-Lato.txt)). Le NRO lie le compilateur de shaders `uam` de devkitPro (licence zlib) et
les sources de Mesa qu'il importe (MIT) : leurs mentions sont dans `third_party/uam/LICENSE`, copié dans le NRO sous `romfs:/licenses/uam.txt`.
