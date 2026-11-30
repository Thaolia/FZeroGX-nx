> English version: [DECOMP_REQUESTS.md](DECOMP_REQUESTS.md)

# Demandes pour la décomp — sources à convertir dans `port/portable-types`

Transmission du port Switch vers [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp), branche `port/portable-types`. Le port ne modifie jamais la décomp : chaque changement listé ici se fait dans le dépôt de la décomp.

Chaque changement doit garder le build matching : `python3 configure.py --version GFZE01 && ninja` affiche `16 files OK`, et `tools/portable/mwcc_objs.py compare AVANT APRES` rapporte 0 objet différent (voir `docs/PORTABLE_TYPES.md` dans la décomp).

Généré par `python3 src/probe_build.py --requests` à partir du dernier probe. La liste automatique contient les erreurs AArch64 absentes du run PPC32, et les warnings de cast pointeur/entier : ce que le modèle de données LP64 casse. Les entrées manuelles (bugs à l'exécution, endianness) vont entre les marqueurs `manual` et survivent à la régénération.

## Résumé

- HEAD de la décomp: `f7b3333`
- fichiers concernés: 138, sites: 1417
  - `ptr_int_cast`: 1393
  - `other`: 23
  - `negative_array`: 1
- Erreurs communes à PPC32 et AArch64 (dialecte CodeWarrior, TU collapse ; suivies par le travail R1 de la décomp, non listées ici): 1004

## Entrées manuelles

<!-- manual:begin -->
### M-001 · `include/dolphin/card.h:50`, `src/dol/card/CARDBios.c:543`

- HEAD de la décomp : `f7b3333` · Statut : ouverte
- Catégorie : `type_mismatch` (mauvais retypage)
- Symptôme : `CARDGetResultCode` est déclarée comme renvoyant `sptr`. Elle renvoie un code
  résultat CARD (`CARD_RESULT_*`, de 0 à -128), pas une adresse. Le retypage vient du commit
  `0fe5904` (`ptrreturns.py`). `src/rel/main_rel/memcard_regional.c:305` et `:396` la déclarent
  encore localement en `u32 CARDGetResultCode(u32)`, ce qui entre en conflit avec le header en
  LP64 (`u32` contre `sptr`).
- Correction proposée : lui rendre `s32` dans `card.h` et `CARDBios.c`. Supprimer les deux
  `extern` locaux de `memcard_regional.c`, ou leur donner le `s32 (s32)` du header. Chercher
  ensuite pourquoi `ptrreturns.py` a retenu cette fonction : un appelant caste le résultat en
  pointeur, ou une valeur stockée est relue comme pointeur. Corriger l'appelant, pas le type de
  retour.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent (`s32` et
  `sptr` sont tous deux `signed long` sous MWCC).

### M-002 · initialiseurs statiques qui castent une adresse en entier 32 bits

- HEAD de la décomp : `f7b3333` · Statut : ouverte
- Catégorie : `other` (les 23 sites `initializer element is not a compile-time constant` de la
  liste automatique : `profile.c`, `sound.c`, `bg_cas_d.c`, `emb_paste_editor.c`, …)
- Symptôme : une table de portée fichier stocke `(u32)&symbole`. En LP64, la troncature d'une
  adresse ne peut pas être résolue à l'édition de liens, donc l'initialiseur n'est pas constant.
- Correction proposée : retyper l'élément en `uptr` (ou en type pointeur) dans le typedef de la
  table, ou dans `typedefs.json` pour les headers générés ; `ptrglobals.py` ne traite que les
  scalaires, les tableaux sont écartés exprès.
- Vérification : comme M-001.

### M-003 · prototypes CARD locaux qui contredisent le SDK (`memcard_regional.c`, `memcard.c`)

- HEAD de la décomp : `f7b3333` · Statut : ouverte
- Catégorie : `conflicting_decl` (invisible au probe : chaque prototype n'est comparé qu'aux
  appels de son propre bloc)
- Symptôme : `src/rel/main_rel/memcard_regional.c:9-34`, `:284`, `:305`, `:396`, `:423-434`,
  `:460`, `:481`, `:605-606` et `src/rel/main_rel/memcard.c:2904` déclarent eux-mêmes une
  vingtaine de fonctions CARD, avec d'autres types que `include/dolphin/card.h` : résultats
  `void` au lieu de `s32`, canaux en `u8`, `int` là où le SDK prend un `CARDCallback`, `void *`
  pour des longueurs et des offsets (`CARDReadAsync`, `CARDWriteAsync`, `CARDCreateAsync`),
  `CARDMountAsync(u8, u32, void (*)(void), s32)`. En PPC32 chaque argument est un registre
  32 bits, donc les appels fonctionnent. En LP64 un `int` 0 passé à la place d'un pointeur laisse
  la moitié haute du registre indéfinie : la couche CARD du port appellerait un callback
  aléatoire. Les résultats que le jeu ignore (`void`) sont aussi perdus.
- Correction proposée : supprimer les déclarations locales et inclure `<dolphin/card.h>` ; y
  ajouter le `s32 CARDFormatAsync(s32 chan, CARDCallback callback);` qui manque. Là où l'appel
  passe `0` comme callback, écrire `NULL` ; donner aux arguments longueur/offset leur type `s32`
  à l'appel.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent (les
  appels passent les mêmes valeurs 32 bits ; seuls les types C changent).
<!-- manual:end -->

## Entrées automatiques

<!-- auto:begin -->

### P-6f4950 · `src/rel/main_rel/ghost.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×94
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/ghost.c:1322` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/ghost.c:1323` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/ghost.c:1324` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/ghost.c:1325` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/ghost.c:1340` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'fn_1_E9CFC_Obj *'
  - `src/rel/main_rel/ghost.c:1341` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/ghost.c:1374` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/ghost.c:1408` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/ghost.c:1418` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'fn_1_E9CFC_Obj *'
  - `src/rel/main_rel/ghost.c:1741` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'f32 *' (aka 'float *')
  - `src/rel/main_rel/ghost.c:1745` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'f32 *' (aka 'float *')
  - `src/rel/main_rel/ghost.c:1749` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'f32 *' (aka 'float *')
  - … 82 autres sites

### P-8a8328 · `src/rel/main_rel/sound.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×62, `other` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/main_rel/sound.c:814` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sound.c:1506` `other`: initializer element is not a compile-time constant
  - `src/rel/main_rel/sound.c:1535` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sound.c:1539` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'Sig_fn_800174D0_Fn800174D0Object *' (aka 'struct Sig_fn_800174D0_Fn800174D0Object *') to parameter of type 'uptr' (aka 'unsigned long')
  - `src/rel/main_rel/sound.c:1539` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'void *' to parameter of type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sound.c:1547` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sound.c:1551` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'Sig_fn_800174D0_Fn800174D0Object *' (aka 'struct Sig_fn_800174D0_Fn800174D0Object *') to parameter of type 'uptr' (aka 'unsigned long')
  - `src/rel/main_rel/sound.c:1551` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'void *' to parameter of type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sound.c:1559` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sound.c:1563` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'Sig_fn_800174D0_Fn800174D0Object *' (aka 'struct Sig_fn_800174D0_Fn800174D0Object *') to parameter of type 'uptr' (aka 'unsigned long')
  - `src/rel/main_rel/sound.c:1563` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'void *' to parameter of type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sound.c:1570` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 51 autres sites

### P-d10c2f · `src/rel/interview/interview.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×55
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/interview/interview.c:1857` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/interview/interview.c:1858` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/interview/interview.c:1876` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/interview/interview.c:2140` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'IvInfo *' (aka 'struct IvInfo *')
  - `src/rel/interview/interview.c:2180` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/interview/interview.c:2181` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/interview/interview.c:2181` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'IvActor *' (aka 'struct IvActor *')
  - `src/rel/interview/interview.c:2197` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/interview/interview.c:2198` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/interview/interview.c:2198` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'IvActor *' (aka 'struct IvActor *')
  - `src/rel/interview/interview.c:2212` `ptr_int_cast` (warning): cast to 'ADXTHandle *' (aka 'struct ADXTHandle *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/interview/interview.c:2213` `ptr_int_cast` (warning): cast to 'ADXTHandle *' (aka 'struct ADXTHandle *') from smaller integer type 'u32' (aka 'unsigned int')
  - … 43 autres sites

### P-a76ad2 · `src/rel/main_rel/sel_static_disp.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×47, `other` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/main_rel/sel_static_disp.c:1501` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1501` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1513` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1513` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1513` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1518` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1518` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1526` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1526` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1526` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1540` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp.c:1540` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - … 36 autres sites

### P-50d0e7 · `src/rel/main_rel/bg_common.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×45
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bg_common.c:211` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:336` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:356` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:493` `ptr_int_cast` (warning): cast to 'u8 **' (aka 'unsigned char **') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:848` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:1501` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:1501` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:1507` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:1507` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:1512` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:1512` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_common.c:1517` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - … 33 autres sites

### P-3c1613 · `src/rel/main_rel/camera_c.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×45
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/camera_c.c:454` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:523` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/camera_c.c:523` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/camera_c.c:1293` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:1302` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:1303` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:1306` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:1307` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:1336` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:1339` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:1340` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/rel/main_rel/camera_c.c:1343` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - … 33 autres sites

### P-1db7ff · `src/rel/main_rel/background.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×42
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/background.c:1030` `ptr_int_cast` (warning): cast to 'f32 *' (aka 'float *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:1250` `ptr_int_cast` (warning): cast to 'NameEntry *' (aka 'struct NameEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:1387` `ptr_int_cast` (warning): cast to 'fn_1_9A770_callback' (aka 'void (*)(void)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:3416` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:3416` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/background.c:3417` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:3417` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/background.c:3439` `ptr_int_cast` (warning): cast to 'fn_1_9AF80_Obj *' (aka 'struct fn_1_9AF80_Obj *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:3445` `ptr_int_cast` (warning): cast to 'fn_1_9AF80_Obj *' (aka 'struct fn_1_9AF80_Obj *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:3455` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:3483` `ptr_int_cast` (warning): cast to 'BurnerEntry *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/background.c:3510` `ptr_int_cast` (warning): cast to 'BurnerEntry *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 30 autres sites

### P-40627d · `src/rel/customize/_prolog.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×39
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/customize/_prolog.c:453` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/customize/_prolog.c:470` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/customize/_prolog.c:472` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/_prolog.c:473` `ptr_int_cast` (warning): cast to 's32 *' (aka 'int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/_prolog.c:492` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/customize/_prolog.c:495` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/_prolog.c:535` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/_prolog.c:628` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/_prolog.c:630` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/_prolog.c:633` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/_prolog.c:1634` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/_prolog.c:3307` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 27 autres sites

### P-080bd3 · `src/rel/main_rel/car.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×36
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/car.c:5453` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:6109` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:6124` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:6277` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:6999` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:7001` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:7005` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:7154` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'int'
  - `src/rel/main_rel/car.c:7204` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:7217` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:7219` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/car.c:7220` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 24 autres sites

### P-91f309 · `src/rel/title/operation.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×36
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/title/operation.c:590` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:592` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:1417` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:1419` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:2891` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:2895` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:2897` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:2898` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:2899` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:2900` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:2901` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation.c:2902` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 24 autres sites

### P-846d20 · `src/rel/title/operation_c.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×36
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/title/operation_c.c:486` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:504` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:571` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:595` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:620` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:624` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:631` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:633` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:635` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:636` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:640` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/operation_c.c:642` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - … 24 autres sites

### P-a398ba · `src/rel/title/title.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×35
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/title/title.c:1121` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's16' (aka 'short')
  - `src/rel/title/title.c:8384` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's16' (aka 'short')
  - `src/rel/title/title.c:9767` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10111` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10113` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10115` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10116` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10118` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10120` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10122` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10126` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/title/title.c:10128` `ptr_int_cast` (warning): cast to 'struct fn_8_5C54_Sig_fn_1_F453C_fn_1_F453C_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 23 autres sites

### P-06ee2d · `src/rel/main_rel/phys.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×31
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/phys.c:1382` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:1616` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/main_rel/phys.c:1617` `ptr_int_cast` (warning): cast to 'Record24 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:1640` `ptr_int_cast` (warning): cast to 'Record38 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:1764` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:1781` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:2016` `ptr_int_cast` (warning): cast to 'void **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:2194` `ptr_int_cast` (warning): cast to smaller integer type 's32' (aka 'int') from 'LocalStruct *' (aka 'struct LocalStruct *')
  - `src/rel/main_rel/phys.c:2207` `ptr_int_cast` (warning): cast to 'Elem_3BE0 *' (aka 'struct Elem_3BE0 *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:2981` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:2983` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/phys.c:2987` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 19 autres sites

### P-8e4c84 · `src/rel/main_rel/archive.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×30
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/archive.c:535` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/archive.c:536` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/archive.c:540` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/archive.c:542` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/archive.c:553` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/archive.c:559` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/archive.c:563` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/archive.c:822` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/archive.c:891` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/archive.c:893` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/archive.c:895` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/main_rel/archive.c:964` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - … 18 autres sites

### P-c4ef42 · `src/rel/movie_module/sfx_cnv.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×30
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfx_cnv.c:471` `ptr_int_cast` (warning): cast to 'const MovieData *' (aka 'const struct MovieData *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfx_cnv.c:492` `ptr_int_cast` (warning): cast to 'MovieArg *' (aka 'struct MovieArg *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfx_cnv.c:492` `ptr_int_cast` (warning): cast to 'MovieModule *' (aka 'struct MovieModule *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfx_cnv.c:492` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfx_cnv.c:739` `ptr_int_cast` (warning): incompatible integer to pointer conversion passing 'u32' (aka 'unsigned int') to parameter of type 'struct fn_12_F70_Arg0 *'
  - `src/rel/movie_module/sfx_cnv.c:739` `ptr_int_cast` (warning): incompatible integer to pointer conversion passing 'u32' (aka 'unsigned int') to parameter of type 'struct fn_12_F70_Arg1 *'
  - `src/rel/movie_module/sfx_cnv.c:739` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'void *' to parameter of type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfx_cnv.c:751` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfx_cnv.c:753` `ptr_int_cast` (warning): incompatible integer to pointer conversion passing 'u32' (aka 'unsigned int') to parameter of type 'struct fn_12_F70_Arg0 *'
  - `src/rel/movie_module/sfx_cnv.c:753` `ptr_int_cast` (warning): incompatible integer to pointer conversion passing 'u32' (aka 'unsigned int') to parameter of type 'struct fn_12_F70_Arg1 *'
  - `src/rel/movie_module/sfx_cnv.c:753` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'void *' to parameter of type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfx_cnv.c:756` `ptr_int_cast` (warning): incompatible integer to pointer conversion passing 'u32' (aka 'unsigned int') to parameter of type 'struct fn_12_F70_Arg0 *'
  - … 18 autres sites

### P-9b3ce6 · `src/dol/os/OSLink.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×27
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/os/OSLink.c:36` `ptr_int_cast` (warning): cast to 'OSImportInfo *' (aka 'struct OSImportInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:37` `ptr_int_cast` (warning): cast to 'OSImportInfo *' (aka 'struct OSImportInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:45` `ptr_int_cast` (warning): cast to 'OSRel *' (aka 'struct OSRel *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:49` `ptr_int_cast` (warning): cast to 'OSSectionInfo *' (aka 'struct OSSectionInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:100` `ptr_int_cast` (warning): cast to 'OSSectionInfo *' (aka 'struct OSSectionInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:101` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:155` `ptr_int_cast` (warning): cast to 'OSSectionInfo *' (aka 'struct OSSectionInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:163` `ptr_int_cast` (warning): cast to 'OSImportInfo *' (aka 'struct OSImportInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:164` `ptr_int_cast` (warning): cast to 'OSImportInfo *' (aka 'struct OSImportInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:169` `ptr_int_cast` (warning): cast to 'OSSectionInfo *' (aka 'struct OSSectionInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:176` `ptr_int_cast` (warning): cast to 'OSSectionInfo *' (aka 'struct OSSectionInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSLink.c:183` `ptr_int_cast` (warning): cast to 'OSSectionInfo *' (aka 'struct OSSectionInfo *') from smaller integer type 'u32' (aka 'unsigned int')
  - … 15 autres sites

### P-a5fb3d · `src/rel/main_rel/rob.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×26
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/rob.c:6202` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8334` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8334` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8342` `ptr_int_cast` (warning): cast to 'Sig_fn_1_41418_Fn41418Data *' (aka 'struct Sig_fn_1_41418_Fn41418Data *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8342` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8350` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8354` `ptr_int_cast` (warning): cast to 'Sig_fn_1_41418_Fn41418Data *' (aka 'struct Sig_fn_1_41418_Fn41418Data *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8355` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8372` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8373` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8536` `ptr_int_cast` (warning): cast to 'u16 *' (aka 'unsigned short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/rob.c:8538` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 14 autres sites

### P-4c2bdd · `src/rel/profile/profile.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×20, `other` ×6
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/profile/profile.c:2768` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/profile/profile.c:2770` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/profile/profile.c:3030` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/profile/profile.c:3092` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/profile/profile.c:19925` `other`: initializer element is not a compile-time constant
  - `src/rel/profile/profile.c:19939` `other`: initializer element is not a compile-time constant
  - `src/rel/profile/profile.c:20101` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/profile/profile.c:36912` `other`: initializer element is not a compile-time constant
  - `src/rel/profile/profile.c:36922` `other`: initializer element is not a compile-time constant
  - `src/rel/profile/profile.c:37058` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/profile/profile.c:37254` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/profile/profile.c:37294` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 14 autres sites

### P-6cbfde · `src/rel/customize/toolkit_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×25
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/customize/toolkit_b.c:2006` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'Light1E5C0 *' (aka 'struct Light1E5C0 *')
  - `src/rel/customize/toolkit_b.c:2242` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2248` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2254` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2260` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2312` `ptr_int_cast` (warning): cast to 'Sig_fn_1_55210_Fn55210Arg *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2312` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2319` `ptr_int_cast` (warning): cast to 'Sig_fn_1_553C4_Fn1_553C4Input *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2319` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2492` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'struct fn_3_1F958_lbl_1_data_1E5C0 *'
  - `src/rel/customize/toolkit_b.c:2499` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit_b.c:2721` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'Fn3_1FF7C_Camera *'
  - … 13 autres sites

### P-024381 · `src/rel/main_rel/screen_effect_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×24, `other` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/main_rel/screen_effect_b.c:945` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:956` `ptr_int_cast` (warning): cast to 'EffectManager *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:978` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:981` `ptr_int_cast` (warning): cast to 'fn_1_78EBC_Rec_D4 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:1014` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:1019` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:1052` `ptr_int_cast` (warning): cast to 'ScreenEffectTable *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:1181` `ptr_int_cast` (warning): cast to 'const Sig_fn_80036070_Fn80036070Data *' (aka 'const struct Sig_fn_80036070_Fn80036070Data *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:1195` `ptr_int_cast` (warning): cast to 'const Sig_fn_80036070_Fn80036070Data *' (aka 'const struct Sig_fn_80036070_Fn80036070Data *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:1321` `ptr_int_cast` (warning): cast to 'ScreenEffectSource *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:1463` `ptr_int_cast` (warning): cast to 's8 *' (aka 'signed char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect_b.c:1961` `ptr_int_cast` (warning): cast to 'Obj_1_bss_3BE4 *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 13 autres sites

### P-b5c559 · `src/rel/main_rel/bg_for.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×23
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bg_for.c:440` `ptr_int_cast` (warning): cast to 'void **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:469` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:471` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:562` `ptr_int_cast` (warning): cast to 'DDModels *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:586` `ptr_int_cast` (warning): cast to 'DDModels *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:623` `ptr_int_cast` (warning): cast to 'DDModels *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:632` `ptr_int_cast` (warning): cast to 'DDModels *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:641` `ptr_int_cast` (warning): cast to 'DDModels *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:743` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:753` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:759` `ptr_int_cast` (warning): cast to 'f32 *' (aka 'float *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_for.c:759` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - … 11 autres sites

### P-71248f · `src/rel/main_rel/coli.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×23
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/coli.c:5011` `ptr_int_cast` (warning): cast to 'fn_1_16BA0_Seg *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5146` `ptr_int_cast` (warning): cast to 'StcoliSegment *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5357` `ptr_int_cast` (warning): cast to 'ColiEntry *' (aka 'struct ColiEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5469` `ptr_int_cast` (warning): cast to 'fn_1_17920_Slot *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5581` `ptr_int_cast` (warning): cast to 'Fn17B5C_Slot *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5582` `ptr_int_cast` (warning): cast to 'Fn17B5C_Slot *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5586` `ptr_int_cast` (warning): cast to 'f32 *' (aka 'float *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5600` `ptr_int_cast` (warning): cast to 'Fn17B5C_Slot *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5806` `ptr_int_cast` (warning): cast to 'fn_1_17FCC_StcoliEntry *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5812` `ptr_int_cast` (warning): cast to 'fn_1_17FCC_StcoliEntry *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5863` `ptr_int_cast` (warning): cast to 'Entry_180F4 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli.c:5875` `ptr_int_cast` (warning): cast to 'Entry_180F4 *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 11 autres sites

### P-c92f79 · `src/rel/main_rel/live_camera.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×22
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/live_camera.c:1017` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1023` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1030` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1037` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1107` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1111` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1115` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1119` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1452` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/live_camera.c:1480` `ptr_int_cast` (warning): cast to smaller integer type 'u8' (aka 'unsigned char') from 'void *'
  - `src/rel/main_rel/live_camera.c:1692` `ptr_int_cast` (warning): cast to smaller integer type 'u8' (aka 'unsigned char') from 'void *'
  - `src/rel/main_rel/live_camera.c:1698` `ptr_int_cast` (warning): cast to smaller integer type 'u8' (aka 'unsigned char') from 'void *'
  - … 10 autres sites

### P-4bd4d3 · `src/dol/adx/adx_tsvr.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×19
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/adx_tsvr.c:205` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:206` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:213` `ptr_int_cast` (warning): cast to 'Fn1' (aka 'int (*)(unsigned int, int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:213` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:222` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:239` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:252` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:264` `ptr_int_cast` (warning): cast to 'Fn2' (aka 'int (*)(unsigned int, int, unsigned int, void *)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:264` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:266` `ptr_int_cast` (warning): cast to 'Fn3' (aka 'int (*)(unsigned int, int, void *)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:266` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_tsvr.c:272` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 7 autres sites

### P-9fd0e5 · `src/rel/main_rel/motasglist_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×19
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/motasglist_b.c:515` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:561` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:562` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:563` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:566` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:567` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:571` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:586` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:587` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:588` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:591` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/motasglist_b.c:592` `ptr_int_cast` (warning): cast to 'Fn14270CEntry *' (aka 'struct Fn14270CEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - … 7 autres sites

### P-f608fc · `src/rel/main_rel/sel_static_disp_c.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×16, `other` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/main_rel/sel_static_disp_c.c:2233` `ptr_int_cast` (warning): cast to smaller integer type 's16' (aka 'short') from 'void *'
  - `src/rel/main_rel/sel_static_disp_c.c:3251` `ptr_int_cast` (warning): cast to 'char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_c.c:3252` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_c.c:3446` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_c.c:3489` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's16' (aka 'short')
  - `src/rel/main_rel/sel_static_disp_c.c:3489` `ptr_int_cast` (warning): cast to smaller integer type 's16' (aka 'short') from 'void *'
  - `src/rel/main_rel/sel_static_disp_c.c:3514` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's16' (aka 'short')
  - `src/rel/main_rel/sel_static_disp_c.c:3514` `ptr_int_cast` (warning): cast to smaller integer type 's16' (aka 'short') from 'void *'
  - `src/rel/main_rel/sel_static_disp_c.c:4307` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_c.c:4310` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_c.c:4313` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_c.c:4359` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 7 autres sites

### P-6f30ff · `src/rel/main_rel/effect.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×18
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/effect.c:4768` `ptr_int_cast` (warning): cast to 'MgrObj *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect.c:5087` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect.c:6600` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's32' (aka 'int')
  - `src/rel/main_rel/effect.c:6808` `ptr_int_cast` (warning): cast to 'void **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect.c:6821` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect.c:6848` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect.c:7011` `ptr_int_cast` (warning): cast to 'fn_1_5F9B8_Assets *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect.c:7027` `ptr_int_cast` (warning): cast to 'fn_1_5F9B8_Assets *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect.c:7723` `ptr_int_cast` (warning): cast to 'const void *' from smaller integer type 'int'
  - `src/rel/main_rel/effect.c:8058` `ptr_int_cast` (warning): cast to 'EffectInner *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect.c:8562` `ptr_int_cast` (warning): cast to 'const void *' from smaller integer type 'int'
  - `src/rel/main_rel/effect.c:9482` `ptr_int_cast` (warning): cast to 'EffectRoot *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 6 autres sites

### P-32e80d · `src/rel/main_rel/memcard.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×17
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/memcard.c:4869` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/main_rel/memcard.c:5414` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u8' (aka 'unsigned char')
  - `src/rel/main_rel/memcard.c:5538` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u8' (aka 'unsigned char')
  - `src/rel/main_rel/memcard.c:8739` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/memcard.c:8744` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/memcard.c:9279` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/memcard.c:9280` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/memcard.c:9300` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/memcard.c:9301` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/memcard.c:9304` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/memcard.c:9473` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/memcard.c:10321` `ptr_int_cast` (warning): cast to 'fn_1_B4AC0_Fn1' (aka 'unsigned int (*)(unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - … 5 autres sites

### P-4dfbd2 · `src/rel/movie_module/mpv_dec.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×17
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mpv_dec.c:832` `ptr_int_cast` (warning): cast to 's16 *' (aka 'short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:834` `ptr_int_cast` (warning): cast to 's16 *' (aka 'short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:963` `ptr_int_cast` (warning): incompatible integer to pointer conversion passing 's32' (aka 'int') to parameter of type 'const SJCK *' (aka 'const struct SJCK *')
  - `src/rel/movie_module/mpv_dec.c:978` `ptr_int_cast` (warning): cast to 'fn_12_975C_Fn0' (aka 'unsigned int (*)(struct fn_12_975C_Arg1 *, unsigned int, unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:993` `ptr_int_cast` (warning): cast to 's16 *' (aka 'short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:994` `ptr_int_cast` (warning): cast to 's16 *' (aka 'short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:1010` `ptr_int_cast` (warning): cast to 'fn_12_975C_Fn1' (aka 'unsigned int (*)(unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:1015` `ptr_int_cast` (warning): cast to 's16 *' (aka 'short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:1044` `ptr_int_cast` (warning): cast to 'fn_12_975C_Fn1' (aka 'unsigned int (*)(unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:1045` `ptr_int_cast` (warning): cast to 'fn_12_975C_Fn1' (aka 'unsigned int (*)(unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:1046` `ptr_int_cast` (warning): cast to 'fn_12_975C_Fn1' (aka 'unsigned int (*)(unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_dec.c:1060` `ptr_int_cast` (warning): cast to 'fn_12_975C_Fn0' (aka 'unsigned int (*)(struct fn_12_975C_Arg1 *, unsigned int, unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - … 5 autres sites

### P-55b446 · `src/rel/customize/emb_memcard.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×16
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/customize/emb_memcard.c:403` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:1630` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:1990` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:1992` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:1994` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:1996` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:1999` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:2003` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:2005` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:2014` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:2016` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_memcard.c:2018` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 4 autres sites

### P-25b511 · `src/rel/main_rel/effect_car.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×15
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/effect_car.c:2384` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:2439` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:2642` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:3100` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:3575` `ptr_int_cast` (warning): cast to 'Tgt_T *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:4436` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:5504` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:5505` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:5506` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:5507` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:5508` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/effect_car.c:5734` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - … 3 autres sites

### P-7a2975 · `src/rel/main_rel/bg_cas_c.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×14
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bg_cas_c.c:545` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:546` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:549` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:550` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:555` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:568` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:572` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:577` `ptr_int_cast` (warning): cast to 'f32 *' (aka 'float *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:577` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:578` `ptr_int_cast` (warning): cast to 'f32 *' (aka 'float *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:578` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_c.c:937` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 2 autres sites

### P-dcd649 · `src/rel/movie_module/mwsfdset.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×14
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mwsfdset.c:169` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:391` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:422` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:466` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:471` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:477` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:479` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:557` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:582` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:746` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdset.c:846` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'Fn12_39A68_Result *' (aka 'struct Fn12_39A68_Result *') to parameter of type 'uptr' (aka 'unsigned long')
  - `src/rel/movie_module/mwsfdset.c:846` `ptr_int_cast` (warning): incompatible pointer to integer conversion passing 'void *' to parameter of type 'uptr' (aka 'unsigned long')
  - … 2 autres sites

### P-a53c7b · `src/rel/sel/sel.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×13
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/sel/sel.c:2758` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel.c:2796` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel.c:3252` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel.c:4804` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u8' (aka 'unsigned char')
  - `src/rel/sel/sel.c:5144` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel.c:5151` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's32' (aka 'int')
  - `src/rel/sel/sel.c:5168` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's16' (aka 'short')
  - `src/rel/sel/sel.c:6562` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel.c:7582` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's16' (aka 'short')
  - `src/rel/sel/sel.c:8067` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel.c:8418` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel.c:8426` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - … 1 autres sites

### P-ce8b02 · `src/rel/main_rel/accessory.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×11
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/accessory.c:5069` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:10793` `ptr_int_cast` (warning): cast to 'struct fn_1_11677C_Part *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:11043` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'char *'
  - `src/rel/main_rel/accessory.c:11811` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:11816` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:11818` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:11823` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:11825` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:11830` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:11841` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory.c:11846` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-70ab08 · `src/rel/movie_module/sfd_mps.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×11
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_mps.c:476` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_mps.c:477` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_mps.c:572` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_mps.c:666` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's32' (aka 'int')
  - `src/rel/movie_module/sfd_mps.c:697` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's32' (aka 'int')
  - `src/rel/movie_module/sfd_mps.c:1128` `ptr_int_cast` (warning): cast to 'const void *' from smaller integer type 'int'
  - `src/rel/movie_module/sfd_mps.c:1130` `ptr_int_cast` (warning): cast to 'const void *' from smaller integer type 'int'
  - `src/rel/movie_module/sfd_mps.c:1131` `ptr_int_cast` (warning): cast to 'const void *' from smaller integer type 'int'
  - `src/rel/movie_module/sfd_mps.c:1142` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_mps.c:1348` `ptr_int_cast` (warning): cast to 'const u8 *' (aka 'const unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_mps.c:1392` `ptr_int_cast` (warning): cast to 'const u8 *' (aka 'const unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-62fbb8 · `src/rel/movie_module/sfd_ply.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×11
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_ply.c:571` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_ply.c:583` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_ply.c:588` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_ply.c:594` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_ply.c:599` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_ply.c:603` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_ply.c:606` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_ply.c:621` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_ply.c:647` `ptr_int_cast` (warning): cast to 'fn_12_2B9F8_MovieCallback' (aka 'void (*)(struct fn_12_2B9F8_MovieModule *, void *, struct MovieState *)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_ply.c:663` `ptr_int_cast` (warning): cast to 'fn_12_2BA6C_MovieCallback' (aka 'void (*)(struct fn_12_2BA6C_MovieModule *, void *, int *)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_ply.c:794` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's32' (aka 'int')

### P-ca72f3 · `src/dol/gx/GXFifo.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×9
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/gx/GXFifo.c:136` `ptr_int_cast` (warning): cast to smaller integer type 'u16' (aka 'unsigned short') from 'void *'
  - `src/dol/gx/GXFifo.c:137` `ptr_int_cast` (warning): cast to smaller integer type 'u16' (aka 'unsigned short') from 'void *'
  - `src/dol/gx/GXFifo.c:139` `ptr_int_cast` (warning): cast to smaller integer type 'u16' (aka 'unsigned short') from 'void *'
  - `src/dol/gx/GXFifo.c:140` `ptr_int_cast` (warning): cast to smaller integer type 'u16' (aka 'unsigned short') from 'void *'
  - `src/dol/gx/GXFifo.c:174` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'unsigned int'
  - `src/dol/gx/GXFifo.c:175` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'unsigned int'
  - `src/dol/gx/GXFifo.c:176` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'unsigned int'
  - `src/dol/gx/GXFifo.c:209` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'unsigned int'
  - `src/dol/gx/GXFifo.c:215` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'unsigned int'

### P-a3e998 · `src/dol/runtime/alloc.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×9
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/runtime/alloc.c:588` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/runtime/alloc.c:589` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/runtime/alloc.c:591` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/runtime/alloc.c:609` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/runtime/alloc.c:612` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/runtime/alloc.c:613` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/runtime/alloc.c:638` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/runtime/alloc.c:647` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/runtime/alloc.c:648` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-7fe77a · `src/rel/main_rel/sel_static_disp_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×9
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/sel_static_disp_b.c:1974` `ptr_int_cast` (warning): cast to 'char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_b.c:1983` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u8' (aka 'unsigned char')
  - `src/rel/main_rel/sel_static_disp_b.c:3091` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_b.c:3110` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_b.c:3219` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_b.c:3234` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_b.c:3717` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u8' (aka 'unsigned char')
  - `src/rel/main_rel/sel_static_disp_b.c:3911` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/sel_static_disp_b.c:3914` `ptr_int_cast` (warning): cast to 'Obj_1_bss_4B9CC *' from smaller integer type 'u32' (aka 'unsigned int')

### P-142b73 · `src/dol/adx/adx_dcd5.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×8
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/adx_dcd5.c:64` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'short **'
  - `src/dol/adx/adx_dcd5.c:65` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'short *'
  - `src/dol/adx/adx_dcd5.c:66` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'short *'
  - `src/dol/adx/adx_dcd5.c:159` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'short **'
  - `src/dol/adx/adx_dcd5.c:160` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'short *'
  - `src/dol/adx/adx_dcd5.c:161` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'short *'
  - `src/dol/adx/adx_dcd5.c:225` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'short *'
  - `src/dol/adx/adx_dcd5.c:377` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'short *'

### P-a6cdde · `src/dol/ar/ar.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×8
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/ar/ar.c:192` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/ar/ar.c:193` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/ar/ar.c:194` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/ar/ar.c:195` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/ar/ar.c:196` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/ar/ar.c:197` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/ar/ar.c:198` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/ar/ar.c:199` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-ecd154 · `src/dol/os/OSArena.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×8
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/os/OSArena.c:30` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSArena.c:30` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/dol/os/OSArena.c:32` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSArena.c:32` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/dol/os/OSArena.c:42` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSArena.c:42` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')
  - `src/dol/os/OSArena.c:44` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/os/OSArena.c:44` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u8 *' (aka 'unsigned char *')

### P-d00b54 · `src/rel/customize/emblem.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×8
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/customize/emblem.c:228` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emblem.c:508` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emblem.c:510` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emblem.c:544` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emblem.c:546` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emblem.c:596` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emblem.c:597` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emblem.c:601` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-b28723 · `src/rel/customize/toolkit.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×8
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/customize/toolkit.c:219` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/rel/customize/toolkit.c:676` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit.c:729` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit.c:998` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit.c:1327` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit.c:1524` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit.c:1527` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/toolkit.c:1579` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-250bcf · `src/rel/main_rel/driver.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×8
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/driver.c:818` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/driver.c:890` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/driver.c:1021` `ptr_int_cast` (warning): cast to 'FnA7E60Object *' (aka 'struct FnA7E60Object *') from smaller integer type 's32' (aka 'int')
  - `src/rel/main_rel/driver.c:1043` `ptr_int_cast` (warning): cast to 'struct fn_1_A79D8_Obj *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/driver.c:1059` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/driver.c:1062` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/driver.c:2068` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'int'
  - `src/rel/main_rel/driver.c:2412` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'u32 *' (aka 'unsigned int *')

### P-7e4a88 · `src/rel/main_rel/screen_effect.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×8
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/screen_effect.c:1875` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect.c:1878` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect.c:2268` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect.c:2269` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect.c:2272` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect.c:2284` `ptr_int_cast` (warning): cast to 'Sig_GXInitTexObj_GXTexObj *' (aka 'struct Sig_GXInitTexObj__GXTexObj *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect.c:2284` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/screen_effect.c:2285` `ptr_int_cast` (warning): cast to 'Sig_GXInitTexObjLOD_GXTexObj *' (aka 'struct Sig_GXInitTexObjLOD__GXTexObj *') from smaller integer type 'u32' (aka 'unsigned int')

### P-d1584b · `src/rel/movie_module/mpv_cdec.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×8
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mpv_cdec.c:575` `ptr_int_cast` (warning): cast to 'f64 *' (aka 'double *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_cdec.c:606` `ptr_int_cast` (warning): cast to 'f64 *' (aka 'double *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_cdec.c:639` `ptr_int_cast` (warning): cast to 'f64 *' (aka 'double *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_cdec.c:672` `ptr_int_cast` (warning): cast to 'f64 *' (aka 'double *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_cdec.c:704` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_cdec.c:741` `ptr_int_cast` (warning): cast to 'f64 *' (aka 'double *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_cdec.c:778` `ptr_int_cast` (warning): cast to 'f64 *' (aka 'double *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_cdec.c:778` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-9acfcf · `src/dol/av/avsystem.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×7
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/av/avsystem.c:241` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/av/avsystem.c:248` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/av/avsystem.c:349` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/av/avsystem.c:354` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/av/avsystem.c:627` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/av/avsystem.c:628` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/av/avsystem.c:629` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-6c832c · `src/dol/os/heap.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×7
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/os/heap.c:117` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/dol/os/heap.c:172` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'Cell *' (aka 'struct Cell *')
  - `src/dol/os/heap.c:172` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/dol/os/heap.c:173` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'Cell *' (aka 'struct Cell *')
  - `src/dol/os/heap.c:185` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'Cell *' (aka 'struct Cell *')
  - `src/dol/os/heap.c:185` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'void *'
  - `src/dol/os/heap.c:186` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'Cell *' (aka 'struct Cell *')

### P-34538c · `src/rel/main_rel/bg_cas_d.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×6, `other` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/main_rel/bg_cas_d.c:419` `ptr_int_cast` (warning): cast to 'FE7D8_Spawn *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_d.c:1018` `ptr_int_cast` (warning): cast to 'u8 **' (aka 'unsigned char **') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_d.c:1097` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_d.c:1255` `ptr_int_cast` (warning): cast to 'Vec3 *' (aka 'struct Vec3 *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_d.c:1842` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_d.c:1879` `other`: initializer element is not a compile-time constant
  - `src/rel/main_rel/bg_cas_d.c:1922` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-1eef47 · `src/rel/customize/emb_paste_editor.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4, `other` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/customize/emb_paste_editor.c:1508` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_paste_editor.c:2017` `other`: initializer element is not a compile-time constant
  - `src/rel/customize/emb_paste_editor.c:2019` `other`: initializer element is not a compile-time constant
  - `src/rel/customize/emb_paste_editor.c:2192` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_paste_editor.c:2193` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/emb_paste_editor.c:2370` `ptr_int_cast` (warning): cast to 'void (*)(void)' from smaller integer type 'u32' (aka 'unsigned int')

### P-33aade · `src/rel/main_rel/_prolog_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×6
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/_prolog_b.c:387` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/_prolog_b.c:1908` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/_prolog_b.c:2043` `ptr_int_cast` (warning): cast to 'fn_1_41A8_Manager *' (aka 'struct fn_1_41A8_Manager *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/_prolog_b.c:2264` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/_prolog_b.c:2266` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/_prolog_b.c:2288` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-f610d2 · `src/rel/main_rel/enemy_ctrl_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×6
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/enemy_ctrl_b.c:1648` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/main_rel/enemy_ctrl_b.c:2434` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'int'
  - `src/rel/main_rel/enemy_ctrl_b.c:2434` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/main_rel/enemy_ctrl_b.c:3290` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'int'
  - `src/rel/main_rel/enemy_ctrl_b.c:3309` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/main_rel/enemy_ctrl_b.c:3320` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'

### P-8c2dcf · `src/rel/movie_module/sfd_aoap.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×6
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_aoap.c:68` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_aoap.c:79` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_aoap.c:88` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_aoap.c:147` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'int'
  - `src/rel/movie_module/sfd_aoap.c:151` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'int'
  - `src/rel/movie_module/sfd_aoap.c:273` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'

### P-f89d3d · `src/rel/movie_module/sfd_buf.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×6
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_buf.c:930` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_buf.c:2071` `ptr_int_cast` (warning): cast to 'unsigned char *' from smaller integer type 'unsigned int'
  - `src/rel/movie_module/sfd_buf.c:2086` `ptr_int_cast` (warning): cast to 'unsigned char *' from smaller integer type 'unsigned int'
  - `src/rel/movie_module/sfd_buf.c:2113` `ptr_int_cast` (warning): cast to 'unsigned char *' from smaller integer type 'unsigned int'
  - `src/rel/movie_module/sfd_buf.c:2138` `ptr_int_cast` (warning): cast to 'unsigned char *' from smaller integer type 'unsigned int'
  - `src/rel/movie_module/sfd_buf.c:2162` `ptr_int_cast` (warning): cast to smaller integer type 'unsigned int' from 'unsigned char *'

### P-178c16 · `src/rel/movie_module/sfd_mpv.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×6
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_mpv.c:1213` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'fn_12_270AC_MovieObject *' (aka 'struct fn_12_270AC_MovieObject *')
  - `src/rel/movie_module/sfd_mpv.c:1274` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_mpv.c:1280` `ptr_int_cast` (warning): cast to 'struct Sig_fn_12_2AAD4_fn_12_2AAD4_Arg0 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_mpv.c:1300` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_mpv.c:1306` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_mpv.c:1323` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-8c7df9 · `src/dol/adx/ax_rna.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×5
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/ax_rna.c:683` `ptr_int_cast` (warning): cast to 'fn_8005B010_Fn0' (aka 'unsigned int (*)(unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/ax_rna.c:683` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/ax_rna.c:702` `ptr_int_cast` (warning): cast to 'fn_8005B068_Fn0' (aka 'unsigned int (*)(unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/ax_rna.c:702` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/ax_rna.c:1265` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-cbc69f · `src/dol/adx/cri_cvfs.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×5
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/cri_cvfs.c:528` `ptr_int_cast` (warning): cast to 'fn_800546A0_Fn1' (aka 'unsigned int (*)(unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/cri_cvfs.c:558` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/cri_cvfs.c:559` `ptr_int_cast` (warning): cast to 'fn_800547C8_Fn1' (aka 'unsigned int (*)(unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/cri_cvfs.c:559` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/cri_cvfs.c:576` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'int'

### P-ed9fc8 · `src/dol/adx/sj_rbf.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×5
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/sj_rbf.c:196` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'char *'
  - `src/dol/adx/sj_rbf.c:203` `ptr_int_cast` (warning): cast to 'char *' from smaller integer type 'int'
  - `src/dol/adx/sj_rbf.c:203` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'char *'
  - `src/dol/adx/sj_rbf.c:204` `ptr_int_cast` (warning): cast to 'char *' from smaller integer type 'int'
  - `src/dol/adx/sj_rbf.c:204` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'char *'

### P-317344 · `src/rel/customize/customize.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3, `other` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/customize/customize.c:382` `other`: initializer element is not a compile-time constant
  - `src/rel/customize/customize.c:528` `other`: initializer element is not a compile-time constant
  - `src/rel/customize/customize.c:1135` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/customize.c:1141` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/customize.c:1176` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-3515df · `src/rel/main_rel/accessory_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×5
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/accessory_b.c:4666` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u8' (aka 'unsigned char')
  - `src/rel/main_rel/accessory_b.c:4671` `ptr_int_cast` (warning): cast to 'void **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory_b.c:4677` `ptr_int_cast` (warning): cast to 'void **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory_b.c:4759` `ptr_int_cast` (warning): cast to 'struct fn_1_129D9C_chain *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/accessory_b.c:4766` `ptr_int_cast` (warning): cast to 'struct fn_1_129D9C_chain *' from smaller integer type 'u32' (aka 'unsigned int')

### P-39a2c2 · `src/rel/main_rel/burner.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×5
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/burner.c:1091` `ptr_int_cast` (warning): cast to 'fn_1_98F28_Emitter **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/burner.c:1122` `ptr_int_cast` (warning): cast to 'fn_1_98F28_Emitter **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/burner.c:1157` `ptr_int_cast` (warning): cast to 'fn_1_98F28_Emitter **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/burner.c:1227` `ptr_int_cast` (warning): cast to 'fn_1_98F28_Emitter **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/burner.c:1305` `ptr_int_cast` (warning): cast to 'fn_1_98F28_Emitter **' from smaller integer type 'u32' (aka 'unsigned int')

### P-ae9cd6 · `src/rel/main_rel/get_line.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×5
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/get_line.c:218` `ptr_int_cast` (warning): cast to 's8 *' (aka 'signed char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/get_line.c:219` `ptr_int_cast` (warning): cast to 's8 *' (aka 'signed char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/get_line.c:230` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/get_line.c:234` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/get_line.c:239` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-3c9c21 · `src/rel/main_rel/som.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×5
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/som.c:232` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/som.c:234` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/som.c:252` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/som.c:254` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/som.c:261` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-43c9ec · `src/rel/main_rel/spline.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3, `other` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/main_rel/spline.c:433` `ptr_int_cast` (warning): cast to 'NodeContainer *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/spline.c:864` `ptr_int_cast` (warning): cast to smaller integer type 'u32' (aka 'unsigned int') from 'Transform *' (aka 'struct Transform *')
  - `src/rel/main_rel/spline.c:2791` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/spline.c:2914` `other`: initializer element is not a compile-time constant
  - `src/rel/main_rel/spline.c:2924` `other`: initializer element is not a compile-time constant

### P-b5140f · `src/rel/movie_module/mwsfdsl.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×5
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mwsfdsl.c:383` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdsl.c:390` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdsl.c:401` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdsl.c:408` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mwsfdsl.c:559` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-b86c21 · `src/dol/gx/GXInit.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/gx/GXInit.c:97` `ptr_int_cast` (warning): cast to 'volatile u16 *' (aka 'volatile unsigned short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/gx/GXInit.c:98` `ptr_int_cast` (warning): cast to 'volatile u16 *' (aka 'volatile unsigned short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/gx/GXInit.c:112` `ptr_int_cast` (warning): cast to 'volatile u16 *' (aka 'volatile unsigned short *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/gx/GXInit.c:113` `ptr_int_cast` (warning): cast to 'volatile u16 *' (aka 'volatile unsigned short *') from smaller integer type 'u32' (aka 'unsigned int')

### P-5115f3 · `src/dol/runtime/mem.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/runtime/mem.c:19` `ptr_int_cast` (warning): cast to smaller integer type 'unsigned int' from 'const void *'
  - `src/dol/runtime/mem.c:19` `ptr_int_cast` (warning): cast to smaller integer type 'unsigned int' from 'void *'
  - `src/dol/runtime/mem.c:21` `ptr_int_cast` (warning): cast to smaller integer type 'unsigned int' from 'const void *'
  - `src/dol/runtime/mem.c:21` `ptr_int_cast` (warning): cast to smaller integer type 'unsigned int' from 'void *'

### P-3f1fbf · `src/rel/customize/editor.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/customize/editor.c:147` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/editor.c:148` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/editor.c:149` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/customize/editor.c:150` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-96ceea · `src/rel/main_rel/coli_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/coli_b.c:4771` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli_b.c:4772` `ptr_int_cast` (warning): cast to 'Sig_fn_1_23640_Fn_1_23640 *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/coli_b.c:8193` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/main_rel/coli_b.c:8197` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'int'

### P-8aa534 · `src/rel/main_rel/enemy_ctrl_c.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/enemy_ctrl_c.c:1551` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/enemy_ctrl_c.c:1553` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 's32' (aka 'int')
  - `src/rel/main_rel/enemy_ctrl_c.c:1593` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/enemy_ctrl_c.c:1595` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 's32' (aka 'int')

### P-53c310 · `src/rel/main_rel/font.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/font.c:755` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's32' (aka 'int')
  - `src/rel/main_rel/font.c:755` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u16' (aka 'unsigned short')
  - `src/rel/main_rel/font.c:760` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/font.c:767` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-c2e1c3 · `src/rel/movie_module/mps_lib.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mps_lib.c:63` `ptr_int_cast` (warning): cast to 'fn_12_6A90_MovieError *' (aka 'struct fn_12_6A90_MovieError *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mps_lib.c:169` `ptr_int_cast` (warning): cast to 'MovieModule *' (aka 'struct MovieModule *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mps_lib.c:277` `ptr_int_cast` (warning): cast to 'fn_12_6CA8_MovieError *' (aka 'struct fn_12_6CA8_MovieError *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mps_lib.c:289` `ptr_int_cast` (warning): cast to 'fn_12_6CA8_MovieError *' (aka 'struct fn_12_6CA8_MovieError *') from smaller integer type 'u32' (aka 'unsigned int')

### P-cb149f · `src/rel/movie_module/mpv_lib.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mpv_lib.c:232` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_lib.c:277` `ptr_int_cast` (warning): cast to 'MovieObject *' (aka 'struct MovieObject *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_lib.c:297` `ptr_int_cast` (warning): cast to 'MovieSlot *' (aka 'struct MovieSlot *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_lib.c:367` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-00e4f4 · `src/rel/movie_module/mwsfdfrm.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mwsfdfrm.c:228` `ptr_int_cast` (warning): cast to 'Sig_fn_12_2B25C_MovieModule *' (aka 'struct Sig_fn_12_2B25C_MovieModule *') from smaller integer type 'int'
  - `src/rel/movie_module/mwsfdfrm.c:228` `ptr_int_cast` (warning): cast to 'struct fn_12_33C78_Movie *' from smaller integer type 's32' (aka 'int')
  - `src/rel/movie_module/mwsfdfrm.c:483` `ptr_int_cast` (warning): cast to 'Sig_fn_12_2B25C_MovieModule *' (aka 'struct Sig_fn_12_2B25C_MovieModule *') from smaller integer type 'int'
  - `src/rel/movie_module/mwsfdfrm.c:538` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-8263ca · `src/rel/movie_module/sfd_adxt.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_adxt.c:918` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_adxt.c:921` `ptr_int_cast` (warning): cast to 'fn_12_208C4_Movie *' (aka 'struct fn_12_208C4_Movie *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_adxt.c:1251` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'int'
  - `src/rel/movie_module/sfd_adxt.c:1552` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')

### P-3cd004 · `src/rel/sel/sel_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×4
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/sel/sel_b.c:6415` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel_b.c:6432` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel_b.c:6829` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/sel/sel_b.c:10285` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')

### P-057f97 · `src/dol/OS.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/OS.c:302` `ptr_int_cast` (warning): cast to 'BI2Debug *' (aka 'struct BI2Debug *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/OS.c:309` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u8' (aka 'unsigned char')
  - `src/dol/OS.c:441` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-a79105 · `src/dol/adx/adx_fs.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/adx_fs.c:99` `ptr_int_cast` (warning): cast to 'AdxfPartitionEntry *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_fs.c:102` `ptr_int_cast` (warning): cast to 'AdxfPartitionEntry *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_fs.c:116` `ptr_int_cast` (warning): cast to 'AdxfPartitionEntry *' from smaller integer type 'u32' (aka 'unsigned int')

### P-971d07 · `src/dol/perf/perf.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/perf/perf.c:271` `ptr_int_cast` (warning): cast to 'PerfFrame *' (aka 'struct PerfFrame *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/perf/perf.c:273` `ptr_int_cast` (warning): cast to 'PerfEntry *' (aka 'struct PerfEntry *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/perf/perf.c:276` `ptr_int_cast` (warning): cast to 'PerfEvent *' (aka 'struct PerfEvent *') from smaller integer type 'u32' (aka 'unsigned int')

### P-50b1f7 · `src/dol/trk/targimpl.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/trk/targimpl.c:557` `ptr_int_cast` (warning): cast to 's32 *' (aka 'int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/trk/targimpl.c:563` `ptr_int_cast` (warning): cast to 's32 *' (aka 'int *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/trk/targimpl.c:565` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-ddc78e · `src/rel/main_rel/bg_cas_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bg_cas_b.c:169` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_b.c:471` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas_b.c:487` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-dc29c6 · `src/rel/main_rel/bg_san.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bg_san.c:537` `ptr_int_cast` (warning): cast to 'u32 **' (aka 'unsigned int **') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_san.c:1021` `ptr_int_cast` (warning): cast to 'void **' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_san.c:1759` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-d4fb1c · `src/rel/main_rel/bitmap.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bitmap.c:88` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bitmap.c:131` `ptr_int_cast` (warning): cast to 'Tex_1_47AD4_Entry *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bitmap.c:135` `ptr_int_cast` (warning): cast to 'GXTexObj *' from smaller integer type 'u32' (aka 'unsigned int')

### P-9d46e8 · `src/rel/main_rel/custom_memcard.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/custom_memcard.c:345` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/custom_memcard.c:1366` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/custom_memcard.c:1389` `ptr_int_cast` (warning): cast to 'Obj_1_bss_4B9CC *' from smaller integer type 'u32' (aka 'unsigned int')

### P-1f9905 · `src/rel/main_rel/load.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2, `other` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/rel/main_rel/load.c:638` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/load.c:875` `other`: initializer element is not a compile-time constant
  - `src/rel/main_rel/load.c:1308` `ptr_int_cast` (warning): incompatible integer to pointer conversion assigning to 'u32 *' (aka 'unsigned int *') from 'u32' (aka 'unsigned int'); take the address with &

### P-79089b · `src/rel/movie_module/sfd_con.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_con.c:257` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_con.c:270` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_con.c:283` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-54178f · `src/rel/movie_module/sfd_lib.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×3
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_lib.c:118` `ptr_int_cast` (warning): cast to 'fn_12_249BC_MovieCallback' (aka 'void (*)(void *, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_lib.c:119` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfd_lib.c:189` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-6e9101 · `src/dol/adx/adx_sje.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/adx_sje.c:618` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/adx/adx_sje.c:783` `ptr_int_cast` (warning): cast to 'const void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-c27de2 · `src/dol/av/avdisp_tail.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/av/avdisp_tail.c:214` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/av/avdisp_tail.c:235` `ptr_int_cast` (warning): cast to 'Fn80078CDCData *' from smaller integer type 'u32' (aka 'unsigned int')

### P-2fbf7a · `src/dol/av/mathutil.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/av/mathutil.c:2418` `ptr_int_cast` (warning): cast to 'Vec3 *' (aka 'struct Vec3 *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/av/mathutil.c:2419` `ptr_int_cast` (warning): cast to 'Vec3 *' (aka 'struct Vec3 *') from smaller integer type 'u32' (aka 'unsigned int')

### P-b424cc · `src/dol/fn_800433A4.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/fn_800433A4.c:10` `ptr_int_cast` (warning): cast to 'fn_800433A4_Fn0' (aka 'unsigned int (*)(unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/fn_800433A4.c:41` `ptr_int_cast` (warning): cast to 'fn_800433F4_Fn0' (aka 'unsigned int (*)(unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')

### P-bca79a · `src/dol/runtime/mem_funcs.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/runtime/mem_funcs.c:165` `ptr_int_cast` (warning): cast to smaller integer type 'unsigned int' from 'unsigned char *'
  - `src/dol/runtime/mem_funcs.c:207` `ptr_int_cast` (warning): cast to smaller integer type 'unsigned int' from 'unsigned char *'

### P-ea2c68 · `src/dol/sasnd/sasnd_core.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/sasnd/sasnd_core.c:237` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/dol/sasnd/sasnd_core.c:403` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-0a942a · `src/dol/thp/THPDec_mcu.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/thp/THPDec_mcu.c:78` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'u8 *' (aka 'unsigned char *')
  - `src/dol/thp/THPDec_mcu.c:159` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-f211e2 · `src/rel/main_rel/bg_cas.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bg_cas.c:458` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/bg_cas.c:699` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-97381a · `src/rel/main_rel/camera_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/camera_b.c:1728` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 's16' (aka 'short')
  - `src/rel/main_rel/camera_b.c:1728` `ptr_int_cast` (warning): cast to smaller integer type 's16' (aka 'short') from 'void *'

### P-c7296a · `src/rel/main_rel/game.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/game.c:10051` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/game.c:13112` `ptr_int_cast` (warning): cast to 'u32 **' (aka 'unsigned int **') from smaller integer type 'u32' (aka 'unsigned int')

### P-5d5332 · `src/rel/main_rel/ranking.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/ranking.c:79` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/main_rel/ranking.c:86` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-d5232c · `src/rel/main_rel/ranking_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `other` ×1, `ptr_int_cast` ×1
- Correction proposée (`other`): erreur propre à AArch64 : à examiner
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/ranking_b.c:78` `other`: initializer element is not a compile-time constant
  - `src/rel/main_rel/ranking_b.c:84` `ptr_int_cast` (warning): cast to 'Obj_1_bss_8F574_At0 *' from smaller integer type 'u32' (aka 'unsigned int')

### P-4fc904 · `src/rel/movie_module/mpv_err.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mpv_err.c:63` `ptr_int_cast` (warning): cast to 'MovieCallback' (aka 'void (*)(void *)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_err.c:63` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-ca7581 · `src/rel/movie_module/mpv_get.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mpv_get.c:70` `ptr_int_cast` (warning): cast to 'MovieObject *' (aka 'struct MovieObject *') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/mpv_get.c:70` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-529bef · `src/rel/movie_module/sfd_mem.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_mem.c:27` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'
  - `src/rel/movie_module/sfd_mem.c:53` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'

### P-b7aac7 · `src/rel/movie_module/sfx_lib.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×2
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfx_lib.c:55` `ptr_int_cast` (warning): cast to 'Fn12Callback' (aka 'void (*)(unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')
  - `src/rel/movie_module/sfx_lib.c:113` `ptr_int_cast` (warning): cast to 'Fn12Callback' (aka 'void (*)(unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')

### P-11c012 · `src/rel/title/_prolog.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `other` ×1, `ptr_int_cast` ×1
- Correction proposée (`other`): erreur propre à AArch64 : à examiner
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/title/_prolog.c:401` `other`: initializer element is not a compile-time constant
  - `src/rel/title/_prolog.c:581` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-dc78f2 · `src/dol/OSError.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/OSError.c:74` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-be3158 · `src/dol/adx/adx_sugc.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `other` ×1
- Correction proposée (`other`): erreur propre à AArch64 : à examiner

  - `src/dol/adx/adx_sugc.c:9` `other`: initializer element is not a compile-time constant

### P-176ea7 · `src/dol/adx/lsc_err.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/lsc_err.c:23` `ptr_int_cast` (warning): cast to 'void (*)(u32, char *)' (aka 'void (*)(unsigned int, char *)') from smaller integer type 'u32' (aka 'unsigned int')

### P-157702 · `src/dol/adx/sj_mem.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/adx/sj_mem.c:146` `ptr_int_cast` (warning): cast to 'fn_8005795C_Fn0' (aka 'unsigned int (*)(unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')

### P-ad70e4 · `src/dol/av/avdisp_mat.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/av/avdisp_mat.c:1269` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-f35a60 · `src/dol/ax/AXAlloc.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/ax/AXAlloc.c:184` `ptr_int_cast` (warning): cast to 'AXVPBNode *' (aka 'struct AXVPBNode *') from smaller integer type 'u32' (aka 'unsigned int')

### P-74157d · `src/dol/os/OSContext.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/os/OSContext.c:425` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-0737cb · `src/dol/runtime/strtold.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `negative_array` ×1
- Correction proposée (`negative_array`): une assertion de taille à la compilation échoue seulement en LP64 : même cause qu'un contrôle de layout

  - `src/dol/runtime/strtold.c:30` `negative_array`: 'LConvSizeCheck' declared as an array with a negative size

### P-21c3a5 · `src/dol/sasnd/sasnd_ctrl.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/dol/sasnd/sasnd_ctrl.c:610` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'int'

### P-b02690 · `src/rel/main_rel/background_c.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/background_c.c:214` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-5ce1d8 · `src/rel/main_rel/bg_lig.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bg_lig.c:104` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-28a966 · `src/rel/main_rel/bg_lig_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/bg_lig_b.c:334` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'u32' (aka 'unsigned int')

### P-90e022 · `src/rel/main_rel/cloth.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/cloth.c:581` `ptr_int_cast` (warning): cast to 'struct Slot8 *' from smaller integer type 'u32' (aka 'unsigned int')

### P-9ebde6 · `src/rel/main_rel/enemy_ctrl.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/enemy_ctrl.c:2195` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'struct FILE *'

### P-f5dc0d · `src/rel/main_rel/face.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/face.c:128` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')

### P-0a7ce0 · `src/rel/main_rel/game_b.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/game_b.c:156` `ptr_int_cast` (warning): cast to 'Obj_1_bss_38458_Target *' from smaller integer type 'u32' (aka 'unsigned int')

### P-6dc464 · `src/rel/main_rel/mdlload.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/mdlload.c:564` `ptr_int_cast` (warning): cast to 'MdlloadItem *' from smaller integer type 'u32' (aka 'unsigned int')

### P-4f576b · `src/rel/main_rel/ranking_d.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/ranking_d.c:596` `ptr_int_cast` (warning): cast to 'fn_1_15B544_RankingEntry *' from smaller integer type 'u32' (aka 'unsigned int')

### P-c84846 · `src/rel/main_rel/replay.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/replay.c:852` `ptr_int_cast` (warning): cast to 'u16 *' (aka 'unsigned short *') from smaller integer type 'u32' (aka 'unsigned int')

### P-1d67eb · `src/rel/main_rel/shadowmap.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/main_rel/shadowmap.c:166` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'

### P-71a34d · `src/rel/movie_module/fn_12_2A6FC.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/fn_12_2A6FC.c:152` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'MovieEntry *' (aka 'struct MovieEntry *')

### P-0bcf79 · `src/rel/movie_module/fn_12_A374.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/fn_12_A374.c:30` `ptr_int_cast` (warning): cast to 'u32 *' (aka 'unsigned int *') from smaller integer type 'int'

### P-708467 · `src/rel/movie_module/mpv_umc.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mpv_umc.c:658` `ptr_int_cast` (warning): cast to 'u8 *' (aka 'unsigned char *') from smaller integer type 'u32' (aka 'unsigned int')

### P-b4eb4c · `src/rel/movie_module/mwsfdlib.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mwsfdlib.c:88` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'SfdCallbackObject' (aka 'int')

### P-d73558 · `src/rel/movie_module/mwsfdsst.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/mwsfdsst.c:232` `ptr_int_cast` (warning): cast to 'MovieModule *' (aka 'struct MovieModule *') from smaller integer type 'u32' (aka 'unsigned int')

### P-8ffb79 · `src/rel/movie_module/sfd_pl2.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_pl2.c:64` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'const char *'

### P-3f043c · `src/rel/movie_module/sfd_tim.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_tim.c:645` `ptr_int_cast` (warning): cast to 'fn_12_2E374_Fn0' (aka 'unsigned int (*)(unsigned int, unsigned int, unsigned int, unsigned int)') from smaller integer type 'u32' (aka 'unsigned int')

### P-b484e1 · `src/rel/movie_module/sfd_trn.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_trn.c:530` `ptr_int_cast` (warning): cast to 'Sig_fn_12_24A88_MovieObject *' (aka 'struct Sig_fn_12_24A88_MovieObject *') from smaller integer type 'int'

### P-2289e2 · `src/rel/movie_module/sfd_vom.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfd_vom.c:84` `ptr_int_cast` (warning): cast to smaller integer type 'int' from 'void *'

### P-a82538 · `src/rel/movie_module/sfh_main.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sfh_main.c:142` `ptr_int_cast` (warning): cast to 'MovieEntry *' (aka 'struct MovieEntry *') from smaller integer type 'u32' (aka 'unsigned int')

### P-634137 · `src/rel/movie_module/sud_lib.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/movie_module/sud_lib.c:62` `ptr_int_cast` (warning): cast to 'const char *' from smaller integer type 'u32' (aka 'unsigned int')

### P-4d7eda · `src/rel/option/name_entry.c`

- HEAD de la décomp: `f7b3333` · Statut: ouverte
- Catégorie: `ptr_int_cast` ×1
- Correction proposée (`ptr_int_cast`): un entier porte une adresse : le retyper `uptr`/`sptr` (`tools/portable/ptrcast.py`, `ptrbases.py`, `ptrfields.py`, `ptrglobals.py` ou `ptrreturns.py` selon le site ; `i2p_census.py` indique lequel)

  - `src/rel/option/name_entry.c:1052` `ptr_int_cast` (warning): cast to 'void *' from smaller integer type 'u32' (aka 'unsigned int')
<!-- auto:end -->

## Corrigées (plus signalées par le probe)

<!-- fixed:begin -->

<!-- fixed:end -->
