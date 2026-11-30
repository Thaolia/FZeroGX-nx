> English version: [FINDINGS.md](FINDINGS.md)

# Ce qui bloque un portage natif — résultats du probe (décomp `f7b3333`, 2026-11-30)

Chiffres bruts : [probe_f7b3333.md](probe_f7b3333.md) (run précédent : [probe_143202a.md](probe_143202a.md)).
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
   51 assertions de taille négative propres à AArch64 à `143202a` ont disparu. Il en reste une,
   `src/dol/runtime/strtold.c:30` (`LConvSizeCheck`) : du code runtime MSL que le port remplace par
   newlib, donc pas bloquant.
2. **Erreurs propres à AArch64 : 24.** 23 sont des tables de portée fichier initialisées avec
   `(u32)&symbole`, qui ne peut pas être constant quand une adresse fait 64 bits (demande M-002).
   Toutes les autres erreurs sont communes aux deux cibles.
3. **Casts entier → pointeur : 1 467 warnings AArch64, contre 90 en PPC32.** Ce sont surtout des
   `(T *)valeur_u32` : un entier qui porte une adresse et n'est pas encore retypé `uptr`. Chacun
   tronque un pointeur à l'exécution. Ils sont listés par fichier dans `DECOMP_REQUESTS.fr.md`
   (138 fichiers, 1 393 sites distincts) avec le codemod de `tools/portable/` adapté.
4. **Erreurs communes aux deux cibles : 1 004 sites distincts** (11 270 à `143202a`). Le TU
   collapse en a retiré la plupart : `conflicting_decl` passe de 6 502 diagnostics dans 58 fichiers à
   100 dans 24, `other` de 5 127 dans 200 fichiers à 612 dans 102. Ce qui reste : identifiants non
   déclarés (155), erreurs de parsing (108 + 91), casts en lvalue (69), `static` après une
   déclaration non statique (35).
5. **Assembleur inline : 306 erreurs dans 26 fichiers** ; 152 blocs asm dans 27 fichiers sources,
   plus les unités asm que le probe ne compile pas. Chacun demande une version C, ou un
   remplacement dans la couche plateforme pour le code SDK.
6. **Constructions plateforme dans `src/`** : 795 appels d'intrinsics MWCC dans 124 fichiers,
   384 usages paired-single dans 6 fichiers, 43 littéraux de registres matériels dans 16 fichiers.
   `__declspec(section)` (14 183) et `#pragma` (24 350) règlent le placement et l'optimiseur :
   ignorés par clang.
7. **Les unités de données sont propres** (3 428/3 429 ; la dernière inclut un `.inc` d'asset extrait).
8. **Mauvais retypage trouvé à la lecture, pas par le probe** : `CARDGetResultCode` renvoie `sptr`
   depuis `0fe5904`, alors qu'elle renvoie un code résultat (demande M-001).

## Conséquence pour le port Switch

1. La décomp corrige les 24 erreurs propres à AArch64 et les casts de pointeurs de
   `DECOMP_REQUESTS.fr.md`. Ce sont ceux que le port ne peut pas contourner : une adresse tronquée
   plante à l'exécution.
2. R1 (TU collapse) continue dans la décomp pour les 1 004 sites communs.
3. Le port fournit `src/compat/` : intrinsics MWCC portables (`__fabs` → `fabsf`,
   `__cntlzw` → `__builtin_clz`, `__lwbrx` → byte swap…) et du C pour les blocs asm du code de jeu.
4. Couche plateforme : GX → deko3d, OS/DVD/CARD/PAD/AX → libnx. La carte mémoire est écrite
   (`src/platform/card/gcmc.c`, voir [ARCHITECTURE.fr.md](ARCHITECTURE.fr.md)).
