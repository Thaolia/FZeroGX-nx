> English version: [README.md](README.md)

# FZeroGX-nx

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

- **Launcher.** Un menu deko3d avant le jeu : disque (un dossier extrait, ou une image `.iso` / `.gcm`), format d'image (16:9,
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
- **Formats de disque.** Dossiers extraits et images `.iso` / `.gcm` ; RVZ, WIA et GCZ par l'outil disque. GFZE01 est le
  disque de référence ; GFZP01 et GFZJ01 sont pris en charge.

### Performances

La course tient **60 images par seconde à l'échelle EFB 1 avec les horloges d'origine** (sans overclock), sur tous les
circuits que le propriétaire a joués : le jeu a ses 60 ticks par seconde et l'image est dessinée à la même cadence (run
console du build `a0ca2a3` sur la décomp `3dd44ca44`). L'échelle EFB 2, que le launcher choisit par défaut, dessine quatre
fois plus de pixels et est plus lente ; les options d'overclock et de saut d'images sont désactivées par défaut et ne sont
plus nécessaires. Quelques écrans restent sous 60 : les écrans de chargement, et l'écran Machine Settings avec sa grille de
1 500 draws par image (environ 50 fps).

### Problèmes connus

- Machine Settings en Practice montrait la grille des machines et pas le grand modèle : le port prenait un instantané périmé de l'écran pour l'image du modèle
  (M-153, corrigé dans le port et confirmé sur la console le 2026-12-10, voir [docs/DECOMP_REQUESTS.fr.md](docs/DECOMP_REQUESTS.fr.md)) ; le même écran en Time Attack n'a pas été relancé.
- La sauvegarde d'un ghost en Time Attack fonctionne sur la console depuis la décomp `5e648b9c5` (M-154, une table de gestionnaires fausse ; log du 2026-12-10) ; la sauvegarde d'un replay aussi.
- Machine Settings ouvert depuis le Grand Prix termine le jeu sur une faute du GPU (`GPU queue in error state`, `ABORT 0x367`, vue le 2026-12-10 (Machine Settings du Grand Prix, image 11123, 1 507 draws enregistrés) et le 2026-12-11 (la sélection du pilote et de la machine, image 957, 1 505 draws enregistrés), et cinq fois de plus le 2026-12-11 (images 808, 957, 1147, 1487 et 2499, 1 500 à 1 519 draws), 0,3 à 6 s après la première image de l'écran, donc intermittente ; l'option de profil GPU était activée pour deux des six fautes, pas pour les quatre autres ; les builds du 2026-12-11 à partir de `9017a5f-dirty` fautent dans 5 runs sur 7, les builds précédents dans 1 run sur 13 (voir ARCHITECTURE) ; ce n'est pas la réutilisation du format de sommet (elle a fauté avec elle éteinte) ; un run avec tous les états sur l'ubershader (3 fps) n'a pas fauté en environ 120 frames de l'écran, ce qui est trop peu pour conclure ; ouverte, cause inconnue, entrée M-153 de [docs/DECOMP_REQUESTS.fr.md](docs/DECOMP_REQUESTS.fr.md)).
- La boutique du garage plantait sur une exception de données (M-152) : la décomp l'a corrigé (décomp `6412a170a`, reprise), et le correctif n'a pas encore
  tourné sur la console.
- Une course sur le circuit st38 s'arrête (M-144, ouvert).
- Le reste du travail du portage, avec les mesures de chaque point, est dans [docs/ARCHITECTURE.fr.md](docs/ARCHITECTURE.fr.md).

Résultats du probe : [docs/FINDINGS.fr.md](docs/FINDINGS.fr.md). Ce que la décomp doit changer :
[docs/DECOMP_REQUESTS.fr.md](docs/DECOMP_REQUESTS.fr.md). Conception : [docs/ARCHITECTURE.fr.md](docs/ARCHITECTURE.fr.md).

## Récupérer les sources

```sh
git clone --recurse-submodules git@github.com:Thaolia/FZeroGX-nx.git
# ou, dans un clone existant :
git submodule update --init
```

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

### Préparer le disque

```sh
python3 -I src/tools/fzgx_disc.py info    "F-Zero GX (USA).iso"
python3 -I src/tools/fzgx_disc.py extract "F-Zero GX (USA).iso" ~/fzgx-disc/GFZE01
python3 -I src/tools/fzgx_disc.py convert-le ~/fzgx-disc/GFZE01
```

Les images RVZ, WIA et GCZ demandent `DolphinTool` de Dolphin (dans le `PATH`, ou
`FZGX_DOLPHINTOOL=/chemin`). Copier le résultat dans `sdmc:/switch/fzerogx/disc/GFZE01/`. Disques
pris en charge : GFZE01 (référence), GFZP01, GFZJ01.

Une image `.iso` ou `.gcm` peut aussi être posée directement dans `sdmc:/switch/fzerogx/` : la ligne Disc du lanceur
liste les dossiers et les images, et la ligne Debug options contient les interrupteurs pour traquer une faute (off, au
prochain lancement seulement, ou toujours). `fzgx_disc.py pack <dossier> <image.iso>` reconstruit une image depuis un dossier
extrait.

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
stick principal, stick droit vers le stick C. L ne sert pas. Maintenir moins 3 secondes quitte, dans les menus comme en jeu.

Deux à quatre joueurs : la ligne Controllers du launcher montre ce que tient chaque joueur et ouvre l'écran Manettes de la console, où chaque joueur reçoit une Pro Controller ou
une paire de Joy-Con (un Joy-Con seul n'est pas accepté). Pas encore exécuté sur la console.

## Licence

MIT pour le code de ce dépôt ([LICENSE](LICENSE)). Le jeu, son code et ses données ne sont pas
couverts ; le sous-module de la décomp a sa propre licence.
