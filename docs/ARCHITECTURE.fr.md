> English version: [ARCHITECTURE.md](ARCHITECTURE.md)

# Architecture

FZeroGX-nx compile le C de [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp)
(branche `port/portable-types`) pour la Switch (AArch64, libnx) et remplace le SDK GameCube
sous-jacent par une couche plateforme. Aucun émulateur. Le dépôt ne contient ni code ni données
du jeu : la décomp est un sous-module git, et les assets viennent du disque de l'utilisateur.

## Organisation du dépôt

| Chemin | Contenu |
|---|---|
| `third_party/fzero-gx-decomp/` | sous-module de la décomp, commit épinglé, **lecture seule** |
| `src/platform/card/` | carte mémoire : image `.raw` compatible Dolphin (`gcmc.c`) |
| `src/tools/fzgx_disc.py` | outil PC : image disque → arborescence, conversion little-endian |
| `src/tools/check_third_party.sh` | échoue si le sous-module est modifié ou pas au commit épinglé |
| `src/probe_build.py` | probe LP64 de la décomp, écrit `docs/DECOMP_REQUESTS*.md` |
| `tests/` | tests host (`make test`) |
| `docs/` | constats, demandes à la décomp, ce fichier |

Prévu, dans cet ordre : `src/launcher/` (étape 2), `src/compat/` (intrinsics MWCC, C pour les
blocs asm), `src/platform/{os,dvd,vi,gx,pad,ax}` (étape 4).

## La décomp est en lecture seule

Le port ne modifie jamais `third_party/fzero-gx-decomp`. Quand un source du jeu ne compile pas ou
se comporte mal en LP64, le problème est écrit dans `docs/DECOMP_REQUESTS.fr.md` (et son jumeau
anglais) et corrigé dans le dépôt de la décomp, où le build matching doit toujours afficher
`16 files OK`. `make check` lance `check_third_party.sh` avant tout build.

`docs/DECOMP_REQUESTS.md` a trois blocs balisés : `manual` (écrit à la main, conservé tel quel),
`auto` (réécrit par `python3 src/probe_build.py --requests` depuis le dernier probe : erreurs
AArch64 absentes du run PPC32, et warnings de cast pointeur/entier), et `fixed` (entrées sorties
de la liste automatique, avec la HEAD de la décomp où elles ont disparu). La régénération est
déterministe : deux runs donnent les mêmes octets.

## Flux de données à l'exécution

```
disque de l'utilisateur (ISO/GCM/RVZ) --fzgx_disc.py extract--> sdmc:/switch/fzerogx/disc/<GAMEID>/{sys,files}
                                      --fzgx_disc.py convert-le--> .../le/** + le/manifest.json
launcher (NRO) --choisit un disque, écrit config.ini--> jeu (même process)
appels DVD du jeu --> platform/dvd : copie le/ si le manifest liste le fichier, sinon files/ (swappé au chargement)
appels CARD du jeu --> platform/card --> sdmc:/switch/fzerogx/MemoryCardA.<USA|EUR|JAP>.raw
```

## Carte mémoire (`src/platform/card/gcmc.c`)

Le fichier de sauvegarde est l'image brute de carte qu'utilise Dolphin (`MemoryCardA.USA.raw`) :
il se copie entre la Switch et Dolphin dans les deux sens.

- Blocs de 8 Kio. Bloc 0 : header (numéro de série, date de formatage, taille en Mbit, encodage ;
  checksum en 0x1FC). Blocs 1-2 : deux copies du directory (127 entrées de 0x40 octets ; compteur
  de mise à jour en 0x1FFA, checksum en 0x1FFC). Blocs 3-4 : deux copies de la BAT (checksum en 0,
  compteur en 4, blocs libres en 6, dernier bloc alloué en 8, un u16 par bloc à partir de 0xA :
  0 libre, 0xFFFF fin de fichier, sinon bloc suivant). Données à partir du bloc 5.
- Checksum : somme des mots 16 bits big-endian, et somme de leurs compléments ; un résultat de
  0xFFFF est stocké comme 0.
- Dans chaque paire, la copie valide au compteur le plus élevé (différence signée sur 16 bits, le
  compteur peut boucler) est la courante. Un changement copie la courante dans l'autre bloc,
  incrémente le compteur et la scelle, comme le SDK. Une copie cassée est reconstruite depuis la
  bonne au chargement ; `gcmc_repair` libère les blocs qu'aucun fichier ne possède. Une chaîne
  croisée ou cassée est refusée.
- L'allocation part du bloc qui suit le dernier alloué et boucle, comme le SDK.
- La sauvegarde écrit `<carte>.new`, supprime l'ancien fichier, puis renomme (le FS d'Horizon ne
  renomme pas sur un fichier existant) ; le chargement se rabat sur `<carte>.new` si la carte manque.
- Taille par défaut : 251 blocs (16 Mbit). Encodage : 0 (ANSI) pour USA/EUR, 1 (Shift-JIS) pour JAP.
- Écrit d'après la description publique du format, pas d'après le code de Dolphin (GPL), pour que
  le port reste sous MIT.

Reste à écrire : l'API SDK qu'appelle le jeu (`CARDMountAsync`, `CARDOpen`, `CARDCreateAsync`,
`CARDReadAsync`, `CARDWriteAsync`, `CARDGetStatus`/`CARDSetStatusAsync`, `CARDDeleteAsync`,
`CARDFastDeleteAsync`, `CARDRenameAsync`, `CARDCheck`, `CARDFreeBlocks`, `CARDGetSerialNo`,
`CARDProbeEx`, `CARDGetResultCode`, `CARDUnmount`, `CARDFormatAsync` ; liste tirée des appels de
`src/rel`). Les appels async se terminent au prochain poll ou à la prochaine frame, jamais dans
l'appel, car le jeu peut encore préparer son état quand l'appel revient.

## Outil disque (`src/tools/fzgx_disc.py`)

- `info` / `extract` lisent ISO et GCM directement. RVZ, WIA et GCZ passent par
  `DolphinTool convert` (programme externe, trouvé dans le `PATH` ou via `FZGX_DOLPHINTOOL` ;
  jamais lié ni copié).
- L'image n'est pas fiable : magic `0xC2339F3D`, chaque offset et taille contre la taille de
  l'image, imbrication du FST et noms de fichiers (`..`, séparateurs, noms vides refusés) sont
  vérifiés avant usage.
- `extract` écrit `sys/{boot.bin,bi2.bin,apploader.img,main.dol,fst.bin}`, `files/**` et
  `disc.json` (ID du jeu, région, SHA-1 de chaque fichier).
- `convert-le` lance les convertisseurs enregistrés dans l'outil (un par format d'asset, ajoutés à
  mesure que la couche plateforme rencontre chaque format) vers `le/`, avec `le/manifest.json`.
  Aucun n'est encore enregistré.

## Affichage et cadence

- Sortie 1280×720, swapchain deko3d avec `presentInterval = 1` : 60 Hz par défaut. Un disque PAL
  tourne dans son mode 60 Hz (EURGB60) sauf si l'utilisateur choisit 50 Hz dans le launcher.
- 16:9 par défaut : les projections perspective reçoivent `m[0][0] *= 0.75` ((4/3)/(16/9)) ; les
  projections orthographiques (HUD, menus) restent en 4:3, centrées. Une option du launcher
  remet le 4:3.

## Règles Switch suivies par ce code

Tirées de `.claude/rules/switch-homebrew.md` : arbres de build sur ext4 (`BUILD_DIR`),
`-fsigned-char`, `armGetSystemTick` uniquement (jamais `cntvct_el0`), mode application obligatoire,
un seul writer de log par process plus `svcOutputDebugString`, sous-allocation deko3d depuis
quelques gros blocs mémoire, deux frames en vol, fences avec timeout, scissor toujours posé, RGBA8
à la place des render targets RGB565/RGB5A1, uam lancé sous `setarch -R` avec ses control words
réécrits avant usage.
