> English version: [FINDINGS.md](FINDINGS.md)

# Ce qui bloque un portage natif — résultats du probe (décomp `cc36288dc`, 2026-11-30)

Chiffres bruts : [probe_cc36288dc.md](probe_cc36288dc.md), avec src/compat :
[probe_compat_cc36288dc.md](probe_compat_cc36288dc.md) (runs précédents : [probe_3b7f98a9a.md](probe_3b7f98a9a.md),
[probe_02a6d0302.md](probe_02a6d0302.md),
[probe_29f94a5a2.md](probe_29f94a5a2.md),
[probe_f7b3333.md](probe_f7b3333.md), [probe_143202a.md](probe_143202a.md)).
Demandes par fichier à la décomp : [DECOMP_REQUESTS.fr.md](DECOMP_REQUESTS.fr.md).
Régénérer avec `make probe` (ou `python3 src/probe_build.py` puis `--requests`).

## Méthode et limites

- Chaque fichier C que compile le build matching (3 899 : sources d'unités, unités de données et
  les 158 fichiers TU ; unités asm exclues) passe dans `clang -fsyntax-only -std=gnu11
  -ffreestanding -nostdinc` avec les chemins d'include et les defines de la décomp, pour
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

## Constats

1. **Les types portables fonctionnent.** Sur `port/portable-types`, `u32`/`s32` sont `int` hors
   MWCC et les adresses vont dans `uptr`/`sptr`. Les 15 échecs `CHECK_SIZE`/`CHECK_OFFSET` et les
   51 assertions de taille négative propres à AArch64 à `143202a` ont disparu, et la dernière aussi
   (`strtold.c`, corrigée dans `bb97a147a`).
2. **Erreurs propres à AArch64 : 21**, toutes des tables de portée fichier initialisées avec
   `(u32)&symbole`, qui ne peut pas être constant quand une adresse fait 64 bits (demande M-002 ;
   inchangé depuis `02a6d0302`, 22 à `29f94a5a2`). Toutes les autres erreurs sont communes aux deux cibles.
3. **Casts entier → pointeur : 587 warnings AArch64, contre 45 en PPC32** (841 à `3b7f98a9a`,
   881 à `02a6d0302`, 985 à `29f94a5a2`, 1 467 à `f7b3333` : la décomp continue de relancer ses codemods `tools/portable/`). Ce sont surtout des `(T *)valeur_u32` : un
   entier qui porte une adresse et n'est pas encore retypé `uptr`. Chacun tronque un pointeur à
   l'exécution. Ils sont listés par fichier dans `DECOMP_REQUESTS.fr.md` (99 fichiers, 558 sites
   de cast distincts) avec le codemod adapté.
4. **Erreurs communes aux deux cibles : 984 sites distincts** (1 001 à `02a6d0302`, 11 270 à
   `143202a`). Le TU
   collapse en a retiré la plupart : `conflicting_decl` passe de 6 502 diagnostics dans 58 fichiers à
   93 dans 25, `other` de 5 127 dans 200 fichiers à 600 dans 98. Ce qui reste : identifiants non
   déclarés (155), erreurs de parsing (102 + 85), casts en lvalue (69), `static` après une
   déclaration non statique (35).
5. **Assembleur inline : 306 erreurs dans 26 fichiers** ; 152 blocs asm dans 27 fichiers sources,
   plus les unités asm que le probe ne compile pas. Chacun demande une version C, ou un
   remplacement dans la couche plateforme pour le code SDK.
6. **Constructions plateforme dans `src/`** : 795 appels d'intrinsics MWCC dans 124 fichiers (tous
   couverts par `src/compat/mwcc_intrinsics.h` : avec lui, `probe_build.py --compat` ne signale
   plus aucune intrinsic non déclarée),
   384 usages paired-single dans 6 fichiers, 43 littéraux de registres matériels dans 16 fichiers.
   `__declspec(section)` (14 183) et `#pragma` (24 350) règlent le placement et l'optimiseur :
   ignorés par clang.
7. **Les unités de données sont propres** (3 428/3 429 ; la dernière inclut un `.inc` d'asset extrait).
8. **Visibles seulement avec `--compat`** (appels non déclarés en erreur) : builtins varargs MWCC
   (demande M-004) et fonctions du jeu appelées sans prototype (demande M-005), dont l'`int`
   implicite tronque les pointeurs renvoyés en LP64. Les deux sont corrigées pour le code du jeu à
   `02a6d0302` ; ce qui reste (136 appels dans 33 fichiers à `cc36288dc`) est dans le code SDK que
   le port remplace.
9. **Trouvé à la lecture, pas par le probe** : `CARDGetResultCode` retypée en `sptr` (M-001,
   corrigée) ; prototypes CARD locaux (M-003, corrigée) ; fonctions d'arène déclarées en `u32`
   (M-006, corrigée dans le code du jeu, trois fichiers de `src/dol` restants), prototypes de
   threads locaux (M-007), points d'entrée REL lus dans l'image chargée (M-008), frame buffer
   passé en `u32` (M-009) et écritures dans la FIFO GX (M-010), toutes corrigées à `cc36288dc` ;
   écritures FIFO via l'adresse matérielle `GX_FIFO_BASE` dans 11 fichiers du jeu (M-011),
   ouverte. Le probe les compte parmi ses 43 littéraux matériels sans savoir que ce sont des
   écritures FIFO.

## Conséquence pour le port Switch

1. La décomp corrige les 21 erreurs propres à AArch64, le reste de M-006, M-011 et les casts de
   pointeurs de
   `DECOMP_REQUESTS.fr.md`. Ce sont ceux que le port ne peut pas contourner : une adresse tronquée
   plante à l'exécution.
2. R1 (TU collapse) continue dans la décomp pour les 984 sites communs.
3. Le port fournit `src/compat/` (fait : intrinsics et hooks `fzgx_platform_*` de la décomp) ; la
   décomp fournit du C pour les blocs asm du code de jeu.
4. Couche plateforme : GX → deko3d, OS/DVD/CARD/PAD/AX → libnx. La carte mémoire est écrite
   (`src/platform/card/`, voir [ARCHITECTURE.fr.md](ARCHITECTURE.fr.md)).
