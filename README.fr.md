> English version: [README.md](README.md)

# FZeroGX-nx

Portage natif Nintendo Switch (libnx, deko3d) de F-Zero GX, construit à partir de la
décompilation [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp) (branche
`port/portable-types`). Aucun émulateur : le C décompilé du jeu est compilé pour AArch64
au-dessus d'une couche plateforme de remplacement.

Ce dépôt ne contient ni code ni données du jeu. La décomp est un sous-module git dans
`third_party/`, utilisé en lecture seule. Les assets viennent uniquement du disque de l'utilisateur.

## État

| Étape | État |
|---|---|
| 0. Dépôt, sous-module de la décomp, probe LP64, demandes à la décomp | fait |
| 1. Arborescence de build, outil disque (ISO/GCM/RVZ → fichiers) | fait |
| 2. Launcher (menu deko3d : disque, 16:9 / 4:3 / 4:3 étiré, 60 / 50 Hz, carte mémoire) | fait : menu, création de carte et aller-retour vers le jeu vérifiés sur Ryujinx 1.1.1375 |
| 3. Carte mémoire au format `.raw` de Dolphin | fait : bibliothèque d'image et API CARD (tests host) |
| 4. Couche plateforme (OS, DVD, VI, GX → deko3d, PAD, AX) | commencée : `src/compat` (intrinsics MWCC, hooks de la décomp) cœur de l'OS (arène, heure, reports) threads (ordonnancement par priorité de la GameCube) modules REL, fenêtres MMU, DVD (dossier ou ISO, thread d'E/S) VI (cadence des retraces), décodage GX (flux de commandes, textures), ubershaders TEV et XF (sommets) thread de rendu deko3d, brouillard, lignes et points, copies vers texture, 16:9, texturage indirect, z texturing, texgens bump, formats des copies vers texture et copies de profondeur faits (auto-test GX vérifié sur Ryujinx 1.1.1375) ; objets texture, palettes et listes d'affichage GX avec une carte d'adresses façon MEM1, PAD/SI (HID libnx), ARAM/ARQ et le mixeur audio AX/MIX/AXFX (audout) faits, testés sur hôte seulement ; la bibliothèque MTX du SDK et la synchronisation GX ensuite |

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

## Licence

MIT pour le code de ce dépôt ([LICENSE](LICENSE)). Le jeu, son code et ses données ne sont pas
couverts ; le sous-module de la décomp a sa propre licence.
