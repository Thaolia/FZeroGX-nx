> English version: [FINDINGS.md](FINDINGS.md)

# Ce qui bloque un portage natif — résultats du probe (décomp `046ddbe03`, 2026-11-30)

Chiffres bruts : [probe_046ddbe03.md](probe_046ddbe03.md), avec src/compat :
[probe_compat_046ddbe03.md](probe_compat_046ddbe03.md) (runs précédents : [probe_54e34b508.md](probe_54e34b508.md),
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
Analyse au niveau de l'édition de liens : [link_046ddbe03.md](link_046ddbe03.md) (précédentes :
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
3. **Casts entier → pointeur : aucun** à `046ddbe03`. Les 16 que `c1b08c4b8` avait ramenés (des
   tables typées `u32 *` dont les mots contiennent des adresses) sont corrigés dans `1165c6cf3`
   (M-019) : chaque table est faite d'emplacements de la largeur d'un pointeur, ou de mots fixes de
   32 bits écrits par `FZGX_MMU_HANDLE` et lus par `FZGX_MMU_ADDR`. Décomptes précédents : 27 à
   `200ed9bb9` (tous dans `OSLink.c`, que le port remplace et que le probe ne compile plus), 110 à
   `d23526cd5`, 237 à `cfd21e501`, 343 à `4f39d395e`, 453 à `5515fbcce`, 587 à `cc36288dc`, 841 à
   `3b7f98a9a`, 881 à `02a6d0302`, 985 à `29f94a5a2`, 1 467 à `f7b3333`. `DECOMP_REQUESTS.fr.md` ne
   liste aucune entrée automatique.
4. **Erreurs communes aux deux cibles : 552 sites distincts** (558 à `54e34b508`, 560 à `76d4bf790`, 972 à `871ba8e22`, 973 à
   `e0b5ac7bf`, 1 001 à `02a6d0302`, 11 270 à `143202a`). `conflicting_decl` a disparu (6 502
   diagnostics dans 58 fichiers à `143202a`, 87 dans 22 à `871ba8e22`), `other` descend à 380 dans
   63 fichiers. Ce qui reste : erreurs de parsing (97 + 80), identifiants non déclarés (91), casts en
   lvalue (67), `static` après une déclaration non statique (23), presque tous dans des sources du
   SDK que le port remplace.
5. **Assembleur inline : 178 erreurs dans 17 fichiers** (306 dans 26 à `871ba8e22`). Le probe
   compte 1 963 lignes asm dans 32 fichiers, pour la plupart la branche MWCC de fonctions qui ont
   maintenant une version C sous `#else` ; 17 unités asm n'en ont toujours pas (M-024).
6. **Constructions plateforme dans `src/`** : 796 appels d'intrinsics MWCC dans 124 fichiers (tous
   couverts par `src/compat/mwcc_intrinsics.h` : avec lui, `probe_build.py --compat` ne signale
   plus aucune intrinsic non déclarée), 384 usages paired-single dans 6 fichiers, 41 littéraux de
   registres matériels dans 16 fichiers. `__declspec(section)` (14 183) et `#pragma` (24 350)
   règlent le placement et l'optimiseur : ignorés par clang. Le locked cache du Gekko, la seule
   adresse matérielle que le code du jeu déréférençait (`LC_BASE`), est un buffer du port hors MWCC
   depuis `e6fcd3cc5` (M-023).
7. **Les unités de données sont propres sauf une** (3 428/3 429) : elle inclut un `.inc` d'asset
   extrait. Les deux qui définissaient en `u32` des globales que leurs en-têtes déclarent `uptr`
   sont corrigées (M-012).
8. **Visibles seulement avec `--compat`** (appels non déclarés en erreur) : builtins varargs MWCC
   (demande M-004) et fonctions du jeu appelées sans prototype (demande M-005), dont l'`int`
   implicite tronque les pointeurs renvoyés en LP64. Les deux sont corrigées pour le code du jeu à
   `02a6d0302` ; ce qui reste (123 appels dans 29 fichiers à `046ddbe03`) est dans le code SDK que
   le port remplace.
9. **Trouvé à la lecture, pas par le probe** : `CARDGetResultCode` retypée en `sptr` (M-001,
   corrigée) ; prototypes CARD locaux (M-003, corrigée) ; fonctions d'arène déclarées en `u32`
   (M-006), prototypes de threads locaux (M-007), points d'entrée REL lus dans l'image chargée
   (M-008), frame buffer passé en `u32` (M-009), écritures dans la FIFO GX (M-010), écritures
   FIFO via l'adresse matérielle `GX_FIFO_BASE` dans 11 fichiers du jeu (M-011 :
   `GX_FIFO_LITERAL_*`/`PLAIN_*`/`PTR_*` gardent les stores retail sous MWCC et passent par
   `GX_WRITE_*` ailleurs) et unités de données qui contredisaient des en-têtes retypés (M-012) :
   toutes corrigées à `4f39d395e` et toujours à `046ddbe03`. La table des voitures que le jeu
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
11. **Compilation totale avec le GCC de devkitA64 : 3 828 fichiers sur 3 898** (70 échouent, tous
    dans `main.dol` ; 74 à `54e34b508`, 122 à `871ba8e22`, 138 à `e0b5ac7bf`). Toutes les sources
    du jeu compilent. Par première erreur : déclarations MWCC à adresse fixe `T x : ADDR;` (31),
    `asm` MWCC (16), déclarations implicites (15), casts en lvalue (4), déclarations
    contradictoires (2), le `.inc` d'asset extrait (1), `EXIUart.c` (1) : du code SDK que le port
    remplace et du code MSL que newlib remplace (`printf.c`, `__mem.c`). `dol/mtx/mtx.c`
    (assembleur paired-single) est fourni par le port (`src/platform/mtx/`).
12. **Édition de liens** ([link_046ddbe03.md](link_046ddbe03.md)), sur les 3 828 objets et ceux du
    port :
    - Références non définies : 182 symboles appartiennent aux 70 sources qui ne compilent pas
      (aucun dans `rel/`), 1 est `_dtors`, que le démarrage du port remplace, et 2 sont des blocs de
      registres du script d'édition de liens : `__DSPRegs` (`dol/ar/ar.c` de la décomp, que le port
      remplace) et `__PIRegs` (`GXMisc.c`, dont le port fournira les fonctions de synchronisation et
      de PE). 97 sont ce que fournit le port (`src/platform`, `src/compat`), 11 ce que fournit
      newlib. Il ne reste aucune unité asm, donnée sans propriétaire, référence intérieure ni
      symbole d'outillage (M-016 à M-018, M-021, M-024).
    - Les objets du port définissent aussi 73 symboles de 19 sources de la décomp : le SDK que le
      port remplace, laissé hors de l'édition de liens.
    - Définitions en double : seulement les points d'entrée REL de chaque module, que le port
      renomme. Sans `-fcommon`, des objets non initialisés définis deux fois (40 à `e0b5ac7bf` ; la
      règle de MWCC pour les définitions provisoires les fusionne).
    - Le runtime de la décomp définit 33 symboles que newlib a aussi (`string.c`, `mem.c`,
      `qsort.c`, `exit.c`, les maths fdlibm) : l'édition de liens du port n'en garde qu'un de
      chaque.
## Conséquence pour le port Switch

1. Toutes les demandes sont corrigées sauf M-029 (`DECOMP_REQUESTS.fr.md`) : les contrôles de
   disposition de la décomp ne sont pas des expressions constantes pour GCC, donc ils n'y contrôlent
   rien et cassent les builds en `-Werror` ; en attendant, le port inclut les en-têtes de la décomp
   avec `-isystem`.
2. Plus rien dans les objets du jeu lui-même n'empêche de les lier : ce qui reste est du code SDK et
   MSL que le port remplace.
3. R1 (TU collapse) continue dans la décomp pour les 552 sites communs.
4. Le code du jeu est compilé avec `-fcommon` (les définitions provisoires de MWCC). Le port fournit
   `src/compat/` (intrinsics et hooks `fzgx_platform_*` de la décomp).
5. Couche plateforme : GX → deko3d, OS/DVD/CARD/PAD/AR/AX → libnx. PAD, ARAM, audio, l'API de
   texture GX et les fonctions MTX du SDK sont écrits ; les fonctions de synchronisation et de PE de
   GX, puis l'édition de liens du jeu dans le NRO, sont les prochaines. La carte mémoire est écrite
   (`src/platform/card/`, voir [ARCHITECTURE.fr.md](ARCHITECTURE.fr.md)).
