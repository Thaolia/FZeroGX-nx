> English version: [FINDINGS.md](FINDINGS.md)

# Ce qui bloque un portage natif — résultats du probe (décomp `62b2be4de`, 2026-11-30)

Chiffres bruts : [probe_62b2be4de.md](probe_62b2be4de.md), avec src/compat :
[probe_compat_62b2be4de.md](probe_compat_62b2be4de.md) (runs précédents : [probe_e0b5ac7bf.md](probe_e0b5ac7bf.md),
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
Analyse au niveau de l'édition de liens : [link_62b2be4de.md](link_62b2be4de.md) (précédente : [link_e0b5ac7bf.md](link_e0b5ac7bf.md)).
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
3. **Casts entier → pointeur : de nouveau 16** (aucun à `e0b5ac7bf`). `c1b08c4b8` a donné `u32 *`
   à plusieurs pointeurs dont les mots parcourus contiennent des adresses que le code reconvertit
   en pointeurs (`driver.c`, `bg_common.c`, `bg_for.c`, `screen_effect_b.c`, `mpv_cdec.c`...) :
   demande M-019. Avant cela, les 27 derniers warnings AArch64 étaient
   tous dans `src/dol/os/OSLink.c`, que le port remplace (`src/platform/os/os_module.c`) ; le probe
   ne compile plus les sources listées dans `PORT_REPLACED` (`src/probe_build.py`) (27 à
   `200ed9bb9` avant cette exclusion, 110 à `d23526cd5`, 237 à `cfd21e501`,
   343 à `4f39d395e` et `2282402c0`, 453 à `5515fbcce`,
   587 à `cc36288dc`,
   841 à `3b7f98a9a`,
   881 à `02a6d0302`, 985 à `29f94a5a2`, 1 467 à `f7b3333` : la décomp relançait ses codemods `tools/portable/`). C'étaient surtout des `(T *)valeur_u32`,
   un entier portant une adresse pas encore retypé `uptr`, chacun un pointeur tronqué à
   l'exécution.
4. **Erreurs communes aux deux cibles : 972 sites distincts** (973 à `e0b5ac7bf`, 979 à `200ed9bb9` avec `OSLink.c`, 980 à `cfd21e501`, 984 à `4f39d395e`, 990 à `2282402c0`, 984 à `cc36288dc`, 1 001 à
   `02a6d0302`, 11 270 à
   `143202a`). Le TU
   collapse en a retiré la plupart : `conflicting_decl` passe de 6 502 diagnostics dans 58 fichiers à
   87 dans 22 (99 dans 27 pendant la régression M-012, corrigée), `other` de 5 127 dans 200 fichiers à 594 dans 97. Ce qui reste : identifiants non
   déclarés (155), erreurs de parsing (100 + 83), casts en lvalue (67), `static` après une
   déclaration non statique (35).
5. **Assembleur inline : 306 erreurs dans 26 fichiers** ; 152 blocs asm dans 27 fichiers sources,
   plus les unités asm que le probe ne compile pas. Chacun demande une version C, ou un
   remplacement dans la couche plateforme pour le code SDK.
6. **Constructions plateforme dans `src/`** : 795 appels d'intrinsics MWCC dans 124 fichiers (tous
   couverts par `src/compat/mwcc_intrinsics.h` : avec lui, `probe_build.py --compat` ne signale
   plus aucune intrinsic non déclarée),
   384 usages paired-single dans 6 fichiers, 40 littéraux de registres matériels dans 15 fichiers (43 dans 16 à
   `2282402c0`, avant M-011).
   `__declspec(section)` (14 183) et `#pragma` (24 350) règlent le placement et l'optimiseur :
   ignorés par clang.
7. **Les unités de données sont propres sauf une** (3 428/3 429) : elle inclut un `.inc` d'asset
   extrait. Les deux qui définissaient en `u32` des globales que leurs en-têtes déclarent `uptr`
   sont corrigées (M-012).
8. **Visibles seulement avec `--compat`** (appels non déclarés en erreur) : builtins varargs MWCC
   (demande M-004) et fonctions du jeu appelées sans prototype (demande M-005), dont l'`int`
   implicite tronque les pointeurs renvoyés en LP64. Les deux sont corrigées pour le code du jeu à
   `02a6d0302` ; ce qui reste (136 appels dans 33 fichiers à `62b2be4de`) est dans le code SDK que
   le port remplace.
9. **Trouvé à la lecture, pas par le probe** : `CARDGetResultCode` retypée en `sptr` (M-001,
   corrigée) ; prototypes CARD locaux (M-003, corrigée) ; fonctions d'arène déclarées en `u32`
   (M-006), prototypes de threads locaux (M-007), points d'entrée REL lus dans l'image chargée
   (M-008), frame buffer passé en `u32` (M-009), écritures dans la FIFO GX (M-010), écritures
   FIFO via l'adresse matérielle `GX_FIFO_BASE` dans 11 fichiers du jeu (M-011 :
   `GX_FIFO_LITERAL_*`/`PLAIN_*`/`PTR_*` gardent les stores retail sous MWCC et passent par
   `GX_WRITE_*` ailleurs) et unités de données qui contredisaient des en-têtes retypés (M-012) :
   toutes corrigées à `4f39d395e` et toujours à `62b2be4de`. La table des voitures que le jeu
   mappe par la MMU à l'adresse virtuelle 0x23800000 se lit par `FZGX_MMU_ADDR`
   (`include/mmu_addr.h`, `4939c80ae`), que le port implémente ; la lecture directe et les
   prototypes VM (M-013) sont corrigés dans `e0b5ac7bf`. Les descripteurs de voiture gardent leur
   disposition retail sur toutes les cibles depuis `c1b08c4b8` (M-014) : le mot 0 est un `u32`, et
   le nom de la machine personnalisée, un pointeur hôte, est stocké sous la forme
   `FZGX_MMU_HANDLE(p)`, que le port retraduit (`os_mmu.c`).
10. **Pointeurs qui mélangent cibles de 64 et de 32 bits : il reste 1 site** (`sfd_lib.c:305` ;
    60 dans 26 fichiers à `e0b5ac7bf`, corrigés dans `c1b08c4b8`, certains en devenant les
    troncatures du constat 3). Un `uptr *` qui parcourt des données `u32` (ou l'inverse) lit et
    écrit des mots de 8 octets sur des mots de 4 en LP64 : `driver.c:1035`, `car.c:6263`,
    `emblem.c`, `emb_memcard.c`, `sfd_ply.c`, `sfd_mps.c` étaient de tels sites. Les pointeurs de
    fonction comptaient aussi : `sasnd_core.c` passait des callbacks `void (uptr)` comme
    `ARQCallback` (`void (*)(u32)`), si bien que l'appelé lisait un registre de 64 bits que
    l'appelant n'avait rempli que sur 32.
11. **Compilation totale avec le GCC de devkitA64 : 3 776 fichiers sur 3 898** (122 échouent : 91
    dans `main.dol`, 15 `main_rel`, 11 `movie_module`, 3 `customize`, 1 `interview`, 1 `option` ;
    3 760 à `e0b5ac7bf`). Par première erreur : déclarations MWCC à adresse fixe `T x : ADDR;` (37,
    toutes dans `src/dol/`, dont trois dans des bibliothèques que le port garde : `__OSBusClock` dans
    `av/avsystem.c:71`, `adx/gcci.c:13` et `sasnd/sasnd_core.c:889`, demande M-020), fonctions et
    blocs `asm` de MWCC (27), déclarations contradictoires (26), déclarations implicites dans le
    code SDK (20), casts en lvalue (5), types pointeur incompatibles, une erreur depuis GCC 14 (3 :
    des types de structure dupliqués par le collapse des TU), une référence intérieure non déclarée
    dans `_prolog_b.c` (1), le `.inc` d'asset extrait (1), et `EXIUart.c` et `bg_san.c`, déjà
    comptés par le probe. La seule erreur que GCC était seul à signaler, `return;` dans une fonction
    `s32` (M-015), est corrigée dans `c1b08c4b8`.
12. **Édition de liens** ([link_62b2be4de.md](link_62b2be4de.md)), sur les 3 776 objets :
    - Références non définies : 985 symboles appartiennent aux 122 sources qui ne compilent pas
      encore (625 au code de jeu de `rel/`, le reste à `dol/`, `av` en tête avec 103), 344 sont des
      références intérieures `OWNER__fzgx_offset_HEX` que seul le pool binding au niveau objet du
      build matching résout (M-016), 67 sont des objets de données retail qu'aucune unité C ne
      possède encore, 12 sont des unités asm, 13 sont des amorces et puits de l'outillage de
      matching (M-017). 60 sont ce que le port fournit déjà (`src/platform`, `src/compat`), 10 ce
      que fournit newlib. Aucune fonction n'est référencée sans unité C. (`e0b5ac7bf` : 1 127, 324,
      70, 12, 12, 57.)
    - Définitions en double : 31 objets initialisés définis à la fois dans une source et dans son
      unité de données (M-018), cinq noms d'amorce définis dans plusieurs modules (M-017), et les
      points d'entrée REL de chaque module, que le port renomme. 40 objets non initialisés de plus
      sont définis deux fois : ils se lient dès que le code du jeu est compilé avec `-fcommon`, la
      règle de MWCC pour les définitions provisoires.
    - Le runtime de la décomp définit 33 symboles que newlib a aussi (`string.c`, `mem.c`,
      `qsort.c`, `exit.c`, les maths fdlibm), et 10 que le port définit (`OSArena.c`, `OSRtc.c`,
      `CARDGetSerialNo.c`) : l'édition de liens du port garde un seul des deux, le runtime de la
      décomp ou newlib.

## Conséquence pour le port Switch

1. La décomp corrige M-019 (`DECOMP_REQUESTS.fr.md`) : chacun de ces 16 casts tronque un pointeur
   hôte à l'exécution ; le port ne peut pas réélargir un mot de 32 bits en adresse.
2. M-016 à M-018 et M-020 sont ce qui empêche de lier les objets qui compilent, ou de compiler les
   bibliothèques du jeu que le port garde.
3. R1 (TU collapse) continue dans la décomp pour les 972 sites communs.
4. Le code du jeu est compilé avec `-fcommon` (les définitions provisoires de MWCC). Le port
   fournit `src/compat/` (fait : intrinsics et hooks `fzgx_platform_*` de la décomp) ; la
   décomp fournit du C pour les blocs asm du code de jeu.
5. Couche plateforme : GX → deko3d, OS/DVD/CARD/PAD/AX → libnx. La carte mémoire est écrite
   (`src/platform/card/`, voir [ARCHITECTURE.fr.md](ARCHITECTURE.fr.md)).
