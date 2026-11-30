> English version: [FINDINGS.md](FINDINGS.md)

# Ce qui bloque un portage natif — résultats du probe (décomp `29f94a5a2`, 2026-11-30)

Chiffres bruts : [probe_29f94a5a2.md](probe_29f94a5a2.md) (runs précédents : [probe_f7b3333.md](probe_f7b3333.md),
[probe_143202a.md](probe_143202a.md)).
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
2. **Erreurs propres à AArch64 : 22**, toutes des tables de portée fichier initialisées avec
   `(u32)&symbole`, qui ne peut pas être constant quand une adresse fait 64 bits (demande M-002 ;
   23 à `f7b3333`). Toutes les autres erreurs sont communes aux deux cibles.
3. **Casts entier → pointeur : 985 warnings AArch64, contre 64 en PPC32** (1 467 à `f7b3333` : la
   décomp a relancé ses codemods `tools/portable/`). Ce sont surtout des `(T *)valeur_u32` : un
   entier qui porte une adresse et n'est pas encore retypé `uptr`. Chacun tronque un pointeur à
   l'exécution. Ils sont listés par fichier dans `DECOMP_REQUESTS.fr.md` (126 fichiers, 935 sites
   de cast distincts ; 12 fichiers sont sortis de la liste depuis `f7b3333`) avec le codemod adapté.
4. **Erreurs communes aux deux cibles : 1 003 sites distincts** (11 270 à `143202a`). Le TU
   collapse en a retiré la plupart : `conflicting_decl` passe de 6 502 diagnostics dans 58 fichiers à
   99 dans 25, `other` de 5 127 dans 200 fichiers à 612 dans 102. Ce qui reste : identifiants non
   déclarés (155), erreurs de parsing (108 + 91), casts en lvalue (69), `static` après une
   déclaration non statique (35).
5. **Assembleur inline : 306 erreurs dans 26 fichiers** ; 152 blocs asm dans 27 fichiers sources,
   plus les unités asm que le probe ne compile pas. Chacun demande une version C, ou un
   remplacement dans la couche plateforme pour le code SDK.
6. **Constructions plateforme dans `src/`** : 795 appels d'intrinsics MWCC dans 124 fichiers (tous
   couverts par `src/compat/mwcc_intrinsics.h` : avec lui, `probe_build.py --compat` ne signale
   plus aucune intrinsic non déclarée ; [probe_compat_29f94a5a2.md](probe_compat_29f94a5a2.md)),
   384 usages paired-single dans 6 fichiers, 43 littéraux de registres matériels dans 16 fichiers.
   `__declspec(section)` (14 183) et `#pragma` (24 350) règlent le placement et l'optimiseur :
   ignorés par clang.
7. **Les unités de données sont propres** (3 428/3 429 ; la dernière inclut un `.inc` d'asset extrait).
8. **Visibles seulement avec `--compat`** (appels non déclarés en erreur) : builtins varargs MWCC
   dans 10 fichiers (demande M-004) et fonctions appelées sans prototype dans 12 fichiers de jeu,
   dont l'`int` implicite tronque les pointeurs renvoyés en LP64 (demande M-005).
9. **Trouvé à la lecture, pas par le probe** : `CARDGetResultCode` avait été retypée en `sptr`
   (demande M-001, corrigée dans `29f94a5a2`) ; les prototypes CARD locaux du jeu sont faux en LP64
   (demande M-003, ouverte) : un callback passé en `int` 0 serait appelé à une adresse aléatoire.

## Conséquence pour le port Switch

1. La décomp corrige les 22 erreurs propres à AArch64, M-003 à M-005 et les casts de pointeurs de
   `DECOMP_REQUESTS.fr.md`. Ce sont ceux que le port ne peut pas contourner : une adresse tronquée
   plante à l'exécution.
2. R1 (TU collapse) continue dans la décomp pour les 1 003 sites communs.
3. Le port fournit `src/compat/` (fait : intrinsics et hooks `fzgx_platform_*` de la décomp) ; la
   décomp fournit du C pour les blocs asm du code de jeu.
4. Couche plateforme : GX → deko3d, OS/DVD/CARD/PAD/AX → libnx. La carte mémoire est écrite
   (`src/platform/card/`, voir [ARCHITECTURE.fr.md](ARCHITECTURE.fr.md)).
