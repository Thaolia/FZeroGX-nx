> English version: [FINDINGS.md](FINDINGS.md)

# Ce qui bloque un portage natif — résultats du probe (décomp `b58578e00`, 2026-12-01)

Chiffres bruts : [probe_b58578e00.md](probe_b58578e00.md), avec src/compat :
[probe_compat_b58578e00.md](probe_compat_b58578e00.md) (runs précédents : [probe_6416ee51c.md](probe_6416ee51c.md),
[probe_dbd185ab7.md](probe_dbd185ab7.md),
[probe_a1779196a.md](probe_a1779196a.md),
[probe_046ddbe03.md](probe_046ddbe03.md),
[probe_54e34b508.md](probe_54e34b508.md),
[probe_76d4bf790.md](probe_76d4bf790.md),
[probe_871ba8e22.md](probe_871ba8e22.md),
[probe_62b2be4de.md](probe_62b2be4de.md),
[probe_e0b5ac7bf.md](probe_e0b5ac7bf.md),
[probe_200ed9bb9.md](probe_200ed9bb9.md),
[probe_d23526cd5.md](probe_d23526cd5.md),
[probe_cfd21e501.md](probe_cfd21e501.md),
[probe_4f39d395e.md](probe_4f39d395e.md),
[probe_2282402c0.md](probe_2282402c0.md),
[probe_5515fbcce.md](probe_5515fbcce.md),
[probe_cc36288dc.md](probe_cc36288dc.md),
[probe_3b7f98a9a.md](probe_3b7f98a9a.md),
[probe_02a6d0302.md](probe_02a6d0302.md),
[probe_29f94a5a2.md](probe_29f94a5a2.md),
[probe_f7b3333.md](probe_f7b3333.md), [probe_143202a.md](probe_143202a.md)).
Analyse au niveau de l'édition de liens : [link_b58578e00.md](link_b58578e00.md) (précédentes :
[link_6416ee51c.md](link_6416ee51c.md),
[link_dbd185ab7.md](link_dbd185ab7.md),
[link_a1779196a.md](link_a1779196a.md),
[link_046ddbe03.md](link_046ddbe03.md),
[link_54e34b508.md](link_54e34b508.md),
[link_76d4bf790.md](link_76d4bf790.md),
[link_871ba8e22.md](link_871ba8e22.md), [link_62b2be4de.md](link_62b2be4de.md), [link_e0b5ac7bf.md](link_e0b5ac7bf.md)).
Demandes par fichier à la décomp : [DECOMP_REQUESTS.fr.md](DECOMP_REQUESTS.fr.md).
Régénérer avec `make probe` (ou `python3 src/probe_build.py` puis `--requests`).

## Méthode et limites

- Chaque fichier C que compile le build matching (3 898 : sources d'unités, unités de données et
  les 158 fichiers TU ; unités asm et sources `PORT_REPLACED` exclues) passe dans
  `clang -fsyntax-only -std=gnu11 -ffreestanding -nostdinc` avec les chemins d'include et les defines de la décomp, pour
  `powerpc-none-eabi` (ILP32 big-endian, le modèle de données de la GameCube) et
  `aarch64-none-elf` (LP64 little-endian, la Switch).
- La différence entre les deux cibles est ce que casse le seul changement de modèle de données ;
  les erreurs communes aux deux relèvent du dialecte CodeWarrior et de la cohérence des sources.
- Les fichiers `tu_split` sont compilés entiers alors que le build matching les compile encore en
  plusieurs unités générées : leurs erreurs mesurent la distance à R1 (une TU = une unité).
- Syntaxe seulement : mnémoniques asm, endianness et problèmes d'édition de liens ne sont pas vus.
  L'endianness n'apparaît qu'à l'exécution, quand les données du disque sont lues.
- Depuis `f7b3333`, le probe classe `cast to 'T *' from smaller integer type` en `ptr_int_cast`
  (c'était `other`) : les comptes de casts de 143202a ne sont pas comparables.
- Depuis ce run (`e0b5ac7bf`, second probe), clang signale aussi les types pointeur incompatibles
  (`-Wincompatible-pointer-types`), et le probe classe en `ptr_width` ceux dont les deux types,
  tableaux et fonctions ramenés à des pointeurs, ne diffèrent que par `long` contre `int`. PPC32
  donne les mêmes messages, mais les deux largeurs y font 32 bits : seuls les sites AArch64 sont
  des demandes.
- `make compile-game` (`src/tools/compile_game.py`) compile chacun de ces fichiers en objet avec le
  GCC de devkitA64 et les options du port, qui voit ce dont clang ne fait qu'avertir. `make
  link-game` (`src/tools/link_game.py`) lit les symboles globaux de ces objets, lie tous les
  modules dans un seul exécutable comme le fait le port, et attribue chaque référence non définie
  à l'aide des `units.json`, `symbols.txt` et `ldscript.tpl` de la décomp.

## Constats

1. **Les types portables fonctionnent.** Sur `port/portable-types`, `u32`/`s32` sont `int` hors
   MWCC et les adresses vont dans `uptr`/`sptr`. Les 15 échecs `CHECK_SIZE`/`CHECK_OFFSET` et les
   51 assertions de taille négative propres à AArch64 à `143202a` ont disparu, et la dernière aussi
   (`strtold.c`, corrigée dans `bb97a147a`).
2. **Erreurs propres à AArch64 : aucune.** Les deux cibles signalent maintenant les mêmes erreurs.
   Les 21 dernières étaient des tables de portée fichier initialisées avec `(u32)&symbole`
   (demande M-002, corrigée dans `4939c80ae` ; 22 à `29f94a5a2`).
3. **Casts entier → pointeur : 75 avertissements dans 25 fichiers** à `b58578e00`, tous nouveaux : la
   première passe de M-036 (`8b84a42c5`) a accordé des appels à leur définition en castant en
   pointeurs (et inversement) des entiers 32 bits qui tiennent des adresses, alors que ces entiers
   devraient eux-mêmes être des `uptr` ou des pointeurs ; `DECOMP_REQUESTS.fr.md` les liste en
   entrées automatiques. Il n'y en avait aucun à `6416ee51c`. Les 16 que `c1b08c4b8` avait ramenés (des
   tables typées `u32 *` dont les mots contiennent des adresses) sont corrigés dans `1165c6cf3`
   (M-019) : chaque table est faite d'emplacements de la largeur d'un pointeur, ou de mots fixes de
   32 bits écrits par `FZGX_MMU_HANDLE` et lus par `FZGX_MMU_ADDR`. Décomptes précédents : 27 à
   `200ed9bb9` (tous dans `OSLink.c`, que le port remplace et que le probe ne compile plus), 110 à
   `d23526cd5`, 237 à `cfd21e501`, 343 à `4f39d395e`, 453 à `5515fbcce`, 587 à `cc36288dc`, 841 à
   `3b7f98a9a`, 881 à `02a6d0302`, 985 à `29f94a5a2`, 1 467 à `f7b3333`.
4. **Erreurs communes aux deux cibles : 51 sites distincts** (552 à `046ddbe03`, 558 à `54e34b508`, 972 à
   `871ba8e22`, 11 270 à `143202a`). Depuis `66b895148`, les sources SDK, MSL et MetroTRK
   compilent aussi (3 881 fichiers sur 3 898 sont propres sur les deux cibles). Les 17 qui ne le
   sont pas sont du code SDK que le port remplace (les bibliothèques CARD et DVD, `VI.c`,
   `av/mmu.c`) et l'unité de données du point 7.
5. **Assembleur inline : 6 erreurs, toutes dans `dol/av/mmu.c`** (178 dans 17 fichiers à `046ddbe03`,
   306 dans 26 à `871ba8e22`), dont le port remplace le code de table des pages (`os_mmu.c`).
6. **Constructions plateforme dans `src/`** : 799 appels d'intrinsics MWCC dans 124 fichiers (tous
   couverts par `src/compat/mwcc_intrinsics.h` : avec lui, `probe_build.py --compat` ne signale
   plus aucune intrinsic non déclarée dans le code du jeu), 386 usages paired-single dans 7 fichiers, 22 littéraux de
   registres matériels dans 11 fichiers. `__declspec(section)` (14 186) et `#pragma` (24 350)
   règlent le placement et l'optimiseur : ignorés par clang. Le locked cache du Gekko (`LC_BASE`)
   est un buffer du port hors MWCC depuis `e6fcd3cc5` (M-023) ; d'autres adresses fixes que le jeu
   déréférence apparaissent à l'exécution (M-030).
7. **Les unités de données sont propres sauf une** (3 428/3 429) : elle inclut un `.inc` d'asset
   extrait. Les deux qui définissaient en `u32` des globales que leurs en-têtes déclarent `uptr`
   sont corrigées (M-012).
8. **Visibles seulement avec `--compat`** (appels non déclarés en erreur) : builtins varargs MWCC
   (demande M-004) et fonctions du jeu appelées sans prototype (demande M-005), dont l'`int`
   implicite tronque les pointeurs renvoyés en LP64. Les deux sont corrigées pour le code du jeu à
   `02a6d0302` ; ce qui reste à `a1779196a` (45 appels dans 14 fichiers, et 64 appels à des fonctions
   internes du SDK `__CARD*`/`__OS*` que le probe classe en intrinsics) est dans les sources CARD
   et DVD que le port remplace.
9. **Trouvé à la lecture, pas par le probe** : `CARDGetResultCode` retypée en `sptr` (M-001,
   corrigée) ; prototypes CARD locaux (M-003, corrigée) ; fonctions d'arène déclarées en `u32`
   (M-006), prototypes de threads locaux (M-007), points d'entrée REL lus dans l'image chargée
   (M-008), frame buffer passé en `u32` (M-009), écritures dans la FIFO GX (M-010), écritures
   FIFO via l'adresse matérielle `GX_FIFO_BASE` dans 11 fichiers du jeu (M-011 :
   `GX_FIFO_LITERAL_*`/`PLAIN_*`/`PTR_*` gardent les stores retail sous MWCC et passent par
   `GX_WRITE_*` ailleurs) et unités de données qui contredisaient des en-têtes retypés (M-012) :
   toutes corrigées à `4f39d395e` et toujours à `6416ee51c`. La table des voitures que le jeu
   mappe par la MMU à l'adresse virtuelle 0x23800000 se lit par `FZGX_MMU_ADDR`
   (`include/mmu_addr.h`, `4939c80ae`), que le port implémente ; la lecture directe et les
   prototypes VM (M-013) sont corrigés dans `e0b5ac7bf`. Les descripteurs de voiture gardent leur
   disposition retail sur toutes les cibles depuis `c1b08c4b8` (M-014) : le mot 0 est un `u32`, et
   le nom de la machine personnalisée, un pointeur hôte, est stocké sous la forme
   `FZGX_MMU_HANDLE(p)`, que le port retraduit (`os_mmu.c`).
10. **Pointeurs qui mélangent cibles de 64 et de 32 bits : aucun** (60 dans 26 fichiers à
    `e0b5ac7bf`, corrigés dans `c1b08c4b8` et `1165c6cf3`). Un `uptr *` qui parcourt des données
    `u32` (ou l'inverse) lit et écrit des mots de 8 octets sur des mots de 4 en LP64 ; les pointeurs
    de fonction comptaient aussi (`sasnd_core.c` passait des callbacks `void (uptr)` comme
    `ARQCallback`). Des prototypes locaux en cachent d'autres au probe : trouvés en écrivant les
    couches plateforme, demandes M-022 (callbacks SI/PAD), M-025 (ARQ), M-026 (AX/MIX/AXFX), M-028
    (appels GX).
11. **Compilation totale avec le GCC de devkitA64 : 3 876 fichiers sur 3 898** (22 échouent ; 70 à
    `046ddbe03`, 138 à `e0b5ac7bf`) : les bibliothèques CARD et DVD, `VI.c` et `av/mmu.c`, toutes
    remplacées par le port, et `dol/data/lbl_80095EC0.c`, dont les octets sont un asset du disque
    (point 7). Ce buffer est une image CMPR 640x480 que dessine `game_main.c` : le port le définit
    et copie ses octets depuis le `main.dol` du disque de l'utilisateur au démarrage, pour la
    version dont le code est compilé (GFZE01) ; il n'intègre jamais de données du disque à
    l'exécutable.
12. **Édition de liens** ([link_b58578e00.md](link_b58578e00.md)), sur les 3 876 objets et ceux du port :
    - Les objets du port définissent 204 symboles de 43 sources de la décomp (le SDK qu'il
      remplace, laissé hors de l'édition de liens) et newlib 44 symboles de 24 sources (le runtime
      MSL et fdlibm).
    - Les références non définies de l'ensemble des objets (18 blocs de registres et mots de
      mémoire basse du script d'édition de liens, 14 symboles des sources qui ne compilent pas, les
      tables de démarrage) appartiennent toutes à des objets que le jeu n'atteint jamais : le jeu
      se lie (`make game-nro`). Son archive contient 3 812 objets, 64 sources étant écartées
      (42 remplacées par le port, 22 de plus par newlib), et l'édition de liens prend ce
      qu'atteignent le `main` du jeu et les points d'entrée de ses quinze modules, sans symbole
      non défini ni doublon.
13. **Déclarations qui contredisent une définition d'un autre fichier** ([abi_b58578e00.md](abi_b58578e00.md),
    `make abi-check`) : la fusion de types de GCC à l'édition de liens sur l'archive du jeu en trouve
    1 724 (1 309 symboles ; 2 476 à `6416ee51c`, avant la première passe de M-036), dont 348 d'un
    genre qu'AArch64 casse : pointeurs rangés dans des objets de 4 octets 34 (M-037), structure par
    valeur contre pointeur 38 (62), pointeur contre entier 32 bits 188 (486), f32 contre f64 2 (3),
    flottant contre entier 5 (27), paramètres manquants 79 (482), sans prototype 2 (4). MWCC passait les structures par valeur via un pointeur et laissait
    les registres en place, donc le build retail ne s'en souciait pas. Un pointeur rangé dans un objet
    de 4 octets écrase le suivant, quel qu'il soit selon l'édition de liens : un tel bogue se déplace
    ou disparaît quand la disposition change.

## Conséquence pour le port Switch

1. Le jeu se lie dans le NRO (`make game-nro`) et démarre sur Ryujinx avec le disque USA : le
   launcher monte le disque, lance l'audio et le renderer, et entre dans le `main` du jeu, qui passe
   sa mise en place (M-030 à M-032), garde son arène 64 bits (M-033 à M-035, `94a17a97d`) et
   exécute `OSInit`, `DVDInit`, `VIInit`, `VIConfigure`, tout `GXInit` et, depuis la première passe
   de M-036, la mise en place de l'affichage de `fn_80071D30`.
2. Ce qui l'arrête maintenant, c'est un pointeur rangé dans un objet que la décomp définit sur
   4 octets : `lbl_801A6D2C` (`u8[4]`) reçoit un pointeur dont la moitié haute met à zéro
   `lbl_801A6D30`, que `fn_80070774` lit aussitôt (accès NULL, M-037). Le point 13 liste les 34 objets
   de ce genre et les incohérences que M-036 a laissées ; le probe ne voit ni les uns ni les autres.
3. R1 (TU collapse) descend à 51 sites communs, tous dans du code SDK que le port remplace.
4. Le code du jeu est compilé avec `-fcommon` (les définitions provisoires de MWCC). Le port fournit
   `src/compat/` (intrinsics, hooks `fzgx_platform_*` de la décomp, runtime CodeWarrior).
5. Couche plateforme : GX → deko3d, OS/DVD/CARD/PAD/AR/AX → libnx, toutes écrites, avec les
   fonctions de synchronisation et de PE de GX et le reste de l'OS du SDK (`os_sdk.c`). La carte
   mémoire est écrite (`src/platform/card/`, voir [ARCHITECTURE.fr.md](ARCHITECTURE.fr.md)).
