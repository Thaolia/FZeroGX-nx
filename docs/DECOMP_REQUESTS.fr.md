> English version: [DECOMP_REQUESTS.md](DECOMP_REQUESTS.md)

# Demandes pour la décomp — sources à convertir dans `port/portable-types`

Transmission du port Switch vers [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp), branche `port/portable-types`. Le port ne modifie jamais la décomp : chaque changement listé ici se fait dans le dépôt de la décomp.

Chaque changement doit garder le build matching : `python3 configure.py --version GFZE01 && ninja` affiche `16 files OK`, et `tools/portable/mwcc_objs.py compare AVANT APRES` rapporte 0 objet différent (voir `docs/PORTABLE_TYPES.md` dans la décomp).

Généré par `python3 src/probe_build.py --requests` à partir du dernier probe. La liste automatique contient les erreurs AArch64 absentes du run PPC32, les warnings de cast pointeur/entier et les pointeurs dont la cible fait 64 bits d'un côté et 32 de l'autre (`ptr_width`) : ce que le modèle de données LP64 casse. Les entrées manuelles (bugs à l'exécution, endianness) vont entre les marqueurs `manual` et survivent à la régénération. Les sources que le port remplace (`PORT_REPLACED` dans `src/probe_build.py`, par exemple `src/dol/os/OSLink.c`) ne sont pas sondées.

## Résumé

- HEAD de la décomp : `ba799e318`
- fichiers concernés : 0, sites : 0
- Erreurs communes à PPC32 et AArch64 (dialecte CodeWarrior, TU collapse ; suivies par le travail R1 de la décomp, non listées ici) : 15

## Entrées manuelles

<!-- manual:begin -->
### M-001 · `include/dolphin/card.h:50`, `src/dol/card/CARDBios.c:543`

- HEAD de la décomp : `f7b3333` · Statut : **corrigée dans `29f94a5a2`** (`card.h`, `CARDBios.c` et les deux `extern` locaux renvoient `s32`)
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

- HEAD de la décomp : `d23526cd5` · Statut : **corrigée dans `4939c80ae`** (plus aucune erreur propre à AArch64 à `200ed9bb9`)
- Catégorie : `other` (les 23 sites `initializer element is not a compile-time constant` de la
  liste automatique : `profile.c`, `sound.c`, `bg_cas_d.c`, `emb_paste_editor.c`, …)
- Symptôme : une table de portée fichier stocke `(u32)&symbole`. En LP64, la troncature d'une
  adresse ne peut pas être résolue à l'édition de liens, donc l'initialiseur n'est pas constant.
- Correction proposée : retyper l'élément en `uptr` (ou en type pointeur) dans le typedef de la
  table, ou dans `typedefs.json` pour les headers générés ; `ptrglobals.py` ne traite que les
  scalaires, les tableaux sont écartés exprès.
- Vérification : comme M-001.

### M-003 · prototypes CARD locaux qui contredisent le SDK (`memcard_regional.c`, `memcard.c`)

- HEAD de la décomp : `29f94a5a2` · Statut : **corrigée dans `7cd31b32e`** (les appels passent par `dolphin/card.h`, qui déclare `CARDFormatAsync` ; les trois déclarations locales restantes y sont conformes)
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

### M-004 · varargs CodeWarrior (`__builtin_va_info`, `_var_arg_typeof`)

- HEAD de la décomp : `29f94a5a2` · Statut : **corrigée dans `c0a46bc14`** pour le code du jeu (`fzgx_va_start` dans `runtime/va_list.h`), et dans `3b7f98a9a` pour `font_regional.c` (hors du build USA) ; ne reste que dans du code SDK de `src/dol` que le port remplace
- Catégorie : `other` (`use of unknown builtin` et un `_var_arg_typeof` non déclaré ; visibles
  avec `probe_build.py --compat`, qui refait des appels non déclarés des erreurs)
- Symptôme : `va_start`/`va_arg` sont écrits avec les builtins de MWCC et son curseur
  `__va_list` (`include/runtime/va_list.h`) dans `src/rel/main_rel/driver.c`, `font.c`,
  `sprite.c`, `src/rel/movie_module/mwsfdsvm.c`, `src/rel/sel/sel_b.c`, et dans du code
  SDK/bibliothèque que le port remplace (`src/dol/OSError.c`, `printf.c`, `runtime/scanf.c`,
  `adx/lsc_err.c`, `adx/svm.c`). Aucun autre compilateur n'a ces builtins, et le curseur suit
  l'EABI PowerPC.
- Correction proposée : un header (par ex. `include/fzgx_stdarg.h`) qui envoie
  `va_list`/`va_start`/`va_arg`/`va_end` vers les formes MWCC sous `__MWERKS__` et vers
  `<stdarg.h>` (`__builtin_va_*`) sinon ; les cinq fichiers de jeu l'utilisent. Les fichiers de
  `src/dol` peuvent attendre : le port ne les compile pas.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-005 · fonctions du jeu appelées sans prototype

- HEAD de la décomp : `29f94a5a2` · Statut : **corrigée dans `02a6d0302`** (`probe_build.py --compat` ne trouve plus aucun appel non déclaré dans `src/rel`)
- Catégorie : `implicit_function` (visibles avec `probe_build.py --compat`)
- Symptôme : l'appel d'une fonction non déclarée renvoie un `int` implicite. En LP64 un pointeur
  renvoyé est tronqué à 32 bits, et un résultat `float` est lu dans le mauvais registre. Fichiers
  de jeu : `src/rel/main_rel/car.c` (`OSGetArenaHi`, `OSGetArenaLo` : des pointeurs),
  `archive.c` et `custom_memcard.c` (`OSTicksToCalendarTime`), `load.c` (`DVDCancelAsync`),
  `sel/record.c` (`memset`), `accessory_b.c`, `bg_cas_d.c`, `bg_san_d.c`, `cloth.c`,
  `effect.c`, `movie_module/mwsfdfrm.c`, `pilotpoint/pilotpoint.c` (fonctions locales
  `fn_*`/`lbl_*`). 33 autres fichiers dans `src/dol` (SDK, remplacé par le port).
- Correction proposée : inclure le header SDK ou ajouter le prototype dont chaque appel a besoin.
- Vérification : comme M-004.

### M-006 · fonctions d'arène déclarées avec des types entiers

- HEAD de la décomp : `29f94a5a2` · Statut : **corrigée dans `aebfe932a`** pour `src/rel` (`dolphin/os/OSArena.h`) et dans `4fd6da041` pour `src/dol/av/avdisp_mat.c`, `src/dol/av/game_main_disc.c` et `src/dol/exit.c` (ils incluent `OSArena.h` ; plus aucune déclaration locale en `u32`)
- Catégorie : `conflicting_decl` (prototypes locaux ; invisibles au probe)
- Symptôme : des fichiers de jeu déclarent eux-mêmes les fonctions d'arène du SDK avec `u32` là
  où le SDK prend ou renvoie un pointeur : `extern u32 OSGetArenaHi(void);`,
  `extern u32 OSGetArenaLo(void);`, `extern void OSSetArenaHi(u32);`, `extern void OSSetArenaLo(u32);`,
  `extern u32 OSAllocFromArenaLo(u32, u32);` (`uptr` et un pointeur de struct ailleurs). En LP64
  l'arène du port est une adresse 64 bits : chacun de ces appels la tronque. Fichiers de jeu :
  `src/rel/main_rel/_prolog.c:6-8`, `:572`, `:576`, `:714`, `bitmap.c:30-33`, `font.c:283-288`,
  `bg_lig.c:136`, `src/rel/sample/_prolog.c:18` ; dans `src/dol` (remplacé par le port, cité pour
  être complet) : `av/avdisp_mat.c`, `av/avsystem.c`, `av/game_main.c`, `av/game_main_disc.c`,
  `av/mmu.c`, `exit.c`, `runtime/GCN_Mem_Alloc.c`.
- Correction proposée : une seule déclaration de chacune dans `include/dolphin/os.h` avec les
  types du SDK (`void *OSGetArenaLo(void)`, `void OSSetArenaLo(void *)`, `void
  *OSAllocFromArenaLo(u32 size, u32 align)`, idem pour `Hi`), les déclarations locales retirées,
  et les variables qui reçoivent les résultats retypées en `void *`/`uptr` quand elles portent
  l'adresse.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-007 · prototypes de threads déclarés localement

- HEAD de la décomp : `29f94a5a2` · Statut : **corrigée dans `5f442949c`** (`dolphin/os/OSThread.h` ; plus aucune déclaration locale dans `src/rel`)
- Catégorie : `conflicting_decl` (prototypes locaux ; invisibles au probe)
- Symptôme : le jeu déclare lui-même les fonctions de threads du SDK, avec des types qui
  diffèrent entre eux et de ceux du SDK. Celle qui compte en LP64 est
  `src/rel/main_rel/bg_common.c:2388`, `OSResumeThread` déclarée comme renvoyant `long` : le SDK
  renvoie `s32`, donc en LP64 la moitié haute du registre de résultat est indéfinie (le résultat
  y est ignoré aujourd'hui). Les autres (`OSCreateThread` avec `u32` pour la priorité et
  l'attribut et `void *` pour la fonction, `OSIsThreadTerminated` renvoyant `s32` ou `u32`,
  `OSCancelThread(void *)`) passent les mêmes valeurs sur les deux cibles. Fichiers :
  `bg_common.c:31-32`, `:2386-2388`, `bg_common_regional.c:30-31`, `accessory.c:3945-3946`,
  `accessory_b.c:3940-3941`, `live_camera.c:404`, `live_camera_regional.c:13`, `som.c:148`.
- Correction proposée : déclarer `BOOL OSCreateThread(OSThread *, void *(*)(void *), void *, void *,
  u32, OSPriority, u16)`, `s32 OSResumeThread(OSThread *)`, `void OSCancelThread(OSThread *)` dans
  `include/dolphin/os/OSThread.h` (`OSIsThreadTerminated` est déjà dans `os.h`), et supprimer les
  déclarations locales.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-008 · points d'entrée des REL appelés via l'image chargée

- HEAD de la décomp : `29f94a5a2` · Statut : **corrigée dans `bda6ce4ed`** (`include/rel_module.h`, `FZGX_MODULE_ENTRY` aux cinq sites d'appel)
- Catégorie : frontière plateforme (pas un diagnostic du compilateur)
- Symptôme : après `OSLink`/`OSLinkFixed`, le jeu appelle le point d'entrée d'un module via l'image
  du module lue sur le disque, par ex. `src/rel/main_rel/face.c:1111-1113` (`OSLink(...)` puis
  `object->init()`), et les chargeurs de modules de `sound.c:5191-5193`,
  `sound_regional.c:781-783`, `relocation.c:35` (`OSUnlink` après l'appel d'un pointeur de fonction
  lu dans le module), et `src/rel/sample/_prolog.c:85`. Dans un REL ces champs font 32 bits,
  big-endian, remplis par la relocation de la console. Un port lie tous les modules
  statiquement : il n'y a rien à reloger, les champs ne peuvent pas contenir une adresse 64 bits,
  et une struct C plaquée sur l'image a une autre disposition en LP64.
- Correction proposée : hors `__MWERKS__`, prendre le point d'entrée auprès de la plateforme et non
  dans l'image : `fzgx_module_fn fzgx_platform_module_entry(const void *module_image, int which)`
  avec `which` = 0 prolog, 1 epilog, 2 unresolved (`typedef void (*fzgx_module_fn)(void);`),
  déclarée dans un header portable à côté des hooks de `include/ppc_ops.h`. Le port l'implémente
  (`src/platform/os/os_module.c` : registre des modules liés, par id REL). L'image est toujours lue
  et passée à `OSLink`, donc les tailles de buffers et l'allocation du bss ne changent pas. Sous
  MWCC l'appel reste celui du retail.
- Note pour le build du port, pas pour la décomp : chaque module définit
  `_prolog`/`_epilog`/`_unresolved` ; le port les renomme par module quand il les lie ensemble.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-009 · adresse du frame buffer passée en `u32` à VI

- HEAD de la décomp : `02a6d0302` · Statut : **corrigée dans `231929654`** (`include/dolphin/vi.h`, utilisé par `avsystem.c` et `game_main.c`)
- Catégorie : `conflicting_decl` (prototype local ; invisible au probe)
- Symptôme : `src/dol/av/avsystem.c:126` déclare `extern void VISetNextFrameBuffer(u32);` et les
  appels de `:295` et `:632` y passent l'adresse du frame buffer externe. Le SDK prend un `void *`.
  En LP64 l'adresse est tronquée, et le renderer du port lirait l'image à une mauvaise adresse.
  `avsystem.c` est le code vidéo du jeu lui-même, que le port compile. Même fichier :
  `extern s32 VIConfigure(void *);` (`:130`, le SDK renvoie `void`), et
  `src/dol/av/game_main.c:55` `extern u32 VIInit(void);` (`void` dans le SDK) : sans effet tant
  que les résultats sont ignorés.
- Correction proposée : un `include/dolphin/vi.h` avec les prototypes du SDK (`void VIInit(void)`,
  `void VIConfigure(const GXRenderModeObj *)`, `void VIFlush(void)`, `void VIWaitForRetrace(void)`,
  `void VISetNextFrameBuffer(void *)`, `void VISetBlack(BOOL)`, `u32 VIGetTvFormat(void)`,
  `u32 VIGetNextField(void)`, `u32 VIGetDTVStatus(void)`, `u32 VIGetCurrentLine(void)`,
  `u32 VIGetRetraceCount(void)`, les setters de callbacks de retrace), utilisé à la place des
  déclarations locales ; les variables de frame buffer qui portent l'adresse retypées en
  `void *`/`uptr`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-010 · les écritures dans la FIFO GX doivent atteindre le port

- HEAD de la décomp : `02a6d0302` · Statut : **corrigée dans `07d84918a`** (`include/dolphin/gx_wgpipe.h` ; la bibliothèque GX, les écritures `GXWGFifo` du jeu et `psvec_fifo.h` passent par `GX_WRITE_*` ; `src/dol/perf/perfdraw.c` du SDK, que le port ne compile pas, écrit encore dans `__GXWGFifo`). Écritures via le littéral `GX_FIFO_BASE` : M-011
- Catégorie : frontière plateforme (pas un diagnostic du compilateur)
- Symptôme : hors MWCC, `include/dolphin/gx.h` déclare `extern volatile PPCWGPipe GXWGFifo;` pour
  que le port le définisse. Une variable ne peut pas porter un flux : chaque écriture écrase la
  précédente, donc les commandes du GPU sont perdues. Les écritures viennent de
  `GX_WRITE_*`/`GX_WRITE_RAS_REG`/`GX_WRITE_XF_REG_HDR` (`gx.h`), d'affectations directes
  `GXWGFifo.<membre> = ...` dans des fichiers de jeu (`src/rel/customize/emb_memcard.c`,
  `src/rel/main_rel/avline.c`, `screen_effect.c`, `bg_lig.c`, `driver_b.c`, `load.c`,
  `bg_cas_d.c`, `spline.c`, `shadowmap.c`, `src/rel/movie/movie.c`, `src/rel/option/_prolog.c`,
  `src/dol/av/avdisp_head.c`), et de `&GXWGFifo` passé comme destination (`include/psvec_fifo.h`,
  `src/rel/main_rel/bg_san_c.c`). La bibliothèque GX du SDK (`src/dol/gx/*.c`,
  `include/dolphin/gx/GXPriv.h`) l'écrit aussi.
- Correction proposée : hors `__MWERKS__`, faire de chaque écriture un appel au port, qui ajoute
  la valeur en big-endian à son flux de commandes : `void fzgx_platform_gx_write_u8(u8)`,
  `void fzgx_platform_gx_write_u16(u16)`, `void fzgx_platform_gx_write_u32(u32)`,
  `void fzgx_platform_gx_write_f32(f32)` (déclarées à côté des autres hooks `fzgx_platform_*`).
  `GX_WRITE_U8(v)` devient `fzgx_platform_gx_write_u8((u8)(v))` et ainsi de suite ; les
  affectations directes des fichiers de jeu utilisent les macros `GX_WRITE_*` (l'expansion MWCC
  reste l'écriture dans `GXWGFifo`, donc le code généré ne change pas) ; les versions portables de
  `WriteMTXPS4x3` et des autres fonctions de `psvec_fifo.h` appellent `fzgx_platform_gx_write_f32`
  quand leur destination est la FIFO. Le port les implémente (`src/platform/gx/gx_fifo.c`) et
  décode le flux (`gx_gp.c`).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-011 · écritures FIFO via l'adresse matérielle `GX_FIFO_BASE`

- HEAD de la décomp : `7530104a4` · Statut : **corrigée dans `1244d7d24`** (`GX_FIFO_LITERAL_*`, `GX_FIFO_PLAIN_*`, `GX_FIFO_PORT` et `GX_FIFO_PTR_*` dans `dolphin/gx_wgpipe.h` : les stores retail sous `__MWERKS__`, `GX_WRITE_*` ailleurs ; `grep GX_FIFO_BASE src/rel src/dol/av` est vide à `4f39d395e`)
- Catégorie : frontière plateforme (`hw_literal` ; le probe les compte sans savoir que ce sont des écritures FIFO)
- Symptôme : en plus de `GXWGFifo` (M-010, corrigée), du code du jeu écrit la FIFO par son propre
  pointeur vers l'adresse matérielle, par exemple `src/rel/main_rel/effect.c:8197`
  (`#define WGPIPE (*(volatile Fifo *)GX_FIFO_BASE)`). Sur Switch, 0xCC008000 n'est pas mappée :
  la première écriture de ce genre plante. Sites (une macro ou un pointeur par fichier, puis ses
  utilisations) : `src/rel/main_rel/background_c.c:280`, `:569`, `:685`, `:779` ; `bg_cas.c:432` ;
  `bg_cas_c.c:950` ; `coli.c:10135`, `:10197`, `:10311` ; `effect.c:8197` ; `font.c:824` ;
  `rob.c:9059` ; `sprite.c:958` ; `src/rel/option/_prolog.c:1827`, `:2231` ;
  `src/rel/title/operation.c:7352` ; `src/dol/av/avdisp_state.c:43`, `:71` (`fifo = GX_FIFO_BASE;`,
  le code d'affichage du jeu). Leurs commentaires expliquent pourquoi MWCC a besoin du littéral
  plutôt que de `GXWGFifo` (ordonnancement des instructions) ; cela reste vrai sous `__MWERKS__`.
- Correction proposée : garder chaque macro telle quelle sous `__MWERKS__` ; en dehors, la définir
  avec les `GX_WRITE_*` de `dolphin/gx_wgpipe.h` (`GX_WRITE_F32(v)` pour une écriture f32,
  `GX_WRITE_U8`/`U16`/`U32` selon le membre écrit). Pour `avdisp_state.c`, qui garde l'adresse dans
  une variable, la même chose via les helpers portables `fzgx_fifo_*` de `psvec_fifo.h` (ils
  comparent la destination à `&GXWGFifo` : la variable contiendrait alors `&GXWGFifo` hors MWCC).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; puis
  `grep -rn GX_FIFO_BASE src/rel src/dol/av` ne montre plus que des branches `__MWERKS__`.

### M-012 · des unités de données définissent encore en `u32` des globales que les en-têtes déclarent `uptr`

- HEAD de la décomp : `5515fbcce` · Statut : **corrigée dans `15ff10b0d`** (les deux unités de données déclarent et définissent les trois globales en `uptr`)
- Catégorie : `conflicting_decl` (sur les deux cibles : `uptr` est `unsigned long`, `u32` `unsigned int`)
- Symptôme : `ptrglobals` a retypé trois globales en `uptr` dans leurs en-têtes, mais les unités de
  données générées qui les définissent n'ont pas été régénérées, donc chaque TU voit deux types :
  `include/rel/main_rel/screen_effect.h:115` et `:155` (`extern uptr lbl_1_bss_6D774;`,
  `lbl_1_bss_6D770`) contre `src/rel/main_rel/data/lbl_1_bss_6D770.c:5-6`, `:10`, `:14`
  (`extern u32 ...` et les définitions) ; `include/rel/title/operation.h:77` et
  `include/rel/title/title.h:49` (`extern uptr lbl_8_bss_2B0;`) contre
  `src/rel/title/data/lbl_8_bss_2B0.c:5`, `:14`. Les unités de données propres du probe passent de
  3 428 à 3 426, et `conflicting_decl` de 93 à 99 diagnostics.
- Correction proposée : que le générateur data-import (ou `ptrglobals`) prenne le type dans
  l'en-tête pour les globales qu'il retype, et régénérer ces deux unités (déclarations et
  définitions en `uptr` ; `lbl_1_bss_6D774` est aussi `uptr` dans l'en-tête).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; le probe
  revient à 3 428/3 429 unités de données propres.

### M-013 · la table des voitures à l'adresse virtuelle 0x23800000 : une lecture directe, et des fonctions VM sans prototype unique

- HEAD de la décomp : `200ed9bb9` · Statut : **corrigée dans `e0b5ac7bf`** (`include/mmu.h` déclare les trois fonctions une fois ; `_prolog.c:772`, `coli_b.c` et `sel_static_disp_c.c` lisent les noms par `FZGX_MMU_ADDR`, qui renvoie toute autre adresse inchangée ; `os_mmu.c` du port inclut les deux en-têtes)
- Catégorie : frontière de plateforme (`include/mmu_addr.h`, `FZGX_MMU_ADDR`)
- Symptôme :
  - `src/rel/main_rel/_prolog.c:763` met dans `name` l'adresse virtuelle `0x23800000 + 0x1CE0`
    (via `fn_1_15C35C`), et `:772` (`name += strlen(name) + 1;`) la lit directement. Hors MWCC
    rien n'y est mappé : le premier `strlen` plante. Les noms qu'il range dans le mot 0 de chaque
    machine (`:771`) et de chaque pièce (`:787`, depuis `:776`) sont aussi des adresses virtuelles :
    le code qui déréférence un nom lu dans un descripteur copié (`car.c:7157` et `:7182` copient
    les 45 mots) doit donc le traduire aussi.
  - Les fonctions VM que le port remplace (`src/dol/av/mmu.c` est de l'assembleur PowerPC autour
    de C) ont des prototypes locaux contradictoires : `fn_800071B8` est `void` dans `mmu.c:64` et
    `u32` dans `src/dol/av/game_main.c:60` ; `fn_800074C4` prend le buffer en `u32` dans
    `mmu.c:175` et en `u8 *` dans `_prolog.c:711` ; `fn_800075AC` est `void (uptr, u32, u32)` dans
    `mmu.c:209`, `u32 (uptr, u32, u32)` dans `src/rel/main_rel/game.c:5218` (dont `fn_1_3FCF8`
    renvoie le résultat, `:13247` : la version retail renvoie ce que contenait r3) et
    `void (u8 *, u32, u32)` dans `_prolog.c:712`.
- Correction proposée : `strlen((char *)FZGX_MMU_ADDR(name))` à `_prolog.c:772`, et
  `FZGX_MMU_ADDR` partout où un nom tiré de la table est déréférencé ; un seul en-tête (par exemple
  `include/mmu.h`) qui déclare les trois fonctions une fois, inclus par `mmu.c`, `game_main.c`,
  `game.c` et `_prolog.c`, avec le buffer en pointeur. Le port les implémente dans
  `src/platform/os/os_mmu.c` (`void fn_800071B8(void)`,
  `void fn_800074C4(u32, u8 *, u32, u32, u32, u32)`, `u32 fn_800075AC(uptr, u32, u32)` qui renvoie 0).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; plus aucun
  `extern` local de ces trois fonctions.

### M-014 · les descripteurs de voiture de 0xB4 octets lus par des structures dont le mot 0 est un pointeur

- HEAD de la décomp : `e0b5ac7bf` · Statut : **corrigée dans `c1b08c4b8`** (le mot 0 est `u32` dans `StcoliDesc`, `DispEntry` et `StatRecord`, contrôlé par `CHECK_SIZE_FIXED`/`CHECK_OFFSET_FIXED` ; le nom personnalisé est stocké sous la forme `FZGX_MMU_HANDLE(p)`, que le port implémente)
- Catégorie : disposition R2 (aucun diagnostic : le probe ne peut pas le voir)
- Symptôme : un descripteur de voiture fait 45 mots `u32` (0xB4 octets) : la table que construit
  `fn_1_95C` dans la fenêtre 0x23800000 (`_prolog.c:771` : le mot 0 est l'adresse du nom), et les
  copies qu'en fait `car.c` (`F83070Desc`, le buffer `u32` de `fn_1_82EDC`). Deux structures les
  lisent avec le mot 0 déclaré comme un pointeur, 8 octets en LP64 : ce mot lit les mots 0 et 1
  ensemble et chaque champ suivant se trouve 4 octets trop loin :
  - `DispEntry` (`src/rel/main_rel/sel_static_disp_c.c:236`, `u8 *kind`, puis `f04`...) :
    `fn_1_14F6F8` (`:4835`) lit `x`, `y` (`:4836-4837`) et `z` (`:4861`) dans la table, et écrit
    `out` (`:4866`, un pointeur vers `lbl_1_data_4634C` dans les mots 0 et 1), qui est le buffer
    `u32` que passe `car.c:7166` ;
  - `StcoliDesc` (`src/rel/main_rel/coli_b.c:2358`, `char *name`, puis `wheelPos` à 0x54 et
    `pointPos` à 0x84) : `car.c:7239` passe un `F83070Desc` copié, donc les positions des roues
    et des points de chaque voiture seraient lues 4 octets plus loin.
- Correction proposée : déclarer le mot 0 en `u32` dans les deux structures (une adresse de
  fenêtre y tient) et garder la disposition vérifiée (`CHECK_OFFSET` de `f04` = 4, `wheelPos` =
  0x54, taille 0xB4), en le déréférençant par `FZGX_MMU_ADDR`. Le nom de la machine personnalisée
  (`:4866`) est un pointeur hôte qu'un `u32` ne peut pas contenir en LP64 : il lui faut une autre
  représentation, par exemple une adresse de fenêtre que le port peut mapper, ou un pointeur gardé
  hors de la disposition de 0xB4 octets.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; plus aucun
  membre pointeur dans une structure posée sur les descripteurs.

### M-015 · `src/rel/movie_module/mwsfdset.c:153` : `return;` dans une fonction qui renvoie `s32`

- HEAD de la décomp : `e0b5ac7bf` · Statut : **corrigée dans `c1b08c4b8`** (`return` nu gardé sous MWCC, `return 0` ailleurs)
- Catégorie : `other` (GCC seulement : le probe clang ne le signale pas, GCC 16 de devkitA64 le
  rejette, `-Wreturn-mismatch` est une erreur depuis GCC 14)
- Symptôme : `fn_12_39CF8` renvoie `s32` ; sa branche d'erreur (`state == 0`) se termine par un
  `return;` nu après `MWSFSVM_Error`. GCC refuse de compiler le fichier. Sous MWCC l'appelant
  reçoit ce que contient `r3` après l'appel d'erreur ; avec tout autre compilateur la
  valeur est indéfinie.
- Correction proposée : renvoyer la valeur que le retail laisse dans `r3` sur ce chemin, écrite
  de façon que MWCC produise le même objet (par exemple le résultat de l'appel d'erreur, ou `0` si
  l'objet reste identique) ; si aucune écriture ne garde l'objet, une branche hors MWCC avec une
  valeur explicite.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; le fichier
  compile avec `aarch64-none-elf-gcc -c` (`make compile-game` dans le port).

### M-016 · références intérieures `OWNER__fzgx_offset_HEX` : 324 symboles qu'aucun C ne définit

- HEAD de la décomp : `e0b5ac7bf` · Statut : **corrigée dans `7fe857060`** (`FZGX_OWNER` de `include/fzgx_interior.h` écrit OWNER + 0xHEX hors MWCC ; `phys.c` lit une table de noms ; les points d'entrée de rotation sont des fonctions C)
- Catégorie : link (construction propre au système de build ; trouvée par `make link-game` dans le
  port)
- Symptôme : 17 fichiers déclarent `extern` des symboles nommés `OWNER__fzgx_offset_HEX` (par
  exemple `rel/movie_module/mpv_hdec.c:120`, `rel/profile/profile.c:609`) et les utilisent dans des
  tables. Rien ne les définit : le build matching réécrit la relocation en `OWNER + 0xHEX` dans
  l'objet (pool binding), si bien que tout autre compilateur et éditeur de liens laisse 324
  références non définies. La plupart sont dans `sel_static_disp_c.c` (155), `title/operation.c`
  (34), `profile/profile.c` (31), `enemy_ctrl.c` et `phys.c` (22 chacun), `spline.c` (20),
  `mpv_hdec.c` (18), `emb_paste_editor.c` (10). À `62b2be4de`, `emb_memcard.c` compilant, 344
  dans 18 fichiers (21 dans `emb_memcard.c`).
  - 296 sont à l'offset 0 (278 objets de données, 18 fonctions) : le propriétaire lui-même ;
  - 10 pointent à l'intérieur d'un objet de données ;
  - 18 pointent à l'intérieur d'une fonction : 16 adresses de code dans `phys.c`
    (`fn_1_E1A00__fzgx_offset_50` à `_1E4`), sans doute une table de sauts que le C ne peut
    exprimer que par un `switch`, et des appels à `mathutil_mtxA_rotate_x`/`_z` + 0xC
    (`camera_b.c:332`, `:1568`, `camera_b_regional.c:297`, `accessory_b.c:4707`, `:4737`) : un
    second point d'entrée après le prologue, qu'il faut en C sous forme de fonction à part.
- Correction proposée : hors MWCC, écrire la référence en C : le propriétaire (`&OWNER`) à
  l'offset 0, `(u8 *)&OWNER + 0xHEX` à l'intérieur d'un objet (une constante d'adresse, valide
  dans un initialiseur statique), la construction C que la table représente à l'intérieur de
  `fn_1_E1A00`, et une fonction pour chaque second point d'entrée. Une macro utilisée seulement par
  les builds non-MWCC garde les objets matching inchangés.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; le
  `make link-game` du port ne signale plus de référence intérieure.

### M-017 · amorces et puits de pool de littéraux : symboles en double et non définis

- HEAD de la décomp : `e0b5ac7bf` · Statut : **corrigée dans `7fe857060`** (amorces, puits et sections `.fzgxpool` réservés à MWCC)
- Catégorie : link (outillage de matching dans les sources du jeu)
- Symptôme : les amorces que le build matching compile dans `.fzgxpool` (une section que mwld
  ignore) sont des fonctions globales, et deux noms sont définis dans plusieurs fichiers :
  `fzgx_pool_primer` (`dol/adx/adx_tlk.c:213`, `rel/main_rel/sel_static_disp_c.c:5749`,
  `rel/movie_module/fn_12_3D624.c:18`) et `fzgx_bss_primer`
  (`rel/customize/emb_paste_editor.c:2506`, `rel/main_rel/effect_car.c:5678`). D'autres sont
  appelés mais jamais définis : `fzgx_sink`, `fzgx_sinkf`, `fzgx_int` (`adx_tlk.c:185-187`),
  `fzgx_touch` (`emb_paste_editor.c`), `fzgx_pool_use` (`sel/name_entry_b.c`),
  `primer_c`/`primer_d`/`primer_f`, `pool_f32`/`pool_f64`, `fn_8_89B8_primer_c` et
  `fn_8_8E00_pool_color` (`title/operation.c`). À `62b2be4de`, plus de fichiers compilant, aussi
  `fzgx_pool_primer2` (`adx_tlk.c`, `bg_for.c`), `fzgx_pool_primer_3` et `_4` (`emb_memcard.c`,
  `enemy_ctrl.c`), et `fzgx_pool_sink` non défini. Un port qui lie tous les modules dans un seul
  exécutable obtient des définitions en double et des références non définies.
- Correction proposée : ne compiler les amorces et leurs puits que pour MWCC (`#ifdef __MWERKS__`),
  ou les rendre `static` avec des noms privés ; elles ne produisent aucun code que le jeu exécute.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; plus aucun
  symbole `fzgx_*`/`*primer*` dans le rapport `make link-game` du port.

### M-018 · données initialisées définies à la fois dans une source et dans son unité de données

- HEAD de la décomp : `e0b5ac7bf` · Statut : **corrigée dans `7fe857060`** (les données restent dans le bloc sous MWCC et sont `extern` ailleurs)
- Catégorie : link (R3, propriété des données)
- Symptôme : 31 objets initialisés (`.data`/`.rodata`) sont définis deux fois dans le même module :
  - `rel/title/operation_c.c` et `rel/title/data/lbl_8_rodata_0.c` : 23 (`lbl_8_rodata_408`,
    `operation_c.c:1675`, et 22 autres) ;
  - `rel/main_rel/enemy_ctrl.c` et `data/lbl_1_data_3D138.c` / `lbl_1_data_3D158.c` : 5
    (`lbl_1_data_3D144` ... `3D174`) ;
  - `dol/adx/adx_bsc.c` / `lbl_800900A0.c`, `dol/adx/mfci.c` / `lbl_80092528.c`,
    `dol/adx/ax_rna.c` / `lbl_80092790.c` (`lbl_800927BC`) : un chacun.

  Le build matching compile ces sources fonction par fonction, donc leurs définitions de données
  n'arrivent jamais à son édition de liens ; compilé entier (R1), l'objet est défini deux fois.
  Les 40 objets non initialisés dans la même situation se lient une fois que le port compile avec
  `-fcommon` (la règle des définitions provisoires de MWCC) : ils ne sont pas listés.
- Correction proposée : une seule définition par objet : la garder dans l'unité de données et la
  déclarer `extern` dans la source, ou la déplacer dans la TU et la retirer de l'unité de données.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; plus aucun
  doublon dans le rapport `make link-game` du port.

### M-019 · corrections `ptr_width` qui ont changé un mélange de largeurs en troncature : 16 casts

- HEAD de la décomp : `62b2be4de` · Statut : **corrigée dans `1165c6cf3`** (chaque table est faite d'emplacements de la largeur d'un pointeur, ou de mots fixes écrits par `FZGX_MMU_HANDLE` et lus par `FZGX_MMU_ADDR` ; la zone de travail de `sfd_lib.c` est une struct)
- Catégorie : `ptr_int_cast` (les entrées automatiques de ces fichiers)
- Symptôme : `c1b08c4b8` a donné `u32 *` à plusieurs pointeurs dont les mots parcourus contiennent
  des adresses, que le code reconvertit ensuite en pointeurs. Le probe AArch64 signale donc de
  nouveau 16 `cast to 'T *' from smaller integer type 'u32'` (aucun à `e0b5ac7bf`) :
  - `rel/main_rel/driver.c:1035-1036` : `u32 *table`, puis `(struct fn_1_A79D8_Obj *)table[arg0]` ;
  - `rel/main_rel/bg_common.c:2311-2313` : `set[0x30 / 4]` et `set[0x38 / 4]` comme pointeurs de
    modèle ;
  - `rel/main_rel/bg_for.c:1381-1384`, `:1394-1395` : `(void *)v2[n]` passé à `fn_1_9E14C` /
    `fn_1_9E194` ;
  - `rel/main_rel/screen_effect_b.c:1192`, `:1225`, `rel/main_rel/_prolog_b.c:387`,
    `rel/main_rel/sel_static_disp.c:5892`, `rel/movie_module/mpv_cdec.c:704`,
    `rel/movie_module/mpv_umc.c:658`, `dol/adx/lsc_err.c:23` (un callback lu dans une table de
    `u32`).

  En LP64, chacun lit un mot de 32 bits et l'élargit en pointeur : la moitié haute de l'adresse
  hôte est perdue.
- Correction proposée : décider pour chaque table ce que sont ses mots.
  - Emplacements que le jeu remplit de pointeurs à l'exécution : `uptr *` (ou `T **`), et un
    buffer dimensionné et disposé pour des emplacements de la largeur d'un pointeur sur toutes les
    cibles.
  - Mots de 32 bits d'une disposition fixe (données du disque, structures retail) : garder `u32`,
    et y stocker une adresse comme l'a fait M-014, `FZGX_MMU_HANDLE(p)` relu par `FZGX_MMU_ADDR`,
    ou sous forme de décalage depuis une base que le code connaît.

  Le site `ptr_width` restant, `rel/movie_module/sfd_lib.c:305` (`uptr (*)[137]` passé comme
  `u32 *`), demande la même décision.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; le probe du
  port ne liste plus de site `ptr_int_cast` ni `ptr_width`.

### M-020 · `__OSBusClock` déclaré à une adresse fixe dans des bibliothèques du jeu

- HEAD de la décomp : `62b2be4de` · Statut : **corrigée dans `1165c6cf3`** (`__OSBusClock` vient de `dolphin/hw_regs.h`)
- Catégorie : link (déclaration MWCC à adresse fixe ; GCC rejette le fichier)
- Symptôme : trois bibliothèques que le port garde déclarent le mot d'horloge de bus de l'OS avec
  la syntaxe MWCC `T x : ADDR;` : `src/dol/av/avsystem.c:71`, `src/dol/adx/gcci.c:13` et
  `src/dol/sasnd/sasnd_core.c:889`. GCC s'arrête sur cette ligne, donc le fichier entier ne compile
  pas (`make compile-game`), et le port ne peut pas placer une variable en 0x800000F8.
- Correction proposée : hors MWCC, la déclarer `extern u32 __OSBusClock;` (une seule déclaration
  partagée dans un en-tête du SDK suffirait), et le port la définit avec l'horloge de bus de la
  console. Les autres déclarations à adresse fixe sont dans des sources du SDK que le port
  remplace.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; les trois
  fichiers compilent avec `aarch64-none-elf-gcc -c`.

### M-021 · 69 symboles référencés qu'aucun C ne définit : labels d'entrée de mathutil et données sans propriétaire

- HEAD de la décomp : `871ba8e22` · Statut : **corrigée dans `1165c6cf3`** (définitions C des fonctions asm et des labels d'entrée de mathutil hors MWCC ; les données sans propriétaire appartiennent à des TU qui compilent maintenant)
- Catégorie : link (trouvé par le `make link-game` du port)
- Symptôme : les objets compilés référencent 69 symboles que `symbols.txt` connaît mais qu'aucune
  unité ne définit :
  - 22 labels de code à l'intérieur de `dol/av/mathutil.c` (0x8006CFF8-0x8006FCB4), de
    `lbl_8006D1BC`, `fn_8006E294`, `fn_8006E2B0` à `mathutil_mtxA_rotate_z_s_c` : des seconds
    points d'entrée de ses fonctions asm, appelés par `bg_cas_d.c`, `bg_for.c`, `coli.c`,
    `camera_b.c`, `shadowmap.c`... ;
  - 46 objets de données qu'aucune unité de données ne définit : 24 objets `.bss` de `main_rel`
    (`lbl_1_bss_25BA0`, `lbl_1_bss_3C30`, `lbl_1_bss_7167C`...), 8 objets `.bss` et un mot `.sbss`
    utilisés par `dol/sasnd/sasnd_fx.c` et `sasnd_ctrl.c`, 4 objets `.data` et 4 `.rodata` de
    `main_rel` (`coli.c`, `coli_b.c`, `car_test.c`, `camera_b.c`...), 4 objets `.data` de
    `customize` (`customize.c`), `lbl_8015AB70` (`dol/av/avload.c`) ;
  - `_dtors`, le label d'éditeur de liens de la table des destructeurs, que le démarrage propre au
    port remplace.
- Correction proposée : une fonction C pour chaque point d'entrée de mathutil que du code C appelle
  (comme M-016 l'a fait pour `mathutil_mtxA_rotate_x`/`_z` + 0xC), et une définition dans une unité
  de données (ou la TU propriétaire) pour chaque objet de données.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; le
  `make link-game` du port ne liste plus aucun symbole « retail data with no C unit » hormis
  `_dtors`.

### M-022 · gestionnaire de scrutation SI et callback d'échantillonnage PAD passés en entiers de 32 bits

- HEAD de la décomp : `871ba8e22` · Statut : **corrigée dans `e6fcd3cc5`** (`PADSetSamplingCallback`, `lbl_801A6830` et le gestionnaire de scrutation SI gardent des types pointeur de fonction ; `fn_80013428` garde son callback à la largeur d'un pointeur)
- Catégorie : `ptr_int_cast` (aucun diagnostic : les casts sont explicites ; trouvé en écrivant la
  couche PAD du port)
- Symptôme : `src/dol/fn_800137C4.c:95-96` déclare localement `extern u32
  SIRegisterPollingHandler(u32)` et `SIUnregisterPollingHandler(u32)`, contre le
  `__OSInterruptHandler` de `dolphin/si.h`, et passe `(uptr)SamplingHandler` ;
  `PADSetSamplingCallback(u32 arg0)` (`:98-101`) range le callback dans `lbl_801A6830` à travers un
  `u32`. `src/dol/si/SISteering.c:47` renvoie `(s32)(uptr)fn_800133DC`. En LP64, chaque pointeur
  de fonction perd ses 32 bits hauts, si bien que le gestionnaire ou le callback plante à l'appel.
  Seul le chemin du volant y mène aujourd'hui (`lg.c`, qui ne compile pas encore), mais
  l'enregistrement du gestionnaire de scrutation passe déjà un pointeur tronqué.
- Correction proposée : utiliser les prototypes de l'en-tête
  (`BOOL SIRegisterPollingHandler(__OSInterruptHandler)`), un type pointeur de fonction pour
  l'argument et le résultat de `PADSetSamplingCallback` et pour `lbl_801A6830`, et un pointeur de
  fonction (ou `uptr`) pour le résultat de `fn_80013428`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-023 · le locked cache lu à son adresse console `0xE0000000`, et un pointeur de pile de matrices sur 32 bits

- HEAD de la décomp : `76d4bf790` · Statut : **corrigée dans `e6fcd3cc5`** (hors MWCC, `LC_BASE` est le `fzgx_platform_locked_cache` de 16 Kio du port, que définit `os_core.c` ; les sites littéraux écrivent `LC_BASE` ; le pointeur de pile de matrices a la largeur d'un pointeur)
- Catégorie : frontière plateforme (aucun diagnostic : des constantes entières converties en
  pointeurs)
- Symptôme : `include/dolphin/hw_regs.h:9` définit `LC_BASE 0xE0000000u` pour tous les
  compilateurs, et le code du jeu le déréférence : `include/mathutil_lc.h:15-17` (`mathutilData`,
  matrices A et B), `src/dol/av/mathutil.c:122` (`mathutilLC`), `src/rel/main_rel/game.c:13070-13072`
  (`*(f32 *)(LC_BASE + 0x8)`), `src/rel/main_rel/car.c:7518`, et `0xE0000000` littéral dans
  `src/dol/av/avsystem.c:385` et `src/dol/av/avdisp_mtx.c:406` : 85 utilisations dans 28
  fichiers hors des sources de l'OS. `mathutil_lc.h` dit qu'un port les fait pointer vers un buffer
  ordinaire, mais rien ne le permet : sur la Switch, l'adresse 0xE0000000 n'est pas mappée et la
  première opération sur une matrice plante. Le pointeur de pile de matrices est aussi un `u32`
  (`mathutil.c:114-119`, `stackTop` à 0x94, écrit par `avsystem.c` et par `mathutil_set_stack_top`
  en `:2282-2283` sous la forme `(u32)(uptr)top`) : une pile hôte au-delà de 4 Gio est tronquée.
- Correction proposée : hors MWCC, faire de `LC_BASE` l'adresse d'un buffer fourni par le port
  (`fzgx_platform_locked_cache()`, ou un `extern u8 fzgx_locked_cache[]` que le port définit, de
  16 Kio comme le locked cache du Gekko), écrire `LC_BASE` aux sites qui utilisent `0xE0000000`
  littéral, et garder le pointeur de pile de matrices dans un champ de la largeur d'un pointeur
  hors MWCC (une disposition de `MathutilLockedCache` propre au port, ou un `uptr` séparé).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; plus aucun
  `0xE0000000` littéral hors de `hw_regs.h` et des sources de l'OS.

### M-024 · ce qui empêche encore de lier les objets compilés à `76d4bf790`

- HEAD de la décomp : `76d4bf790` · Statut : **corrigée dans `097e54292`** (amorces réservées à MWCC, une définition par objet, définitions hors MWCC des données du pool, C pour les 17 unités asm que le jeu appelle)
- Catégorie : link (le `make link-game` du port ; toutes les sources du jeu compilent maintenant,
  75 sources du SDK non)
- Symptôme :
  - Deux amorces sont globales et définies deux fois : `fzgx_bss_layout__prolog`
    (`rel/customize/_prolog.c:419`, `rel/profile/profile.c:2744`) et `fzgx_pool_primer_3`
    (`rel/customize/emb_memcard.c:1794`, `rel/customize/toolkit_b.c:2126`) ; aucune n'est réservée
    à MWCC.
  - Deux objets initialisés sont définis dans une source et dans son unité de données :
    `lbl_12_rodata_2E10` (`rel/movie_module/MWSST_StartSj.c`, `data/lbl_12_rodata_0.c`) et
    `lbl_1_data_2A0C0` (`rel/main_rel/background.c`, `data/lbl_1_data_28060.c`) ;
    `background.c:2925` fait aussi référence à `fn_1_9AA2C__lbl_1_data_2A0C0`, que rien ne définit.
  - 17 objets de données dont la source propriétaire compile mais ne les définit pas hors MWCC,
    sans doute la correction de M-018 (données gardées dans le bloc pour MWCC, `extern` ailleurs,
    sans autre définition) : `lbl_3_data_C8`, `_100`, `_104`, `_1C0`, `_240`, `_288`, `_2FC`,
    `_318`, `_E58`, `_E60`, `_E6C`, `_E74` (`rel/customize/_prolog.c`, par exemple `:7375` crée un
    alias de `lbl_3_data_E58`), `lbl_17_data_63190` et `_64150` (`rel/interview/interview.c`),
    `lbl_1_data_36EC` (`camera_b.c`), `lbl_1_data_41A30` (`sel_static_disp.c`), `lbl_1_data_6730`
    (`load.c`).
  - 17 fonctions sont des unités asm sans C : `fn_12_12564`, `fn_12_33664`, `fn_12_33698`,
    `fn_12_52E8`, `fn_12_D0B8`, `fn_12_3CB74`, `fn_12_3D144` (movie_module), `fn_8003AB08`,
    `fn_8003B010`, `fn_8003BCE4`, `fn_8003BD78` (THP), `fn_8003D4C0`, `fn_80072558`,
    `fn_80078538`, `fn_80078884`, `fn_80078944`, `u_gxutil_upload_some_mtx`.
- Correction proposée : amorces réservées à MWCC (ou `static`) ; une seule définition par objet ;
  une définition hors MWCC pour chaque objet de données que M-018 a laissé `extern` ; une version C
  sous `#else` pour chaque unité asm que le jeu appelle.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; le
  `make link-game` du port n'en liste plus aucun.

### M-025 · ARAM : un seul en-tête ARQ/AR ; adresses en mémoire principale, callbacks et tampons de requête tronqués en LP64

- HEAD de la décomp : `76d4bf790` · Statut : **corrigée dans `097e54292`** (`dolphin/arq.h` et `dolphin/ar.h` ; la couche ARAM du port les inclut)
- Catégorie : `ptr_int_cast` (aucun diagnostic : prototypes locaux ; trouvé en écrivant la couche
  ARAM du port)
- Symptôme : chaque appelant déclare lui-même `ARQPostRequest`, le plus souvent avec source et
  destination en `u32` (`sasnd_core.c:53`, `bg_common.c:1170`, `ghost.c:927`, `load.c:90`, `:858`,
  `load_regional.c:111` ; `font.c:281` avec une source `void *`, `movie.c:230` avec une destination
  `void *`, `game.c:4829` avec aussi le callback en `u32`) : un pointeur en mémoire principale
  passé en `(uptr)` est tronqué à l'appel. Les dispositions de la requête divergent :
  `include/sasnd/sasnd.h:473-484` en champs `u32`, `ax_rna.c:103-112` en `unsigned long` (8 octets
  en LP64), et les callbacks lisent la requête à travers elles (`sasnd_core.c:202` libère
  `->source` comme un pointeur, `ax_rna.c:528` lit `->owner`, `ax_rna.c:571-590` le propriétaire au
  décalage 4). Les tampons de requête sont des tableaux d'octets dimensionnés pour la requête
  d'origine de 0x20 octets (`font.c:426` `u8[0x20]`, `ghost.c:7097` `u8[0x20]`, `ghost.c:7118`
  `s8[0x18]`), trop petits pour une requête à champs de 64 bits.
- Correction proposée : `include/dolphin/arq.h` avec `typedef void (*ARQCallback)(uptr)` et
  `typedef struct ARQRequest { struct ARQRequest *next; u32 owner, type, priority; uptr source,
  dest; u32 length; ARQCallback callback; } ARQRequest;` (0x20 octets sous MWCC),
  `void ARQPostRequest(ARQRequest *, u32 owner, u32 type, u32 priority, uptr source, uptr dest,
  u32 length, ARQCallback)`, `ARQSetChunkSize`/`ARQGetChunkSize` nommées (`fn_800206FC`/
  `fn_8002071C`, trois prototypes locaux aujourd'hui) ; `include/dolphin/ar.h` avec
  `ARInit(u32 *, u32)`, `ARAlloc`, `ARFree(u32 *)`, `ARGetDMAStatus`, `ARStartDMA(u32 type,
  uptr mainmem, u32 aram, u32 length)` ; déclarations locales retirées, tampons typés `ARQRequest`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-026 · AX/MIX/AXFX appelés par des prototypes locaux qui tronquent les pointeurs, et l'AXVPB propre à `ax_rna.c`

- HEAD de la décomp : `76d4bf790` · Statut : **corrigée dans `097e54292`** (`dolphin/ax.h`, `mix.h`, `axfx.h`, un seul `AXVPB` contrôlé sur toutes les cibles ; la couche audio du port les inclut)
- Catégorie : `ptr_int_cast` et disposition (trouvé en écrivant la couche audio du port)
- Symptôme : `sound.c:235-237` (appels en `:531`, `:535`, `:580`, `:819-820`) déclare
  `fn_80022014(u32)` (AXRegisterCallback), `fn_80025D50(u32, u32)` (AXFXSetHooks) et
  `fn_8002361C(u32 buffer, u32)` (AXInitProfile) : des pointeurs de fonction et de tampon passés en
  `u32`. `sasnd_fx.c:2-3` et `sasnd_core.c:61-62` passent le contexte d'effet de `fn_800211E0`/`EC`
  (AXRegisterAuxA/BCallback) en `u32`. `ax_rna.c:187` déclare son propre `struct _AXVPB` avec des
  membres pointeurs et `unsigned long` : en LP64 ses champs sont ailleurs que dans le bloc d'origine
  que sasnd lit par décalage (état à 0x146 dans `sasnd_core.c:9-12`, contexte utilisateur au mot 5
  dans `sasnd_ctrl.c`) ; `ax_rna.c:614` lit `currentAddressHi/Lo` comme un seul `u32`, ce qui
  suppose un hôte gros-boutiste.
- Correction proposée : `include/dolphin/ax.h`, `mix.h`, `axfx.h` aux noms et types du SDK
  (callbacks en pointeurs de fonction, contextes en `void *`) ; un seul `AXVPB` gardant la
  disposition 32 bits d'origine sur toutes les cibles, ses emplacements de pointeur en mots `u32`
  hors MWCC ; l'adresse lue en `(hi << 16) | lo`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-027 · bibliothèque GX : adresses masquées depuis des pointeurs hôtes, `GXData` dimensionné pour 32 bits, accès matériels

- HEAD de la décomp : `76d4bf790` · Statut : **corrigée dans `097e54292`** (`FZGX_GX_ADDRESS`/`FZGX_GX_POINTER` et les crochets de GXInit de `dolphin/gx_platform.h`, qu'implémente `src/platform/gx/gx_platform.c` ; `gxData` dimensionné d'après `GXData`)
- Catégorie : frontière plateforme (trouvé en écrivant l'API GX du port ; le port garde l'essentiel
  de la bibliothèque GX de la décomp, qui ne fait qu'écrire des registres dans le FIFO)
- Symptôme :
  - `GXAttr.c:930` (`GXSetArray`), `GXFrameBuf.c:388` (`fn_80035110`, GXCopyDisp),
    `GXFrameBuf.c:474` (`fn_8003526C`, GXCopyTex) et `GXDisplayList.c:81` (`GXCallDisplayList`)
    font d'un pointeur hôte une valeur de registre par `(uptr)p & 0x3FFFFFFF`, ce qui tronque un
    pointeur 64 bits. Le port associe la mémoire du jeu à des adresses GX de 32 bits
    (`src/platform/gx/gx_addr.c`) mais ne peut pas atteindre ces sites.
  - `dol/data/gxData.c:4-8` déclare `u8 gxData[1272]`, mais `sizeof(GXData)` vaut 1280 en LP64
    (pointeurs de callback) : `gx->dirtyState` à 1276 déborde du tableau ; `GXInit.c:190-192` et
    `:290` placent l'objet FIFO à `+1272`, `GXDisplayList.c:39` et `:62` copient `0x4f8` octets.
  - `GXInit.c` lit l'horloge de bus en mémoire basse (`:239`), écrit `__cpReg`/`__piReg`
    (`:183-186`, `:273`) et HID2, et appelle `GXSetVtxAttrFmtv` sans prototype ; `GXMisc.c:109` et
    `:135` déclarent `__PIRegs` à une adresse fixe.
- Correction proposée : un `FZGX_GX_ADDRESS(p)` portable qui garde le masque sous MWCC et appelle
  `u32 fzgx_platform_gx_address(const void *p)` ailleurs (le port l'implémente) ; `gxData`, le
  décalage du FIFO et les tailles de copie à partir de `sizeof(GXData)` hors MWCC ; les accès
  matériels de `GXInit.c`/`GXMisc.c` derrière des crochets plateforme (ou isolés dans des
  fonctions que le port peut fournir), et un prototype pour `GXSetVtxAttrFmtv`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-028 · appels GX qui passent objets texture, images et listes d'affichage en entiers de 32 bits

- HEAD de la décomp : `76d4bf790` · Statut : **corrigée dans `097e54292`** (les enveloppes de listes d'affichage transmettent la liste et sa taille ; objets texture et images gardent des types pointeur)
- Catégorie : `ptr_int_cast` (aucun diagnostic : prototypes locaux)
- Symptôme :
  - `dol/av/avdisp_head.c:101-102`, `:415`, `:419` : `fn_8003887C`/`fn_80038944`
    (GXBeginDisplayList/GXEndDisplayList) sont déclarées `(void)`, et les enveloppes
    `fn_800723B8`/`fn_800723D8` ne transmettent ni `(void *list, u32 size)` ni la taille renvoyée :
    sur AArch64 les arguments sont perdus.
  - `rel/main_rel/screen_effect.c:367-370` et `:2274-2278` (`fn_1_77B80`) : l'objet texture est
    passé en `u32` à `GXGetTexObjWidth`/`Height` et à `fn_800360D8`, et `fn_80036104` est appelée
    sans argument.
  - `dol/av/game_main.c:105-106` et `:346` : `GXInitTexObj(u32, u32, ...)` reçoit l'objet et
    l'image en `u32` (le fichier ne compile pas encore à cause de son assembleur inline).
- Correction proposée : les prototypes du SDK (`GXTexObj *`, `void *`,
  `u32 GXEndDisplayList(void)`, `void GXBeginDisplayList(void *, u32)`) et des arguments transmis
  par les enveloppes.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-029 · `CHECK_OFFSET_FIXED` n'est pas une expression constante pour GCC ni clang

- HEAD de la décomp : `046ddbe03` · Statut : **corrigée dans `66b895148`** (`LAYOUT_OFFSETOF` vaut `__builtin_offsetof` hors MWCC ; le port inclut de nouveau les en-têtes de la décomp avec `-I`)
- Catégorie : build (trouvé quand la couche audio du port s'est mise à inclure `dolphin/ax.h`)
- Symptôme : `include/layout_check.h` calcule le décalage par `(unsigned long)&((T *)0)->field`
  (`CHECK_OFFSET_FIXED`, et `CHECK_OFFSET` là où les pointeurs font 4 octets). GCC ne le prend pas
  pour une expression entière constante : chaque usage déclare un tableau « variably modified » à la
  portée du fichier, un avertissement qu'aucune option ne désactive (`variably modified
  'layout_offset_fixed_AXPB83' at file scope`), si bien que tout build en `-Werror` qui inclut
  `dolphin/ax.h` (`:83-84`, `:129-133`) échoue. Et comme la borne n'est pas constante, un mauvais
  décalage ne fait pas échouer la compilation : sous GCC le contrôle ne contrôle rien. En attendant,
  le port inclut les en-têtes de la décomp avec `-isystem`.
- Correction proposée : hors MWCC, `__builtin_offsetof(T, field)` (ou `offsetof` de
  `<stddef.h>`), par exemple `#ifndef __MWERKS__ #define LAYOUT_OFFSETOF(T, f)
  __builtin_offsetof(T, f)`, en gardant la forme MWCC telle quelle.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; un fichier
  qui inclut `dolphin/ax.h` compile avec `gcc -Wall -Werror`, et un décalage volontairement faux le
  fait échouer.

### M-030 · Adresses fixes de matériel et de mémoire basse que le jeu déréférence à l'exécution

- HEAD de la décomp : `a1779196a` · Statut : **corrigée dans `5bf1d64bf`**
- Catégorie : exécution (trouvée sur Ryujinx : premier lancement du jeu lié)
- Symptôme : `src/dol/av/game_main.c:158-170`, les premières lignes de `main`, écrivent `0x4C000064`
  en 0x80000200 ... 0x80001300 (les vecteurs d'exception PowerPC,
  `base = (u32 *)((u32)0x40000000 << 1)`). Sur la Switch rien n'y est mappé : le jeu s'arrête sur
  un accès invalide en 0x80000000, 0,36 s après être entré dans `main`. Le même genre d'accès reste
  partout où un commentaire `fzgx-allow: A1` garde une adresse fixe que le code lit ou écrit hors
  MWCC (4 314 commentaires de ce type ; la plupart sont de simples constantes, certains de vrais
  accès, par exemple `rel/main_rel/memcard.c:14546` lit l'horloge du bus en 0x800000F8).
- Correction proposée : hors MWCC, omettre ce qui ne fait que configurer le PowerPC (les vecteurs
  d'exception), et faire passer chaque accès restant à la mémoire basse ou à un registre par un nom
  que le port définit : les externs de `hw_regs.h` (`__OSBusClock` pour 0x800000F8, comme
  `OS_BUS_CLOCK` le fait déjà) ou un hook `fzgx_platform_*`. Un relevé des sites
  `fzgx-allow: A1` déréférencés (pas comparés ni passés comme valeurs) en donne la liste.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; le jeu lié
  par le port dépasse la mise en place de `main` sur Ryujinx.

### M-031 · `memcard.c` déclare `__div2i` avec un diviseur 64 bits coupé en deux

- HEAD de la décomp : `a1779196a` · Statut : **corrigée dans `5bf1d64bf`**
- Catégorie : `type_mismatch` (trouvée quand le port a fourni les helpers du runtime CodeWarrior)
- Symptôme : `rel/main_rel/memcard.c:2918` déclare `extern u64 __div2i(u64, u32, u32);` et
  l'appelle en `__div2i(time, 0, bus_clock >> 2)` (`:14546`) : les paires de registres PowerPC d'un
  diviseur 64 bits écrites comme deux arguments 32 bits. `fn_12_2FE60.c:60` et `mwsfdfrm.c:121`
  déclarent le vrai `s64 __div2i(s64, s64)`, que le port définit. En AArch64, le diviseur se lit
  alors 0 (le port renvoie 0 au lieu de planter) : le temps mesuré est faux.
- Correction proposée : déclarer `s64 __div2i(s64, s64)` dans `memcard.c` et passer le diviseur
  en une seule valeur (`__div2i(time, (s64)(OS_BUS_CLOCK >> 2))`), ce qui règle aussi la lecture de
  0x800000F8 de M-030.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-032 · `memcard.c` appelle `CARDSetAttributesAsync` (`fn_80030754`) avec un prototype faux

- HEAD de la décomp : `a1779196a` · Statut : **corrigée dans `5bf1d64bf`**
- Catégorie : `type_mismatch` (trouvée quand le port a fourni les appels CARD que le jeu lie)
- Symptôme : `rel/main_rel/memcard.c` (et `memcard_regional.c`) déclarent
  `extern void fn_80030754(u8 value, void *data, int size, int mode);` et appellent
  `fn_80030754(obj->field0, obj->field14, 0x1c, 0)` (`memcard.c:5953`). La fonction est celle du SDK
  `s32 CARDSetAttributesAsync(s32 chan, s32 fileNo, u8 attr, CARDCallback callback)`
  (`dol/CARDGetSerialNo.c:61`) : le numéro de fichier part comme pointeur, l'attribut comme `int` et
  le callback comme un `int` 0, qui en LP64 ne remplit que la moitié basse du registre du callback.
- Correction proposée : la déclarer avec le prototype du SDK (`dolphin/card.h` pourrait le porter)
  et typer `field14` comme le numéro de fichier qu'il contient.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.
### M-033 · Bornes de l'arène gardées dans des mots de 32 bits : l'arène du jeu lié est coupée à 32 bits au démarrage

- HEAD de la décomp : `dbd185ab7` · Statut : **corrigée dans `94a17a97d`**
- Catégorie : `type_mismatch` (trouvée sur Ryujinx avec la trace de démarrage du port)
- Symptôme : des prototypes locaux que contredit `dolphin/os/OSArena.h` de la décomp :
  `dol/av/avsystem.c:151-153` (`u32 OSGetArenaHi(void)`, `void OSSetArenaLo(u32)`,
  `void OSSetArenaHi(u32)`), `dol/av/game_main.c:95` (`void OSSetArenaLo(u32)`),
  `dol/runtime/GCN_Mem_Alloc.c:8-11`, et des adresses d'arène gardées en `u32` (`var_r29` de
  `fn_80070538`, `lbl_801A6CF8`/`lbl_801A6CFC`, que `dol/data/lbl_801A6CF8.c` définit en `u32`).
  `fn_80070538` (`avsystem.c:462-494`) rend l'arène coupée à 32 bits : la trace montre
  `OSSetArenaLo(0xdc0)` et `OSSetArenaHi(0x2000dc0)` juste après `VIInit`, et chaque allocation
  suivante tombe dans de la mémoire non mappée (le jeu s'arrête en 0xFFFFF000 pendant `GXInit`).
- Correction proposée : remplacer les prototypes locaux par `dolphin/os/OSArena.h`, garder les
  adresses d'arène en `void *`/`uptr` (`var_r29`, `lbl_801A6CF8`, `lbl_801A6CFC` et leur unité de
  données).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur Ryujinx
  la trace montre les bornes de l'arène inchangées après `fn_80070538`.

### M-034 · `game_main.c` appelle le point d'entrée REL lu dans l'image comme un pointeur host

- HEAD de la décomp : `dbd185ab7` · Statut : **corrigée dans `94a17a97d`**
- Catégorie : `ptr_width` (trouvée en suivant le chemin de démarrage)
- Symptôme : `dol/av/game_main.c:13-16` pose `struct Module { u8 pad[0x34]; void *(*entry)(void); }`
  sur l'image REL et `fn_8000591C` appelle `((Module *)module)->entry()` (`:307`). Le mot en 0x34 est
  un champ 32 bits de l'en-tête REL : en LP64 l'appel lit 8 octets, dont la moitié est le champ
  suivant, et saute à une adresse sans signification. Le port résout les points d'entrée avec
  `fzgx_platform_module_entry`.
- Correction proposée : le lire via `FZGX_MODULE_ENTRY` (`rel_module.h`, M-008), comme le fait le
  chargeur de modules.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.

### M-035 · `mpv_lib.c` copie une table 32 bits qui contient un pointeur de fonction dans un tableau `uptr`

- HEAD de la décomp : `dbd185ab7` · Statut : **corrigée dans `94a17a97d`**
- Catégorie : `ptr_width` (trouvée à la lecture ; le module vidéo n'est pas encore atteint)
- Symptôme : `rel/movie_module/mpv_lib.c:140` copie 16 mots `u32` de `lbl_12_rodata_8E4` (qui
  contient un pointeur de fonction, `at_20`) dans `uptr lbl_12_bss_528C[25]` via des casts `u32 *` :
  en LP64 chaque case `uptr` reçoit deux mots de 32 bits, donc les cases lues ensuite
  (`[17]`-`[23]`) et le pointeur de fonction sont faux.
- Correction proposée : copier champ par champ (ou donner à la table rodata les mêmes cases `uptr`).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.
### M-036 · Déclarations qui contredisent la définition d'un autre fichier (ABI AArch64)

- HEAD de la décomp : `6416ee51c` · Statut : corrigée dans `67b9858e1` (passes `8b84a42c5`, `bc2779140`, `16c9cc500` ; vérifiée à `b7653b012`)
- Catégorie : ABI (trouvée sur Ryujinx, puis listée en entier avec la fusion de types de GCC à
  l'édition de liens)
- Symptôme : le jeu lié s'arrête en 0xFFFFF000 dans le démarrage de `fn_80071D30`
  (`dol/av/avdisp_head.c`). `avdisp_head.c:95-96` déclarent `fn_800725DC`/`fn_80072614` prenant un
  `AvDispColor` **par valeur** ; `dol/av/avdisp_state.c:37/65` les définissent avec `u32 *` et lisent
  `*arg0`. MWCC passe une structure par valeur via un pointeur vers une copie, donc les deux côtés
  concordaient sur PowerPC ; AArch64 passe une structure de 4 octets dans `w0`, et l'appelé
  déréférence la couleur comme une adresse. Dans le même fichier : `GXSetFog` (`fn_800377F8`) est
  déclarée `u32 (u32, void *, f32, f32)` (`:97`) contre `void (GXFogType, f32, f32, f32, f32, GXColor)`
  (`dol/gx/GXPixel.c:11`), et `GXSetProjectionv` est déclarée sans prototype (`:99`) et appelée sans
  son argument (`:383` ; ça ne marche aujourd'hui que parce que GCC laisse par hasard l'adresse du
  tableau dans `x0`).
  `make abi-check` du port (`src/tools/abi_check.py`) compile l'archive du jeu en `-flto` et laisse
  GCC comparer chaque déclaration à sa définition d'un fichier à l'autre : 2 476 incohérences sur
  1 909 symboles à `6416ee51c` ([abi_6416ee51c.md](reports/abi_6416ee51c.md)), par genre : structure par valeur contre
  pointeur 62, pointeur contre entier 32 bits 486, f32 contre f64 3, flottant contre entier 27, moins
  de paramètres déclarés que définis 482, sans prototype 4, objets déclarés avec un autre type 864,
  non lues 33, bénignes 515 (largeurs, signe, enums). Chaque cas dangereux est un plantage ou une
  valeur fausse qui attend sur son chemin ; le probe ne peut pas les voir (chaque fichier est
  cohérent à lui seul).
- Correction proposée : un seul prototype par fonction, dans un en-tête que les deux côtés incluent
  (les `extern` locaux retirés), pour que le compilateur vérifie chaque appel ; au moins pour les
  genres dangereux. `make abi-check` dans le port liste ce qui reste.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ;
  `make abi-check` du port ne signale plus de structure par valeur, de pointeur, de flottant ni de
  nombre d'arguments.
- Reste à `b58578e00` ([abi_b58578e00.md](reports/abi_b58578e00.md)) : 1 724 incohérences sur 1 309 symboles ;
  structure par valeur contre pointeur 38, pointeur contre entier 32 bits 188, f32 contre f64 2,
  flottant contre entier 5, paramètres manquants 79, sans prototype 2. La passe a aussi changé des
  appels en casts d'entiers 32 bits vers des pointeurs : les 75 avertissements `ptr_int_cast` des
  entrées automatiques ci-dessous sont nouveaux à cette HEAD (aucun à `6416ee51c`).
- Vérifiée à `b7653b012` ([abi_b7653b012.md](reports/abi_b7653b012.md)) : 1 366 incohérences sur 1 038 symboles,
  plus aucune ligne structure par valeur, pointer_storage, flottant ou sans prototype. Il en reste
  deux, sans effet sur AArch64, à corriger à la prochaine retouche de ces fichiers :
  `dol/perf/perf.c:105` déclare `fn_80034378` (`GXSetDrawSyncCallback`) avec un callback,
  `dol/gx/GXInit.c:86` le déclare `u32 (u32)` et passe 0 ; `rel/main_rel/bg_cas_b.c:121` déclare
  `int` les trois derniers paramètres de `GXInitTexObjLOD`, que la définition déclare
  `u8, u8, int`. Les avertissements `ptr_int_cast` tombent à 50 dans 10 fichiers.

### M-037 · Des pointeurs rangés dans des objets de 4 octets

- HEAD de la décomp : `b58578e00` · Statut : corrigée dans `16c9cc500` et `67b9858e1` (`abi-check` ne liste aucun `pointer_storage` à `b7653b012`)
- Catégorie : disposition des données (trouvée sur Ryujinx ; listée par `make abi-check` du port,
  genre `pointer_storage`)
- Symptôme : après la première passe de M-036, le jeu passe `fn_80071D30` et s'arrête sur un accès
  NULL dans `fn_80070774` (`dol/av/avsystem.c`), juste après `fn_800744F8`. `avdisp_head.c:72`
  déclare `extern AvDispEntry8 *lbl_801A6D2C;` et `fn_80071D30` y range un pointeur (`:166`), mais
  `dol/data/lbl_801A6D28.c:9` définit `u8 lbl_801A6D2C[4]`. L'écriture de 8 octets écrase l'objet
  suivant, `lbl_801A6D30` (la table des frame buffers que `fn_80070774` lit aussitôt), avec la moitié
  haute du pointeur : 0. L'objet touché dépend de la disposition de l'édition de liens (un build
  tracé ne plantait pas), donc chacune de ces définitions est une corruption mémoire en attente.
  `reports/abi_b58578e00.md` en liste 34 (section `pointer_storage`) : un pointeur, ou un tableau de
  pointeurs, déclaré sur un stockage `u32`/`s32`/`f32` ou `u8[4]`.
- Correction proposée : donner à chacune de ces définitions le type pointeur déclaré (ou `uptr`),
  pour que l'objet ait la taille d'un pointeur ; `fzgx data-import` pourrait émettre `uptr` pour les
  mots dont les relocations montrent qu'ils tiennent des adresses. Les objets que tous les fichiers
  déclarent `u32` et castent en pointeur ne sont pas dans la liste (GCC n'y voit aucune
  incohérence) ; les entrées automatiques `ptr_int_cast` ci-dessous en couvrent une partie.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ;
  `make abi-check` du port ne signale plus de `pointer_storage`.
### M-038 · Des structures du SDK recopiées avec leur disposition PowerPC

- HEAD de la décomp : `b7653b012` · Statut : corrigée dans `09f9e3d1a` (types du SDK, `include/dol/avfile.h` ; vérifiée à `555aac3ae` : `fze.str` reçoit un tampon de 0x280 octets et `fze.sample.rel` se lie)
- Catégorie : disposition des données (trouvée sur Ryujinx ; ni le probe ni `abi-check` ne peuvent
  la voir)
- Symptôme : une fois M-037 corrigée, le jeu ouvre `fze.str`, lui alloue 0 octet, puis ouvre
  `fze.sample.rel`, le lie comme « REL version 0 » et meurt sur un accès NULL.
  `dol/av/game_main.c:8` déclare son propre `DVDFileInfo`, `{ u8 pad[0x34]; u32 length; u8
  tail[0x10]; }` (0x48 octets), et `fn_80005858` (`:257`) passe à `DVDOpen` un objet local
  `{ u8 pad[0x34]; u32 size; }` (0x38 octets). Avec `<dolphin/dvd.h>` sur AArch64, `DVDFileInfo`
  fait 0x58 octets avec `length` à 0x4C : le jeu lit 0 à 0x34, lit 0 octet de chaque fichier, et
  `DVDOpen`/`DVDReadAsyncPrio` écrivent jusqu'à 0x20 octets au-delà de l'objet de l'appelant, sur la
  pile. Même motif : `rel/sample/_prolog.c:11` (`struct PrologFile { u8 pad[0x34]; u32 length; u32
  callback; }`, passée à `DVDOpen` et `fn_80006354`), `rel/main_rel/face.c:1060` (`LocalData { u8
  unk_0[0x34]; u32 size; }` passée à `DVDOpen`) et `dol/adx/gcci.c:15` (`DVDCommandBlock` en
  `u8 pad[0x30]`, 0x48 octets sur AArch64, dans son propre `DVDFileInfo`).
- Correction proposée : inclure `<dolphin/dvd.h>` et utiliser ses `DVDFileInfo`/`DVDCommandBlock`
  (lire `.length`) ; ne garder les versions à `pad` sous `#ifdef __MWERKS__` que si la sortie de
  MWCC en a besoin. Les autres structures du SDK que des fichiers redéclarent avec des `pad[]`
  (`OSThread`, `GXTexObj`, `DVDCommandBlock`...) méritent le même examen : un premier tri est
  `grep -rn "pad\[0x3[0-9A-F]\]" src`, comparé à la disposition de l'en-tête sur une cible 64 bits.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le port,
  le jeu journalise `DVDOpen(fze.str)` avec une allocation non nulle et lie `fze.sample.rel` sans
  « REL version 0 ».
### M-039 · `rel/sample/_prolog.c` construit le nom de fichier et déchiffre `line__.bin` dans l'ordre d'octets de l'hôte

- HEAD de la décomp : `555aac3ae` · Statut : corrigée dans `60666078c` (`include/fzgx_endian.h` ; vérifiée à `6a161fc74` : le jeu ouvre `enemy_line/line__.bin` et lie le module 1)
- Catégorie : boutisme (trouvée sur Ryujinx ; aucun diagnostic du compilateur ni d'`abi-check`)
- Symptôme : une fois M-038 corrigée, le jeu lie `fze.sample.rel`. Son `_prolog` ouvre alors
  `hxSry_lien/line__.bi` suivi de deux octets parasites, au lieu de `enemy_line/line__.bin`.
  `DVDOpen` ne trouve pas ce fichier, `file.length` reste indéfini et `OSAllocFromArenaHi` panique
  sur une demande de 1 Gio. Un modèle de `_prolog.c:44-63` dans les deux ordres d'octets donne
  exactement ces deux noms. Trois endroits lisent ou écrivent une valeur de plusieurs octets dans
  l'ordre de l'hôte, là où la version retail suppose le big-endian :
  - le nom : `:47` `*(u32 *)magic` (le littéral `"FUCK"` lu comme un mot), `:56`
    `*(u16 *)(name+8) = half`, `:62` `*(u32 *)(name+20) ^= 0x62A782`. Les `__stwbrx`/`__lhbrx` de
    `:47`, `:51` et `:55` sont des accès little-endian explicites, donc déjà portables ;
  - le déchiffrement : `:71-74` `data[i] ^= v1` combine par XOR des mots du disque, qui sont
    big-endian, avec une clé calculée dans l'ordre de l'hôte ;
  - l'en-tête du REL décodé : `:79-80` lisent `module->offset` (0x48, `fixSize`) et
    `module->size` (0x20, `bssSize`) directement dans des données big-endian. `module->entry`
    (`:84`) passe par `FZGX_MODULE_ENTRY` et ne pose pas de problème. `sample_lz_decode` lit son
    en-tête avec `__lwbrx` et ne pose pas de problème non plus.
  Vérifié sur `enemy_line/line__.bin` du GFZE01 de l'utilisateur (1 038 355 octets) : avec des mots
  big-endian, le déchiffrement donne un en-tête LZ de 1 038 347/2 221 812, qui se décode en un REL
  d'id 1, version 3, `bssSize` 0x8FEA4 et `fixSize` 0x1BA03C. Avec des mots dans l'ordre d'un hôte
  little-endian, l'en-tête LZ est déjà faux.
- Correction proposée : rendre ces accès big-endian quel que soit l'hôte :
  - lire le magic avec `(m[0] << 24) | (m[1] << 16) | (m[2] << 8) | m[3]` ;
  - écrire `half` avec `name[8] = half >> 8; name[9] = half;` ;
  - appliquer le XOR à `name[20..23]` octet par octet, avec `0x00`, `0x62`, `0xA7` et `0x82` ;
  - dans la boucle, charger chaque mot en big-endian, appliquer le XOR, puis le réécrire en
    big-endian ;
  - lire `bssSize` et `fixSize` dans l'image avec une lecture 32 bits big-endian.
  MWCC produit le même code pour ces écritures ; on peut aussi les garder sous
  `#ifndef __MWERKS__`. Une petite paire de fonctions de lecture et d'écriture big-endian dans un
  en-tête portable (à côté de `include/ppc_ops.h`) servirait aussi aux autres chargeurs qui lisent
  des structures du disque.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, le jeu logge `DVDOpen(enemy_line/line__.bin)` puis l'`OSLinkFixed` du module 1.
### M-040 · Les deux fiches de carte de `memcard.c` (`lbl_1_bss_716C8`) lues par des vues de tailles différentes

- HEAD de la décomp : `6a161fc74` · Statut : corrigée dans `9ea40de64` (`include/rel/main_rel/memcard_card.h` ; vérifiée à `1ffbd8eb0` : le jeu dépasse `DVDOpen(./font/fnt_asc_24x24.bin)`)
- Catégorie : disposition des données (trouvée sur Ryujinx ; ni le probe ni `abi-check` ne peuvent
  la voir, les vues sont des casts à l'intérieur d'un même module)
- Symptôme : une fois M-039 corrigée, le jeu déchiffre `line__.bin`, lie le module 1, exécute son
  `_prolog` et ouvre `./font/fnt_asc_24x24.bin`. La boucle d'attente DVD `fn_80006354`
  (`game_main_disc.c:307`) appelle alors le hook d'attente que le module a installé
  (`_prolog.c:288`, `fn_80006AEC(fn_1_B7E48)`), et `fn_1_B7E48` (`memcard.c:11621`) déréférence un
  pointeur invalide : accès invalide à 0xFD000000. L'objet est défini
  `static fn_1_AAB98_Entry lbl_1_bss_716C8[2]` (`memcard.c:3467`), mais le fichier le lit à
  travers d'autres vues :
  - `Ent` (`:661`) ;
  - `DriverEntry` (`:726`) ;
  - `CardTask` (`:5982`) ;
  - `fn_1_B4AC0_Channel` (`:2130`) ;
  - `Obj_1_bss_716C8` (`include/rel/main_rel/memcard.h:24`), avec la seconde fiche à `+ 0xA0`
    (`:10578`, `:10681`) ou à `pad_A0` (`:11629`) ;
  - `memcard_regional.c:553` (`s8 [320]`, fiche `index * 0xa0`).
  Ces vues concordent sur PowerPC (0xA0 par fiche) et divergent sur AArch64, mesuré avec le GCC de
  devkitA64 :

  | Vue | Taille d'une fiche | `unk_24` |
  |---|---|---|
  | `fn_1_AAB98_Entry` (la définition) | 0xB0 | 0x30 |
  | `DriverEntry`, `fn_1_B4AC0_Channel` | 0xA8 | |
  | `Ent` | 0xA0 | |
  | `Obj_1_bss_716C8` | 0x148 pour les deux fiches | 0x28 (seconde fiche 0xCC) |

  `fn_1_B7E48` lit donc `unk_24` à 0x28 et 0xCC, là où la définition le range à 0x30 et 0xE0.
  `Obj_1_bss_716C8` déclare aussi `u32 unk_C` là où la définition a `void *unk_C`.
- Correction proposée :
  - donner à `lbl_1_bss_716C8` un seul type de fiche dans un en-tête (le `fn_1_AAB98_Entry` de la
    définition, avec ses pointeurs) ;
  - faire indexer `[0]`/`[1]` de ce type par toutes les fonctions, au lieu d'une vue privée, d'un
    décalage `+ 0xA0`/`* 0xa0` ou de `pad_A0` ;
  - donner la même déclaration à `memcard_regional.c`.
  Les offsets retail peuvent être vérifiés sous MWCC avec `CHECK_OFFSET`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, le jeu dépasse `DVDOpen(./font/fnt_asc_24x24.bin)`.
### M-041 · Des décodeurs LZSS renvoient l'adresse d'une variable locale (`return &size;`)

- HEAD de la décomp : `1ffbd8eb0` · Statut : corrigée dans `245e49a7d` (vérifiée à `e713847de` : la première police se décode). Le risque d'aliasing relevé par la décomp est fermé côté port : le code du jeu est compilé avec `-fno-strict-aliasing` (`src/tools/compile_game.py`)
- Catégorie : comportement indéfini (trouvée sur Ryujinx ; le jeu est compilé avec `-w`, qui cache
  le `-Wreturn-local-addr` de GCC)
- Symptôme : une fois M-040 corrigée, le jeu charge `./font/fnt_asc_24x24.bin` et meurt sur un accès
  NULL dans `fn_1_12860` (`live_camera.c`). Trois décodeurs LZSS finissent par `return &size;`,
  l'adresse de leur propre variable locale `size`, et leurs appelants la lisent après le retour :
  - `live_camera.c:3956` (`fn_1_1289C`), lu par `fn_1_12860` (`return fn_1_1289C(...)[0];`). Le
    commentaire à cet endroit dit que le bogue de durée de vie retail est gardé exprès ;
  - `som.c:151` (`fn_1_1304C`), lu par `live_camera.c:4057` (`fn_1_12F78`) et `:4071`
    (`fn_1_12FD4`) ;
  - `rel/sample/_prolog.c:186` (`fn_18_444`), lu par `sample_lz_decode` (`:109`), dont `_prolog`
    ignore le résultat.
  Sur PowerPC, l'appelant lisait l'emplacement de pile mort avant que quoi que ce soit ne l'écrase.
  GCC considère l'adresse d'une variable locale morte comme invalide : il renvoie NULL, et là où il
  insère l'appel en ligne, il compile la lecture en piège (`mov x0, #0; ldr w0, [x0]` à la fin de
  `fn_1_12860`).
- Correction proposée : hors MWCC, renvoyer la valeur par un stockage qui survit à l'appel, par
  exemple `static u32 fzgx_size; fzgx_size = size; return &fzgx_size;` sous `#ifndef __MWERKS__`.
  Mieux encore, donner aux trois décodeurs un résultat `u32` là où les appelants le permettent.
  MWCC garde le code retail.
- À regarder aussi : GCC a transformé deux autres chemins en écriture ou en lecture via NULL.
  `movie_module/sfh_main.c:155` (`fn_12_3310C`) écrit `last->used` quand aucune entrée libre n'a
  été trouvée et que `last` vaut encore 0. `replay.c` (`fn_1_F2820`, à partir de `:165`) lit
  `entry` alors qu'il vaut encore NULL. Ce sont peut-être des chemins retail jamais exécutés ;
  compiler les sources du jeu avec `-Wreturn-local-addr -Wnull-dereference` liste ces cas.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; le
  `aarch64-none-elf-objdump -d` de `live_camera.o` ne montre plus, dans `fn_1_12860`, de
  `mov x0, #0x0` suivi d'une lecture de `[x0]` ; sur le port, le jeu dépasse la première police.
### M-042 · Les appelants du chargeur de fichiers (`fn_1_45730`) passent des tampons à la taille PowerPC pour `LoadFile`

- HEAD de la décomp : `e713847de` · Statut : corrigée dans `c43b274fa` (`include/rel/main_rel/loadfile.h` ; vérifiée à `8e3151434` : chaque appelant déclare un `LoadFile`. Le jeu s'arrête toujours à la même allocation, pour une autre raison : M-043)
- Catégorie : disposition des données (trouvée sur Ryujinx ; les appelants déclarent `fn_1_45730`
  avec `void *` ou un type privé, donc ni le probe ni `abi-check` ne comparent l'objet)
- Symptôme : une fois M-041 corrigée, le jeu décode sa première police. Ensuite `fn_1_47AD4`
  (`bitmap.c:57`, appelée par `fn_1_479B0` dans le `_prolog` de main_rel) demande 0x60000000 octets
  à `OSAllocFromArenaLo`, et l'arène panique. `fn_1_45730` (`load.c:405`) remplit un `LoadFile`
  (`load.c:19` : `kind`, `AvFile file`, `LoadEntry entry`), et `fn_1_45B2C` (`load.c:675`) renvoie
  `entry.size` ou la longueur de l'`AvFile`. Depuis que M-038 a donné à `AvFile` son vrai
  `DVDFileInfo`, un `LoadFile` fait 0x88 octets sur AArch64 (`entry` à 0x70, `entry.size` à 0x80,
  mesuré avec le GCC de devkitA64). Les appelants déclarent encore la taille PowerPC : le chargeur
  écrit jusqu'à 0x30 octets au-delà de leur objet sur la pile, et `fn_1_45B2C` lit `entry.size` dans
  ce qui se trouve là. Appelants et objet passé :
  - `u8 [0x5C]` :
    - `bitmap.c:66`, sous le nom `Sig_1_47AD4_Info` ;
    - `som.c:45` ;
    - `bg_common.c:2265` ;
    - `stcoli.c:522` ;
    - `ghost.c:1114-1115` ;
    - `title/operation.c:3911` ;
    - `title/operation_regional.c:110`.
  - `u8 [0x58]` : `mdlload.c:137`, `:182`.
  - `u8 [0x60]` :
    - `mdlload.c:229` ;
    - `archive.c:440`, `:645` ;
    - `background.c:5842` ;
    - `customize/emblem.c:504`.
  - `struct { u32 a[24]; }` : `_prolog.c:631`.
  - Types privés, à comparer avec `LoadFile` :
    - `LoadResult` (`emb_paste_editor.c:2378`, `enemy_ctrl_c.c:1491`, `enemy_ctrl.c:2261`) ;
    - `SelArcInfo` (`sel.c:2724`) ;
    - `FileInfo` (`memcard.c:13706`) ;
    - `MovieLoadResult` (`movie.c:983`) ;
    - `File_72C0` (`interview.c:143857`) ;
    - `res` dans `car.c:5715` ;
    - `Sig_fn_1_45730_LoadResult` (`include/game/main_rel/live_camera_types.h:38`, utilisé par
      `live_camera.c`).
- Correction proposée :
  - déplacer `LoadFile`/`LoadEntry` dans un en-tête (par exemple `include/rel/main_rel/load.h`),
    avec les prototypes de `fn_1_45730`, `fn_1_45850`, `fn_1_458A0`, `fn_1_45964`, `fn_1_45B2C` et
    `fn_1_45B68` qui prennent un `LoadFile *` ;
  - faire déclarer un `LoadFile` à chaque appelant, et retirer ses prototypes locaux et ses types
    privés.
  Les tailles retail peuvent rester sous MWCC si un tableau d'octets est nécessaire pour le
  matching.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, le second `OSAllocFromArenaLo` de `fn_1_47AD4` demande la taille du fichier et le jeu
  continue.
### M-043 · Les objets retail découpés en copies par fonction sont des zones mémoire séparées une fois liés (R2)

- HEAD de la décomp : `8e3151434` · Statut : **corrigée** pour GFZE01 (PAL et JP non comptés ; `a9e87bf76` : l'état de `load.c` est un seul objet typé par objet retail ; `b0c619d57` : `tools/portable/scaffold_alias.py` fait de 2 115 des 2 991 copies sans pointeur des alias de leur propriétaire hors MWCC. À `ddd53323b`, `link_game.py` compte 118 objets dédoublés, contre 489, et `lbl_1_bss_384D8` n'en fait plus partie ; 80 à `ee372625b` selon ce décompte. Depuis `ee372625b`, l'outil voit aussi les copies nommées `<fonction>__lbl_*` et compte la définition retail comme une zone de plus : 254 (bss 142, data 99, rodata 13), à commencer par M-050 ; 123 à `9c81825b4` après `bcd0c2a9d`) À `537217cfe` (2026-12-27), la décomp propose de la fermer : les copies restantes sont sans effet (son décompte, GFZE01 seulement : 14 objets, 35 stockages en trop ; PAL et JP non comptés). `link_game.py` du port y compte 8 objets : sept mots `.rodata` en lecture seule et `lbl_1_data_4568`, le texte d'un menu dans `live_camera.c` ; `lbl_1_bss_384D8` n'en fait pas partie.
- Catégorie : propriété des données (le point R2 du périmètre de la décomp ; trouvée sur Ryujinx,
  mesurée par `link_game.py`)
- Symptôme : une fois M-042 corrigée, `fn_1_47AD4` demande toujours 0x60000000 octets à l'arène. Le
  fichier vient de la table de chargement de main_rel (`LoadFile.kind` 1, aucun `DVDOpen` dans le
  log), et cette table n'est pas un seul objet. `fn_1_46144` (`load.c:1022`) écrit ses
  emplacements dans `fn_1_46144__fn_1_46144_fzgx_obj_lbl_1_bss_384D8`. `fn_1_45730` (`load.c:410`)
  lit `lbl_1_bss_384D8`, défini par `data/lbl_1_bss_384D8.c`, que `load_regional.c` et
  `motasglist_b.c` utilisent aussi. Neuf autres fonctions définissent chacune leur propre copie :
  - `fn_1_442D8` ;
  - `fn_1_45BF0` (`:706`) ;
  - `fn_1_46838` (`:1302`) ;
  - `fn_1_46A60`/`fn_1_46B44` (`:1473`) ;
  - `fn_1_46BA0` ;
  - `fn_1_46BFC` ;
  - `fn_1_46EE8` ;
  - `fn_1_4706C` ;
  - `fn_1_47330`.
  Le build de matching lie chaque copie à l'adresse retail. Liées comme du C, les onze sont des
  zones mémoire différentes : ce que le chargeur d'archives enregistre n'est jamais vu par le
  lecteur, qui lit ce que contient sa propre copie. Plusieurs de ces copies utilisent en plus une
  vue d'emplacement de 0x10 octets, alors que `LoadEntry` fait 0x18 en LP64.
- Ampleur : `docs/reports/link_8e3151434.md`, section « Retail objects defined more than once », liste 489
  objets de données retail qui ont deux copies ou plus, sur les 3 876 objets compilés :
  - main_rel : 289 dans `.bss`, 20 dans `.data` ;
  - customize : 86 dans `.bss`, 11 dans `.data` ;
  - interview : 60 dans `.bss`, 1 dans `.data` ;
  - title : 18 dans `.bss` ;
  - movie_module : 3 dans `.bss`, 1 dans `.rodata`.
  Jusqu'à 23 copies pour un même objet (`lbl_17_bss_0`) ; 473 de ces objets sont dans l'ELF du jeu.
  Chacun est un état que le jeu peut écrire dans une fonction et lire dans une autre.
- Correction proposée (R2) : une seule définition par objet retail, avec son vrai type, dans la
  source qui le possède (ou son unité de données), et `extern` partout ailleurs. Les copies
  `fzgx_obj_*` et les membres `__fzgx_offset_*` ne restent que sous MWCC, là où les primers de
  disposition en ont besoin. Commencer par `lbl_1_bss_384D8` et le reste de l'état de `load.c`
  (`lbl_1_bss_384C0`/`384D0`, `3DCDC`, `3DCE4`, `3DD28`), dont le jeu a besoin pour charger le
  moindre fichier archivé. Le `split_objects` de `link_game.json` donne la liste complète, avec le
  nom de chaque copie.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `make link-game` ne liste plus `lbl_1_bss_384D8` et le décompte baisse ; `fn_1_47AD4`
  obtient une vraie taille de fichier.
### M-044 · Le chargeur de banques de textures de `bitmap.c` lit l'en-tête big-endian du disque en ordre natif et range des pointeurs dans des mots de 32 bits

- HEAD de la décomp : `ddd53323b` · Statut : corrigée dans `50f0155f9` (vérifiée à `a8529f28e` : après `DVDFastOpen(92)`, le jeu demande 0x260 octets à l'arène, soit 19 << 5)
- Catégorie : boutisme et largeur des pointeurs (trouvée sur Ryujinx). C'est le premier analyseur
  d'asset que le jeu atteint. Décision du propriétaire (2026-12-01) : le code du jeu lit les données
  du disque en big-endian avec `include/fzgx_endian.h`, et le port ne convertit aucun fichier.
  Chaque analyseur que le jeu atteindra ensuite fera l'objet d'une entrée comme celle-ci.
- Symptôme : avec la correction de `load.c` (M-043), le jeu ouvre `bmp_e/bmp_com.tpl.lz`
  (`DVDFastOpen(92)`, 0x6AC5 octets) et le décompresse, puis `fn_1_47AD4` (`bitmap.c:57`) demande
  0x60000000 octets à `OSAllocFromArenaLo`. La banque contient 19 textures : `*(u32 *)hdr` à `:117`
  lit en ordre natif le compteur big-endian, 19 devient 0x13000000, et 0x13000000 << 5 donne
  0x60000000. Vérifié sur le fichier de l'utilisateur : un compteur de 19 et des entrées de 16
  octets `{u32 flags; u32 offset; u16 width; u16 height}` (la première : flags 5, offset 0x140,
  12x12). Deux problèmes dans la même fonction :
  - ordre des octets : le compteur (`:118`) et les champs `unk_0`/`unk_4`/`unk_8`/`unk_A` de
    chaque entrée (`Tex_1_47AD4_Entry`, `:124-128`) sont lus en ordre natif dans des données
    big-endian ;
  - largeur des pointeurs : `fn_1_47AD4` utilise une vue privée `Obj_1_47AD4_Arg0` (`:55-62`,
    `u32 unk_20`) et des offsets bruts dans `dst`, au lieu de `BitmapResource`/`BitmapImages`
    (`include/rel/main_rel/bitmap_resource.h`, qui déclarent `images`, `info` et `textures`
    comme des pointeurs) :
    - `*(u32 *)(dst+4) = hdr+4` (`:118`) tronque un pointeur que `:124` relit comme
      `*(uptr *)(dst+4)` ;
    - `*(u32 *)(dst+0xC) = OSAllocFromArenaLo(...)` (`:119-120`) tronque le tableau d'objets de
      texture que `:128` relit comme `*(uptr *)(dst+0xC)` ;
    - `arg0->unk_20 = dst` (`:133`, et les lectures de `:96` et `:111`) garde la banque dans un
      `u32`.
    Sur le port, l'arène est au-dessus de 4 Gio : chacune de ces écritures perd l'adresse.
- Correction proposée :
  - typer `dst` en `BitmapImages *` et `arg0` en `BitmapResource *` ;
  - lire le compteur et les entrées avec `FZGX_BE32_LOAD` et une lecture 16 bits big-endian, et
    ranger le compteur en ordre hôte dans `BitmapImages.count`. Sur le port, l'en-tête de la
    banque reste tel qu'il a été lu sur le disque, et seul le `BitmapImages` côté hôte contient des
    valeurs en ordre hôte ;
  - faire de `info` et `textures` des pointeurs.
  Si d'autres fonctions parcourent directement dans le fichier les `BitmapImageInfo` (les entrées
  de 16 octets), il leur faut les mêmes lectures big-endian, ou une copie des entrées en ordre hôte
  faite ici. `include/rel/main_rel/bitmap_resource.h` et les voisines de `fn_1_47AD4` dans
  `bitmap.c` (les autres chargeurs de banques `.tpl.lz`) sont les endroits à regarder.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, le `OSAllocFromArenaLo` qui suit `DVDFastOpen(92)` demande 19 << 5 = 0x260 octets.
### M-045 · Deux chargeurs LZSS construisent leur en-tête dans un registre et le relisent avec `__lwbrx`

- HEAD de la décomp : `a8529f28e` · Statut : corrigée dans `fc7a0bfba` (vérifiée à `0c06854e3` : le log montre `mmu: 0x23800000-0x23806000 mapped` après `DVDFastOpen(1362)`)
- Catégorie : boutisme (trouvée sur Ryujinx : l'image de l'émulateur se fige et le log s'arrête)
- Symptôme : une fois M-044 corrigée, le jeu ouvre `game/cardata.lz` (`DVDFastOpen(1362)`,
  0x171A octets) dans `fn_1_95C` (`_prolog.c:742` de main_rel). Il ne logue ensuite plus rien, pas
  même le chien de garde du port, et l'image de Ryujinx se fige ; la ligne `mmu:` du mapping qui
  suit le chargement n'arrive jamais. `fn_1_12B88` (`live_camera.c:4087-4096`) lit l'en-tête LZSS
  de 8 octets un octet à la fois dans un registre, octet de poids fort en premier
  (`hdr[0] = b0 << 24 | b1 << 16 | b2 << 8 | b3`), le range dans `u32 hdr[2]` et le relit avec
  `__lwbrx(hdr, 0)` :
  - sur PowerPC, l'écriture est big-endian, donc `__lwbrx` donne `b0 | b1 << 8 | …`, la valeur
    little-endian du fichier ;
  - sur un hôte little-endian, l'écriture est little-endian, donc `__lwbrx` donne la valeur telle
    qu'elle a été assemblée, octets inversés.
  Pour le `cardata.lz` de l'utilisateur, cela donne `end` 0x12170008 au lieu de 0x171A, et `size`
  0x9A540000 au lieu de 0x549A. La boucle tourne alors environ 300 millions de fois : elle lit
  au-delà du fichier et écrit via `dst` bien au-delà des 0x549A octets de sortie, sous le haut de
  l'arène. C'est cet écrasement qui réduit tous les threads au silence. `som.c:80-90`
  (`fn_1_1304C`) fait la même chose avec `header[]` et `fn_1_1361C`. Le commentaire de
  `live_camera.c:4086` dit que l'en-tête est big-endian dans le flux ; il est little-endian, ce que
  supposent les `__lwbrx` des autres lecteurs LZSS sur les octets bruts.
- Correction proposée : assembler directement la valeur little-endian,
  `end = (b0 | b1 << 8 | b2 << 16 | b3 << 24) + 8`, et de même pour `size`. Ou bien lire les
  8 octets dans un `u8 hdr[8]` et utiliser `__lwbrx(hdr, 0)`/`__lwbrx(hdr, 4)` comme les autres
  décodeurs. Sous MWCC, l'une ou l'autre écriture peut garder la forme retail si la sortie change.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, le log montre `mmu: 0x23800000-0x23806000 mapped to …` après `DVDFastOpen(1362)`.
### M-046 · `adx_tlk.c` efface un handle ADXT avec sa taille PowerPC (`memset(…, 0, 192)`)

- HEAD de la décomp : `0c06854e3` · Statut : **corrigée dans `1bf8c8bf2`** (`memset(…, 0, sizeof(ADXTHandle))` à `adx_tlk.c:804` et `:826` ; vérifié à `e40aa622b`)
- Catégorie : disposition des données (trouvée en traçant le démarrage du son sur Ryujinx)
- Symptôme : `fn_8004CD70` (création ADXT, `dol/adx/adx_tlk.c:883`) prend un emplacement libre de
  `lbl_80178CBC` et l'efface avec `memset(v2, 0, 192)` ; le chemin de destruction fait de même à
  `:861`. 192 (0xC0) est la taille PowerPC d'un `ADXTHandle`. Sur AArch64, il fait 0x118 octets
  (mesuré avec le GCC de devkitA64 : le handle contient les pointeurs du flux, du décodeur, du
  rendu et des stream-joints de sortie), donc les 0x58 derniers octets gardent ce qu'un handle
  précédent y a laissé. Un emplacement détruit puis recréé démarre alors avec des pointeurs
  périmés. La table est en `.bss`, donc la première utilisation de chaque emplacement est propre ;
  ce n'est pas ce qui arrête le jeu aujourd'hui (c'est M-047), mais
  le moteur de son crée et détruit des handles ADXT pour chaque flux.
- Correction proposée : `memset(handle, 0, sizeof(ADXTHandle))` aux deux endroits (MWCC y donne
  192, donc le code retail ne change pas). Une recherche d'autres `memset(…, 0, <littéral>)` sur
  des structures contenant des pointeurs dans `src/dol/adx` et `src/dol/sasnd` vaut la peine en
  même temps.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent.
### M-047 · Des objets déclarés plus grands que leur définition sur AArch64 (180, à commencer par la table des pistes du moteur de son)

- HEAD de la décomp : `0c06854e3` · Statut : **corrigée dans `b80cc72c9`** (`make abi-check` à `ee372625b` : plus aucun débordement ; avant, `1bf8c8bf2`, vérifié à `e40aa622b` : 7 débordements sur 180 restent, plus de ligne `OSCheckHeap: Failed`, le démarrage du son entre dans `fn_8004CD70` et s'y arrête sur M-048)
- Catégorie : disposition des données (trouvée sur Ryujinx ; mesurée par le nouveau genre
  `overflow` de `make abi-check`)
- Symptôme : une fois M-045 corrigée, le jeu démarre le son (`fn_1_9FFD8`, `sound.c`) et meurt sur
  un accès NULL. L'endroit changeait d'un build à l'autre : chaque build de trace dispose les
  objets du jeu autrement, donc l'écrasement touchait autre chose, ou plus tard. Ce n'est pas une
  concurrence. `include/sasnd/sasnd.h:485` déclare `SndTrack lbl_80192D68[16]` ; sur AArch64,
  `SndTrack` fait 0x58 octets (son pointeur `regions`), soit 0x580 pour la table.
  `dol/data/lbl_80192D68.c:8` définit `u8 lbl_80192D68[1344]`, la taille PowerPC 0x540.
  `fn_800631EC` (`sasnd_track.c:913`, appelée par `fn_80068BFC`) initialise les 16 pistes, et les
  `voices` de la piste 15 débordent de 0x40 octets au-delà de la définition. Dans l'édition de liens
  du port, c'est là que se trouve l'état du tas (`lbl_801A6730`, le contexte de tas actif, puis
  `ArenaEnd`, `ArenaStart`, `HeapArray`). Ces variables reçoivent le motif `00 00 ff ff` : le tas
  bascule vers un contexte qui n'existe pas, `HeapArray` devient 0xFFFF0000FFFF0000 (la valeur du
  dump de registres de Ryujinx), et le log montre `OSCheckHeap: Failed HeapArray in 848` avant
  l'écriture à NULL.
- Ampleur : `docs/reports/abi_0c06854e3.md`, section `overflow`, liste 180 déclarations dont la taille
  déclarée, mesurée par une sonde `sizeof` compilée pour AArch64, dépasse celle de l'objet qui les
  définit :
  - movie_module : 86 ;
  - `src/dol` : 48 (dont `Ecb`, `WaitingQueue`, `AlarmQueue` et `gTRKState`) ;
  - main_rel : 26 ;
  - customize : 6 ;
  - sel, profile et interview : 4 chacun ;
  - title : 2.
  La plupart sont une unité de données qui définit encore la taille PowerPC (`u8[N]`, `u32`) pour
  un objet qu'un en-tête ou une source déclare avec des pointeurs. Certaines sont des déclarations
  qui couvrent plusieurs objets retail que l'unité de données définit séparément (`lbl_17_bss_0`,
  déclaré sur 0x100 octets pour une définition d'un octet) ; celles-là supposent que l'édition de
  liens les garde côte à côte et dans l'ordre.
- Reste à `e40aa622b` (`docs/reports/abi_e40aa622b.md`, section `overflow`) : `lbl_12_bss_7C64`
  (`sfd_set.c:9`, 0x448 sur 0x258), `lbl_17_bss_0` (interview), `lbl_1_bss_38460` (`game.c:5268`),
  `lbl_1_bss_7B180` (état des fantômes, 0x3BDC sur 0x8), `lbl_1_bss_8E518` (`sel_static_disp.h:11`),
  `lbl_1_rodata_6780` (`phys.c:320`) et `lbl_3_rodata_768` (`toolkit_b.c:9306`).
  Les lignes de `src/dol` qu'un passage sur toutes les sources fait apparaître (`RunQueue` dans
  `dol/os/OSThread.c`, reset OS, PAD, AI, ARQ, AX, GX, MIX) sont dans des fichiers que le port
  remplace par sa propre couche plateforme : les 65 sources de `port_clash` et `libc_clash` dans
  `link_game.json` ne sont pas liées, donc `make abi-check` les écarte. Les corriger ne fait pas de
  mal, mais le port ne les attend pas.
- Correction proposée : définir chaque objet avec le type que déclarent ses utilisateurs
  (`SndTrack lbl_80192D68[16]` dans `dol/data/lbl_80192D68.c`, en incluant `sasnd.h`), ou garder le
  tableau d'octets sous MWCC seulement. Là où une déclaration couvre plusieurs objets retail, leur
  donner une seule définition. `make abi-check` sur le port liste ce qui reste ; son décompte
  `overflow` doit tomber à 0.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de ligne `OSCheckHeap: Failed`, et `fn_1_9FFD8` dépasse `fn_8004CD70`.

### M-048 · Des tables d'interface CRI définies avec des mots réservés de 32 bits, lues avec des cases de la taille d'un pointeur

- HEAD de la décomp : `e40aa622b` · Statut : **corrigée dans `bb961e5a9`** (vérifié à `cce01cffc` : le démarrage du son dépasse `fn_8004CD70`)
- Catégorie : disposition des données (trouvée sur Ryujinx, après M-047)
- Symptôme : le démarrage du son entre maintenant dans la création ADXT (`fn_8004CD70`) et
  s'arrête sur une écriture à NULL dans `fn_80057DB8` (`dol/adx/sj_rbf.c:64`). `fn_8004B4E0` →
  `adxstm_CreateIn` demande au stream joint combien il contient de données par
  `src->vtbl->get_count(src, 0)` (`adx_stmc.c:610`). La table du lecteur (`adx_stmc.c:568`) place
  `get_count` après 9 cases de pointeur, à 72 sur AArch64 (0x24 sur PowerPC). La table lue est
  `lbl_80132300` (`sj_rbf.c:406`), définie par `include/dol/data/lbl_80132300.h:7` : trois mots
  `u32`, puis les pointeurs de fonction. Sur AArch64 ces mots prennent 12 octets plus 4 de
  remplissage, donc l'offset 72 contient la 8e fonction de la table, `fn_80057DB8` (`get_chunk`,
  quatre arguments), au lieu de la 7e, `fn_80058380`. `fn_80057DB8` est appelée avec deux
  arguments et écrit son résultat par le quatrième, absent (`x3` = 0).
- Même disposition, même risque : `lbl_801322D0` (`lbl_801322D0.h:7`, que le stream joint mémoire
  installe à `sj_mem.c:289`) et le `lbl_12_data_D38` du lecteur vidéo (`lbl_12_data_D38.h:7`), que
  `mwsfdcre.c:231` lit comme `void *reserved[3]` suivi des fonctions. `make abi-check` ne voit pas
  les deux premières : le lecteur atteint la table par le pointeur d'un objet, pas par son nom. Un
  balayage des en-têtes de données à la recherche de structures qui commencent par des mots de
  32 bits puis continuent par des pointeurs de fonction liste aussi `lbl_1_data_1D62C` (3 mots) et
  `lbl_12_rodata_E34` (2), à regarder ; celles qui ont 8 mots ou plus en tête ressemblent à des
  enregistrements de données, pas à des tables d'interface.
- Correction proposée : donner aux trois mots réservés la taille d'un pointeur dans ces types de
  données (`void *at_0;` …, ou `uptr`), comme les déclarent les lecteurs ; MWCC leur donne les
  mêmes 4 octets, donc les données retail ne changent pas.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `offsetof(Data_lbl_80132300, at_24)` vaut 72 et le jeu dépasse `fn_8004CD70`.

### M-049 · Des valeurs utilisées depuis des fonctions définies `void` (à commencer par `fn_80071794`, le crochet d'allocation de l'affichage)

- HEAD de la décomp : `cce01cffc` · Statut : **corrigée dans `7e43d7b89`** (vérifié à `ee372625b` : le jeu dépasse `fn_8007785C` ; il reste 6 lignes `void_return` sur 105, voir plus bas)
- Catégorie : convention d'appel (trouvée sur Ryujinx, après M-048 ; mesurée par le genre
  `void_return` de `make abi-check`)
- Symptôme : après le démarrage du son, le `_prolog` de main_rel (`fn_1_ECC` → `fn_1_A96FC` →
  `fn_1_451C`) appelle `fn_8007785C` (`dol/av/avdisp_mat.c:1047`), qui alloue les tables de
  matrices par `fn_80071794` et meurt sur une écriture à l'adresse 0. `avload.c:427` définit
  `void fn_80071794(u32)`, dont le corps appelle le crochet d'allocation `lbl_801A6D0C` sans
  argument (`avload.c:428`). Sur PowerPC, la taille reste dans r3 pour le crochet, et le résultat
  du crochet reste dans r3 pour l'appelant, qui déclare `u32 fn_80071794(u32)`
  (`avdisp_mat.c:1045`, `avdisp_tail.c:90`). Sur AArch64, GCC charge l'adresse du crochet par x0 :
  le crochet reçoit donc cette adresse comme taille, échoue et renvoie 0. La boucle de
  `avdisp_mat.c:1064` écrit ensuite à travers ce 0.
- Deux autres défauts dans la même fonction, que la correction fera apparaître :
  - le résultat est un pointeur gardé dans un `u32` (le `mov w0, w0` après chaque appel le
    tronque) ;
  - la table des pointeurs de matrices est dimensionnée `count * 4` (`:1055`, `:1061`) et remplie
    d'entrées de 32 bits (`:1064`), alors que `avdisp_tail.c:72` la lit comme `void **`, 8 octets
    par entrée.
- Ampleur : la fusion de types de GCC à l'édition de liens ne signale pas une déclaration qui ne
  diffère de sa définition que par un retour `void`. `abi_check.py` balaie donc aussi les sources du
  jeu à la recherche de valeurs utilisées depuis des fonctions définies `void`.
  `docs/reports/abi_cce01cffc.md`, section `void_return`, liste 105 utilisations de ce genre pour 86
  fonctions : 46 où les paramètres diffèrent aussi (lignes de GCC), 59 trouvées par le balayage. La
  plupart sont des enveloppes qui finissent par un appel (`fn_80041530`, `adx_sjd.c:262` : des
  accesseurs du décodeur ADX que lit le serveur du son ; `fn_1_12A32C`, `archive.c:427`, dont
  `car.c`, `rob.c` et `sel.c` gardent le résultat ; `camera_forward_status`, `camera.c:721`). Elles
  ne marchent sur AArch64 que tant que GCC fait de cet appel un appel terminal avec x0 intact.
- Correction proposée : donner à chaque fonction le type de retour que déclarent ses appelants et
  renvoyer (`return`) la valeur de l'appel qui la termine (`void *fn_80071794(u32 size)`, qui
  renvoie le résultat du crochet appelé avec `size` ; le type du crochet prend une taille et renvoie
  un pointeur). Dans `fn_8007785C`, garder les résultats dans des pointeurs et dimensionner la table
  à `count * sizeof(void *)`, dans le chemin du tas comme dans celui de l'arène. MWCC génère le même
  code pour les enveloppes.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, le décompte `void_return` de `make abi-check` tombe à 0 et le jeu dépasse `fn_8007785C`.
- Reste à `ee372625b` (`docs/reports/abi_ee372625b.md`) : `fn_1_407C` (utilisée par `option/_prolog.c:1539`),
  `fn_80046718` et `fn_80046738` (`adx_sje.c:355`, `:326`), `mathutil_mtxA_rotate_x`/`_y`/`_z`
  (`game.c:5441`, `driver.c:624`, `game.c:5443`). À regarder ; aucune n'est sur le chemin que le
  jeu prend aujourd'hui.

### M-050 · L'état de mode de main_rel : `fn_1_ECC` lit ses propres copies, et `fn_1_E9C` écrit 16 octets à partir d'un objet de 2 octets

- HEAD de la décomp : `ee372625b` · Statut : **corrigée dans `bcd0c2a9d`** (vérifié à `9c81825b4` : le log montre `DVDOpen(fze.title.rel)`)
- Catégorie : propriété des données (R2, comme M-043 ; trouvée sur Ryujinx, après M-049)
- Symptôme : après la mise en place de l'affichage, le `_prolog` de main_rel charge le module du
  premier mode de jeu : `fn_1_A96FC` (`driver.c:2502`) formate `fze.%s.rel` avec l'entrée de table
  que choisit `lbl_1_bss_960`, et obtient `fze.advertise.rel`, l'entrée 0, que le disque USA n'a
  pas. `OSPanic` suit, et le port revient à son launcher. Le mode vaut 0 à cause de deux défauts :
  - `fn_1_ECC` (`rel/main_rel/_prolog.c:909`) lit les demandes de changement de mode par
    `fn_1_ECC__lbl_1_bss_964` … `fn_1_ECC__lbl_1_bss_96C`, définies à `_prolog.c:890`-`:894` hors de
    `#ifdef __MWERKS__` comme des objets à part. `lbl_1_bss_960` et `_962` sont des alias de leur
    propriétaire (`:885`-`:888`), pas ces cinq-là. Le reste du jeu écrit les objets retail
    (`lbl_1_bss_96A` dans `pilotpoint.c:710` et ailleurs) ; `fn_1_ECC` ne le voit jamais, et sa copie
    de la demande `lbl_1_bss_968` reste à 0 depuis le `.bss` au lieu de -1, ce qui se lit « passer
    au mode 0 ».
  - `fn_1_E9C` (`_prolog.c:854`) initialise tout l'état par des écritures à `&lbl_1_bss_960 + 0`
    … `+ 0xC`. Les unités de données définissent `lbl_1_bss_960`, `_962`, `_964`, `_966`
    (`data/lbl_1_bss_960.c`) et `_968`, `_96A`, `_96C` (`data/lbl_1_bss_968.c`) comme des objets
    séparés de 2 et 4 octets, que l'édition de liens du port ne garde ni contigus ni dans l'ordre
    (`nm` : `_960` à +0, `_964` à +4, `_966` à +8, `_968` à +0x10). Ses écritures tombent sur
    d'autres objets.
- Ampleur : `link_game.py` ne voyait pas ces copies, nommées sans marqueur `fzgx`. Il les compte
  maintenant, et compte la définition retail comme une zone de plus : 254 objets de données retail
  sont dédoublés à `ee372625b` (bss 142, data 99, rodata 13 ; [link_ee372625b.md](reports/link_ee372625b.md)), dont 163 sous
  la forme d'une copie à côté de l'objet retail. Les copies en lecture seule sont sans effet.
- Correction proposée : une seule définition pour l'état de mode, une structure des sept champs, que
  `fn_1_E9C`, `fn_1_ECC` et les autres utilisateurs atteignent par champ (ou faire des cinq copies
  de `fn_1_ECC` des alias de leur propriétaire comme pour `_960` et `_962`, et définir les sept
  objets comme un seul) ; ensuite, les autres copies `<fonction>__lbl_*` que `link_game.json` liste
  sous `split_objects`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `lbl_1_bss_968` absent de `split_objects`, et le log montre `DVDOpen(fze.title.rel)` (ou le
  premier mode que charge le jeu retail) au lieu de `fze.advertise.rel`.

### M-051 · `fn_80009CD4` de `heap.c` redimensionne un bloc du tas avec des offsets PowerPC et des liens de 32 bits

- HEAD de la décomp : `9c81825b4` · Statut : **corrigée dans `89f1afd68`** (vérifié à `71b216520` : plus de faute à 0x326000 ; le redimensionnement s'exécute, et `make heapcheck-nro` montre que la taille qu'il reçoit est fausse, M-052)
- Catégorie : disposition des données (trouvée sur Ryujinx, après M-050)
- Symptôme : le jeu ouvre maintenant `fze.title.rel` (0x24D80 octets), et `fn_1_A5AA0`
  (`rel/main_rel/sound.c:5833`) réduit le tampon du module avec `fn_80009CD4`
  (`dol/os/heap.c:417`). L'émulateur s'arrête alors sur un accès à 0x326000, la moitié basse de
  l'adresse d'arène 0x200326000. `fn_80009CD4` parcourt les cellules et les descripteurs du tas par
  offsets d'octets PowerPC, avec des lectures et écritures `u32` :
  - l'en-tête de cellule est pris 32 octets avant le bloc (`:427`) et sa taille arrondie par
    `(size + 63) & ~31` (`:483`) ; `next` est lu à +4 et `size` à +8 ;
  - le descripteur de tas est `HeapArray + heap * 12` (`:426`), avec `free` à +4 et `allocated` à
    +8 ; `find_block` (`:409`) suit les liens en `u32`.
  Le reste de `heap.c` utilise ses propres types, qui donnent sur AArch64 (mesuré avec le GCC de
  devkitA64) une `Cell` de 0x30 octets (un en-tête de 64 octets une fois aligné sur 32), `next` à
  +8 et `size` à +0x10, et un `HeapDesc` de 0x18 octets avec `free` à +8 et `allocated` à +0x10.
  Chaque lien que lit `fn_80009CD4` est une moitié de pointeur, et chaque lien qu'elle écrit tronque
  un pointeur à 32 bits.
- Appelants : `fn_1_A5AA0` après chaque chargement de module, et `fn_80009CAC` (`heap.c:405`), que
  `car.c:3466` et `rob.c:6335` utilisent.
- Correction proposée : écrire `fn_80009CD4` avec `Cell *` et `HeapDesc *`, comme `OSFreeToHeap` et
  `OSAllocFromHeap` le sont dans le même fichier (`DLExtract`/`DLInsert`, `HEADERSIZE`,
  `ALIGNMENT`) ; MWCC doit toujours donner le code retail.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, après `DVDFastOpen(1359)`, le module titre se lie (une ligne de trace `OSLink`) au lieu de
  l'accès à 0x326000.

### M-052 · Le chargeur de modules de main_rel `fn_1_A5AA0` lit les tailles de l'en-tête REL en ordre natif

- HEAD de la décomp : `71b216520` · Statut : **corrigée dans `ed17eca55`** (vérifié à `233ecb4dc` : `OSLinkFixed(0x2003df840, 0x2003fe720)`, le bss après la partie fixe du module ; avant, `16c66c223` lisait les tailles en big-endian, vérifié à `2a6b85d69` : le tas est sain et le module titre se lie ; fixSize est encore lu au mauvais offset, voir plus bas)
- Catégorie : ordre des octets des données du disque (trouvée sur Ryujinx avec
  `make heapcheck-nro`, après M-051)
- Symptôme : `fn_1_A5AA0` (`rel/main_rel/sound.c:5793`, la version USA ; `sound_regional.c` n'est
  pas dans le build GFZE01) charge `fze.title.rel`, le premier module qui passe par elle, puis
  calcule la place dont le module a besoin après sa partie fixe à partir de deux champs d'en-tête
  lus en ordre natif : `s->unk48` (fixSize, offset 0x48) à `:5829` et `s->unk20` (bssSize, 0x20) à
  `:5830` et `:5835`. L'en-tête du disque est big-endian. Mesuré sur le disque USA : bssSize vaut
  0x556, lu 0x56050000 ; fixSize vaut 0x1EED8, lu 0xD8EE0100. Le redimensionnement de `:5833`
  demande alors 0x56050000 octets (la valeur du rapport de la vérification du tas), et
  l'`OSCheckHeap` du jeu échoue juste après sur le tas 1 (`0 < atotal && atotal <= hd->size`) ;
  l'allocation suivante dans ce tas renvoie 0 et une écriture à travers elle faute à l'adresse 0.
- La largeur des pointeurs est déjà juste dans cette version : `link` est un `uptr`, et la pile
  des modules chargés est écrite en `void **` (M-051).
- Correction proposée : lire fixSize et bssSize, et tout autre champ d'en-tête que cette fonction
  lit avant `OSLink`, avec `include/fzgx_endian.h`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `make heapcheck-nro` ne signale aucun échec après `DVDFastOpen(1359)`, et le module titre se
  lie et exécute son `_prolog`.
- Reste à `2a6b85d69` : `Fn1A5AA0Section` (`sound.c:5780`) décrit l'en-tête du disque avec un pointeur
  de fonction, `unk34` (`:5784`, l'offset de 32 bits du prologue). Sur AArch64 ce champ prend
  8 octets, donc `unk48` se trouve à 0x50 (mesuré avec le GCC de devkitA64), et
  `FZGX_BE32_LOAD(&s->unk48)` (`:5831`) lit l'offset 0x50 de l'en-tête, qui vaut 0 sur le disque.
  `link` vaut alors l'adresse du module lui-même, et le module est lié avec sa propre image comme
  bss : `OSLinkFixed(0x2003df920, 0x2003df920)` dans la trace. L'`OSLink` du port refuse
  maintenant d'effacer un bss situé dans l'image et le logue. Correction : donner à la structure
  d'en-tête des champs de 32 bits là où le disque a des offsets de 32 bits (`u32 unk34`), ou lire
  les champs à leur offset d'octets (`(u8 *)s + 0x48`).

### M-053 · `fn_8_B7C` de `title.c` lit la table des sous-modes `lbl_8_data_318` avec une entrée PowerPC de 16 octets

- HEAD de la décomp : `2a6b85d69` · Statut : **corrigée dans `383b11d82`** (vérifié à `233ecb4dc` : plus d'instruction indéfinie ; le code du sous-mode du titre s'exécute et charge `bmp_e/bmp_logo.tpl.lz`)
- Catégorie : disposition des données (trouvée sur Ryujinx, après M-052)
- Symptôme : le module titre se lie et son `_prolog` demande le sous-mode 158. `fn_1_ECC` appelle
  l'entrée du sous-mode, `fn_1_A97E4`, qui appelle `lbl_1_bss_71684`, que le `_prolog` du titre a
  réglé sur `fn_8_B7C` (`rel/title/title.c:239`). `fn_8_B7C` (`:391`) indexe `lbl_8_data_318` par
  `sous-mode - 153` (`:396`) à travers une structure locale (`:380`) : 4 octets de remplissage, un
  `uptr`, puis deux `u32` qu'elle range dans `lbl_1_bss_71688` et `_7168C` (`:397`-`:398`) avant
  d'appeler le `uptr` (`:399`). Cela fait 24 octets sur AArch64. Le type propre de la table
  (`include/rel/title/data/lbl_8_data_318.h:6`) a, par entrée, un pointeur de nom et trois
  pointeurs de fonction, soit 32 octets sur AArch64. Pour le sous-mode 158, le lecteur prend
  l'entrée 5 à l'offset 0x78 et appelle le mot à 0x80, qui est le pointeur de nom de l'entrée 4 :
  le jeu saute dans `lbl_8_data_2D4`, une chaîne, et Ryujinx s'arrête sur une instruction indéfinie
  (ses octets se lisent « menu »).
- Correction proposée : lire la table avec son propre type d'entrée (un pointeur de nom et trois
  pointeurs de fonction), en gardant les deuxième et troisième fonctions comme pointeurs quand elles
  vont dans `lbl_1_bss_71688`/`_7168C`. `make abi-check` ne peut pas voir une telle vue locale : le
  lecteur convertit `&lbl_8_data_318` au lieu de le déclarer.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus d'instruction indéfinie après l'`OSLinkFixed` du module titre, et les fonctions du
  sous-mode du titre s'exécutent.

### M-054 · La réserve de nœuds de tâches `fn_1_3CF0` est allouée avec sa taille PowerPC (`0x173C`) et remplit ses cases à 4 octets d'intervalle

- HEAD de la décomp : `233ecb4dc` · Statut : **corrigée dans `cc31fb752`** (vérifié à `c0ed0790e` : `make heapcheck-nro` ne signale aucun échec ; la banque de textures du logo se charge)
- Catégorie : disposition des données (trouvée sur Ryujinx avec `make heapcheck-nro`, après M-053)
- Symptôme : le `_prolog` du titre alloue deux réserves de `0x173C` octets (`rel/title/title.c:230`,
  `:232`) et initialise chacune avec `fn_1_3CF0(buf, 0x80)` (`rel/main_rel/_prolog_b.c:2119`). La
  réserve est un gestionnaire, 32 pointeurs de case et 32 nœuds fixes (`struct fn_1_3CF0_Mgr`,
  `:110`), puis `count` nœuds de plus (`struct fn_1_3CF0_Node`, `:98`). Mesuré avec le GCC de
  devkitA64 : un nœud fait 0x38 octets (0x24 sur PowerPC) et les nœuds commencent à 0x120 (0x98),
  donc 32 + 0x80 nœuds demandent 0x2420 octets là où 0x173C ont été alloués. Les liens de nœuds
  écrits au-delà du bloc tombent sur l'en-tête de la cellule de tas suivante ; `make heapcheck-nro`
  signale le tas 1 corrompu avant l'allocation suivante (la banque de textures du logo, `fn_1_47AD4`
  de `bitmap.c`), avec la taille et le lien `next` de la cellule qui contiennent des adresses, et le
  bloc de 0x173C de `title.c:230` qui se termine 4 octets sous cet en-tête.
- Dans la même fonction, `fn_1_3CF0_init_fixed` range l'adresse de chaque nœud fixe dans le tableau
  de cases du gestionnaire en avançant de 4 octets (`(u8 *)mgr + 4`, `:2109`) : sur AArch64, les
  écritures de 8 octets se chevauchent et les cases après la première sont fausses.
- Même taille littérale ailleurs : `sel.c:2701`, `:2703` et `winning.c:585`, `:586`, `:2202`,
  `:2203` (`0x173C` chacune, count 0x80). Les appelants de customize et de story
  (`customize/_prolog.c:504`, `story_mode.c:4118`) passent leurs propres objets ; leurs tailles
  méritent aussi une vérification.
- Correction proposée : dimensionner les réserves à partir des types
  (`offsetof(struct fn_1_3CF0_Mgr, nodes) + (32 + count) * sizeof(struct fn_1_3CF0_Node)`, une macro
  partagée par les appelants), et ranger les cases par `mgr->slots[j]`. MWCC donne 0x173C et les
  mêmes écritures.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le port,
  `make heapcheck-nro` ne signale aucun échec après `DVDFastOpen(104)`.

### M-055 · `fn_80068BFC` reçoit le tampon de travail du moteur de son en `u32`, par un appel sans prototype

- HEAD de la décomp : `c0ed0790e` · Statut : **corrigée dans `fe10d8294`** (vérifié à `1108ee231` : plus d'accès à 0x2FE000 ; le titre atteint la boucle de son sous-mode)
- Catégorie : largeur des pointeurs (trouvée sur Ryujinx, après M-054)
- Symptôme : le code du sous-mode du titre charge la banque d'effets sonores
  `/snd/normal_se/PACK0.bin`, et `fn_80066C14` (`dol/sasnd/sasnd_core.c`) la copie dans une case de
  banque par `memcpy` vers `unk_104[slot]` ; Ryujinx s'arrête sur un accès à 0x2FE000 dans
  `memcpy`, dont la destination est 0x2FED00, la moitié basse de l'adresse de tas 0x2002FED00 du
  tampon de travail de 0x28000 octets. La table des cases est en `uptr`
  (`include/sasnd/sasnd.h:314`) et le corps de `fn_80065B08` pour le port la remplit en typé ; sa
  base `unk_104[0]` vient de `unk_100` (`sasnd_core.c:1242`), que `fn_80068BFC` règle à partir de son
  `arg3` (`:1223`). `fn_80068BFC` est définie avec `u32 arg3` (`sasnd_core.c:1202`, les cinq premiers
  paramètres sont des `u32`), et `rel/main_rel/sound.c:518` lui passe `SND_CONTROL.work`, un
  pointeur, à travers `extern s32 fn_80068BFC();` (`sound.c:147`), une déclaration sans prototype :
  le pointeur de 64 bits part dans x3 et la définition garde w3.
- `make abi-check` ne l'a pas vu : la fusion de types de GCC ne compare pas une déclaration sans
  prototype avec les paramètres de la définition.
- Correction proposée : déclarer le paramètre du tampon comme un pointeur (`void *` ou `uptr`,
  `arg3` de `fn_80068BFC`), et donner à `sound.c` le prototype depuis un en-tête au lieu de
  `fn_80068BFC()`. Les autres déclarations sans prototype des sources du jeu méritent le même
  traitement.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus d'accès à 0x2FE000 après `DVDFastOpen(3247)`, et la banque d'effets sonores est copiée
  dans sa case.

### M-056 · Le `_prolog` du titre écrit son état à travers une seule vue de `lbl_8_bss_0` sur plusieurs objets retail

- HEAD de la décomp : `1108ee231` · Statut : **corrigée dans `007868f0d`** (vérifié à `6cff9afe3` : plus de faute dans `fn_1_407C` ; le titre exécute ses tâches, dessine des images et charge `bmp_e/bmp_adv.tpl.lz`)
- Catégorie : propriété des données (R2, comme M-043 et M-050 ; trouvée sur Ryujinx, après M-055)
- Symptôme : `fn_8_AA8` (`rel/title/title.c:346`), qui exécute les tâches du titre à chaque image,
  sélectionne chaque réserve de tâches par `fn_1_435C(lbl_8_bss_234)` et `fn_1_435C(lbl_8_bss_238)`
  (`:347`, `:350`) et l'exécute avec `fn_1_407C`, qui relit le gestionnaire de la réserve dans
  `lbl_1_bss_DAC`. La réserve vaut 0, et `fn_1_407C` faute à sa première lecture du gestionnaire
  (`mgr + 0x1C` ; Ryujinx donne la page, l'adresse 0). Le `_prolog` a rangé les deux réserves
  (`:230`-`:233`) par `p_lbl_8_bss_0`, l'adresse de `lbl_8_bss_0` convertie en
  `struct _prolog_lbl_8_bss_0` (`:205`), une vue de 0x23E octets avec `unk_234` et `unk_238` en
  `uptr` et les octets `unk_23C`/`unk_23D` (écrits à `:240`). Les unités de données définissent ces
  objets retail séparément : `lbl_8_bss_0` (1 octet), `lbl_8_bss_20` (0x204), `lbl_8_bss_234`
  (`uptr`, `data/lbl_8_bss_230.c:10`), `lbl_8_bss_238` (`u8[112]`, `data/lbl_8_bss_238.c:8`), et
  l'édition de liens du port les place où elle veut (`nm` : `lbl_8_bss_0` à +0, `lbl_8_bss_20` à
  +0x40, `lbl_8_bss_234` à +0x260). Les écritures du `_prolog` tombent dans les derniers octets de
  `lbl_8_bss_20` ; `fn_8_AA8` lit `lbl_8_bss_234`, toujours à 0. `link_game.py` liste aussi
  `lbl_8_bss_234` et `lbl_8_bss_238` sous `split_objects` (avec des copies `_prolog__fzgx_obj_`).
- Sur AArch64, la vue elle-même ne correspond plus à la disposition retail : `unk_238` fait 8
  octets et recouvre 0x23C-0x23D, les octets que le `_prolog` écrit ensuite.
- Correction proposée : une seule définition de l'état du titre (les objets de `lbl_8_bss_0`
  jusqu'à la fin de `lbl_8_bss_238`), une structure aux tailles LP64 que le `_prolog`, `fn_8_AA8` et
  les autres utilisateurs atteignent par champ, comme M-050 l'a fait pour l'état de mode de
  main_rel ; ou faire écrire au `_prolog` les objets nommés. `make heapcheck-nro` ne verra pas ce
  cas : les écritures restent dans le `.bss` du module.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `lbl_8_bss_234`/`_238` absents de `split_objects`, et plus de faute dans `fn_1_407C` après
  `DVDFastOpen(3247)`.

### M-057 · Le découpage de l'arène de main_rel range les adresses des tampons de chargement dans des objets `u32`

- HEAD de la décomp : `6cff9afe3` · Statut : corrigée dans `a0e222ab7` (vérifiée à `1306f8689` : `DVDFastOpen(43)` lit sans ligne `refused`, et le titre dessine 300 images)
- Catégorie : largeur des pointeurs (trouvée sur Ryujinx, après M-056)
- Symptôme : le titre charge `bmp_e/bmp_adv.tpl.lz` par le chargeur de fichiers de main_rel
  (`fn_1_451E4`, `rel/main_rel/load.c:285`), qui lit le fichier dans `lbl_1_bss_3DD28.buffer`. La
  destination vaut 0x24DCC0 (0x24DDC0 lors d'une autre exécution), la moitié basse d'une adresse
  d'arène ; le service FS de Ryujinx a fauté dessus (`Not mapped: va=0x24D000` dans un tampon IPC).
  La couche DVD du port refuse maintenant une telle lecture et la logue avec l'appelant, et le jeu
  s'arrête sur `OSPanic("load.c", 0x150, "cannot read file")`. L'adresse a été tronquée à 32 bits au
  démarrage :
  - `fn_1_668` (`rel/main_rel/_prolog.c:500`) découpe l'arène à travers `lbl_1_data_8`, une table de
    paires (adresse d'objet, taille), vue localement avec `u32 *arena_lo` et `u32 *aligned_lo`
    (`:494`, `:496`) ; elle y range l'adresse de chaque zone (`:506`, `:508`). Les objets sont
    `lbl_1_bss_958` (`u32[2]`, `data/lbl_1_bss_958.c:8`) et `lbl_1_bss_C` (`u8[72]`,
    `data/lbl_1_bss_0.c:15`) ;
  - `fn_1_4502C` (`rel/main_rel/motasglist_b.c:1882`) recopie `lbl_1_bss_958[0]` dans
    `lbl_1_bss_3DD28.buffer` (`:1904`) ; `load.c:1730` le lit aussi.
  `make abi-check` ne peut pas le voir : toutes les déclarations de `lbl_1_bss_958` disent `u32`, et
  l'écriture passe par un pointeur pris dans une table.
- Correction proposée : donner aux deux objets de tampon de travail un pointeur (ou un `uptr`) pour
  l'adresse qu'ils contiennent, typer en conséquence les entrées de `lbl_1_data_8` et la vue de
  `fn_1_668` (`uptr *`), et lire `lbl_1_bss_958[0]` comme ce pointeur dans `fn_1_4502C` et `load.c` ;
  vérifier qui d'autre lit le premier mot de `lbl_1_bss_C`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de ligne `DVD: read ... refused` après `DVDFastOpen(43)`.

### M-058 · `fn_1_F2740` indexe sa table de temps avec une expression non signée qui passe sous zéro

- HEAD de la décomp : `1306f8689` · Statut : corrigée dans `99fdaaff3` (vérifiée à `7b0ea8dd5` : le titre dépasse `fn_1_F7A20` et dessine 1 800 images de 173 draws)
- Catégorie : largeur des pointeurs, index non signé (trouvée sur Ryujinx, après M-057)
- Symptôme : après 300 images du titre, le jeu faute à 0x40897C000 (Ryujinx : `Invalid memory
  access`, PC dans `fn_1_F2740`, appelée par `fn_1_FA1D8` depuis `fn_1_F7A20`, depuis `fn_8_25F8` du
  titre). `fn_1_F7A20` (`rel/main_rel/spline.c:1610`) appelle `fn_1_FA1D8(i / 6, i % 6, ...)` pour
  `i` de 0 à 0x2F, qui appelle `fn_1_F2740(a, b)` (`rel/main_rel/ghost.c:9493`). Cette fonction ne
  rejette que `a >= 6` et `b >= 6`, puis lit `((u32 *)lbl_1_data_3E5B4)[(a - 1) * 6 + b]` (`:9500`).
  Pour `a == 0`, l'index `u32` boucle à 0xFFFFFFFA + `b` : PowerPC l'ajoute à une adresse 32 bits et
  tombe 24 octets avant la table, soit sur les six derniers mots de `lbl_1_data_3E53C`
  (`.data:0x3E53C`, taille 0x78, juste avant `lbl_1_data_3E5B4` à 0x3E5B4) ; AArch64 étend l'index
  par des zéros et lit 16 Gio après la table. `ghost.c:9229` indexe la même table avec
  `(group - 1) * 6 + entry` (`u32` aussi).
- Correction proposée : calculer l'index en signé (`s32`, ou `sptr`) dans les deux fonctions, pour
  que `a == 0` reste 24 octets sous la table. Pour garder les valeurs de la version retail, la
  lecture doit atteindre la fin de `lbl_1_data_3E53C` : les deux tables (0x3E53C-0x3E62C,
  `data/lbl_1_data_3E538.c:23` et le `FZGX_OWNER` de `ghost.c:3304`) ont besoin d'un seul
  propriétaire qui les garde adjacentes, ou la fonction d'un cas `a == 0` explicite qui lit
  `lbl_1_data_3E53C[24 + b]`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, le titre dépasse `fn_1_F7A20` (images après 300, plus de faute dans `fn_1_F2740`).

### M-059 · Le chargeur de modèles AV relocalise des fichiers `.gma` lus en ordre natif

- HEAD de la décomp : `7b0ea8dd5` · Statut : corrigée dans `6b95f9442` (vérifiée à `b57f8d4d6` : `init/sel.gma` se charge ; la faute suivante est M-060)
- Catégorie : ordre des octets des données du disque (trouvée sur Ryujinx, après M-058 ; même
  classe que M-044)
- Symptôme : après environ 40 s sur le titre, le jeu charge `init/sel.gma` (FST 1382) et
  `init/sel.tpl` par `fn_80070F44` (`dol/av/avload.c:77`), qui lit le fichier et appelle
  `fn_80078DA8` (`dol/av/avdisp_tail.c:291`) ; `fn_80071044` (`avload.c:100`) fait de même depuis
  l'ARAM. `fn_80078DA8` lit le nombre de modèles et le décalage des données de l'en-tête (`:297`,
  `:298`) et le décalage de chaque entrée (`:305`) en ordre natif, les ajoute au handle du fichier
  et lit un `u16` à `+0x18` du résultat par `FZGX_MMU_ADDR`. L'en-tête est big-endian (5 modèles,
  décalage 0x80) ; lu en little-endian, le décalage vaut 0x80000000 et celui de l'entrée 1
  0xE0010000, donc l'adresse du deuxième modèle vaut 0xE05E14E0 (le handle du fichier 0x805D14E0
  plus les deux, sur 32 bits) et la lecture faute. `fn_80078DA8_load` (`:273`) et l'analyse des
  modèles qui suit lisent le même fichier.
- Correction proposée : lire l'en-tête et les entrées du `.gma` par `include/fzgx_endian.h`
  (`fzgx_be32_load`, `fzgx_be16_load` pour le compte à `+0x18`) dans `fn_80078DA8` et dans tout ce
  qui parcourt un modèle chargé (`fn_80078DA8_load`, `fn_80078F0C`, les lecteurs de display lists
  et de matériaux), et l'en-tête `.tpl` dans `fn_800718BC` s'il est aussi lu en ordre natif.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute après `DVDFastOpen(1382)`.

### M-060 · La saisie de nom du titre parcourt ses entrées de menu par offsets d'octets PowerPC

- HEAD de la décomp : `b57f8d4d6` · Statut : corrigée dans `38e90b0dc` (vérifiée à `c5c21abf9` : `fn_8_EFA4` dépasse la lecture de ses entrées de menu ; la faute suivante est M-061)
- Catégorie : largeur des pointeurs, offsets PowerPC (trouvée sur Ryujinx, après M-059 ; même
  classe que M-051)
- Symptôme : juste après le chargement de `init/sel.gma`, `strncpy` faute sur l'adresse source
  0x0878D25800000000 (une adresse 32 bits dans la moitié haute du mot ; dans le mode mémoire non
  vérifié par défaut de Ryujinx, l'émulateur lui-même a planté avec une
  `AccessViolationException`, et le mode vérifié a donné la pile de l'invité : `strncpy` depuis
  `fn_8_EFA4`, depuis `fn_1_407C`). `fn_8_EFA4` (`rel/title/operation_c.c:1415`) prend l'entrée de
  menu courante comme `unk_3C + unk_D * 0x14` (`:1440`) et lit ses pointeurs comme
  `*(uptr *)(base + 4)`, `+ 8`, `+ 12` (`:1630`-`:1636`) et `+ 16` (`:1668`) : l'entrée PowerPC de
  20 octets. Le même fichier type cette table en `MenuEntry` (`:815`, utilisé par `fn_8_E440` à
  `:855`), dont les pointeurs donnent des entrées de 40 octets sur AArch64 ; la lecture de 8 octets
  à +4 chevauche donc la paire de `u16` et le premier pointeur.
- Correction proposée : indexer la table en `MenuEntry *` dans `fn_8_EFA4` et lire `p4`/`p8`/`pC`
  et le dernier champ (un pointeur aussi, vu le `const char *` de `:1668`) à travers elle ;
  vérifier le type du dernier membre de `MenuEntry`, et les copies du même code de saisie de nom
  dans les autres modules (`rel/option/name_entry.c`, `rel/sel/name_entry.c`) pour les mêmes
  offsets.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `strncpy` après `DVDFastOpen(1382)`.

### M-061 · L'écran de sélection déréférence le handle MMU d'un modèle comme un pointeur

- HEAD de la décomp : `c5c21abf9` · Statut : corrigée dans `32ef08cb4` (vérifiée à `60c6e5b85` : plus de faute dans `fn_1_133E04` ; la faute suivante est M-062)
- Catégorie : largeur des pointeurs, handles MMU (trouvée sur Ryujinx, après M-060)
- Symptôme : depuis la saisie de nom du titre (`fn_8_EFA4`), `fn_1_133E04`
  (`rel/main_rel/sel_static_disp.c:1458`) faute à 0x805D14E8 (Ryujinx : page 0x805D1000), le
  handle MMU du premier modèle de `init/sel.gma` plus 8. Elle lit le premier mot d'une entrée de
  modèle en `u32` (`:1534`) et le déréférence directement (`:1535`). Ce mot est ce que
  `fn_80078DA8` (`dol/av/avdisp_tail.c:312`) range en relocalisant un `.gma` :
  `FZGX_MMU_HANDLE(fichier)` plus des décalages, un handle 32 bits (0x80000000 + le décalage dans
  l'arène), pas une adresse sur AArch64.
- Correction proposée : lire l'adresse du modèle de l'entrée par `FZGX_MMU_ADDR` dans
  `fn_1_133E04` (comme `fn_80078DA8` le fait elle-même à `:314`), et chercher les autres lecteurs
  des mots d'entrée d'un modèle chargé (`unk_0`, et `unk_4` relocalisé de même) qui les
  déréférencent sans lui.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_1_133E04` après `DVDFastOpen(1382)`.

### M-062 · `fn_8_DD64` lit la table des options de saisie de nom par sa propre vue locale

- HEAD de la décomp : `60c6e5b85` · Statut : corrigée dans `354975a90` (vérifiée à `1bb31d8da` : la saisie de nom et les modèles du menu se dessinent ; la faute suivante est M-063)
- Catégorie : largeur des pointeurs, vue locale d'une table (trouvée sur Ryujinx, après M-061 ;
  même classe que M-053 et M-060)
- Symptôme : `strcpy` lit l'adresse 0, appelée depuis `fn_8_DD64` (`rel/title/operation_c.c:471`),
  la mise à jour du texte de la saisie de nom du titre. Elle indexe la table des options
  (`unk_3C`, `:530`-`:531`) par une `struct OptionNameEntry` locale (`:485` : deux `u16`, un
  `char *`, 12 octets de remplissage), de 0x14 octets sur PowerPC mais 32 sur AArch64, et copie
  depuis son `chars` (`:536` à `:594`). M-060 a typé la même table en `NameEntryOption`
  (`include/rel/title/name_entry_option.h` : deux `u16` et quatre pointeurs, 40 octets sur
  AArch64), et `lbl_8_data_A1E8` est défini avec ce type hors MWCC : chaque entrée après la
  première est lue au mauvais pas, et `chars` tombe sur les mots d'une autre entrée (un pointeur
  de texte NULL ici).
- Correction proposée : indexer la table en `NameEntryOption *` dans `fn_8_DD64` et lire
  `text[0]` pour `chars` (`cursor` et `length` sont `cleared` et `code`, ou les champs que la
  fonction veut vraiment dire), et chercher d'autres vues locales de la même table dans le titre,
  `option` et `sel`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `strcpy` depuis `fn_8_DD64`.

### M-063 · Le filtre des mots interdits lit deux copies à zéro de ses tables de mots

- HEAD de la décomp : `1bb31d8da` · Statut : corrigée dans `8685196ad` (vérifiée à `3cf2aebad` : la saisie de nom dépasse le filtre et dessine jusqu'à l'image 900 ; la faute suivante est M-064)
- Catégorie : stockage dédoublé (R2, même classe que M-043 et M-050)
- Symptôme : après que le menu s'est dessiné (image 600 : 268 draws, 113 textures),
  `fn_1_14CEB8` (`rel/main_rel/sel_static_disp_c.c:3793`), le filtre des mots interdits de la
  saisie de nom, lit l'adresse 0. Il parcourt les listes de mots Shift-JIS et ASCII par
  `fn_1_14CEB8__lbl_1_data_43C28__fzgx_offset_8` (145 pointeurs) et
  `fn_1_14CEB8__lbl_1_data_4340C__fzgx_offset_4` (130), que le fichier définit lui-même à `{0}`
  (`:3758`, `:3760`), des échafaudages de disposition pour les tables retail à 0x43C30 (dans
  `lbl_1_data_43C28`, `data/lbl_1_data_43618.c:1168`) et 0x43410 (`lbl_1_data_43410`,
  `data/lbl_1_data_43410.c:139`). La build de matching les lie aux adresses retail ; liées en C,
  ce sont des mémoires séparées qui restent à zéro, donc chaque pointeur de mot est NULL. La copie
  voisine `lbl_1_data_42CC8` (`:3752`) lit déjà son propriétaire hors MWCC (`FZGX_OWNER`).
- Correction proposée : hors MWCC, faire des deux copies des vues de leurs propriétaires comme
  celle de `lbl_1_data_42CC8` (le membre pointeur à +8 de `lbl_1_data_43C28` et
  `lbl_1_data_43410`), typées pour AArch64 (des tableaux de `u8 *` à partir de ces membres, pas
  des offsets d'octets).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_1_14CEB8`.

### M-064 · La sortie de la saisie de nom du titre lit son objet aux offsets d'octets PowerPC

- HEAD de la décomp : `3cf2aebad` · Statut : corrigée dans `724d72929` (vérifiée à `da0b4b0af` : plus de faute dans `fn_1_426C` ; la faute suivante est M-065)
- Catégorie : largeur des pointeurs, offsets PowerPC (trouvée sur Ryujinx, après M-063 ; même
  classe que M-051 et M-060)
- Symptôme : après environ 15 s de saisie de nom (image 900), `fn_8_FF9C`
  (`rel/title/name_entry.c:32`) passe 0x70000 à la libération de tâche `fn_1_426C`, qui faute à
  l'adresse 0. Elle lit l'objet de saisie comme `*(u32 *)(obj + 4)` et `+ 24` (`:35`, `:36`), et
  le second chemin de sortie `+ 8` et `+ 28` (`:49`, `:50`), à travers une vue locale à un champ de
  `lbl_8_bss_550`. Le type de l'objet, `Obj_8_bss_550_Target`
  (`include/rel/title/name_entry.h:13`), a `uptr unk_4` et `uptr unk_8` : sur AArch64 chaque
  champ suivant se décale de 8, et +24 tombe sur les champs `u8`/`u16` autour de `unk_12` au lieu
  de `unk_18`.
- Correction proposée : lire `unk_4`, `unk_18` et `unk_8`, `unk_1C` par `Obj_8_bss_550_Target`
  dans `fn_8_FF9C`, à la largeur que prend l'appelé (`fn_1_435C` et `fn_1_426C` prennent des
  handles de tâche `u32`), et regarder `fn_8_10084` (`:57`), qui déclare la même vue à un champ.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_1_426C` à la fermeture de la saisie de nom.

### M-065 · L'exécuteur de tâches de la carte mémoire indexe sa table de handlers par pas de 4 octets

- HEAD de la décomp : `da0b4b0af` · Statut : corrigée dans `f89145bab` (vérifiée à `a7f9ff445` : plus de faute dans `fn_1_B4AC0` ; le jeu ouvre `./memcard/sys_e.bin` ; la faute suivante est M-066)
- Catégorie : largeur des pointeurs, offsets PowerPC (trouvée sur Ryujinx, après M-064 ; même
  classe que M-051)
- Symptôme : après la saisie de nom (image 600), l'exécuteur de tâches de carte mémoire de
  main_rel, `fn_1_B4AC0` (`rel/main_rel/memcard.c:9198`), appelle un handler à
  0x08602F6000000000, une adresse de code dans la moitié haute du mot. À un changement d'état, il
  appelle le handler du nouvel état comme `*(uptr *)(table + (state << 2))` (`:9481`) sur
  `lbl_1_data_3C670`, que le fichier définit en `static void *[41]` (`:2907`) : des entrées de
  8 octets lues au pas de 4. La table des handlers par image `lbl_1_data_3C714`, juste après, est
  indexée comme un tableau (`:9486`) et va bien.
- Correction proposée : indexer `lbl_1_data_3C670` comme le tableau qu'il est
  (`lbl_1_data_3C670[state]`, comme `:9486` le fait pour `lbl_1_data_3C714`), typé avec la
  signature du handler.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_1_B4AC0`.
### M-066 · Les pools de tâches sont alloués à leur taille PowerPC

- HEAD de la décomp : `a7f9ff445` · Statut : corrigée dans `88e28cf48` (vérifiée à `bf3ac65fb` : plus de corruption du tas ; la faute suivante est M-067)
- Catégorie : largeur des pointeurs, tailles PowerPC (trouvée sur Ryujinx, après M-065)
- Symptôme : juste après la lecture de `./memcard/sys_e.bin`, le contrôle du tas trouve le tas 1
  corrompu (une cellule libre 20 octets après la fin d'un bloc, taille 0, `next` 0x75), puis le
  jeu fait une faute à l'adresse 0. Le bloc sous la cellule est
  `lbl_1_bss_5100 = fn_1_45D0(heap, 0x80C, ...)` (`rel/main_rel/game.c:9973`), dans lequel
  `fn_1_3CF0(..., 20)` (`:9974`) construit un pool de tâches. 0x80C est la taille PowerPC du pool
  (0x98 + 53 nœuds × 0x24) ; en LP64 le gestionnaire fait 0x128 octets et un nœud 0x40, donc
  `TASK_POOL_SIZE(20)` (`include/rel/main_rel/task_pool.h`) vaut 0xE68 et `fn_1_3CF0` écrit
  environ 1,6 Kio après le bloc. `sel`, `title`, `story_mode`, `customize` et `winning`
  dimensionnent déjà leurs pools avec `TASK_POOL_SIZE` ; ces appelants passent encore la taille
  PowerPC en dur :
  - `rel/main_rel/game.c:9971`, `:9972`, `:9973` (0x215C, 0x161C, 0x80C : 200, 120, 20 nœuds) ;
  - `rel/option/_prolog.c:1461`, `:1462` (0xE3C : 0x40 nœuds) ;
  - `rel/pilotpoint/pilotpoint.c:690`, `:693`, `rel/replay/replay_mode.c:507`,
    `rel/car_colchg/car_colchg.c:194`, `:196`, `rel/interview/interview.c:2695`, `:2697`
    (0x173C : 0x80 nœuds) ;
  - `rel/profile/profile.c:2953`, `:2954` (0x9BC : 0x20 nœuds) ;
  - `rel/movie/movie.c:365`, `:366`, `:369`, `:370` (0x584 : 2 nœuds).
- Correction proposée : passer `TASK_POOL_SIZE(count)` avec le nombre donné à `fn_1_3CF0` à
  chaque appel ; sur PowerPC la macro redonne les mêmes valeurs.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de corruption du tas après le chargement de la carte mémoire.
### M-067 · La remise à zéro des machines lit les pointeurs du corps aux offsets PowerPC

- HEAD de la décomp : `bf3ac65fb` · Statut : corrigée dans `f566a7f6f` (vérifiée à `4fa80e16e` : plus de faute dans `fn_1_22F90` ; la remise à zéro atteint maintenant les enregistrements de requête de piste, et la faute suivante est M-068)
- Catégorie : largeur des pointeurs, offsets PowerPC (trouvée sur Ryujinx, après M-066 ; même
  classe que M-051, M-060 et M-064)
- Symptôme : en entrant en course (`fn_1_3181C` → `fn_1_83070` → `fn_1_2277C`), la remise à zéro
  des machines `fn_1_22F90` (`rel/main_rel/coli_b.c:4674`) appelle `memset` sur
  0x00b0778000000000 (une valeur dont l'adresse est dans la moitié haute ; en mode
  `HostMappedUnsafe`, Ryujinx lui-même meurt sur une AccessViolationException). La fonction écrit
  le corps uniquement par offsets d'octets PowerPC (`arg0 + 148` à `arg0 + 1564`), et sa dernière
  boucle (`:4774`-`:4776`) passe `*(T **)(p2 + 0x488)` avec `p2 += 4` à `fn_1_235C8` (`:4805`),
  qui efface 200 octets. Sur AArch64, `CarBody` (`include/game/main_rel/car_types.h`) a
  `unk_484` (un `uptr`) à 0x488 et `unk_488[4]` à 0x490, espacés de 8 octets, et fait 0x640
  octets au lieu de 0x620 : la boucle lit un mot à cheval sur deux champs, et tous les champs que
  la fonction écrit au-delà de 0x484 sont décalés.
- Correction proposée : écrire le corps à travers `CarBody` (`((CarBody *)arg0)->unk_488[i2]`
  pour la boucle, ses membres pour les autres champs). `fn_1_2C688` (`:9246`) lit aussi
  `*(u32 *)(v1 + 1160)` : à vérifier dans la même passe.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_1_22F90`.
### M-068 · Les enregistrements de requête de piste des machines sont alloués à leur taille PowerPC

- HEAD de la décomp : `4fa80e16e` · Statut : corrigée dans `3440709ff` (vérifiée à `f04f46a66` : plus de corruption du tas pendant la préparation des machines ; la faute suivante est M-069)
- Catégorie : largeur des pointeurs, tailles PowerPC (trouvée sur Ryujinx, après M-067 ; même
  classe que M-054 et M-066)
- Symptôme : pendant la préparation des machines de course (`fn_1_3181C`), le contrôle du tas
  trouve le tas 3 corrompu : le `prev` d'une cellule allouée vaut 0, et le bloc juste en dessous,
  un `alloc(0xC0)`, se termine à 0 octet de cet en-tête. Le jeu fait une faute à l'adresse 0 dans
  `fn_1_C487C` une seconde plus tard. `rel/main_rel/car.c:7036` alloue chacun des quatre
  enregistrements `car->unk_488[j]` sur 0xC0 octets, leur taille PowerPC ; la remise à zéro des
  machines les efface avec `fn_1_235C8` (`coli_b.c:4561`), `memset(self, 0, sizeof(*self))`, et
  son type d'enregistrement `Sig_fn_1_235C8_Fn_1_235C8` (`coli_b.c:2250`, recopié à
  `coli.c:1841` : deux pointeurs et `data[0xb8]`) fait 0xC8 octets sur AArch64. Chaque effacement
  écrit 8 octets dans l'en-tête de la cellule suivante. C'est M-067 qui a fait arriver la remise à
  zéro jusqu'à ces enregistrements. Le bloc `unk_498` de 0x194 octets (`car.c:7038`) est cohérent
  avec son effacement.
- Correction proposée : donner à l'enregistrement de requête de piste un seul type dans un
  en-tête (à la place des deux copies locales) et allouer `car.c:7036` avec son `sizeof`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de corruption du tas pendant la préparation des machines.
### M-069 · La mise en place CPU d'une machine lit le pointeur de son bloc CPU à un offset PowerPC

- HEAD de la décomp : `f04f46a66` · Statut : corrigée dans `766bb2826` (vérifiée à `0c150c85a` : plus de faute dans `fn_1_C489C` ; l'arrêt suivant est M-070)
- Catégorie : largeur des pointeurs, offsets PowerPC (trouvée sur Ryujinx, après M-068 ; même
  classe que M-064 et M-067)
- Symptôme : pendant la préparation des machines de course (`fn_1_3181C` → `fn_1_83070`, qui
  appelle `fn_1_C487C(car)` à `rel/main_rel/car.c:7084`), `fn_1_C489C` (`enemy_ctrl.c:3064`) fait
  une faute à l'adresse 0. Elle lit le pointeur du bloc CPU comme `*(u32 *)((u8 *)arg0 + 1156)`
  (`:3070`), l'offset PowerPC 0x484 ; sur AArch64, `CarBody` place `unk_484` (un `uptr`, que
  `car.c:7081` fait pointer sur un bloc de 0x88 octets) à 1160, donc la lecture renvoie les 4
  octets de rembourrage qui le précèdent, 0, et la lecture suivante de `v0 + 64` fait la faute. La
  même fonction lit et écrit `arg0 + 1294` (`:3080`, `:3083`), qui est `CarBody.unk_50E`, à 1326
  sur AArch64. L'effacement de 136 octets du bloc correspond à son allocation de 0x88 octets.
- Correction proposée : prendre `arg0` en `CarBody *` (le prototype de `car.c:3338` le fait déjà)
  et lire `unk_484` et `unk_50E` comme membres ; les autres offsets de `arg0` qu'elle utilise sont
  sous 0x484 et ne changent pas.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_1_C489C`.
### M-070 · Le lecteur d'archives ARC lit son en-tête et ses entrées big-endian en ordre natif

- HEAD de la décomp : `0c150c85a` · Statut : corrigée dans `5aff19aa3` (vérifiée à `77554535f` : `ARCInitHandle` accepte les archives décompressées une fois M-071 corrigée)
- Catégorie : ordre des octets des données du disque (trouvée sur Ryujinx, après M-069 ; même
  décision que M-044 : le jeu lit les fichiers du disque en big-endian via
  `include/fzgx_endian.h`)
- Symptôme : pendant la préparation de la course (`game_start_burner` → `fn_1_818BC`), le
  chargeur d'archives `fn_1_12A350` (`rel/main_rel/archive.c:442`) ouvre le fichier 3907 du disque
  et le passe à `ARCInitHandle` (`fn_8006A3DC`, `dol/arc.c:42`), qui s'arrête sur
  `OSPanic ... ARCInitHandle: bad archive format`. `dol/arc.c` n'inclut pas `fzgx_endian.h` : il
  compare `src->magic` à 0x55AA382D en ordre natif (`:44`), donc la magic big-endian se lit
  0x2D38AA55 sur AArch64, et il lit de la même façon tous les autres mots de l'en-tête et des
  entrées (`ARCHeader`, `ARCEntry` à `:3`-`:14`, `entryNum` à `:52`, et les recherches de
  `fn_8006A480`, `fn_8006A554`, `fn_8006A768` et `fn_8006A9B4`).
- Correction proposée : lire les mots d'`ARCHeader` et d'`ARCEntry` avec `fzgx_be32_load` (ou
  `FZGX_BE32_LOAD`, qui reste une lecture simple sous MWCC) partout où `dol/arc.c` les lit.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de panique dans `ARCInitHandle`.
### M-071 · Le chargeur d'archives cherche ses chaînes à des offsets d'un objet de 4 octets

- HEAD de la décomp : `ae4996421` · Statut : corrigée dans `4e2d65d09` (vérifiée à `77554535f` : les archives de course se chargent, `vehicle/*.arc.lz` compris ; la faute suivante est M-072)
- Catégorie : propriété des données, objets adressés depuis une base de TU (trouvée sur Ryujinx,
  après M-070 ; même classe que les objets dédoublés du constat 19 de FINDINGS)
- Symptôme : la préparation de la course charge `vehicle/rgaze_e.arc.lz` (fichier 3907 du disque)
  via `fn_1_12A350` (`rel/main_rel/archive.c:442`), et `ARCInitHandle` s'arrête toujours sur
  `bad archive format`. Une build de trace montre que le chargeur prend la branche non compressée
  de `fn_1_12A4B0` (`:534`) : `fn_1_45B2C` pour la taille, puis `fn_1_458A0` pour 0xe3a0 octets
  bruts, et `fn_8006A3DC` sur ces octets compressés. L'indicateur de compression vient de
  `strncmp(&name[len - 3], d + 0x58, 3)` (`:460`) avec `d = (char *)&lbl_1_data_40600` (`:445`) :
  en retail, les chaînes du fichier sont adressées depuis cette seule base `.data`, mais lié en C,
  `lbl_1_data_40600` est un `u32` de 4 octets (`data/lbl_1_data_40600.c`) et les chaînes sont des
  objets séparés (`lbl_1_data_40608` est 0x110 octets après lui dans l'édition de liens du port,
  pas 8), donc `d + 0x58` n'est pas le suffixe et le test échoue. La même base sert au nom de
  fichier et aux messages des paniques de `:455`, `:466`, `:469`, et à `strings + 8` et aux
  offsets de messages de `fn_1_12A4B0` (`:546`, `:552`, `:573`, `:589`). Le LZSS de la décomp
  (`som.c`) appliqué au fichier du disque donne 0x21000 octets qui commencent par la magic ARC :
  l'archive, le décodeur et le lecteur de M-070 ne sont pas en cause.
- Correction proposée : nommer les chaînes qu'utilisent ces deux fonctions (le suffixe, le nom de
  fichier et les messages des paniques, comme `fn_1_12A734` utilise déjà `lbl_1_data_40608` et
  `lbl_1_data_40720`), ou définir le bloc de chaînes du TU comme un seul objet dans lequel pointe la
  base, hors MWCC.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_12A4B0` prend la branche compressée pour les archives `.lz` et `ARCInitHandle`
  accepte `vehicle/rgaze_e.arc.lz`.
### M-072 · L'initialisation de l'objet burner lit son pointeur propriétaire en `u32` à un offset PowerPC

- HEAD de la décomp : `77554535f` · Statut : corrigée dans `0bafe3fc7` (vérifiée à `fc5340282` : plus de faute dans `fn_1_9885C` ; la faute suivante est M-074)
- Catégorie : largeur des pointeurs, vues locales d'un même objet (trouvée sur Ryujinx, après
  M-071 ; même classe que M-053 et M-062)
- Symptôme : après le chargement des archives de course, `game_start_burner` → `fn_1_82724` →
  `fn_1_983CC` (`rel/main_rel/burner.c:279`) fait une faute à 0x7C dans `lbl_8006D7DC`, appelée
  depuis `fn_1_9885C` (`:496`). `fn_1_983CC` remplit un enregistrement de travail dont `unk_48`
  est un `void *` (`:268`, écrit à `:285`, à 0x50 sur AArch64), et `fn_1_98640` le recopie en
  entier dans un `BurnerObj` (`:419`) puis appelle l'initialisation de son type (`:421`, table à
  `:111`). Cette initialisation, `fn_1_9885C`, lit l'objet à travers sa propre vue
  `struct fn_1_9885C_Arg0` (`:485`), où `unk_48` est un `u32` à 0x48 (`:491`, lu à `:497`) : elle
  lit 32 bits 8 octets trop tôt (0 ici) et passe `v0 + 124` à `lbl_8006D7DC`. `BurnerObj`
  lui-même ne type que `prev`, `next` et `type` et laisse le reste en `body[0x4A0]`.
- Correction proposée : un seul type pour le corps de l'objet burner (la disposition de
  l'enregistrement de travail), utilisé par `fn_1_983CC`, `fn_1_98640` et les initialisations de
  type, avec `unk_48` en pointeur.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_1_9885C`.

### M-073 · `dvd.c` ne compile plus hors MWCC : une macro prend le nom d'un membre

- HEAD de la décomp : `77554535f` · Statut : corrigée dans `0bafe3fc7` (vérifiée à `fc5340282` : de nouveau 51 erreurs communes)
- Catégorie : régression du probe (les erreurs communes à PPC32 et AArch64 passent de 51 à 55)
- Symptôme : `dol/dvd/dvd.c:90` définit `DummyCommandBlock` comme
  `(fzgx_dvd_bss.DummyCommandBlock)` hors MWCC, et quatre instructions nomment aussi le membre à
  travers un pointeur, `bss->DummyCommandBlock` (`:594`, `:643`, `:668`, `:699`), que la macro
  transforme en `bss->(...)` : clang signale `expected identifier` sur chacune. Le port remplace la
  bibliothèque DVD par la sienne (`src/platform/dvd`), donc le jeu n'est pas touché ; le probe et
  quiconque compile ce fichier du SDK le sont.
- Correction proposée : renommer la macro ou le membre, ou écrire ces quatre instructions sans
  `bss->`.
- Vérification : `ninja` → `16 files OK` ; `make probe` côté port → de nouveau 51 erreurs
  communes.
### M-074 · Les cartes d'ombre de la course sont allouées en enregistrements de 0x4C octets, et `ShadowMap` en fait 0x60

- HEAD de la décomp : `fc5340282` · Statut : corrigée dans `d12d8d9a8` (vérifiée à `232f2dc3d` : plus de corruption du tas pendant la préparation de la course ; la faute à 0x3E3B6000 reste et c'est M-075)
- Catégorie : largeur des pointeurs, tailles PowerPC et vues locales (trouvée sur Ryujinx, après
  M-072 ; même classe que M-054, M-066 et M-068)
- Symptôme : pendant la préparation de la course, juste après le chargement du fichier 3510 du
  disque, le contrôle du tas trouve le tas 3 corrompu : le `prev` d'une cellule vaut 0, et le bloc
  en dessous est un `alloc(0x8e8)` que le jeu a étiqueté `car.c:1996`, qui se termine 24 octets
  avant cet en-tête. C'est `rel/main_rel/car.c:6763`, `fn_1_4630(..., count * 0x4c, ...)` pour 30
  cartes d'ombre, que `fn_1_5672C` (`shadowmap.c:156`, appelée à `car.c:6767`) initialise ensuite
  comme des enregistrements `ShadowMap` (`shadowmap.c:34`-`:43` : trois mots, une matrice 3×4 et
  quatre pointeurs). `ShadowMap` fait 0x4C octets sur PowerPC et 0x60 sur AArch64, donc les 30
  cartes dépassent le bloc de 0x258 octets. `car.c` parcourt les mêmes enregistrements à travers
  une vue opaque `CarShadow` de 0x4C octets (`car.c:734`-`:736`, boucle à `:6791`), et
  `rob.c:671`-`:673` a une autre copie de cette vue. Le jeu fait ensuite une faute à 0x3E3B6000.
- Correction proposée : mettre `ShadowMap` dans un en-tête, allouer `count * sizeof(ShadowMap)` à
  `car.c:6763`, et remplacer les deux vues `CarShadow` par ce type.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de corruption du tas après la mise en place des cartes d'ombre.
### M-075 · Trois vues de l'objet modèle du pilote divergent après 0xFC : un flottant écrase le pointeur du modèle

- HEAD de la décomp : `232f2dc3d` · Statut : corrigée dans `7cbae3891` (vérifiée à `5c6638905` : plus de faute dans `fn_80071268` ; la préparation de la course se bloque ensuite, cause pas encore trouvée, voir ARCHITECTURE)
- Catégorie : largeur des pointeurs, vues locales d'un même objet (trouvée sur Ryujinx, après
  M-074 ; même classe que M-072)
- Symptôme : pendant la préparation de la course (`game_start_burner` → `fn_1_8DBB0` →
  `fn_1_84860` → `fn_1_A7854` → `fn_1_A8270`), le jeu fait une faute à 0x3E3B6000 dans
  `fn_80071268` (`dol/av/avload.c:195`), dont l'argument modèle vaut 0x3E3B60AF, les bits d'un
  flottant. Chaque objet modèle de pilote est un bloc de 0x30C octets
  (`rel/main_rel/driver.c:700`) décrit de trois façons :
  - `FnA7E60Object` (`:196`-`:202`), par lequel `fn_1_A7E60` (`:1323`) range le modèle dans
    `unk_104` (`:1345`) : après `pad_fc[0xfc]` et le pointeur `unk_fc`, AArch64 place `unk_100` à
    0x108, `unk_104` à 0x110 et `unk_108` à 0x118 ;
  - `A7B5C_Obj` (`:473`-`:495`), uniquement des flottants jusqu'à 0x128, que remplit `fn_1_A7B5C`
    (`:1112`, appelée juste après à `:1349`) : `unk_114` (`:1119`), `unk_10c` (`:1134`) et
    `unk_110` (`:1135`), à leurs offsets PowerPC 0x10C à 0x11F sur les deux cibles ;
  - `struct fn_1_A8270_Arg0` (`:223`), par laquelle `fn_1_A8270` (`:1473`) lit `unk_104` à 0x110
    (`:1482`) et le passe à `fn_80071268` (`:1487`).
  Sur AArch64, le pointeur du modèle et celui des textures sont donc là où `fn_1_A7B5C` range
  `unk_110` et `unk_114`, et le flottant remplace le modèle. `Slot` (`:715`-`:718`) lit aussi
  `unk_108` derrière `pad_0[0x108]`, un quatrième offset pour le même champ.
- Correction proposée : un seul type pour l'objet modèle du pilote (les flottants et matrices
  d'`A7B5C_Obj`, puis les pointeurs), utilisé par `fn_1_A7E60`, `fn_1_A7B5C`, `fn_1_A8270`, le
  `Slot` de `fn_1_A744C` et l'allocation de `:700` (`sizeof` au lieu de 0x30C).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_80071268` appelée par `fn_1_A8270`.
### M-076 · Le nom du fichier de carte de la piste est formaté depuis une copie de pool coupée avant son terminateur

- HEAD de la décomp : `d1e0b7ac4` · Statut : corrigée dans `8e58e3a8f` (vérifiée à `b4f661d35` : les octets retail sont `"%sst%02d.gma.lz"` ; la carte de la piste se charge et la faute suivante est M-077)
- Catégorie : propriété des données, copies de chaînes de pool (trouvée sur Ryujinx, après le
  blocage de la préparation de la course)
- Symptôme : juste après le chargement des modèles de pilote, `fn_1_7ACDC`
  (`rel/main_rel/screen_effect_b.c:2202`, appelée avec la piste à `game.c:7665`) formate le nom du
  fichier de carte de la piste avec `sprintf(file, str_7E8, str_7E0, course)` (`:2624`), le charge
  avec `fn_1_D3768` (`:2627`) et passe le résultat à `fn_80077BD4` (`:2629`), qui fait une faute à
  l'adresse 0 sur le NULL reçu. Les trois copies de pool qu'utilise la fonction (`:2540`-`:2542`)
  sont dimensionnées par l'écart jusqu'à la copie suivante : `str_7D0` vaut `"%sst%02d.tpl.lz"` avec
  son terminateur, `str_7E0` vaut `"stage/"`, mais `str_7E8` fait exactement les 8 octets
  `"%sst%02d"`, sans terminateur et sans copie après lui. Hors MWCC, `sprintf` lit au-delà du
  tableau, dans ce que l'édition de liens a placé derrière, et le nom ne correspond à aucun fichier.
  Le dossier `stage/` du disque contient `stNN.tpl.lz` et `stNN.gma.lz` pour chaque piste, donc la
  chaîne retail continue très probablement par `".gma.lz"` ; lire les octets retail plutôt que
  cette supposition.
- Correction proposée : donner à `str_7E8` toute sa chaîne retail, terminateur compris (et
  vérifier si le générateur de pool a coupé d'autres copies au début de l'objet suivant sans
  terminateur).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_D3768` ouvre `stage/stNN.gma.lz` et `fn_80077BD4` reçoit une liste de cartes.
### M-077 · Les deux tables de cinq pointeurs du chargeur de mouvements sont allouées sur 0x14 octets

- HEAD de la décomp : `b4f661d35` · Statut : corrigée dans `28aea28b3` (vérifiée à `b4b194c0b` : les deux tables sont allouées sur 0x28 octets ; la faute suivante est M-078)
- Catégorie : largeur des pointeurs, tailles PowerPC (trouvée sur Ryujinx, après M-076 ; même
  classe que M-054, M-066 et M-068)
- Symptôme : après le chargement de la carte de la piste, `fn_1_7ACDC` → `fn_1_13B98` →
  `fn_1_9D420` (`rel/main_rel/background.c:5927`) fait une faute à 0xA00000000 (en mode
  `HostMappedUnsafe`, Ryujinx lui-même meurt sur une AccessViolationException ; `HostMapped` donne
  la faute guest). `fn_1_9D420` alloue les tables de mouvements `lbl_1_bss_6EA78` (`.mta`) et
  `lbl_1_bss_6EA7C` (`.skl`) sur 0x14 octets chacune (`:6026`, `:6027`), cinq pointeurs de 4 octets
  sur PowerPC, puis les indexe comme des `void *[5]` pour `j` de 0 à 4 (`:6030`, `:6039`-`:6040`,
  `:6056`-`:6057`). Sur AArch64, il leur faut 0x28 octets : les entrées 3 et 4 sont au-delà du bloc,
  leur test « déjà chargé » lit ce qui suit, et les chargeurs y rangent leurs pointeurs.
- Correction proposée : allouer `5 * sizeof(void *)` pour les deux tables (ou les typer en
  `void *[5]`).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_1_9D420` et plus de corruption du tas après le remplissage des
  tables de mouvements.
### M-078 · L'adresse du tampon du locked cache est tronquée à 32 bits par une déclaration et une variable locale

- HEAD de la décomp : `b4b194c0b` · Statut : corrigée dans `6b66f6556` (vérifiée à `a259a586d` : la troncature était réelle, mais la faute qui lui était attribuée est restée : les registres des dumps montrent l'effacement déjà fait, et la faute est le nom NULL de M-079)
- Catégorie : largeur des pointeurs, déclaration contradictoire (trouvée sur Ryujinx, après M-077)
- Symptôme : les allocations de `fn_1_9D420` passent par `fn_1_4630`, qui efface chaque bloc avec
  `fn_800793D4` (`dol/av/avdisp_tail.c:525`). Une fois le locked cache mis en place, cet
  effacement écrit d'abord dans le tampon `lbl_801A6DB0` puis le recopie avec `LCStoreBlocks` ; le
  jeu fait une faute là, à une adresse qui bouge avec la disposition (0x6C5192000 et 0 dans deux
  builds ; en mode `HostMappedUnsafe`, Ryujinx lui-même meurt). `fn_800791A4` fixe le tampon
  (`:449`-`:457`) : `fn_800702E4` renvoie un `uptr` (`dol/av/avsystem.c:410`), mais
  `avdisp_tail.c:105` le déclare `extern u32 fn_800702E4(u32)`, et le résultat passe par la variable
  locale `u32 t1` (`:450`, `:453`) avant `lbl_801A6DB0 = t1` (`:454`), un `uptr`. L'adresse est
  tronquée deux fois à ses 32 bits bas. Le contrôle du tas du port n'a vu ni allocation ratée ni
  corruption sur ce chemin.
- Correction proposée : déclarer `fn_800702E4` comme il est défini (`uptr`, idéalement depuis un
  en-tête) et garder le résultat dans une variable locale `uptr`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus de faute dans `fn_800793D4` / `fn_800791E8` une fois le locked cache activé.
### M-079 · Le chargeur de mouvements lit sa table de noms dans une copie de disposition remplie de zéros

- HEAD de la décomp : `a259a586d` · Statut : corrigée dans `c557e0a1d` (vérifiée à `c5ec3810f` : les noms de mouvements sont lus dans `lbl_1_data_2C824` ; la faute à 0 reste et c'est M-080)
- Catégorie : propriété des données, copies de disposition (trouvée sur Ryujinx ; même classe que
  M-063 et que le constat 19 de FINDINGS)
- Symptôme : pendant la préparation de la course, `fn_1_9D420` (`rel/main_rel/background.c`) fait
  une faute à l'adresse 0 juste après ses deux allocations de tables (le bloc JIT du dump commence
  dans le `LCQueueWait` du port et continue à travers `fn_800793D4`, `fn_1_4630` puis de retour dans
  `fn_1_9D420` ; ses registres montrent l'effacement de 0x28 octets déjà fait). Pour chacun des cinq
  mouvements, la boucle prend `name = fn_1_9D420__lbl_1_data_2C824__fzgx_offset_C[j].unk_0`
  (`:6032`) et appelle `strlen(name)` (`:6034`). Cette table est une copie de disposition que le TU
  de la fonction définit aussi hors MWCC,
  `fn_1_9D420_Entry fn_1_9D420__lbl_1_data_2C824__fzgx_offset_C[5] = {{NULL, 1}}` (`:5981`, à côté
  de `fn_1_9D420__fzgx_obj_lbl_1_data_2C824` à `:5980` et des tableaux `fzgx_pool_gap_`), donc tous
  les noms sont NULL. La table retail, avec les noms des mouvements, est `lbl_1_data_2C824`
  (`data/lbl_1_data_2BD40.c:946`) à l'offset 0xC ; seul `lbl_1_data_2A0C0` atteint son propriétaire
  par `FZGX_OWNER` (`:5976`).
- Correction proposée : hors MWCC, faire de la copie de `:5981` (et de ses voisines) une vue de
  `lbl_1_data_2C824` + 0xC par `FZGX_OWNER`, comme le TU le fait pour `lbl_1_data_2A0C0`, et vérifier
  les autres scaffolds `fzgx_obj_`/`fzgx_pool_gap_` définis hors MWCC pour le même problème.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_9D420` trouve les noms des mouvements et ouvre leurs fichiers `.skl` et `_test.mta`.
### M-080 · Le chargeur de mouvements parcourt les objets placés de la piste par une vue de 0x50 octets sur des enregistrements de 0x58

- HEAD de la décomp : `c5ec3810f` · Statut : corrigée dans `7afb3aad6` (vérifiée à `9821e4f78` : `fn_1_9D420` passe ; la faute suivante est M-081)
- Catégorie : largeur des pointeurs, vues locales d'un même objet (trouvée sur Ryujinx, après
  M-079 ; même classe que M-072 et M-075)
- Symptôme : M-079 corrigée, les noms de mouvements sont bons, mais `fn_1_9D420` fait toujours une
  faute à l'adresse 0 avant d'ouvrir le moindre `.skl` : `strlen(model)`
  (`rel/main_rel/background.c:6056`) reçoit NULL de `model = obj->unk_8->unk_8->unk_4` (`:6054`).
  `stcoli.c:1526` passe `lbl_1_bss_3BE0->sub54`, un tableau de `ColiSub54`
  (`include/rel/main_rel/coli_course.h:257`-`:270`, 0x58 octets sur AArch64, `unk_38` à 0x48), et
  `fn_1_9D420` (`:6032`) le parcourt comme son propre `fn_1_9D420_Object` (`:5960`-`:5968`,
  « 0x40 octets » avec des bourrages PowerPC : 0x50 octets sur AArch64, `unk_38` à 0x40). À partir
  du deuxième objet, `obj++` (`:6050`) tombe 8 octets trop court à chaque pas, et `unk_38` est
  `ColiSub54.unk_34` dès le premier. Les vues de la chaîne `unk_8` (`fn_1_9D420_SceneObject`,
  `fn_1_9D420_Lod`) sont locales elles aussi et sont à vérifier face à `ColiModelEntry`.
- Correction proposée : prendre un `ColiSub54 *` et lire ses membres (et la chaîne typée
  `ColiModelEntry`) dans `fn_1_9D420`, et dans ses fonctions auxiliaires qui utilisent les mêmes vues
  locales.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_9D420` ouvre les fichiers `.skl` et `_test.mta` correspondants.

### M-081 · Les copies du pool lues octet par octet gardent leurs octets retail en mots `u32` natifs

- HEAD de la décomp : `9821e4f78` · Statut : corrigée dans `58f0c8c18` et `47e0a0943` (vérifiée à `a54c17c07` : `fn_1_9AABC` ouvre `bg/bg_<décor>.tpl.lz` et `.gma.lz` ; la faute suivante est M-082)
- Catégorie : ordre des octets, données du pool (trouvée sur Ryujinx, après M-080)
- Symptôme : après le chargeur de mouvements, `fn_1_9AABC` (`rel/main_rel/background.c:4073`)
  demande au disque `s0x8895780t.` (loggé par `DVDConvertPathToEntrynum` du port), `fn_1_D3A4C`
  renvoie NULL et `fn_80077D40` (`dol/av/avdisp_mat.c:1332`) fait une faute à l'adresse 0. Les
  pools qu'elle formate (`:4061`-`:4072`) sont des `union { u32 w[]; char v[]; }` initialisées
  avec des mots big-endian (`0x25732573, ...`) et lues par `.v` ; sur un hôte little-endian chaque
  groupe de quatre octets sort inversé (l'ELF contient `s%s%lpt..zl.` pour `"%s%s.tpl.lz"`).
  `string_c` ne contient de plus que les quatre octets `"%s%s"`, sans terminateur (classe M-076) :
  le second `sprintf` (`:4104`) déborde de son tampon de pile de 0x20 octets dans le premier.
  `fzgx_pool_init_fzgx_burner_indices` (`:3834`, `u8 v[0x70]`) est lu de la même façon (`:4074`),
  l'indice de décor est donc faux lui aussi. 34 pools ont cette forme (`u32 w[]` avec une vue
  `char`/`u8`/`s8`) dans `background.c`, `enemy_ctrl.c`, `ghost.c`, `spline.c`, `customize.c`,
  `_prolog.c` et `emb_memcard.c` ; 30 sont lus par la vue octets.
- Correction proposée : émettre les pools lus octet par octet en initialiseurs d'octets
  (`char v[] = "..."` ou listes `u8` dans l'ordre retail) au lieu de mots `u32`, ou choisir
  l'ordre des mots depuis `fzgx_endian.h` ; donner à `string_c` ses octets retail jusqu'au
  terminateur (à lire dans le `.data` retail, sans doute `"%s%s.gma.lz"` puisque `fn_1_D3768`
  charge le modèle `.gma.lz`).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_9AABC` ouvre `bg/bg_<décor>.tpl.lz` et `.gma.lz`.

### M-082 · Le filtre de modèles du burner parcourt les entrées du `.gma` chargé comme des enregistrements `{s32, char *}` de 16 octets

- HEAD de la décomp : `a54c17c07` · Statut : corrigée dans `94466d3da` (vérifiée à `0c60fd91a` : `fn_1_9CF78` reconnaît les noms du modèle du décor et appelle le filtre du décor ; la faute suivante est M-083)
- Catégorie : largeur des pointeurs, vues locales de données chargées (trouvée sur Ryujinx, après
  M-081 ; même classe que M-072, M-075 et M-080)
- Symptôme : M-081 corrigée, `fn_1_9AABC` charge `bg/bg_<décor>.tpl.lz` et `.gma.lz`, puis appelle
  `fn_1_9CF78` (`rel/main_rel/background.c:5810`, depuis `:4166`), qui fait une faute dans
  `strlen` sur `0x8098637f80986720` (en mode `HostMappedUnsafe`, Ryujinx lui-même meurt d'une
  AccessViolationException ; `HostMapped` donne la faute côté jeu). `fn_1_9CF78` suit
  `lbl_1_data_2CC30` jusqu'à `lbl_1_bss_384B4`, le modèle que `fn_1_D3768` a renvoyé, et lit ses
  entrées par le `TblEntry` local (`:5799`-`:5802`, `{ s32 type; const char *str; }` : 16 octets
  sur AArch64, `str` à 8) et le `TblGroup` local (`:5804`-`:5808`). Le chargeur garde ces entrées
  comme les enregistrements de 8 octets du fichier, deux handles 32 bits (`MdlEntry`,
  `mdlload.c:10`-`:13` ; `fn_800711A8` de `dol/av/avload.c` avance de 8 et passe par
  `FZGX_MMU_ADDR`). `s = e->str` (`:5833`) lit donc les deux handles de l'enregistrement suivant
  comme un seul pointeur, et `e++` saute un enregistrement sur deux. Les callbacks du filtre
  reçoivent `e` et lisent son premier mot (`fn_1_9D93C`, `:6198`), qui n'est juste que pour le
  premier enregistrement.
- Vu aussi : les tables de filtres vers lesquelles le pool fait pointer l'`arg0` de `fn_1_9CF78`
  sont des données retail typées en tableaux `u16` (`lbl_1_data_2A30C`,
  `rel/main_rel/data/lbl_1_data_28060.c:551`, `{0x0000, 0x0003, ...}`). Lues par `q->type` comme
  un `s32` sur un hôte little-endian, le type 3 devient 0x30000 et tombe dans `default`. C'est la
  classe M-081 : ces mots devraient être initialisés comme valeurs `s32` (ou permutés via
  `fzgx_endian.h`), avec les pointeurs de chaînes au pas de l'hôte.
- Correction proposée : parcourir les entrées du modèle comme des `MdlEntry` (8 octets, le nom lu par le handle à 4
  via `FZGX_MMU_ADDR`) dans `fn_1_9CF78` et les callbacks qu'elle alimente ; typer les
  tables de filtres en enregistrements `{ s32 type; const char *str; }` avec des pointeurs hôte et
  des types `s32`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_9CF78` reconnaît les noms du modèle du décor et `fn_1_9AABC` revient.

### M-083 · Le burner garde le bloc de travail du décor dans une copie de `lbl_1_data_2A7E0` que les callbacks du décor ne lisent jamais

- HEAD de la décomp : `0c60fd91a` · Statut : corrigée dans `aeff80a22` (vérifiée à `269e77d6b` : le callback du décor écrit dans le bloc de travail ; la faute suivante est M-084)
- Catégorie : propriété des données, copies d'échafaudage (trouvée sur Ryujinx, après M-082 ;
  même classe que M-071 et M-079)
- Symptôme : M-082 corrigée, `fn_1_9CF78` reconnaît les noms du modèle du décor et appelle le
  filtre du décor, `fn_1_DCB9C` (`rel/main_rel/bg_san_d.c:492`), qui fait une faute en écrivant à
  0x1584 (`obj->unk_1584 = *data`, `:498`) : `obj = lbl_1_data_2A7E0.unk_3C` (`:495`) est NULL.
  `fn_1_9AABC` alloue ce bloc dans `fzgx_pool_init_fzgx_burner_state.v.work`
  (`rel/main_rel/background.c:4163`), et y lit et remet à zéro `current`, `buffer` et `work`
  (`:4128`-`:4142`). Ce pool (`:3755`, `fn_1_9AABC_state`) est l'objet retail
  `lbl_1_data_2A7E0` (`work` est son `unk_3C`), mais hors MWCC c'est une mémoire séparée
  (0x88 octets ; le propriétaire fait 0x120 octets ailleurs dans `.data`). Les 89 lecteurs de
  `lbl_1_data_2A7E0.unk_3C` dans 21 fichiers (`bg_*.c`, `ranking_c.c`, `ranking_d.c`, `spline.c`,
  `effect_car.c`, ...) ne voient jamais le bloc ; le premier callback du décor fait la faute. La
  copie d'échafaudage `fn_1_9A1E8__fzgx_obj_lbl_1_data_2A7E0` (`background.c:1523`, `:1538`) est
  encore le même objet.
- Correction proposée : faire utiliser `lbl_1_data_2A7E0` lui-même par `fn_1_9AABC` (et
  `fn_1_9A1E8`), avec `current`, `unk38`, `work` et `buffer` comme membres de `Obj_1_data_2A7E0` à
  leurs offsets hôte, et supprimer les copies.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `lbl_1_data_2A7E0.unk_3C` contient le bloc alloué par `fn_1_9AABC` quand `fn_1_DCB9C`
  s'exécute.
- Pas encore creusé : à partir de 15,6 s, le log répète quelques dizaines de fois
  `ARCOpen(): file 'gazelle_100.tpl'` et `.gma` « not found under /chara/ in the archive » avant la
  faute.

### M-084 · Le filtre de modèles du burner parcourt `lbl_1_data_2CC30` comme une liste de pointeurs dont le terminateur est un `u32` de 4 octets

- HEAD de la décomp : `269e77d6b` · Statut : corrigée dans `260554a83` (vérifiée à `f74079116` : `fn_1_9AABC` revient ; la faute suivante est M-085)
- Catégorie : largeur des pointeurs, données typées par leurs relocations (trouvée sur Ryujinx,
  après M-083)
- Symptôme : M-083 corrigée, `fn_1_9CF78` (`rel/main_rel/background.c`) reconnaît tous les noms
  du modèle du décor (39 noms pour le décor de feu, le dernier `S_GRID`) et le callback du décor
  s'exécute. Le parcours fait ensuite une faute en lisant à 0x900000000.
  `p = (TblGroup ***)&lbl_1_data_2CC30` (`:5872`) avance par `p++` (`:5877`, `:5921`) jusqu'à
  `*p == 0` (`:5874`). L'unité de données type le bloc comme `{ u8 *at_0; u32 at_4; u32 at_8; ... }`
  (`rel/main_rel/data/lbl_1_data_2CC30.c:11`, `include/rel/main_rel/data/lbl_1_data_2CC30.h`) : sur
  AArch64, le NULL qui termine la liste est le `at_4` de 4 octets. Le second `*p` lit donc `at_4`
  et `at_8` ensemble, ce qui donne `0x6D6F746900000000`, les octets de `"moti"` dans la moitié
  haute ; Ryujinx en garde 36 bits. Les mots qui suivent (`at_8`-`at_34` : `"motion"`, `"_SKL0"`,
  `"%s.skl"`, `"%s_test.mta"`, `".."`) sont des mots `u32` natifs : lus en `char`, ils sortent
  inversés sur un hôte little-endian (l'ELF contient `itom` ; classe M-081).
  `include/rel/main_rel/background.h:57`-`:62` déclare aussi `lbl_1_data_2CC30` avec un autre type,
  `Obj_1_data_2CC30`.
- Correction proposée : typer le bloc comme une liste `void *[2]` terminée par NULL, suivie des
  chaînes en tableaux `char` dans l'ordre retail, et utiliser le même type dans `background.h`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_9CF78` revient après le modèle du décor et `fn_1_9AABC` appelle le `enter` du décor.

### M-085 · `fn_1_9A508` lit l'indice de décor dans une copie statique de `lbl_1_data_2A7E0` que rien n'écrit

- HEAD de la décomp : `f74079116` · Statut : corrigée dans `7b845f16d` (vérifiée à `85c52caa3` : `fn_1_9A1E8` revient ; l'arrêt suivant est M-086)
- Catégorie : propriété des données, copies d'échafaudage (trouvée sur Ryujinx, après M-084 ;
  même classe que M-083)
- Symptôme : M-084 corrigée, `fn_1_9AABC` revient et le jeu ouvre une quinzaine de fichiers de
  plus. Ensuite `fn_1_9A1E8` → `fn_1_DAD6C` (`rel/main_rel/bg_san_c.c`) → `fn_1_9A508`
  (`rel/main_rel/background.c:1802`) → `fn_1_9D0EC` fait une faute à l'adresse 0. Le nom de
  l'objet placé est valide ; la table de règles `arg2` est NULL et `r->str` lit à 0+8.
  `fn_1_9A508` prend l'indice dans `fzgx_pool_init_lbl_1_data_2A0C0__fzgx_offset_720.v.index`
  (`:1803`), un `SelectionState` statique (`:1611`-`:1614`) initialisé avec les octets retail.
  0x2A0C0 + 0x720 donne `lbl_1_data_2A7E0`, dont `unk_0` contient l'indice de décor que le burner
  range, mais hors MWCC cette copie est une mémoire séparée que rien n'écrit. GCC la remplace par
  sa valeur initiale, et l'ELF n'en a aucun symbole. `index` n'est donc jamais le décor,
  `…_offset_FBC.v[index]` est l'emplacement vide 0, et la table de règles est NULL. Le callback
  vient de `…_offset_AEC.v[index].callback` (`:1807`). Ce pool est typé `SelectionRow v[34]`
  (`:1605`-`:1609`, 0x28 octets sur AArch64), mais son initialiseur suit la disposition PowerPC
  (`:1752`, `u32 w_0[9]; void *p_24[180]; ...`) : ses rangées ne tombent pas sur `v[]`. C'est
  l'élément déjà listé comme en attente.
- Correction proposée : lire `index` dans `lbl_1_data_2A7E0.unk_0` (ou faire du pool une vue de
  cet objet, comme pour M-083), et initialiser `…_offset_AEC` par `SelectionRow`, avec un
  pointeur hôte par rangée.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_9D0EC` reçoit la table de règles et le callback du décor, et `fn_1_9A1E8` revient.

### M-086 · Le constructeur de lignes des CPU lit les sondes de collision par une vue locale aux offsets PowerPC

- HEAD de la décomp : `85c52caa3` · Statut : corrigée dans `d040f90af` (vérifiée à `fdcf4abf5` : plus de panique `m_search` ; l'arrêt suivant est M-087)
- Catégorie : largeur des pointeurs, vues locales d'un même objet (trouvée sur Ryujinx, après
  M-085 ; même classe que M-072, M-075 et M-080)
- Symptôme : M-085 corrigée, la mise en place du décor va jusqu'au bout (pas de faute, la mise en
  place de la course continue), puis le jeu s'arrête de lui-même : `ERROR in coli.c (0)
  m_search: 00000000` et `OSPanic` depuis `fn_1_207DC` (`rel/main_rel/coli.c:8395`), appelée par
  `fn_1_C3A0C` (`rel/main_rel/enemy_ctrl.c`, `:2041` et `:2070`) ; le launcher reçoit le code de
  sortie -2. `fn_1_C3A0C` prend `fn_1_14F04()` (`coli.c`, `&lbl_801A66CC->radius` dans
  `ColiWork`, `:2870`-`:2894`) comme un `EnemyTrack` (`enemy_ctrl.c:1659`-`:1664`) : `laneCount`
  à +0x1C et `lanes[]` de `Sig_fn_1_207DC_A` (0x80 octets, drapeaux à 0x7C, `:1621`-`:1624`) à
  +0x400. Ce sont les offsets retail de `ColiWork.total` et `ColiWork.probes`. Sur AArch64,
  `ColiContact` contient un pointeur (`link`, `:2844`) et passe de 0x48 à 0x50 octets ; avec
  `hits[5]` et `contacts[8]` devant, `probes` se trouve à +0x46C de `radius` (mesuré avec GCC
  devkitA64 : `radius` 0x1B0, `probes` 0x61C, `ColiProbe` 0x80 avec `mask` à 0x7C). La vue lit
  0x6C octets trop tôt, dans `contacts[]`, donc `unk_7C` vaut 0 et `fn_1_207DC` panique.
  `fn_1_207DC_obj` (`coli.c:838`-`:849`) est la même vue de `ColiProbe`.
- Correction proposée : faire renvoyer `ColiWork *` (ou `ColiProbe *`) par `fn_1_14F04`, et lire
  `total` et `probes[lane]` par `ColiWork`/`ColiProbe` dans `enemy_ctrl.c` et `fn_1_207DC`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, plus d'erreur `m_search` et `fn_1_C3A0C` construit les lignes des CPU.

### M-087 · La table de zones des CPU reste dans l'ordre des octets du disque, et le constructeur de lignes ne trouve jamais son terminateur -1.0

- HEAD de la décomp : `fdcf4abf5` · Statut : corrigée dans `0ef676d61` (vérifiée à `7804d27d0` : le constructeur de lignes ne boucle plus ; la faute suivante est M-088)
- Catégorie : ordre des octets, données du disque lues en natif (trouvée sur Ryujinx, après M-086 ;
  même classe que M-070)
- Symptôme : M-086 corrigée, `fn_1_C3A0C` (`rel/main_rel/enemy_ctrl.c:2069`) passe `fn_1_207DC`,
  puis le thread du jeu se bloque : à partir de 20 s, le watchdog le trouve trois fois de suite à
  l'entrée de `fn_1_214C4` (`rel/main_rel/coli.c:8742`), appelée depuis `fn_1_C3A0C`. L'écran
  reste sur sa dernière image alors que l'émulateur répond encore. `fn_1_C3A0C` fait
  `lbl_1_bss_7AC8C = fn_1_14DC4()` (`:2140`), c'est-à-dire `lbl_1_bss_3BE0->unk_14`.
  `GenerateLines` (`:2037`) le parcourt ensuite comme des enregistrements `LineEntry` jusqu'à ce
  que `e->unk_4 > -1.0` devienne faux (`:2046`), en appelant `fn_1_214C4` pour chacun.
  `stcoli.c:1013` range `unk_14` comme un pointeur brut dans l'image disque (`COLI_RP`, `:495`)
  et ne convertit aucun de ses enregistrements. Tous les floats y sont encore big-endian : le
  terminateur -1.0 (`BF 80 00 00`) se lit comme un minuscule dénormal positif, et le parcours ne
  finit jamais.
- Correction proposée : convertir les enregistrements de zone (`CpuZone`/`LineEntry`, 0x14 octets :
  quatre `f32`, deux `u8`) dans l'ordre natif quand `stcoli.c` construit l'en-tête, comme pour les
  autres enregistrements, terminateur compris. L'autre option est de les lire par
  `FZGX_BE_F32_LOAD` dans `enemy_ctrl.c`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_C3A0C` revient et la mise en place de la course continue.

### M-088 · `enemy_ctrl.c` parcourt les machines par une vue `Machine` locale de 0x628 octets ; `CarBody` fait 0x640 sur AArch64

- HEAD de la décomp : `7804d27d0` · Statut : corrigée dans `16fb26b4d` (vérifiée à `32f4b7e82` : plus de faute dans `fn_1_C40A0` ni d'échec du tas ; la faute suivante est M-089)
- Catégorie : largeur des pointeurs, vues locales d'un même objet (trouvée sur Ryujinx, après
  M-087 ; même classe que M-072, M-075, M-080 et M-086)
- Symptôme : M-087 corrigée, `fn_1_C3A0C` construit les lignes des CPU. La suite varie d'un run à
  l'autre :
  - une faute à 0xF00000000 dans `fn_1_C40A0` (`rel/main_rel/enemy_ctrl.c:2182`, appelée via
    `fn_1_C3A0C` ; le dump de Ryujinx commence dans `fn_1_86624`, le bloc JIT ayant continué après
    son retour) ;
  - ou le tas 2 trouvé corrompu (`OSCheckHeap: Failed 0 < ftotal && ftotal <= hd->size`) à
    l'allocation suivante du chargeur de mouvements `fn_1_9D420`, puis une faute à 0xC80A6B000.

  `fn_1_C40A0` parcourt `count` machines depuis `lbl_1_bss_6D838` (`car.c:8174`) par `racer++`
  (`:2463`) et écrit `sub->lane` à travers `sub = racer->ai` (`:2456`-`:2461`) pour chaque machine
  CPU. Son `Machine` (`:2412`-`:2432`, `ai` à 0x484 en retail, complété jusqu'à 0x620) fait 0x628
  octets sur AArch64. Le tableau des machines contient des `CarBody`
  (`include/game/main_rel/car_types.h:241`), de 0x640 octets sur cette cible, avec `unk_484` à
  0x488 (mesuré avec GCC devkitA64). À partir de la deuxième machine, chaque vue tombe 0x18 octets
  plus court de plus, si bien que `ai` est lu au milieu de la machine précédente : des valeurs du
  genre `0x0000000F00000000`. L'écriture de `lane` tombe alors là où ça pointe, dans le tas 2
  quand la valeur est par hasard mappée, d'où le tas corrompu. Le même `Machine` est déclaré trois
  autres fois dans le fichier (`:214`-`:234`, `:1571`-`:1591`, `:2530`-`:2550`).
- Correction proposée : utiliser `CarBody` (ou une vue de taille `sizeof(CarBody)` avec `ai` à
  `offsetof(CarBody, unk_484)`) aux quatre endroits, avec un `_Static_assert` hôte sur la taille.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_C40A0` lit un `ai` valide pour chaque machine CPU, et heapcheck ne signale aucun
  échec.

### M-089 · Le serveur de flux ADX reçoit un handle CVFS dont la moitié basse vaut 0 et la moitié haute 0x3D800

- HEAD de la décomp : `32f4b7e82` · Statut : corrigée dans `241f10025` (vérifiée à `f6a18f4dd` : le serveur de flux dépasse la lecture du statut d'`execServer_A80C` ; la faute suivante est M-091)
- Catégorie : largeur des pointeurs, valeur 32 bits rangée dans la moitié haute d'un pointeur
  (trouvée sur Ryujinx, après M-088 ; même forme que M-084)
- Symptôme : M-088 corrigée, le thread du jeu ne fait plus de faute. Environ 2 s après la frame
  300, le thread serveur ADX (le thread OS qui exécute `fn_80058DB4` → `fn_80041330` →
  `fn_80047608`) fait une faute à l'adresse 0 dans `fn_800546A0` (`dol/adx/cri_cvfs.c:511`). Elle
  était appelée par `execServer_A80C` (`fn_8004A80C`, `dol/adx/adx_stmc.c:226`,
  `stat = fn_800546A0(stm->file)` à `:238`). Le handle reçu vaut `0x0003D80000000000` : moitié
  basse à 0, moitié haute à `0x3D800` (123 secteurs de 2 Kio), que Ryujinx tronque à la page 0.
  `ADXStream` (`adx_stmc.c:65`-`:95`) est un type natif, et son pool `lbl_8017D708` y est typé
  hors MWCC (`:106`, 40 x 0x88 octets dans l'ELF). `cvFsOpen` (`cri_cvfs.c:606`) remplit les deux
  membres du handle. Quelque chose range donc une taille de 32 bits 4 octets après le début de
  `stm->file` (offset hôte 0x10), ou passe au serveur un mauvais flux. Le `read_size` retail est à
  0x14, exactement cette moitié haute sur AArch64 : un écrivain qui utilise la disposition PowerPC
  d'`ADXStream`, ou une copie de flux au pas PowerPC, colle à la valeur. Aucun écrivain de ce genre
  n'a été trouvé dans `adx_stmc.c`, et les autres fichiers ADX ne tiennent que des `ADXStream *`.
- Correction proposée : trouver l'écriture (un watchpoint matériel sur `&stm->file` + 4, ou une
  assertion sur la moitié haute de `stm->file` dans `fn_8004A80C`), et faire utiliser `ADXStream`
  par cet écrivain.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, le thread serveur ADX dépasse `execServer_A80C`.

### M-090 · Le fondu de sortie du logo AV sort rouge : sa rampe d'alpha atterrit dans le canal rouge

- HEAD de la décomp : `32f4b7e82` · Statut : corrigée dans `4a94ff096` (vérifiée à `f6a18f4dd` : les frames 290, 295 et 300 font maintenant en moyenne (11, 11, 11), (5, 5, 5) et (1, 1, 1))
- Catégorie : ordre des octets, mots de couleur (trouvée avec les captures d'images du port ;
  classe M-081)
- Symptôme : le propriétaire voit un écran rouge entre le logo AV et l'écran de la carte mémoire,
  à `7804d27d0` et encore à `32f4b7e82`, après les deux passes de couleurs. Les captures toutes les
  5 frames (`capture_frames`, 320x180) donnent le fondu de sortie de l'écran AV aux frames 290, 295
  et 300 avec des couleurs moyennes (45, 11, 11), (124, 5, 5) et (205, 1, 1). Le voile qui devrait
  assombrir vers le noir ne monte qu'en rouge, et la frame 305 est noire. Le log du moteur de rendu
  montre la couleur d'effacement de l'EFB qui reste `00 00 00 00`/`00 00 00 ff` pendant ce temps :
  le rouge est donc une couleur dessinée, une couleur de fondu dont l'octet d'alpha est lu comme du
  rouge. Ça colle à un `{r, g, b, a}` construit dans un ordre d'octets et envoyé dans l'autre (un
  `u32` qui porte l'alpha dans son octet de poids faible réinterprété en `GXColor`, ou les octets
  d'un `GXColor` lus comme un mot natif pour `GX_WRITE_U32`). Le dessin appartient à la séquence
  de démarrage avant la vérification de la carte mémoire, pas à `fn_1_B8EDC` de `memcard.c` (son
  fondu écrit l'alpha octet par octet, après `FZGX_BE32_WORD`), et le chemin de la couleur
  d'effacement est correct.
- Correction proposée : trouver le dessin du fondu de l'écran AV (le mode qui affiche `bmp_logo` et
  le fait disparaître avant l'écran de la carte mémoire) et construire sa couleur dans l'ordre de
  la mémoire.
- Vérification : sur le port, les captures des frames 285-305 assombrissent vers le noir avec R, V
  et B égaux.

### M-091 · Les deux vtables de périphériques CVFS font 0xA8 octets sur AArch64, et `cvFsOpen` appelle un emplacement à 0xC0

- HEAD de la décomp : `f6a18f4dd` · Statut : corrigée dans `8d6547fee` (vérifiée à `837667198` : le serveur ADX ouvre `/snd/adx_bgm/adv_gc.adx` et lit le fichier du flux ; la faute suivante est M-092)
- Catégorie : largeur des pointeurs, données typées par leurs relocations (trouvée sur Ryujinx,
  après M-089 ; même classe que M-084)
- Symptôme : M-089 corrigée, le thread serveur ADX ouvre le fichier de son flux. `cvFsOpen`
  (`fn_80054B6C`, `dol/adx/cri_cvfs.c:606`), appelée depuis `fn_8004A5F4`, saute alors à
  `0xFF7012BF0370CD3D` : un appel indirect par la `CvFsInterface` du périphérique à +0xC0,
  emplacement 24 (`OptFn1`, appelé avec `(NULL, 100, 0, 0)`). `CvFsInterface` (`cri_cvfs.c:22`)
  contient 26 pointeurs de fonction, soit 0xD0 octets sur AArch64. Les deux vtables que renvoient
  `fn_80056584` (`gcci.c:590`) et `fn_8005A5A8` (`mfci.c:461`), `lbl_80132260` et `lbl_801324F0`
  (`dol/data/lbl_8012D9B8.c:4333` et `:4448`), sont typées `Data_lbl_80132260`/`Data_lbl_801324F0`
  (`include/dol/data/lbl_80132260.h`, `lbl_801324F0.h`) : 15 emplacements en pointeurs de fonction
  avec des trous `u32`, puis onze mots `u32` pour les emplacements 15 à 25. Elles font 0xA8 octets
  dans l'ELF. Les emplacements à partir du 15 sont lus par paires de mots, et l'emplacement 24 à
  0xC0 tombe au-delà de l'objet, dans les données suivantes. Sur PowerPC, c'est le mot nul à 0x60,
  donc `cvFsOpen` saute l'appel.
- Correction proposée : définir les deux vtables comme des `CvFsInterface` (avec NULL pour les
  emplacements vides), et utiliser ce type dans les en-têtes de l'unité de données.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `cvFsOpen` renvoie un handle pour le fichier du flux ADX.
### M-092 · Départ de course : `fn_1_2E268` lit 28 pointeurs de pilote de `lbl_1_bss_3C30.unk_2C` qui contiennent des flottants

- HEAD de la décomp : `837667198` · Statut : corrigée dans `bb9bc9725` (vérifiée à `9605b0b26` : `fn_1_2E268` ne fait plus de faute et la course démarre ; les fautes suivantes sont M-093 et M-094. Les valeurs aberrantes venaient d'une lecture au mauvais pas, pas d'une écriture en bloc : `game.c` `fn_1_3181C` parcourait le tableau de `CarBody` par un `Racer` de 0x628 octets et rangeait chaque `unk_49C` dans `unk_2C[i]`)
- Catégorie : vues d'agencement (trouvée sur Ryujinx, après M-091)
- Symptôme : environ 24 s après le démarrage, quand la démo d'attraction met en place sa course
  (`fn_1_36330`, ou `fn_1_36B10` → `fn_1_395CC` → `fn_1_35BC4` → `fn_1_359B8`), le thread
  principal faute à `0xF00000000` (adresse aberrante tronquée à 36 bits par Ryujinx) dans
  `fn_1_2E268` (`rel/main_rel/game.c:6695`) : `((GameRaceRecord *)state->unk_2C[i])->unk_115`
  pour `i < unk_9`. Trois runs ont donné le même tableau. Une sonde côté port a vidé la table juste
  avant l'appel : `unk_9` vaut 30, `unk_E[i]` vaut `i`, `unk_2C[0]` et `[1]` sont des pointeurs
  du tas, et `unk_2C[2]` à `[29]` (décalages hôte 0x40 à 0x11F) contiennent une suite dense de
  valeurs de 4 octets : un mot `0x0200FFFF` à +0x44, puis des flottants comme -1,5, -1,2, 1,1,
  1,2, -1,0, 0,9, 1,5, 1,8, -0,8 et 7,7 à +0x4C, +0x54, … +0x10C. Un thread de surveillance a vu
  `unk_2C[0]` et `unk_2C[3]` quitter 0 dans la même fenêtre de 50 µs, entre le second
  `fn_1_D2FB0` (`face.c`) de la mise en place et son premier `fn_1_9A578` (`background.c`). Une
  seule écriture en bloc remplit donc la table, et c'est un enregistrement au pas de 4 octets, pas
  les pointeurs de 8 octets que range `fn_1_8B9B8` (`car.c:11265`) (cette fonction écrit aussi
  `p->unk_115` à travers chaque pointeur et aurait fauté avant). Sur PowerPC, les décalages hôte
  0x40 à 0x11F vont de `unk_2C[5]` à `unk_D4[0]` : l'écrivain est très probablement une vue
  d'`Obj3C30`, ou d'un enregistrement copié dedans, qui garde les tailles PowerPC avant 0x120.
  Pistes vues pendant la recherche (aucune n'écrit cette plage, mais toutes lisent `Obj3C30` aux
  décalages PowerPC) :
  - `car.c:1076` `Fn858A8Data` (utilisée par `fn_1_858A8`, `car.c:7958`, via
    `lbl_1_bss_6D864 = &lbl_1_bss_3C30`) lit `unk_A7` à 0xA7 et `unk_E2` à 0xE2. Sur l'hôte,
    `unk_A7` est à 0x123, et 0xA7 tombe dans `unk_2C[14]`.
  - `bg_win.c:1025` et `:1122` calculent un `PlayerRecord` comme
    `&lbl_1_bss_3C30 + index * 0xA0 + 0xD4`. Le tableau `GamePlayer` de l'hôte commence à un autre
    décalage, au pas de 0xA8.
  - `car.c` `Race8B9B8` (la vue de `fn_1_850C4` et `fn_1_8B9B8`) garde `pad_A4[0x1361]` après
    `unk_2C`, donc `slotMask` et `slots[5]`, que la tâche de course écrit à chaque frame, ne tombent
    pas sur `unk_1405`/`unk_1408`.
  - `Racer8A1B4` lit `unk_1474` par le même pointeur.

  Une seconde issue apparaît sur certains runs du même démarrage. Le tas 2 (`lbl_801A6410`)
  s'épuise : `mdlload.c:122` (`fn_1_45D0`, 0xF73E0 octets) et `som.c:579`/`:580` (0x8000 octets
  chacun) échouent. L'appelant déréférence alors le bloc NULL, dans `fn_1_1361C` (`som.c`) ou
  `fn_1_45964` (`load.c`), sur le chemin `fn_1_36330` → `fn_1_30054` → `fn_1_7ACDC` →
  `fn_1_9AABC` → `fn_1_D3768`. Le chargeur de machines retente `gazelle_100.tpl`/`.gma` sous
  `/chara/` 29 fois avant cela. Cette partie peut relever du port (taille des tas face aux objets
  LP64 plus gros) ; elle n'est notée ici que pour que les deux issues soient connues.
- Correction proposée : trouver le code qui écrit `Obj3C30` aux décalages 0x40 à 0x11F pendant la
  mise en place de la course (`view_audit.py` sur toutes les vues de `lbl_1_bss_3C30` et des
  enregistrements copiés dedans) et lui donner les décalages hôte. Retyper aussi en `Obj3C30` les
  vues listées ci-dessus. Par ailleurs, les quatre déclarations de
  `dol/data/lbl_8012D9B8.c:4378`, `:4379`, `:4405` et `:4406` (`fn_80057B48`, `fn_80057B54`,
  `fn_80058434`, `fn_80058440`) donnent encore des paramètres et des retours `u32` là où
  `sj_mem.c:220`/`:225` et `sj_rbf.c:267`/`:272` prennent et renvoient maintenant des pointeurs
  (le nouveau type `pointer` d'`abi-check`).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `unk_2C[i]` contient un pointeur de pilote pour tout `i < unk_9` quand `fn_1_2E268`
  s'exécute.
### M-093 · L'étape de suspension des roues passe la moitié basse de `CarBody.unk_498` à la requête de collision du circuit

- HEAD de la décomp : `9605b0b26` · Statut : corrigée dans `986bfc935` (vérifiée à `1d35b8665` : plus de faute dans l'étape de suspension ; la faute suivante est M-095)
- Catégorie : vues d'agencement, largeur des pointeurs (trouvée sur Ryujinx, après M-092 ; classe de
  M-086/M-088)
- Symptôme : sur deux runs sur trois, une fois la course de la démo d'attraction lancée, le thread
  principal fait une faute à `0xB19000` dans `fn_1_17098` (`rel/main_rel/coli.c:4235`). Le chemin
  est `fn_1_37AA8` → `fn_1_407C` → `fn_1_83858` → `fn_1_236CC` → `fn_1_289B4` → `fn_1_2AF0C` →
  `fn_1_2ABD4` (`coli_b.c`) → `fn_1_15578` (`coli.c:3362`) → `fn_1_17098`. Le 7e argument (`x6`)
  vaut `0x0000000000B19360` alors que les pointeurs du tas voisins valent `0x00000002_00B19xxx`,
  et `fn_1_17098` y écrit 0. `fn_1_2ABD4` passe `body->f498` comme `arg8` de `fn_1_15578`
  (`coli_b.c:7276`). Sa vue locale `fn_1_2ABD4_Body` (`coli_b.c:2676`) type ce champ `u32` au
  décalage PowerPC 0x498. Dans le `CarBody` de l'hôte, cet emplacement est le pointeur `unk_498`,
  à son décalage élargi : l'appel lit donc le mot bas d'un autre champ et le passe comme pointeur.
  Les deux autres appels de `fn_1_15578` dans `coli_b.c` (`:7105`, `:7134`) passent
  `(sptr)...links.unk_498`, le bon membre.
- Correction proposée : lire `((CarBody *)body)->unk_498` (ou donner à `fn_1_2ABD4_Body`
  l'agencement de `CarBody`), et passer `view_audit.py` sur les autres vues `0x498`/`0x481` de
  `CarBody`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, les requêtes de collision de l'étape de suspension passent sans faute.

### M-094 · `bg_cas_b.c` `fn_1_FB87C` passe des handles d'objets texture à `GXInitTexObjLOD` comme des pointeurs

- HEAD de la décomp : `9605b0b26` · Statut : corrigée dans `986bfc935` (vérifiée à `1d35b8665` : la mise en place du décor dépasse `fn_1_FB87C` ; la faute suivante est M-095)
- Catégorie : handles MMU (trouvée sur Ryujinx, après M-092)
- Symptôme : sur un run sur trois, la mise en place du décor (`fn_1_7ACDC` → `fn_1_9A1E8` →
  `fn_1_DA7E4`, `bg_san_b.c`) fait une faute à `0x80AB8000` dans `GXInitTexObjLOD`, avec `x0` =
  `0x80AB8520` : un handle MMU (`0x80000000` + décalage dans l'arène) utilisé comme `GXTexObj *`.
  `fn_1_DAB5C` (`bg_san_b.c:171`) range le handle de l'objet dans `BgSanBWork.unk_BD4` (un `u32`,
  `include/rel/main_rel/bg_san_b_work.h:26` ; le commentaire au-dessus dit que les lecteurs passent
  par `FZGX_MMU_ADDR`). `fn_1_DA7E4` passe `&obj->unk_BD4` à `fn_1_FB87C` (`bg_san_b.c:58`), qui
  copie chaque valeur dans `lbl_1_bss_85088` et appelle `GXInitTexObjLOD((void *)*dst, ...)`
  (`bg_cas_b.c:168`) sans la traduire. `fn_80073778` reçoit les mêmes valeurs non traduites à
  `bg_cas_b.c:470` et `:486`. `bg_san_b.c:15` déclare aussi `fn_1_FB87C(u32 *, u32)` alors que
  `bg_cas_b.c:150` la définit avec un compte `u8`.
- Correction proposée : traduire les handles par `FZGX_MMU_ADDR` quand `fn_1_FB87C` les copie (ou
  ranger des pointeurs dans `lbl_1_bss_85088`), et aligner la déclaration sur la définition.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, la mise en place du décor dépasse `fn_1_FB87C`.
### M-095 · Première frame de course : `fn_1_864E8` fait une faute en lisant les drapeaux de la machine visée par la caméra

- HEAD de la décomp : `1d35b8665` · Statut : corrigée dans `d9b23c85f` (vérifiée à `142df4454` : plus de faute dans `fn_1_864E8`. Les autres unités indexaient `lbl_1_bss_6D838` par une vue au pas hôte de 0x620, alors que le tableau fait `count * sizeof(CarBody)` = 0x640. À `662269b34`, la faute s'était déplacée sur un curseur `TrackQuery` NULL dans `fn_1_17098`, atteint par `coli_b.c` `fn_1_2A8D0`, et elle a disparu aussi à `142df4454` ; la faute suivante est M-096)
- Catégorie : encore inconnue (trouvée sur Ryujinx, après M-093 et M-094)
- Symptôme : M-093 et M-094 corrigées, le démarrage passe l'écran de la carte mémoire (dernière
  frame présentée : 360, « The Game Data has been loaded… » dans les captures du port) et entre
  dans la boucle de course. Avant que la course présente sa première frame, le thread principal
  fait une faute à `0x7EF654000` dans `fn_1_864E8` (`rel/main_rel/car.c:8280`,
  `return lbl_1_bss_6D838[index].unk_0;`). Le chemin est `fn_1_37AA8` → `fn_1_407C` →
  `fn_1_E38D4` (`phys.c:1883`) → `fn_1_9C724` (`background.c:5578`, adresse de retour de la
  feuille) → `fn_1_864E8`. Dans `fn_1_9C724`, l'indice est `target`, le `s16` étendu en signe de
  `camera_get_mode()`, testé `>= 0`. Juste avant, `fn_1_862D4(target, &pos)` (`car.c:8226`) lit
  `lbl_1_bss_6D838[target].pos` avec le même indice sans faute. Les `x0` (`0x04000601`) et `x1`
  (`0x0000000200AFBE00`) du dump sont ceux du début du bloc JIT et ne donnent pas l'adresse fautive
  avec un pas de `0x640`. La faute vient donc soit d'un `lbl_1_bss_6D838` abîmé (alloué à
  `car.c:6707`), soit d'un appel depuis un autre des 63 sites d'appel de `fn_1_864E8`. Vue sur un
  run, avec les captures de frames actives.
- Correction proposée : comparer la définition de `camera_get_mode()` aux déclarations `s16`
  (`bg_common.c:1067`, `:1172`, `bg_tow.c:83` et autres) et le champ de cible de la caméra
  qu'elle renvoie. Passer aussi `view_audit.py` sur la caméra et les vues locales de
  `fn_1_9C724` (`fn_1_9C724_Car`, `fn_1_9C724_Progress`), qui lisent les machines aux décalages
  hôte de `CarBody`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, la course présente ses premières frames.
### M-096 · `bg_san.c` `fn_1_D8FC4` range les pointeurs des projecteurs en mots de 4 octets, et `cloth.c` déréférence leur moitié basse

- HEAD de la décomp : `142df4454` · Statut : corrigée dans `4a834e917` (vérifiée à `e3fab6214` : l'étape du décor dépasse les projecteurs ; la faute suivante est M-097)
- Catégorie : largeur des pointeurs, vues locales (trouvée sur Ryujinx, après M-095)
- Symptôme : avant que la course présente sa première frame (la dernière frame présentée est la
  360, le message de la carte mémoire, dans les captures du port), le thread principal fait une
  faute à `0x900000` dans `fn_1_1030D4` (`rel/main_rel/cloth.c`). Le chemin est `fn_1_37AA8` →
  `fn_1_407C` → `fn_1_DC268` → `fn_1_DC454` (`bg_san_d.c`), qui parcourt le tableau de
  `LightClothEntry` du décor. `fn_1_1030D4` charge `entry->light.ptr` et lit `obj->anim` à +0x30 ;
  `light.ptr` contient `0x009xxxxx`, la moitié basse d'un pointeur du tas `0x2_009xxxxx`.
  `cloth_entry.h` donne à `light` un emplacement de 8 octets à +0x00. Le décor `bg_san`
  enregistre ses projecteurs par `fn_1_D8FC4` (`bg_san.c:1240`), qui reçoit l'objet en
  `s32 arg1` et le range par sa propre vue `fn_1_D8FC4_Entry` (`bg_san.c:1227`, `u32 unk_0`) à
  `:1247`, `:1256`, `:1266` et `:1276`. Seuls les 4 octets bas sont écrits, la moitié haute reste
  à 0. `bg_lig.c` `fn_1_D5C70` (`u32 *arg1`, `light.ptr` par `LightClothEntry`) et `bg_aur.c:88`
  ont la bonne forme.
- Correction proposée : donner à `fn_1_D8FC4` un paramètre pointeur (et le type assorti à son
  emplacement dans la table de `background.c:1769`), et écrire `LightClothEntry.light.ptr` par
  `cloth_entry.h`. Par ailleurs, `abi-check` liste une nouvelle ligne `overflow` depuis
  `662269b34` : `lbl_3_rodata_44` est déclaré sur 0xB4 octets à `rel/customize/_prolog.c:5505` et
  défini sur 4 octets à `rel/customize/data/lbl_3_rodata_0.c:69`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_DC454` dépasse les projecteurs et la course présente ses premières frames.
### M-097 · Les nœuds de la table d'ordre sont alloués à leur taille PowerPC : un nœud de 24 octets en reçoit 12 et écrase le `next` du suivant

- HEAD de la décomp : `e3fab6214` · Statut : corrigée dans `4791cfaf3` (vérifiée à `ee114bb51` : plus de faute dans `fn_1_545B8` ; la faute suivante est M-098)
- Catégorie : tailles d'allocation (trouvée sur Ryujinx, après M-096)
- Symptôme : avant que la course présente sa première frame (les captures s'arrêtent toujours à la
  frame 360), le thread principal fait une faute à `0x9C1407000` dans `ord_tbl.c` `fn_1_545B8`
  (depuis `fn_1_407C`), qui parcourt les `OrdTblNode` chaînés de la table d'ordre
  (`include/rel/main_rel/ord_tbl_work.h:13` : `next` et `drawFunc`, 16 octets sur AArch64) et
  appelle la fonction de chaque nœud. Le `next` d'un nœud contient une valeur aberrante. Les nœuds
  viennent de l'allocateur linéaire `fn_1_548AC(size)` (`ord_tbl.c:220`), et plusieurs appelants
  passent une taille PowerPC littérale. Le décor `bg_san`, que ce démarrage utilise, enregistre ses
  callbacks avec 12 octets pour un nœud `{next, callback, contexte}` qui fait 24 octets sur l'hôte :
  le contexte de chaque nœud tombe donc sur le `next` du nœud suivant.
  - `bg_san_d.c:289` (`Handler`, `fn_1_DC6FC`) ;
  - `bg_san.c:481` et `:919` ;
  - `bg_san_c.c:228` ;
  - `bg_common.c:728` (`fn_1_103F58`).

  Autres tailles littérales à vérifier face à leurs types hôte : `accessory_b.c:4602` (0x50), et
  `font_d_regional.c:397`, `:407`, `:476`, `:486`, `:656`, `:667`, `:705`, `:716`, `:770` et
  `:786` (0x78, 0x30, 0x84).
- Correction proposée : passer le `sizeof` du type de nœud à chaque appel de `fn_1_548AC` (la
  plupart des appelants le font déjà : `sizeof(ObjPutNode)`, `sizeof(EffectNode)`, …), et typer
  ces nœuds avec `OrdTblNode` comme premier membre.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_545B8` parcourt la table et la course présente ses premières frames.
### M-098 · La requête de collision des roues de la tâche de course fait une faute à 0 dans `coli.c` `fn_1_17098`

- HEAD de la décomp : `ee114bb51` · Statut : **corrigée dans `666ade491`** (vérifié à `8c17437c0` : aucune faute dans `fn_1_17098` sur 3 runs). Cause : `coli_b.c` `fn_1_2A8D0` échangeait les deux curseurs d'un `TrackQuery` à travers un `u32 *`, ce qui sur LP64 échange les deux moitiés d'`unk_0` (`ColiContext.result`). L'instruction fautive, trouvée avec `coli.c` recompilé avec des hooks ASan « outline » (`-fsanitize=kernel-address`, seuil d'appel 0, sans redzones de globales ni de pile) : `coli.c:4260` `ctx->result->count = 0`, `ldr x19, [x20]` puis `str wzr, [x19]`, avec `x19` = `0x00b0775000000002`, les moitiés de `0x0000000200b07750` (= `ctx + 0x10`) échangées ; Ryujinx coupe cette adresse à 36 bits, d'où « à 0 ». Avant : revenue à `809795972` sur 2 runs sur 3 une fois M-101 corrigée (même chemin, drapeaux `0x3020005`, `arg4` = 1). Avant : non revue à `f53c4ff39` sur 3 runs (`ed783c3b7` a sorti les pointeurs d'`OrdTblWork` et la liste d'ordre des sprites de `ColiWork` dans le bloc partagé). Pas confirmée corrigée : à `ee114bb51`, la build normale a fauté à un endroit différent sur chacun de 3 runs (`bg_san.c` `fn_1_D8F4C`, `som.c` `fn_1_1361C`, `memmove`), et M-099 corrompt l'état partagé avant le départ de la course
- Catégorie : encore inconnue (trouvée sur Ryujinx, après M-097 ; vue d'abord à `662269b34`, masquée
  à `142df4454` et `e3fab6214` par les fautes du décor qui venaient plus tôt dans la frame)
- Symptôme : avant que la course présente sa première frame (les captures s'arrêtent toujours à la
  frame 360), la tâche de course fait une faute à 0 dans `fn_1_17098`
  (`rel/main_rel/coli.c:4235`), sur le chemin `fn_1_37AA8` → `fn_1_407C` → `fn_1_850C4` (`car.c`)
  → `fn_1_266A8` → `fn_1_25A14` → `fn_1_2A8D0` (`coli_b.c`) → `fn_1_15578` (`coli.c:3362`) →
  `fn_1_17098`. Arguments au moment de la faute : drapeaux `0x3020005`, `arg4` = 1, `ctx` = le
  premier `TrackQuery` de la machine (`CarBody.unk_488[0]`), `arg6` = son `unk_498`. Une sonde côté
  port sur `fn_1_15578` a montré ce qui est sain :
  - les quatre emplacements `unk_488` et `unk_498` sont des blocs du tas distincts, espacés de
    0x120 ;
  - les deux curseurs de chaque `TrackQuery` pointent dans ses propres `data` et `data + 0x5C` ;
  - aucun appel n'a atteint `fn_1_15578` avec un curseur NULL.

  Le NULL est donc lu plus loin dans `fn_1_17098`, après ses écritures par `ctx` et `arg6`. Le dump
  JIT donne les registres à l'entrée de la fonction, pas l'instruction fautive. Une branche écrit
  par `lbl_801A66CC` à +0x1B8, que `coli.c:2821` type `ColiWork *` et `ord_tbl.c:12`
  `OrdTblWork *`. Il est posé une seule fois (`dol/av/game_main.c:232`), et la table d'ordre s'en
  sert à chaque frame : il est peu probable qu'il soit NULL.
- Correction proposée : passer `view_audit.py` sur `fn_1_17098` et les enregistrements de collision
  du circuit qu'elle parcourt (cellules de `COLI_HDR->objects`, listes de `ColiNode`, listes
  d'éléments et d'indices lues par `arg3`/`list`), à la recherche d'un pointeur lu à son décalage
  ou à sa largeur PowerPC.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, les requêtes des roues de la tâche de course reviennent et la course présente ses premières
  frames.
### M-099 · `_prolog.c` lit le pointeur d'arène du tampon de la table d'ordre par une vue `u32` et passe sa moitié basse à `fn_1_54868`

- HEAD de la décomp : `f53c4ff39` · Statut : corrigée dans `01015fad` (vérifiée à `38c84bf68` : `OrdTblWork.initPtr`/`currPtr` contiennent le bloc d'arène du tas `0x2_00270D80`)
- Catégorie : largeur des pointeurs, vues d'échafaudage (trouvée sur Ryujinx avec un thread de
  surveillance ; source d'une corruption, pas une faute isolée)
- Symptôme : depuis `ed783c3b7`, deux runs sur trois font une faute avant la première frame de la
  course à `0x26B000` ou `0x270000`, dans `ord_tbl.c` `fn_1_54384` et `fn_1_548AC`. Un thread côté
  port a surveillé les pointeurs d'`OrdTblWork` du bloc de travail partagé (`lbl_801A66CC` à
  `LC + 0x1C00`, pointeurs à +0x930). Dans les deux runs, vers 8,8 s, `currPtr` (+0x948) et
  `initPtr` (+0x950) sont passés ensemble de 0 à `0x270DC0`/`0x270E60` : la moitié basse d'un
  pointeur du tas `0x2_00270xxx`.

  La cause est une écriture et une lecture de `lbl_1_bss_C` à des largeurs différentes :
  - La mise en place de l'arène, `fn_1_668` (`_prolog.c:508`), range un pointeur complet de
    8 octets dans `lbl_1_bss_C[0]` (le slot `uptr *` de `lbl_1_data_8`,
    `data/lbl_1_data_0.c:75`).
  - `_prolog.c:347` passe ce même slot à `fn_1_54868` par `_prolog__fzgx_obj_lbl_1_bss_C`, une vue
    `u32` (`_prolog.c:135`). L'allocateur de nœuds `fn_1_548AC` taille donc tous les nœuds de la
    table d'ordre dans la mémoire basse non mappée.

  Les mêmes vues placent un `CardSlot` à +4 (`_prolog.c:136`) et à +0x24, là où le pointeur de
  8 octets de l'hôte a déjà sa moitié haute. L'écriture de l'arène et l'état des slots de carte
  s'écrasent mutuellement. Sur PowerPC le slot faisait 4 octets, et l'objet fait 0x48 octets sur
  toutes les cibles (`lbl_1_bss_0.c:15`).
- Correction proposée :
  - donner à `lbl_1_bss_C` un agencement hôte : le pointeur d'arène en `uptr` à +0, puis les deux
    `CardSlot` et le `u32` après lui, donc l'objet passe à 0x4C plus remplissage ;
  - lire le slot en `uptr` à `_prolog.c:347` ;
  - vérifier de la même façon toutes les autres vues de `lbl_1_bss_C` et les slots de
    `lbl_1_data_8`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `OrdTblWork.initPtr` vaut le bloc d'arène que `fn_1_668` a rangé, et les nœuds de la table
  d'ordre vivent dans le tas.
### M-100 · `bg_for.c` `fn_1_DCBF4` range les pointeurs des projecteurs en mots de 4 octets, la forme de M-096 dans un autre hook de décor

- HEAD de la décomp : `f53c4ff39` · Statut : corrigée dans `2d0de70cf` (vérifiée à `38c84bf68` : plus de faute dans `fn_1_1030D4` sur 3 runs ; la faute suivante est M-101)
- Catégorie : largeur des pointeurs, vues locales (trouvée sur Ryujinx ; un run sur trois à
  `f53c4ff39`, vue aussi à `142df4454` avant la correction de M-096 et à `0d0e730a2`)
- Symptôme : avant la première frame de la course, le thread principal fait une faute à
  `0x900000` dans `cloth.c` `fn_1_1030D4`. Le chemin est `fn_1_407C` → `fn_1_DC268` → `fn_1_DC454`
  (`bg_san_d.c`), qui parcourt le tableau de `LightClothEntry` du décor, et `entry->light.ptr`
  contient `0x009xxxxx`. La ligne de ce décor dans la table des hooks (`background.c`, ligne 20 :
  `fn_1_DC204` … `fn_1_DCB9C`) enregistre ses projecteurs par `fn_1_DCBF4`, pas par `bg_san.c`
  `fn_1_D8FC4` (M-096, lignes 18/19). `fn_1_9A508` appelle le hook en
  `s32 (*)(s32, NameEntry *)` (`background.c:1847`, via `fn_1_9D0EC`), il reçoit donc un pointeur
  de 64 bits. `fn_1_DCBF4` est défini `(s32 type, s32 data)` (`bg_for.c:258`) et range `data` par
  `BgForSpotLight.data`, un `s32` à +0 (`bg_for.c:28`), à `:268`, `:277`, `:287` et `:297`. Seule
  la moitié basse de l'emplacement `light` de 8 octets de `cloth_entry.h` est écrite. Le cas 0 le
  range aussi dans `unk_1588` (`:263`, `s32`). `bg_for_regional.c:20` a la même vue.
- Correction proposée : comme pour M-096, donner à `fn_1_DCBF4` un paramètre pointeur, et écrire les
  projecteurs par `LightClothEntry` (`light.ptr`, `flags`). Typer `unk_1588` selon ce qu'il
  contient. Vérifier ensuite le 9e hook des autres lignes de décor (`fn_1_DCBF4`, `fn_1_F70C8`,
  `fn_1_FB798`, `fn_1_1013A0`, `fn_1_154410`, `fn_1_15176C`, `fn_1_101454`, `fn_1_15906C`,
  `fn_1_15B70C`, `fn_1_DABB4`, `fn_1_DC1C0`) pour le même paramètre `s32`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_DC454` dépasse `fn_1_1030D4`.
### M-101 · La tête `entries[0]` de la table d'ordre reçoit un enregistrement de 16 octets à +8 à chaque frame, et le parcours d'affichage l'appelle

- HEAD de la décomp : `38c84bf68` · Statut : **corrigée dans `6f79bd094`** (vérifié à `809795972` : aucune faute sur la table d'ordre sur 3 runs ; la tâche de course tourne désormais). Écrivain trouvé à `4feb4aad7` (voir « Cause » plus bas) ; 3 runs sur 3 à `2b2c2ac3f` et à `4feb4aad7`. Revue à `ae1ef0fb0` (1 run sur 3, saut vers `0x0000056440000000`). Une sonde de surveillance a vu l'enregistrement arriver alors que la table n'était pas coupée : `OrdTblWork.entries` = `&lbl_1_bss_64710[0]`, `maxEntries` 4096, `lbl_1_data_2A7E0.unk_68` = 0 et `unk_6C` = 0 : la coupe de `background.c` n'est donc pas active au moment de l'écriture. La première faute de M-105 (`0x00E57000` après `fn_1_98F28`) est aussi cet enregistrement : une sonde du parcours a trouvé `entries[1].next` = `0x000458C0_00E37520` et `entries[0].drawFunc` = `0x00000564_40000000` à la frame 363, déjà avant la passe d'affichage (aucun callback de cette frame ne l'a donc écrit). Le parcours a atteint `entries[1]` juste après le callback du burner et a suivi ce `next` ; Ryujinx coupe l'adresse à 36 bits. Avant : non revue à `6ebe4d985` sur 3 runs (`356326d5a` : la coupe de la table d'ordre pour la seconde passe de `background.c` passe maintenant par les membres d'`OrdTblWork`, et `lbl_1_data_2A7E0.unk_68` garde le pointeur `entries` entier). Pas prouvée comme l'écrivain ; les fautes suivantes sont M-102
- Catégorie : encore inconnue (trouvée sur Ryujinx avec un thread de surveillance, après M-099 et
  M-100)
- Symptôme : sur deux runs sur trois, avant la première frame de la course, le thread principal
  saute à `0x0000056440000000` depuis le parcours d'affichage de la table d'ordre (`ord_tbl.c:186`,
  `node->drawFunc(node)`, appelé depuis `fn_1_407C`). Le nœud est `entries[0]`, la première tête de
  `lbl_1_bss_64710` (`ord_tbl.c:25`, 0x1000 × 16 octets sur l'hôte, bien dimensionné).
  `fn_1_54668` (`ord_tbl.c:154`) remet chaque tête à zéro (`next`, `drawFunc = NULL`) au bon pas.
  Un thread de surveillance côté port sur `entries[0..3]` a trouvé la trace de l'écrivain :
  - à partir d'environ 17-19 s, une fois par frame, 16 octets tombent à `&entries[0] + 8`, sur
    `entries[0].drawFunc` et `entries[1].next` ;
  - l'enregistrement est un mot `0x40000000` (2.0f), un mot qui baisse de un à chaque frame
    (0x55F, 0x55E, …), puis deux mots variables (`0x00DB2D60`, `0x0004DA60`, …) ;
  - `entries[0].next` reste à 0 : c'est une écriture de données, pas une insertion dans la liste ;
  - les 48 octets avant `entries` (la fin de `lbl_1_bss_6C7DC[100]` d'`objput.c`) restent à 0 ;
  - `OrdTblWork.entries`/`lastEntry`/`firstEntry`/`currPtr`/`initPtr` sont sains ;
  - aucune tâche du gestionnaire de `fn_1_407C` n'est en cours à ce moment
    (`lbl_1_bss_DAC->unk_8` est NULL) : l'écriture vient de la boucle de frame ou de la passe
    d'affichage, pas d'une tâche.

  Le troisième run fait une faute à `0x9373FF000` dans `fn_80077B64`, appelée par le hook `bg_san`
  `fn_1_D75CC`.
- Correction proposée : trouver le code qui écrit un enregistrement `{f32 2.0, compteur u32, …}` par
  un pointeur égal à `OrdTblWork.entries + 8`. Les candidats les plus probables sont une vue du
  bloc partagé `lbl_801A66CC` qui lit `entries` (hôte +0x930) comme son propre pointeur, et un nœud
  dont la charge commence à +8 dans une vue à l'agencement retail. Passer `view_audit.py` sur les
  vues du bloc partagé (`ShadowCam`, `RankingScratch`, les vues police et caméra, `Obj_801A66CC`
  dans `game.c`) et sur les utilisateurs de `ColiWork` au-delà de +0x8B4.
- Cause (trouvée à `4feb4aad7`) : l'enregistrement n'est pas `{2.0f, compte à rebours}` mais une
  `LoadEntry` (`include/rel/main_rel/loadfile.h` : `flags` = `0x40000000`, `id` = le numéro du
  fichier sur le disque, puis `addr` et `size`). Les callbacks de fichiers d'`objput.c`
  (`fn_1_565F8`, `objput.c:748`) donnent aux chargeurs d'`avload.c` (`fn_80070F44`,
  `fn_80071484`) le handle de fichier `fn_1_565E8()` = `lbl_1_bss_6C7DC`, un `u8[100]`
  (`objput.c:89`) dimensionné pour le `LoadFile` retail (0x5C). Sur l'hôte, `LoadFile` contient un
  `AvFile` (un `DVDFileInfo` à pointeurs) et mesure 0x80 : `fn_1_45730` (`load.c:382`) écrit
  `result->entry = *entry` à +0x70 (`stp x0, x1, [x19, #112]`, `load.c:390` et `:407`), et
  `fn_80006C2C` (`load.c:414`) remplit `result->file` jusqu'à +0x70. `lbl_1_bss_64710` suit à +0x68
  dans toutes les éditions de liens, donc chaque chargement de texture ou de modèle écrit 16 octets
  sur `entries[0].drawFunc` et `entries[1].next` (et une ouverture sur le disque écrit
  `entries[0].next`). Trouvé sur le thread principal : le port fait tourner un thread de jeu à la
  fois (le tour d'`os_thread.c`), le détenteur du tour au moment de l'écriture était
  `g_default_thread` et aucun callback AX ne tournait ; un contrôle de l'enregistrement dans les
  wrappers de tas et de `FZGX_MMU_ADDR` du heapcheck a ensuite placé l'écriture entre deux
  opérations de tas d'un chargement (`fn_80071484` ← `fn_1_41048` ← `fn_1_36330`).
- Correction proposée (remplace celle ci-dessus) : définir `lbl_1_bss_6C7DC` comme un `LoadFile`
  (ou `u8[sizeof(LoadFile)]` hors disposition retail), avec `fn_1_565E8` qui le renvoie
  (`objput.c:758` est le seul appelant de `fn_80070D60`).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `entries[0].drawFunc` reste NULL tant qu'aucun nœud n'est inséré, et la course présente ses
  premières frames.
### M-102 · Trois fautes différentes avant la première frame de la course à `6ebe4d985`

- HEAD de la décomp : `6ebe4d985` · Statut : corrigée dans `7e955c433` (vérifiée à `b2cb0efe9` : aucune des trois issues sur 3 runs ; la faute suivante est M-104)
- Catégorie : encore inconnue (trouvée sur Ryujinx, après M-101 ; chaque run fait une faute
  ailleurs, cette entrée note donc les issues et les pistes, pas un défaut unique)
- Symptôme : trois runs, trois issues ; les captures s'arrêtent toujours à la frame 360 :
  1. Faute à 0 après `fn_1_84860` (`car.c`) → `fn_1_5745C` (`shadowmap.c:468`) → `fn_1_54384`.
     L'entrée de table d'ordre renvoyée est saine (`entries + 0x3270`), donc le NULL est lu
     ensuite par le code des ombres. `fn_1_5745C` écrit la position de la caméra dans le bloc de
     travail partagé par `ShadowCam` (`pos` à +0xD4, `shadowmap.c:500`), le décalage retail, que
     les autres vues gardent aussi.
  2. Faute à 0 dans `fn_80036104`, appelée depuis le hook `bg_san` `fn_1_D7274` (`bg_san.c:72`). À
     `38c84bf68`, la même ligne de hooks faisait une faute dans `fn_80077B64` depuis `fn_1_D75CC`.
  3. Un retour vers `0x843C070` (juste sous la base de l'image, 0x8500000), avec PC = LR et aucune
     chaîne de trames lisible : une adresse de retour sauvée a été écrasée sur la pile. Le `x25` du dump
     (`background.c` `fn_1_9A5CC`) n'était que la fonction d'une autre tâche ; la trame est
     `live_camera.c` `fn_1_EE44` (M-103).
- Correction proposée : pour 2, auditer la ligne de hooks `bg_san` (`fn_1_D720C` … `fn_1_D8FC4`)
  et les appels GX qu'elle fait avec les données du décor (`fn_80036104`, `fn_80077B64`), à la
  recherche de pointeurs rangés en `u32` ou lus à leur décalage PowerPC. Pour 3, vérifier les
  variables locales du chemin de décor par frame (`fn_1_9A5CC` et ses appelés) : tampons
  dimensionnés sur des structures retail ou écrits au pas PowerPC. Pour 1, vérifier ce que
  `fn_1_5745C` déréférence après `fn_1_54384`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, trois runs de suite atteignent les premières frames de la course.
### M-103 · `live_camera.c` `fn_1_EE44` passe un seul `s16` à `fn_8006F4E0`, qui en écrit trois : la pile est écrasée

- HEAD de la décomp : `6ebe4d985` · Statut : corrigée dans `7e955c433` (vérifiée à `b2cb0efe9` : plus de retour vers une adresse aberrante sur 3 runs)
- Catégorie : tailles de variables locales (trouvée sur Ryujinx avec une build
  `-fstack-protector-all` ; explique la troisième issue de M-102)
- Symptôme : le troisième run de M-102 est revenu vers `0x843C070` avec PC = LR et sans chaîne de
  trames. Une build de diagnostic de tous les objets du jeu avec `-fstack-protector-all` et un
  `__stack_chk_fail` qui journalise a désigné la trame : `fn_1_EE44`
  (`rel/main_rel/live_camera.c:1663`), exécutée comme tâche par `fn_1_407C`. Sa variable locale
  `s16 rotation;` (`:1670`) est passée à `fn_8006F4E0(&rotation)` (`:1767`), et `fn_8006F4E0`
  (`dol/av/mathutil.c:3111`) écrit `arg0[0]`, `arg0[1]` et `arg0[2]`. Cela fait 6 octets dans une
  variable de 2, donc la trame de GCC perd 4 octets à côté (ici la garde ; sans elle, des registres
  sauvés ou l'adresse de retour). `fn_1_549F4(&arg0->unk_1C, &rotation, …)` lit ensuite les trois
  angles. Les autres appelants prévoient la place de trois : `camera_b.c:1214` `s16 loc_30[4]`,
  `alloc_b.c:157` une structure de 8 octets, et `interview/interview.c:2880` `u8 local[8]`.
- Correction proposée : déclarer `rotation` en `s16 rotation[3]` (ou la structure de 3 angles que
  prend `fn_1_549F4`), et la passer comme tableau.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, la build `-fstack-protector-all` ne signale plus `fn_1_EE44`.
### M-104 · `background.c` `fn_1_9D93C` garde le handle MMU d'un objet du décor dans `lbl_1_data_2A7E0.unk_7C`, et `fn_1_9DB04` lit à travers lui

- HEAD de la décomp : `b2cb0efe9` · Statut : corrigée dans `0eaede7ad` (vérifié à `ae1ef0fb0` : aucune faute dans `fn_1_9DB04` sur 3 runs ; les fautes suivantes sont M-101 et M-105)
- Catégorie : handles MMU (trouvée sur Ryujinx, après M-102 et M-103 ; la même faute sur les
  3 runs)
- Symptôme : avant la première frame de la course, le thread principal fait une faute à
  `0x80A98000`, `0x809DD000` et `0x80A2E000` (un run chacun) dans la copie de vecteur
  `lbl_8006E1B0`. Le LR de la feuille est `fn_1_9DB04`, et la chaîne de trames est `fn_1_9AD88` →
  `fn_1_9CC6C`, appelées depuis les hooks de décor `fn_1_D3E08` et `fn_1_DAEFC`. `x0` vaut
  `0x80A986A8`, `0x809DD9E8` et `0x80A2E708` : un handle MMU (`0x80000000` + décalage dans
  l'arène) plus 8.
  - La copie est `lbl_8006E1B0((void *)(lbl_1_data_2A7E0.unk_7C + 8), v)` (`background.c:6544`),
    et `:6545` lit `*(f32 *)(unk_7C + 0x14)` de la même façon.
  - `unk_7C` est posé par `fn_1_9D93C(s32, u32 *arg1)` (`:6328`) en `unk_7C = *arg1` (`:6332`) :
    le handle de l'objet du décor, lu dans un emplacement `u32` de son enregistrement. Le cas 0
    range `unk_80 = *arg1` (`:6330`) de la même façon.
  - Aucune de ces écritures ne passe par `FZGX_MMU_ADDR`, et les lecteurs utilisent la valeur comme
    une adresse.
- Correction proposée : ranger `FZGX_MMU_ADDR(*arg1)` dans `unk_7C` et `unk_80` (déjà des
  `uptr`), ou traduire à chaque lecteur (`:6544`, `:6545`, et partout où `unk_80` est
  déréférencé).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `fn_1_9DB04` lit la position de l'objet et la course présente ses premières frames.
### M-105 · `som.c` `fn_1_1304C` lit un flux dans deux tampons de 32 Ko que le tas 2 n'a pas pu donner (NULL, non vérifié)

- HEAD de la décomp : `ae1ef0fb0` · Statut : ouverte. À `7f25e6747` : tas 2 non signalé corrompu sur 3 runs. À `3124ae2e0`, une sonde du port autour de `fn_1_9D420` (un contrôle du tas après la lecture du `.skl`, `fn_1_4247C`, la lecture du `.mta`, `fn_1_426E4`/`fn_1_41328`, les allocations 0x8F5/0x8FC/0x907 ; la longueur de chaque lecture face à son bloc ; les 0x40 octets de la cellule suivante après chaque étape ; et une marche de chaque `.mta` au format de `mota_native_anim` avant sa conversion) n'a vu aucune corruption sur 4 runs. Trois runs n'ont chargé aucun squelette (un autre circuit) ; le quatrième a lu un `.skl` de 0x140 octets dans un bloc de 0x140 et un `.mta` de 0x5A0 octets dans un bloc de 0x5A0, dont l'unique animation (240 frames, 5 os) finit à +0x56C, et un second objet a réutilisé le `.mta` converti sans le convertir de nouveau. Sur ce circuit, la conversion du `.mta` reste donc dans son bloc ; le circuit aux fichiers de 0x1CC/0x3E80 octets n'est pas sorti. Avant : à `1083daa2f`, le tas 2 est de nouveau signalé corrompu (1 run sur 3), cette fois **avant** le même `alloc(0xf80, 0x8fc)` de `fn_1_9D420` (← `fn_1_13B98` ← `fn_1_7ACDC`), au même numéro de contrôle qu'à `4feb4aad7` (3288-3289), juste après les lectures sur le disque des fichiers 1961 (0x1CC octets) et 1962 (0x3E80 octets) : le vidage de la lecture anticipée ne l'a pas fait disparaître, et sa place est répétable. À `8c17437c0` (`666ade491` : le tas de course reçoit 2 Mio de plus hors disposition retail, `som.c` vide sa lecture anticipée avant de libérer ses tampons) aucune ligne d'échec ni de corruption du `heap 2` sur 3 runs ; l'espace libre du plus grand circuit n'est pas encore mesuré. À `809795972` (`6f79bd094`), `fn_1_1304C` échoue proprement quand un tampon vaut NULL (un run a loggé les deux échecs `som.c:579`/`:580` et a continué), mais le manque reste : dans ce run, `fn_1_9AABC` (`background.c:4221`) reçoit NULL de `fn_1_D3768` pour le modèle du décor et `fn_80077BD4` fait une faute à 0 dessus. Cause trouvée à `4feb4aad7` ; non revue à `2b2c2ac3f` et `4feb4aad7` (6 runs, tous M-101, qui plante plus tôt) À `537217cfe` (2026-12-27), la décomp la garde ouverte et demande deux mesures : `fzgx_heap_stats` du tas 2 avant `som.c:579` sur le pire circuit, et `OSCheckHeap` autour du chargement `.mta` (fichiers 1961 et 1962). Pas encore faites.
- Vérification côté port (2026-12-17) : `src/debug/heap_check.c` a `CELL_HEADER 0x20` depuis la ronde de `0d2b25352` ; aucune ligne `alloc ... failed`, `heap N corrupt` ni `no noted block size` dans le run console de `acaae35` (8 466 frames, tas 2 à 2,10 de 8,19 Mio libres en course) ni dans le run Ryujinx de `4dc02337c` (483 s, frame 13 200). Il ne reste rien à essayer côté port ; l'entrée reste ouverte jusqu'à ce que la décomp la ferme.
- Catégorie : échec d'allocation non vérifié (trouvée sur Ryujinx, après M-104 ; un run sur 3 à `ae1ef0fb0`)
- Mise à jour 2026-12-10 (décomp r760, `e1540c47c`) : la décomp protège maintenant l'appel : `fn_1_1304C` refuse un `dst` NULL (tas 2 plein) et `fn_8006A3DC` d'`arc.c` renvoie 0 pour un `src` NULL. Cela arrête la faute à l'adresse 0 et laisse la cause ouverte, pourquoi le tas 2 est plein ; pas exécuté sur la console.
- Symptôme : la faute à l'adresse 0 dans `memmove`, depuis `ARStartDMA` (une copie ARAM → mémoire
  principale) ← `fn_1_45964` (`load.c:518`) ← `fn_1_1361C` (`som.c:265`) ← `fn_1_1304C` ←
  `fn_1_12F78` (`live_camera.c:4292`) ← `fn_1_D3768`, pendant la mise en place de la course. Les
  arguments de `memmove` dans le dump sont `x0` = 0 (destination), `x1` = `0x94198e0` (dans l'ARAM
  du port), `x2` = 0x8000. Le log heapcheck du même run contient, juste avant :
  `alloc(0x8000) on heap 2 failed (som.c:579)` et `(som.c:580)` : `buffers[0]` et `buffers[1]` de
  `fn_1_1304C` (`fn_1_45D0(lbl_801A6410[0], lbl_1_data_5184, …, 0x243/0x244)`) valent NULL, et
  `fn_1_1361C` donne `b[SOM_BUFFER]` au DMA sans vérification (`som.c:281`). La correspondance ARQ
  (`ARQ_TYPE_ARAM_TO_MRAM` → destination = `dest` de la requête) et la disposition hôte de
  `SomSource` (`path[0x80]`, `dst` à 0x80, `callback` à 0x88, `unk_88` à 0x90) sont saines.
- Le tas 2 est aussi abîmé à `4feb4aad7` (run 2 sur 3) : `heap 2 corrupt after alloc(0xf80, 0x8fc)`
  depuis `fn_1_9D420` ← `fn_1_13B98` ← `fn_1_7ACDC` ← `fn_1_30054` ← `fn_1_36330`, la cellule libre
  `0x2008862c0` a une taille de `0x60592700` (des données sur son en-tête), et aucun bloc contrôlé ne
  se trouve dans les 104 944 octets en dessous. Le tas 2 est donc à la fois trop plein et écrasé
  pendant la mise en place de la course ; reste à savoir si le manque vient d'objets à la taille
  hôte, d'une fuite (les mauvais pas de libération de r120 en étaient une) ou de l'écrasement.
- Mesuré à `4feb4aad7` (sondes de surveillance, 7 runs, tous finis sur M-101) :
  - le tas 2 fait 0x630000 octets ; à la mise en place de la course il contient 853 blocs et une
    seule cellule libre de 0x27580 octets (97,5 % utilisé), avec 0 ou 1 cellule libre pendant la
    plus grande partie du chargement ;
  - `fn_80009CD4`/`fn_80009CAC` (la réduction de bloc, qui gère mal un bloc dont le voisin du
    dessous est libre : `DLInsert` le fusionne dans cette cellule et le code continue de s'en servir)
    ne sont jamais appelées avant le plantage, et aucune allocation ne tombe dans une cellule libre ;
  - un thread de surveillance qui compare les en-têtes des cellules libres du tas 2 hors des
    opérations de tas, avec un anneau des dernières lectures DVD et transferts ARQ, n'a vu aucune
    écriture sur 5 runs : l'écrasement vu une fois à `4feb4aad7` est rare, et M-101 termine chaque
    run avant. Le contrôle juste avant cet `alloc(0xf80)` passait et celui d'après échouait,
    l'écriture était donc concurrente ; le seul thread hôte qui écrit seul dans la mémoire du jeu est
    le `io_thread` DVD (lectures asynchrones), l'ARQ s'exécute sur le thread appelant.
- Tas 2 mesuré à `809795972` (taille, espace libre et utilisateurs de chaque tas à chaque création
  de tas, grosse allocation et échec ; 2 runs) : le tas 2 est le sous-tas de course que
  `fn_1_36330` prend au tas 1, `game.c:9866` (`fn_1_4630(lbl_801A6410, lbl_1_bss_26C3C, "game.c",
  0x19C4)`, 0x630000 dans ce mode de course), gardé à sa taille retail ; le tas 3 est le second
  (`game.c:9884`, 0x601100). Au run 1, `mdlload.c` (0x7A) demande 0xF73E0 octets au tas 2 alors qu'il
  reste une cellule de 0xF03A0 octets : il manque 28 Ko. Ses utilisateurs à ce moment :
  `mdlload.c` 470 0x231E20 (2 blocs), `mdlload.c` 122 0x18B960 (1), `stcoli.c` 0x1FF **0xFD380 en
  1331 blocs**, `stcoli.c` 0x181 0x7FF80 (1), le reste 0x4E00. Les blocs `stcoli.c` 0x1FF n'existent
  que sur l'hôte : `coli_host_alloc` (`stcoli.c:487`) construit une copie hôte des enregistrements de
  collision du circuit avec de vrais pointeurs, là où le retail reloge le fichier sur place, un bloc
  de tas par tableau (chacun avec un en-tête de cellule hôte de 0x40 octets). Cette copie propre au
  port fait environ 1 Mo sur ce circuit, 36 fois le manque ; le tas 1 a encore 0xBD0CC0 octets
  libres à ce moment. Le run 2 (un autre circuit : 517 blocs, 0x30F60 octets) garde 0x107A80 octets
  libres et n'échoue pas.
- Correction proposée (remplace la suivante pour le manque) : hors disposition retail, ajouter au
  tas 2 le budget de la copie hôte (`lbl_1_bss_26C3C` et les tailles des autres modes de course,
  `game.c:9859`-`:9865`), ou prendre les blocs de `coli_host_alloc` dans le tas 1, et les
  sous-allouer dans un bloc par circuit au lieu de 1331 blocs de tas.
- Correction proposée : trouver ce qui remplit le tas 2 avant `fn_1_12F78` (logger le total libre
  d'`OSCheckHeap` du tas 2 à la mise en place de la course, face au retail), trouver ce qui écrit sur
  les cellules libres du tas 2 (un usage après libération, ou une écriture après un bloc qui n'est
  pas passé par `fn_1_45D0`), et faire échouer `fn_1_1304C` proprement (`OSPanic` ou retour 0) quand
  un tampon vaut NULL au lieu de lire le flux vers l'adresse 0.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, aucune ligne `alloc(0x8000) on heap 2 failed` ni `heap 2 corrupt` sur 3 runs.
### M-106 · `lg.c` : `LGFFData` fait 0x1508 octets sur l'hôte mais tient dans une case de 0x11F8 octets de chaque entrée de `lbl_80199670` : l'init du retour de force écrit 0x310 octets après la table

- HEAD de la décomp : `ae1ef0fb0` · Statut : corrigée dans `eaa11d5f2` (vérifié à `4feb4aad7` : `lbl_80199670` fait 0x5560 octets, les entrées avancent de 0x1558, et l'écriture de `0xFF` tombe à `entrée + 0x1550`, dans son entrée)
- Catégorie : taille de structure (membres pointeurs), trouvée sur Ryujinx comme faute de boot à `0xFF`
- Symptôme : dans certaines éditions de liens (ici la build heapcheck avec des `--wrap` en plus),
  le boot saute à `0xFF` depuis `fn_8006CDA8` (`lg_view.c:93`, `lbl_801A6CAC()`). Un thread de
  surveillance sur `lbl_801A6CAC` (lue par son offset ELF, pour que l'édition de liens ne bouge
  pas) a montré `fn_8006CCC8` la remettre à zéro, puis une écriture plus tardive de l'octet `0xFF`.
  La pause du thread principal à ce moment (`svcSetThreadActivity` + `svcGetThreadContext3`) l'a
  placé dans `fn_8006B188` (`lg.c:484`), dont la `fn_8006B92C` inlinée fait `arg0->unk_11F4 = 0xFF`
  (`lg.c:772`) :
  - `Fn8006B048Entry` garde `data_50` en `u8[0x1248 - 0x50]` (`lg.c:94`), et `lbl_80199670` est
    `u8[18720]` = 4 × 0x1248 (`dol/data/lbl_80199670.c:8`) ; tous les usages avancent de `0x1248` ;
  - `LGFFData` (`lg.c:187`) a des membres pointeurs (`unk_0`, `values`, `items[64]`) et 64
    `LGEffect` qui portent chacun un `void *owner` (`lg.c:157`, 0x40 → 0x48 octets) : elle mesure
    0x1508 octets sur l'hôte, donc `unk_11F4` tombe à `data_50 + 0x1500`
    (`str w25, [x19, #0x1200]` avec `x19 = entrée + 0x350`) ;
  - `fn_8006B188` (`lg.c:496`) et `fn_8006C7E8` l'initialisent pour les 4 entrées : chacune écrit
    0x310 octets dans l'entrée suivante, et l'entrée 3 écrit 0x310 octets après la table. Dans
    l'édition de liens normale, ces octets sont `lbl_8019DF90`/`E014`/`E114`/`E094` de `lg.c`,
    `lbl_8019E140` d'`avsystem.c`, `lbl_8019E210`/`F024` d'`avdisp_head.c`, `lbl_8019F130`
    d'`avdisp_tail.c` et le début de `lbl_8019F200` (le `0xFF` à son +0xA8) : une corruption
    silencieuse à chaque boot ; dans l'édition de liens qui plante, c'est l'état de `lg_view.c` et
    son hook `lbl_801A6CAC`.
- Correction proposée : donner à chaque entrée la taille hôte de son bloc de retour de force
  (`data_50` typé `LGFFData`, ou dimensionné à `sizeof(LGFFData)`), avancer de
  `sizeof(Fn8006B048Entry)` au lieu de `0x1248` dans `lg.c` (`fn_8006B188`, `fn_8006B224`,
  `fn_8006B294`, `fn_8006AF94`, …), et définir `lbl_80199670` en `Fn8006B048Entry[4]` ; ou ramener
  `LGFFData` à sa taille retail (handles 32 bits pour `items` et `owner`).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, `_Static_assert(sizeof(LGFFData) <= sizeof(((Fn8006B048Entry *)0)->data_50))` tient et les
  octets qui suivent `lbl_80199670` gardent leurs valeurs à travers `fn_8006B188`.
### M-107 · Trois nouvelles fautes dans la course à `8c17437c0`, après M-098

- HEAD de la décomp : `8c17437c0` · Statut : #2 et #3 corrigées dans `9f3b062f0` ; #1 corrigée dans `4f18cdfda` (vérifié à `d47b60687` : la ligne de garde n'apparaît plus sur 3 runs) ; cause : `effect_car.c` `fn_1_6AF70` écrit un `f32` à l'index -1511 de `lbl_1_bss_6F3A4`, sur la moitié basse de `block` (voir M-110). À `7f25e6747`, la garde s'est déclenchée une fois dans chacun des 3 runs, avec la même ligne, et chaque run a continué. À `3124ae2e0` (`d3a2fdd91` garde les cas 7-10), la garde s'est déclenchée sur 2 runs sur 4 : `command 60 type 7 has no block (run 60 head 69 flags 1 index 0 remaining 2669568 dvd 0 arq 0 mode 0)`, et la dernière transition avant est `event 2 slot 60 type 7 dvd 1 block a0acfd8` : le chargement **a bien** démarré avec un bloc valide et une lecture disque en cours, puis seul `LoadWork.block` est devenu NULL (`flags`, `index`, `remaining` intacts). Quelque chose écrit donc sur `block` pendant la lecture asynchrone ; les callbacks DVD de `load.c` (`fn_1_45BA4`, `fn_1_45BE0`) n'y touchent pas. Les deux runs ont ensuite continué (l'un jusqu'à la frame 10 200). À `1083daa2f` (`9f3b062f0`) : #2 et #3 non revues sur 3 runs ; #1 revue (run 3). Cause de #1, d'après le désassemblage de cette build : le bloc fautif est à `fn_1_451E4+0x220` (pas l'entrée, contrairement à ce qui est écrit plus bas), il charge le pointeur à `lbl_1_bss_3DD28 + 0x88` (`LoadWork.block`, `load_state.h`) et lit `+8` à travers lui (`block->addr`) : le label `transfer:` (`case 7`/`8`/`9`), `LoadWork.block->addr + LoadWork.index * HALF`, avec `block` NULL. `block` n'est posé qu'au début d'un chargement (`case 1`-`6`) ; une commande reprend donc en 7-9 sans lui, ou `LoadWork` est remis à zéro entre-temps
- Catégorie : inconnue pour l'instant (trouvée sur Ryujinx, après M-098 ; un run chacune)
- Symptôme (toutes les trois dans la boucle de course, avant que la course présente une frame) :
  - Le run 1 fait une faute à 0 dans `fn_1_451E4` (`load.c:228`), appelée par la boucle principale
    de `_prolog`. `x0` et `x2` contiennent des adresses de code (`elf+0x10110c`, `elf+0x1012c0`, la
    seconde étant l'entrée de la région elle-même) : c'est peut-être un appel à travers un callback
    NULL de la file de chargement.
  - Le run 2 fait une faute à `0x7EF571000` dans `fn_1_8627C` (`bg_san_c.c`), appelée par le
    callback d'affichage `fn_1_DB53C` (`bg_san_c.c:385`) pendant le parcours de la table d'ordre
    (`fn_1_545B8`). `x2` = 0x640 (le pas retail de `CarBody` est 0x620, celui de l'hôte plus grand).
  - Le run 3 fait une faute à `0x500000000` dans `mathutil_mtxA_transform`, appelée par
    `fn_1_5D1B8` (`effect.c:5987`) ← la tâche `fn_1_58994` (`effect.c:3971`). `x20` =
    `0x424744b500000000` (un flottant, 49,8, dans la moitié haute d'un registre de pointeur) : une
    lecture de 8 octets sur des champs de 4 octets, vue aux offsets retail ou pas de 4 octets.
- Correction proposée : pour les runs 2 et 3, passer `view_audit.py`/`stride_audit.py` sur
  `bg_san_c.c` `fn_1_DB53C`/`fn_1_8627C` et `effect.c` `fn_1_5D1B8` ; pour le run 1, vérifier les
  callbacks rangés dans la file de `load.c` (`fn_1_451E4`) et les types à travers lesquels ils sont
  rangés.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, aucune des trois fautes sur 3 runs.
### M-108 · Deux autres fautes de course à `1083daa2f` : une vue d'`effect.c` oubliée par la correction de M-107, et `car.c` `fn_1_892FC`

- HEAD de la décomp : `1083daa2f` · Statut : corrigée dans `d3a2fdd91` (vérifié à `3124ae2e0` : aucune des deux fautes sur 4 runs)
- Catégorie : inconnue pour l'instant (trouvée sur Ryujinx, après M-107 #2 et #3 ; un run chacune)
- Symptôme :
  - Le run 1 fait une faute à `0x100000000` dans `fn_1_A71AC` (`bg_san.c`), appelée par `effect.c`
    `fn_1_64388` (`effect.c:8989`) pendant le parcours de la table d'ordre (`fn_1_545B8`). `x20` =
    `0x4182dc4100000000`, un flottant (16,36) dans la moitié haute d'un registre de pointeur : la
    même signature que M-107 #3, donc probablement une vue de plus de l'enregistrement d'effet de
    0xE8 octets qui lit un handle 32 bits à +0x34/+0x38 comme un pointeur.
  - Le run 2 fait une faute à `0x400000000` dans `fn_1_892FC` (`car.c:10092`), appelée par
    `fn_1_2BF8C` (`coli_b.c:7953`) ← `fn_1_236CC` (`car.c`) ← la tâche `fn_1_83858` (`car.c:6928`) ;
    `x0` = `x19` = `0x200cfd4c0`, `x1` = `x2` = 0. Même run : le tas 2 est de nouveau signalé
    corrompu (M-105).
- Correction proposée : run 1, chercher dans `effect.c` les vues d'effet pas encore converties
  (`fn_1_64388` et l'enregistrement qu'elle passe à `fn_1_A71AC`) ; run 2, vérifier ce que
  `fn_1_892FC` lit dans l'enregistrement que `fn_1_2BF8C` lui passe (`0x400000000` est un 4 dans la
  moitié haute).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, aucune des deux fautes sur 3 runs.
### M-109 · `effect.c` `fn_1_9CE1C` lit deux handles MMU de 32 bits comme un seul pointeur à `3124ae2e0`

- HEAD de la décomp : `3124ae2e0` · Statut : corrigée dans `3306fa94a` (vérifié à `7f25e6747` : aucune faute dans `fn_1_9CE1C` sur 3 runs)
- Catégorie : handles MMU / champs 32 bits lus comme un pointeur (trouvée sur Ryujinx, après M-108 ; 1 run sur 3)
- Symptôme : la tâche d'effet `fn_1_58994` → `fn_1_6028C` (`effect.c:7254`) → `fn_1_9CE1C`
  (`effect.c`) → `fn_8006FC1C` (`dol/av/mathutil.c`) fait une faute à `0x4809CF000`. `x0` =
  `0x809cf734809cfa20` : deux handles MMU (`0x809cf734`, `0x809cfa20`) lus comme un pointeur de
  8 octets ; une vue déclare donc un pointeur là où l'enregistrement contient deux handles `u32` (la
  classe de M-107 #3/M-108).
- Correction proposée : trouver l'enregistrement que `fn_1_6028C` passe à `fn_1_9CE1C` et lire ces
  deux mots en `u32` à travers `FZGX_MMU_ADDR`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur le
  port, aucune faute dans `fn_1_9CE1C` sur 3 runs.
### M-110 · `burner.c` `fn_1_9835C` (tâche « BurnerDisp ») tourne avec le pointeur du pool des burners `lbl_1_bss_6EA04` à NULL à `7f25e6747`

- HEAD de la décomp : `7f25e6747` · Statut : corrigée dans `4f18cdfda` (vérifié à `d47b60687` : aucune faute dans `fn_1_9835C` et aucune ligne de garde de M-107 #1 sur 3 runs ; la décomp a trouvé la racine : le `CarInitEvent` de `car.c` `fn_1_82724` gardait un `CarBody *` à +0x38 qu'une copie de 0xE8 octets coupait à sa moitié basse)
- Catégorie : index hors bornes lu à un offset retail (trouvée sur Ryujinx ; 1 run sur 3, puis 2 runs sur 12 avec sondes)
- Symptôme : le run 3 fait une faute en page 0 dans le premier bloc JIT de `fn_1_9835C`
  (`burner.c:153`), appelée par la boucle de tâches `fn_1_407C` (LR juste après son `blr x25`,
  `x25` = `fn_1_9835C`), vers 41 s, après la frame 600. Ce bloc ne fait que charger
  `lbl_1_bss_6EA04` par la GOT et lire `->next` à +8 : le pointeur du pool valait donc NULL (ou
  moins de 0x1000). `lbl_1_bss_6EA04` n'est écrit que par `fn_1_981C4` (`burner.c:107`), qui écrit
  ensuite `->next` à travers lui, et « BurnerDisp » est enregistrée juste après (`game.c:9439`,
  `winning.c:2197`) ; `fn_1_982C4` libère le pool sans remettre le pointeur à zéro, donc une tâche
  restée d'un pool libéré verrait un pointeur pendant, pas 0. Quelque chose écrit donc 0 sur
  `lbl_1_bss_6EA04` après l'init. Voisins dans l'édition de liens hôte : `lbl_1_bss_6C840` (8),
  `lbl_1_bss_6C844` (2), `lbl_1_bss_6EA08` (4) avant, `lbl_1_bss_6EA0C` (4) après. Aucun rapport
  heapcheck dans ce run ; la faute arrive 0,1 s après que le watchdog du port a relancé le thread de
  jeu.
- Cause (trouvée à `7f25e6747` avec un build du port seul dont tous les objets du jeu appellent un
  hook à chaque store, `-fsanitize=kernel-address --param asan-instrumentation-with-call-threshold=0
  --param asan-instrument-reads=0`, plus `memset`/`memcpy`/`memmove` enveloppés) : `effect_car.c`
  `fn_1_6AF70` (`effect_car.c:1907`, `lbl_1_bss_6F3A4.unk_0[*(s16 *)(v0 + 4)] = v4 * total;`) écrit
  un `f32` de 4 octets dans la table des 30 niveaux sonores `lbl_1_bss_6F3A4` (`sound.c:242`) avec un
  index lu à l'offset retail brut +4 de `v0 = FZGX_MMU_ADDR(*(u32 *)(arg0 + 56))`, et cet index est
  hors bornes sur l'hôte. Dans l'édition de liens hôte, `LoadWork.block` est l'index -1511/-1510 de
  cette table (M-107 #1 : la moitié basse d'un pointeur inférieur à 4 Gio, donc le pointeur entier
  vaut 0) et `lbl_1_bss_6EA04` l'index -11601/-11600 (une moitié du pointeur du pool : `0x200d19ae0`
  est devenu `0x200000000` dans un run, `0xd19ae0` dans un autre, la faute à `0xD19000`). Le hook a
  pris le store dans `fn_1_6AF70` (← `fn_1_68284` ← `fn_1_58694`, la tâche d'effets) dans les 2 runs
  sur 3 où la garde de M-107 #1 s'est déclenchée, et pas dans le run où elle ne l'a pas fait. Aucun
  code du port n'écrit ces mots : 12 runs avec des contrôles après chaque lecture DVD, requête ARQ,
  copie ARAM, bloc de tas, effacement de bss de REL et callback AX n'en ont vu aucun les couvrir, et
  les deux sont hors de l'arène du tas.
- Correction proposée : lire l'index de `fn_1_6AF70` par le type hôte de l'enregistrement en `v0`
  (et le handle en `arg0 + 56` par le type hôte d'`arg0`), pas aux offsets retail, et le borner à
  `0..29` avant le store ; `view_audit.py` sur `effect_car.c` pour les autres lectures à offset brut
  des mêmes enregistrements. Cela corrige aussi M-107 #1.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; côté port,
  aucune faute dans `fn_1_9835C` sur 3 runs.
### M-111 · `sasnd_core.c` `fn_8006953C` lit en natif l'offset de table big-endian d'une banque sonore à `d47b60687`

- HEAD de la décomp : `d47b60687` · Statut : corrigée dans `7d04a459c` (vérifié à `c7820da5b` : aucune faute dans `fn_8006953C` sur 3 runs ; la faute suivante est M-112)
- Catégorie : ordre des octets (donnée disque lue en natif ; trouvée sur Ryujinx, après M-110 ; 2 runs sur 3)
- Symptôme : le callback de frame AX `fn_1_9FF58` (`sound.c`) → `fn_80067974` (`sasnd_core.c:929`) →
  `fn_8006953C` (`sasnd_core.c:1495`) fait une faute à `0x2F031E000`/`0x2F031F000` sur le fil audio.
  Dans la boucle sur les banques des 16 canaux, `p = (u32 *)(d + 0x24); tbl = (u8 *)(*p + (uptr)d);`
  lit l'offset de table de la banque comme un `u32` natif : un `0x000000F0` big-endian devient
  `0xF0000000`, ajouté à une banque vers `0x2_0031E000`. Les lectures suivantes de la même boucle
  (`*p >> 16`, `*p & 0xFFFF`, `*(u32 *)(rec + 4)`) sont du même type.
- Correction proposée : lire les mots de la banque par `FZGX_BE32_LOAD` (comme le fait déjà le même
  fichier à `sasnd_core.c:271`), et vérifier le reste de `fn_8006953C`/`fn_80067974` pour d'autres
  lectures natives de données de banque.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; côté port,
  aucune faute dans `fn_8006953C` sur 3 runs.
### M-112 · `sasnd_core.c` `fn_80067974` lit la voix AX d'un emplacement de voix utilisé dont `obj` est NULL à `c7820da5b`

- HEAD de la décomp : `c7820da5b` · Statut : corrigée dans `25c73e3bc` (vérifié à `e8d07ad91` : aucune faute dans la boucle des voix de `fn_80067974` sur 3 runs ; le retail libère une voix dans le même ordre, le fil audio du port tombe simplement dans la fenêtre ; la faute suivante est M-113) (écrite d'abord dans cette passe comme « `lbl_801A6C80` se lit NULL » : c'était faux, voir plus bas)
- Catégorie : encore inconnue, probablement une course entre le tick du son sur le fil audio et la libération d'une voix sur un autre fil (trouvée sur Ryujinx, après M-111 ; 3 runs sur 3, et 5 sur 5 instrumentés)
- Symptôme : chaque run fait une faute en page 0 sur le fil audio avant la frame 600 : callback de
  frame AX `fn_1_9FF58` (`sound.c`) → `fn_80067974` (`sasnd_core.c:929`). Un build dont les objets du
  jeu appellent un hook à chaque lecture et écriture, et qui loggue tout accès sous 0x10000, nomme
  l'instruction : une lecture de 2 octets à `0x146` dans la boucle des voix,
  `((SndAxVoice *)lbl_801A6C80->voice[i].obj)->state` (`sasnd_core.c:964`), où `voice[i].state` ne vaut
  pas 0xFF et `voice[i].obj` vaut NULL. Le pointeur d'état du moteur `lbl_801A6C80` reste valide : il
  change une seule fois, dans `fn_80068BFC` (vérifié à chaque store instrumenté), et aucun contrôle
  `-fsanitize=bounds` ne se déclenche avant la faute (7 275 contrôles dans le jeu). Le dump de registres
  de Ryujinx désignait le store de `elapsed` après `floor` : son PC est le début d'une unité traduite,
  pas l'instruction fautive.
- Piste : `KillVoice` (`sasnd_voice.c:803`), `fn_8005FCD8` (`sasnd_voice.c:1511`) et la boucle de
  `sasnd_voice.c:436` remettent d'abord `obj` à zéro, appellent `fn_80060BDC`/`AXARTRemoveSound`, et ne
  posent `state = 0xFF` qu'ensuite. Si l'un d'eux tourne sur le fil de jeu pendant que le callback AX
  parcourt les voix sur le fil audio, le parcours voit exactement cet emplacement. Le fil qui a libéré
  la voix n'est pas prouvé.
- Correction proposée : trouver quels appelants de ces libérations tournent hors du callback AX et si
  le retail les entoure de `OSDisableInterrupts` (le callback AX du port tourne entre les hooks de
  verrou d'interruptions du jeu, donc une libération sous ce verrou ne peut pas s'intercaler) ; sinon
  poser `state = 0xFF` avant de vider `obj`, ou sauter un emplacement dont `obj` est NULL dans
  `fn_80067974`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; côté port,
  aucune faute dans `fn_80067974` sur 3 runs.
### M-113 · `sasnd_voice.c` `fn_8005D258` lit l'en-tête de note `hdr` d'une voix active alors qu'il est NULL à `e8d07ad91`

- HEAD de la décomp : `e8d07ad91` · Statut : corrigée dans `b954c88a1` (vérifié à `6c391e907` : aucune faute sur 3 runs ; les mises à jour des voix prennent le verrou d'interruptions, le parcours saute une voix sans `hdr` ni note, le démarrage de note les pose avant `state`)
- Catégorie : encore inconnue, même classe de fenêtre que M-112 (trouvée sur Ryujinx, après M-112 ; 3 runs sur 3, et 1 sur 1 avec le build qui loggue les accès)
- Symptôme : chaque run fait une faute en page 0 sur le fil audio avant la frame 600. Le build qui
  loggue les accès (hooks sur chaque lecture et écriture du jeu, tout accès sous 0x10000 loggué)
  nomme l'instruction : une lecture d'1 octet à `0x6` dans `fn_8005D258`, depuis son premier argument,
  appelée par `fn_8005C9D8` (`sasnd_voice.c:344`, qui passe `lbl_801A6C80->voice[arg0].hdr` à
  `sasnd_voice.c:303`) ← `fn_80064A30` (`sasnd_ctrl.c:391`, le parcours d'événements des voix dont
  `state` ne vaut ni 0xFF, ni 3, ni 4) ← `fn_80067974` ← callback de frame AX `fn_1_9FF58`. Une voix
  utilisée a donc `hdr` NULL. `hdr` n'est posé qu'à `sasnd_voice.c:1007` et remis à zéro à l'init du
  moteur (`sasnd_core.c:1145`) ; le démarrage de note qui le pose alloue la voix (`fn_8006496C`,
  `sasnd_voice.c:993`) et pose `state = 2` ou `1` (`sasnd_voice.c:1000`/`1002`) avant de poser `hdr`. Un
  parcours qui tombe entre ces stores voit cet emplacement (NULL pour un emplacement jamais utilisé
  depuis l'init). Le fil qui a démarré la note n'est pas prouvé.
- Correction proposée : comme pour M-112, hors MWCC, sauter dans `fn_80064A30` une voix dont `hdr` est
  NULL (ou poser `hdr` avant `state` au démarrage de note), et vérifier si le démarrage de note peut
  tourner hors du tick du moteur côté port.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; côté port,
  aucune faute dans `fn_8005D258` sur 3 runs.
### M-114 · `sasnd_voice.c` `fn_8005CBF4` passe une voix AX NULL à `AXSetVoiceState` à `6c391e907`

- HEAD de la décomp : `6c391e907` · Statut : corrigée dans `218f65861` (vérifié à `f1c1cb694` : aucune faute sur 3 runs ; les libérations sautent un emplacement dont `obj` est déjà NULL)
- Catégorie : la fenêtre de M-112 sur un autre chemin (trouvée sur Ryujinx une fois que le port dessine la scène 3D de l'écran titre ; 4 runs sur 4)
- Symptôme : chaque run fait une faute en page 0 sur le fil audio, après la frame 600 : callback de
  frame AX `fn_1_9FF58` → `fn_80067974` (sa boucle de file de sortie, `sasnd_core.c:1050`) →
  `fn_8005FDE0` (`sasnd_voice.c:1540`) → `fn_8005CBF4` (`sasnd_voice.c:384`) → `fn_80023168`
  (`AXSetVoiceState`, dans `ax.c` du port, qui écrit `voice->pb.state`). La boucle de `fn_8005CBF4`
  sur les 64 voix (`sasnd_voice.c:427-432`) appelle `fn_80023168(voice[i].obj, 0)`, puis `fn_80026D70`
  et `fn_80020ABC`, pour chaque emplacement dont `state` ne vaut pas 0xFF et dont `prio` n'a pas 0x80,
  sans tester `obj` : un emplacement libéré à moitié (`obj` vidé, `state` pas encore à 0xFF, comme dans
  M-112) y arrive. Vue seulement depuis que le port dessine la scène d'éclairs du titre (des frames
  sautées avant changent le rythme).
- Correction proposée : comme M-112, hors MWCC, sauter dans la boucle de `fn_8005CBF4` un emplacement
  dont `obj` est NULL (et dans les autres boucles qui passent `voice[i].obj` aux appels AX : `KillVoice`,
  `fn_8005FCD8`, `sasnd_mix.c:17`), ou prendre le verrou d'interruptions autour des libérations comme
  `b954c88a1` l'a fait pour les mises à jour des voix.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; côté port,
  aucune faute dans `fn_8005CBF4` sur 3 runs.
### M-115 · `_prolog.c` `fn_1_814` écrit le code de langue dans le littéral de chaîne `"ja.gmo"` : une permission fault sur la console à `559a35fb6`

- HEAD de la décomp : `559a35fb6` (vue d'abord sur la console avec le port à `dff69d0`, décomp `f1c1cb694`) · Statut : corrigée dans `1ec33e92a` (vérifié à `9e84d2ec2` dans l'ELF : l'écriture de `fn_1_814` vise maintenant `.data`  ; confirmé sur la console : le second run la passe et atteint la frame 304, puis M-116)
- Catégorie : écriture dans un littéral de chaîne (GCC place les littéraux dans `.rodata`, en lecture seule sur la console ; ceux de MWCC sont modifiables). Matériel seulement : Ryujinx ne fait pas respecter la protection de `.rodata`
- Symptôme : sur la console, le jeu s'arrête 0,9 s après `entering main`, aux trois lancements : le
  gestionnaire de crash du port loggue l'exception 0x101 avec `esr 0x9200004f` (data abort, écriture,
  permission fault) à `pc elf+0x4e048`, `fn_1_814` (`_prolog.c:605`), appelée depuis `_prolog`
  (`_prolog.c:391`, `fn_1_814((struct fn_1_814_Arg0 *)"en")`), puis abandonne (rapport Atmosphère
  2168-0006 sur hbloader). Le `strh` fautif écrit l'adresse ELF `0x274b08`, dans `.rodata` : `fn_1_814`
  fait pointer `v0` sur le littéral `"ja.gmo"` (`_prolog.c:672` à `559a35fb6`) et y écrit les deux octets de la
  langue pour former le nom du fichier `.gmo`.
- Correction proposée : hors MWCC, construire le nom dans un tampon modifiable
  (`static char name[] = "ja.gmo";` ou un `char[7]` local) et le passer à `fn_1_45730`. Puis chercher
  dans l'arbre les autres écritures à travers un pointeur obtenu par cast d'un littéral (`(u8 *)"…"`,
  `(char *)"…"` suivi d'un store), puisqu'aucune ne se voit sur Ryujinx.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur la console,
  le jeu passe `fn_1_814` (le log atteint les lignes de frame de l'écran titre).
### M-116 · `avload.c` `fn_80071484` garde le handle de fichier du chargeur dans un `s32` : un `LoadFile *` hôte coupé à 32 bits, une faute propre à la console à `9e84d2ec2`

- HEAD de la décomp : `9e84d2ec2` (vue sur la console avec le port à `253f9fc`) · Statut : corrigée dans `1fe5cabb1` (vérifié à `e1b321d0f` dans l'ELF : `fn_80071484` garde le handle dans des registres 64 bits ; `fn_80070F44` avait la même coupure et est corrigée aussi ; confirmation console à venir)
- Catégorie : pointeur coupé à 32 bits par un callback typé `s32` (matériel seulement : Ryujinx charge l'exécutable sous 4 Gio, donc un pointeur coupé vers `.data`/`.bss` y fonctionne encore)
- Symptôme : le second run sur console passe M-115 et atteint la frame 304 (titre), puis fait une faute :
  exception 0x101, `esr 0x92000045` (écriture, translation fault), `far 0xd325b8d8` = la moitié basse de
  `0x6fd325b8d8`, une adresse dans la `.bss` de l'exécutable (l'image est à `0x6fd1…` avec l'ASLR), à
  `pc elf+0xffaf8` dans `fn_1_45730` de `load.c` (le store à travers son argument `LoadFile *`), appelée
  par `fn_80071484` (`avload.c:336`) ← `fn_1_411D4` ← `fn_8_F9E4` ← `fn_8_2660` ← `fn_1_ECC` ← `_prolog`.
  `fn_80071484` range le handle renvoyé par le callback d'ouverture dans `s32 temp_r28`
  (`temp_r28 = ((s32 (*)())(lbl_801A6D24))();`) et le passe en `s32` aux callbacks d'ouverture, de taille,
  de lecture et de fermeture (`lbl_801A6D20`, `lbl_801A6D1C`, `lbl_801A6D18`, …, posés par
  `fn_80070AC0.c:122` depuis une table de callbacks). Avec le chargeur de `main_rel`, ce handle est un
  `LoadFile *` hôte.
- Correction proposée : typer le handle en `uptr` (ou `void *`) dans `fn_80071484` et dans chaque cast
  des callbacks `lbl_801A6D10`..`lbl_801A6D24` et leurs implémentations (`fn_80071CB4`..`fn_80071D2C`, la
  table de `main_rel`) ; puis chercher dans l'arbre les autres casts de pointeurs de fonction dont un
  paramètre ou le résultat est `s32`/`u32` alors que l'appelé passe un pointeur, puisque Ryujinx les
  cache tous.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur la console,
  aucune faute dans `fn_1_45730` après la frame 304.

### M-117 · `load.c` `fn_1_479F0` et `fn_1_47A60` lisent les octets big-endian de `lbl_1_data_67F0` comme des `s32` natifs : un index de bitmap inversé, `OSPanic` « ctgr is wrong » à `d8277858c`

- HEAD de la décomp : `d8277858c` (vue aussi à `e1b321d0f`, cinq runs Ryujinx avec le port à `1a15b96`) · Statut : corrigée dans `9623a0996` (vérifié à `429c8c5ca` : plus de panic `ctgr is wrong` dans les deux runs Ryujinx allés au-delà de l'écran SELECT MODE)
- Catégorie : boutisme d'un bloc de données initialisé en octets (`u8 pad_8[0x4A8]`) et lu en mots
- Symptôme : environ 95 s après le démarrage sur Ryujinx (frame ~1280, après l'écran SELECT MODE,
  pendant le chargement des packs de sons), le jeu panique : `OSPanic in bitmap.c:453: Error! : ctgr is
  wrong.`, depuis `fn_1_48004` (`bitmap.c:210`, le test `index > 0xbb`) ← `fn_1_479F0` (`load.c:2185`) ←
  `fn_1_36330` ← `fn_1_ECC` ← `_prolog`. `fn_1_479F0` parcourt `(s32 *)&lbl_1_data_67F0.unk_0 + index *
  20` et passe chaque paire à `fn_1_48004(entry[0], entry[1])`. `Obj_1_data_67F0`
  (`include/rel/main_rel/load.h:29`) n'a que `unk_0` et `unk_4` en `u32` ; les 0x4A8 autres octets sont
  `u8 pad_8[]`, initialisés dans l'ordre d'octets du disque (`src/rel/main_rel/data/lbl_1_data_67F0.c`),
  donc sur l'hôte little-endian chaque entrée après la première paire se lit inversée (`0x94` devient
  `0x94000000`). `fn_1_47A60` (`load.c:2199`) parcourt la même table de la même façon.
- Correction proposée : donner à `lbl_1_data_67F0` son vrai type, `s32 [15][20]` (ou 150 paires
  `{s32 id, image}`), initialisé avec les valeurs, pour que les deux fonctions lisent des entiers natifs ;
  ou lire chaque mot avec `FZGX_BE32_LOAD` dans `fn_1_479F0` et `fn_1_47A60`. Puis chercher les autres
  blocs `.data` typés en quelques champs `u32` plus un pad `u8` que du code indexe en mots au-delà de ces
  champs.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur Ryujinx,
  plus de panic `ctgr is wrong` après l'écran SELECT MODE.
### M-118 · `sel_static_disp.c` `fn_1_140EE8` lit les octets big-endian de `lbl_1_rodata_85AC` comme des identifiants d'image `u32` : un index de bitmap hors bornes, crash sur l'écran de sélection des machines à `429c8c5ca`

- HEAD de la décomp : `429c8c5ca` (code inchangé à `fc6b07e59`) · Statut : corrigée dans `36383f095` (vérifié à `6525142af` : le build heapcheck reste sur SELECT MACHINE sur Ryujinx et passe à l'écran de la coupe ; `lbl_1_rodata_8A5C`, de même forme, typé dans le même commit)
- Catégorie : boutisme d'un bloc de données initialisé en octets (`const u8 [60]`) et lu en mots
- Symptôme : sur la console (port `a1ba1ba-dirty`, le build à entrée automatique commité en `580d73a`, 2026-12-03),
  environ 54 s après le boot sur l'écran SELECT MACHINE : data abort, `far` 0x802b9d4de51bf671, `esr`
  0x92000004, dans `fn_1_4EB74` (`font_b_regional.c`) ← `fn_1_4E724` ← `fn_1_140EE8`
  (`sel_static_disp.c`) ← `fn_1_13C5EC` ← `fn_1_13C1A0` ← `fn_1_407C` ← `fn_1_37AA8`. Ryujinx tombe
  sur la même pile (`Invalid memory access`, ~283 s). `fn_1_140EE8` (`sel_static_disp.c:6377`) fait
  `obj.image = ((u32 *)lbl_1_rodata_85AC)[...]`, mais `lbl_1_rodata_85AC` est défini en
  `const u8 [60]` dans l'ordre d'octets du disque (`src/rel/main_rel/data/lbl_1_rodata_83C0.c:400`) :
  sur l'hôte little-endian l'identifiant sort inversé. `fn_1_4EB74` prend alors
  `(value >> 8) & 0xffff` comme index dans `lbl_1_data_FCD4[188]`, lit bien au-delà de la table, y
  trouve un `loaded` non nul et déréférence un pointeur `images` aberrant.
- Correction proposée : typer `lbl_1_rodata_85AC` en `const u32 [15]` initialisé avec les valeurs
  (même forme que la correction r160 des tables sœurs de M-117), ou le lire avec `FZGX_BE32_LOAD`
  dans `fn_1_140EE8`.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur Ryujinx et
  sur la console, l'écran SELECT MACHINE reste affiché sans fault.

### M-119 · les tables de pièces de `rob.c` sont des tableaux de mots `void *` lus comme des enregistrements `Part92554` : en LP64 le nom du deuxième enregistrement vaut NULL, `strcmp(NULL)` après l'écran de la coupe à `6525142af`

- HEAD de la décomp : `6525142af` · Statut : corrigée dans `a968acc48` (vérifié à `55c8f78e8` : le build heapcheck dépasse l'écran de la coupe jusqu'au chargement de la course sur Ryujinx)
- Catégorie : disposition LP64 d'une table de données écrite en mots 32 bits (`void *[]`) et lue comme une structure qui contient des pointeurs
- Symptôme : sur la console (port `c26fec5-dirty`, le build commité en `c5908a4`, 2026-12-03), environ
  90 s après le boot, après l'écran RUBY CUP / NOVICE CLASS : data abort à l'adresse 0 dans `strcmp`
  ← `fn_1_92554` (`rob.c`) ← `fn_1_13198C` ← `fn_1_131B90` (`custom_memcard.c`) ← `fn_1_8D3F8`
  (`car.c`) ← `fn_1_139F18` ← `fn_1_132774` ← `fn_1_407C` ← `fn_1_37AA8` ; `x0` vaut 0.
  `fn_1_92554` parcourt `car->unk_BC[k]` comme des enregistrements `Part92554`
  (`include/rel/main_rel/rob_car.h:74` : `u16`, `u16`, `char *unk_4`, `u8 *unk_8`, trois `f32`, un
  `Vec3` ; 0x24 octets sur GameCube, 0x30 en LP64) et appelle `strcmp(part->unk_4, ...)`. Les
  enregistrements viennent de `lbl_1_data_26728` et de ses sœurs (`rob.c:4255`), qui pointent vers
  des tables comme `lbl_1_data_240B4` (`rob.c:4085`), définies en `void *[45]`, un mot 32 bits de
  l'enregistrement par élément : 9 éléments par enregistrement. En LP64 chaque élément fait 8 octets :
  le premier enregistrement se lit par chance, le deuxième commence 6 éléments plus loin (un mot nul)
  et lit un nom NULL. 180 tables de `rob.c` ont cette forme ; l'en-tête
  `include/rel/main_rel/data/lbl_1_data_240B4.h` déclare un autre type pour le même symbole (ligne
  `data` d'abi-check).
- Correction proposée : définir les tables de pièces en `Part92554 [n]` (n = le compte correspondant
  dans `lbl_1_data_267DC` et ses sœurs), chaque enregistrement initialisé champ par champ, les
  flottants comme flottants ; faire des tables de pointeurs des `Part92554 *[45]`. `blobword_audit.py`
  peut retrouver les autres tables `void *[]` qui tiennent lieu d'enregistrements.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur Ryujinx et
  sur la console, l'intro de course après l'écran de la coupe dessine les machines sans faute.

### M-120 · `driver.c` `fn_1_A75DC` lit la liste de textures du modèle de pilote par une vue privée aux offsets retail : en LP64 elle lit `unk_100`, une faute à 0 pendant le chargement de la course à `55c8f78e8`

- HEAD de la décomp : `55c8f78e8` · Statut : corrigée dans `294dbed1f` (vérifié à `58be4b92e` : le chargement de la course dépasse `fn_1_A75DC` et affiche le nom du circuit sur Ryujinx)
- Catégorie : disposition LP64, une vue de structure privée avec le padding retail (`u8 pad_0[0x108]`) au lieu du type possédé
- Symptôme : sur Ryujinx (build heapcheck, port `4dc786c`, piloté par `auto_input`), vers 215 s, après
  l'écran de la coupe pendant le chargement de la course (frame ~1800, 1023 textures) :
  `Invalid memory access` à 0 dans `fn_80071470` (`avload.c`) ← `fn_1_A75DC` (`driver.c`) ←
  `fn_1_38CF4` ← `fn_1_36B10` ← `fn_1_ECC`. `fn_1_A75DC` (`driver.c:699`) voit l'objet de
  `Car::unk_394` comme un `Fn1A75dcEntry` (`u8 pad_0[0x108]; Fn1A75dcResult *unk_108;`) et appelle
  `fn_80071470(item->unk_108->unk_8, 0)`. Cet objet est un `DriverModel`
  (`include/rel/main_rel/driver_model.h`) : en LP64 `unk_fc` s'élargit et passe à 0x100, donc
  `unk_108` se trouve à 0x118 et l'offset 0x108 contient `unk_100`, un petit compte. L'écrivain
  `fn_1_A7E60` et les autres lecteurs (`fn_1_A744C`, `fn_1_A7728`) utilisent déjà `DriverModel`.
- Correction proposée : `typedef DriverModel Fn1A75dcEntry;` (comme `Slot` et `FnA7728Resource`) et
  lire `item->unk_108` ; chercher les autres vues privées paddées jusqu'à un offset retail situé
  après un pointeur.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur Ryujinx,
  le chargement de la course dépasse `fn_1_A75DC`.

### M-121 · `face.c` alloue les listes de textures des visages avec `count << 2` et les indexe en `void *` : en LP64 la moitié haute lit au-delà du bloc, une destination DMA aberrante pendant le chargement de la course à `58be4b92e`

- HEAD de la décomp : `58be4b92e` · Statut : corrigée dans `2a956abab` (vérifié à `fe769c765` : le chargement de la course dépasse `fn_1_D123C` sur Ryujinx ; le run console à `58be4b92e` avait fait une faute à la même adresse aberrante `0xad2b00a8d7bd5a00`)
- Catégorie : LP64, une allocation dimensionnée pour des pointeurs de 4 octets
- Symptôme : sur Ryujinx (build heapcheck, port `8a95dc9` + décomp `58be4b92e`, piloté par `auto_input`), vers
  261 s, après l'affichage du nom du circuit pendant le chargement de la course :
  `Invalid memory access` à `0x8D7BD5000` dans `memmove` (le DMA ARAM du port, `ARStartDMA`) ←
  `fn_1_458A0` (`load.c`) ← `fn_1_D123C` (`enemy_ctrl_c.c`) ← `fn_1_D1C94` ← `fn_1_35BC4` ←
  `fn_1_395CC` ← `fn_1_36B10` ← `fn_1_ECC`. La destination vaut `0xad2b00a8d7bd5a00`. `fn_1_D123C`
  prend `entry = lbl_1_bss_7ACE0[(u8)arg0]` (la `list8` du gestionnaire de visages, `void **`), la
  trouve non nulle et charge un `*_face.tpl` dans `(entry + 0x3F) & ~0x1F`. `face.c:146-147` alloue
  `list4` et `list8` avec `fn_1_4630(lbl_801A6410, count << 2, ...)` : 4 octets par entrée. Indexées
  en pointeurs de 8 octets, les entrées au-delà de la moitié du compte sont hors du bloc et contiennent
  ce que le tas y a laissé.
- Correction proposée : dimensionner les deux listes en `count * sizeof(void *)` (MWCC émet toujours le
  même `<< 2`) ; chercher les autres allocations `n << 2` / `n * 4` de tableaux de pointeurs.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur Ryujinx, le
  chargement de la course dépasse `fn_1_D123C`.

### M-122 · `fn_1_D2404` de `face.c` parcourt les entrées de visages avec un `FaceEntry` privé de 0x64 octets, alors qu'elles sont des `Obj_1_bss_7ACD8_Target` de 0x68 octets en LP64 : un mauvais index de voiture, une faute à 0 à `fe769c765`

- HEAD de la décomp : `fe769c765` · Statut : corrigée dans `e3b118f51` (vérifié à `61a6c7b99` : la course démarre sur Ryujinx)
- Catégorie : LP64, une vue d'enregistrement privée qui garde la taille retail pendant que le type possédé s'élargit
- Symptôme : sur Ryujinx (build heapcheck, port `98835ab` + décomp `fe769c765`, piloté par `auto_input`), vers 180 s
  pendant le chargement de la course (frame ~1850, après le nom du circuit) : `Invalid memory access` à
  0 dans `fn_1_86810` (`car.c`) ← `fn_1_D2E44` ← `fn_1_D2404` (`face.c`) ← `fn_1_407C` ←
  `fn_1_37AA8` ← `fn_1_ECC` ; `fn_1_86810` reçoit l'index 0xA0 (160) et lit
  `lbl_1_bss_6D838[160].unk_49C->unk_115`. `face.c` alloue et remplit les entrées en
  `Obj_1_bss_7ACD8_Target` (`include/rel/main_rel/face.h`, `6 * sizeof(...)` à `face.c:141`) : son
  dernier membre est `uptr unk_60`, donc l'enregistrement fait 0x68 octets en LP64. `fn_1_D2404`
  déclare son propre `FaceEntry` (champs `u32` et `u8 pad40[0x24]`, 0x64 octets) et avance par `e++`
  dans le même bloc : dès la deuxième entrée il lit 4 octets de plus de travers par entrée, et
  `(u8)e->id` est faux.
- Correction proposée : parcourir les entrées en `Obj_1_bss_7ACD8_Target` dans `fn_1_D2404` (ou donner
  à `FaceEntry` le même dernier membre `uptr`), et vérifier les autres vues privées des entrées de
  `lbl_1_bss_7ACD8` (`FaceMgrLists` dans `enemy_ctrl_c.c`, `FaceMgrGlobal` dans `face.c`).
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; sur Ryujinx, le
  chargement de la course dépasse `fn_1_D2404`.

### M-123 · la course ne dessine ni circuit ni décor, et rien ne retient les machines : le modèle du circuit et sa collision sont chargés mais jamais utilisés à `61a6c7b99`

- HEAD de la décomp : `61a6c7b99` · Statut : corrigée en partie dans `2a36d98e0` et les commits suivants (vérifié à `53a593ddf` : sur Ryujinx la machine reste sur la piste pendant 20 s de course, pas de RETIRED, et la route à grille, les murs, le tunnel et les bâtiments sont dessinés, après les dispositions du contexte de requête de collision (`4f6438950` ; la troisième passe `382ae005a` n'avait pas suffi) ; le ciel et les panneaux ne sont pas encore comparés à la référence du propriétaire, et le propriétaire n'a pas confirmé sur la console) · Preuves côté port seulement
- Vérification côté port (2026-12-17) : le circuit est dessiné sous Ryujinx en course (335 draws et 57 000 sommets à la frame regardée, contre 8 508 sommets quand c'était cassé) et les courses sur la console dessinent de 42 000 à 100 000 sommets ; le ciel et les panneaux n'ont pas été comparés à l'image de référence du propriétaire et le propriétaire n'a pas confirmé l'image, donc l'entrée reste telle quelle.
- Catégorie : données du circuit qui n'arrivent ni au rendu ni à la physique en LP64 (forme inconnue)
- Symptôme : sur Ryujinx (build heapcheck, port `780eeaf`, piloté par `auto_input`) la course démarre à
  la frame ~2400 (HUD, compte à rebours, la machine du joueur, les 29 autres), mais l'écran est noir
  autour des machines, qui tombent ; la course finit en RETIRED à la frame ~2700. Une trace complète
  de la frame 2520 (`trace_draws`) : 195 commandes, 8508 sommets ; le plus gros draw fait 330
  sommets (un casque de pilote rendu dans une copie 128x128, six fois) ; les 169 autres draws en plein
  viewport sont les machines et le HUD, aucun n'est la piste (environ 1100 textures résidentes : le
  `.tpl` du circuit est donc décodé). Le log montre les fichiers lus dans l'ordre, sans avertissement :
  `stage/st01.tpl.lz`, `st01.gma.lz`, `COLI_COURSE01.lz`, `cam/livecam_stage_1.bin`, `livecam_1.bin`,
  `livecam_ball_1.bin`, `enemy_line/line01.bin`, `bg/bg_mut.tpl.lz`, `bg_mut.gma.lz`,
  `init/race.tpl`, `race.gma`. La piste (`st01.gma`) et le ciel (`bg_mut.gma`) manquent tous les deux,
  et la collision (`COLI_COURSE01`) laisse passer les machines : trois choses qui viennent de trois
  fichiers et d'une seule mise en place du circuit (`fn_1_7ACDC` de `screen_effect_b.c` charge
  `%sst%02d.gma.lz` ; `stcoli.c` charge la course).
- Pistes : ce que la mise en place du circuit range pour les passes de dessin et de physique (liste de
  modèles, en-tête de collision, vues `Obj_1_bss_6D778` et `lbl_1_bss_6D774` dans `fn_1_7ACDC`) lu avec
  des offsets PowerPC ou des pointeurs de 4 octets ; ou un test de visibilité (`fn_1_54E34`,
  `fn_1_5448C`) qui élimine tout le circuit.
- Vérification : sur Ryujinx, la trace d'une frame de course montre les draws du circuit, et les
  machines restent sur la grille jusqu'à la fin du compte à rebours.

### M-124 · `fn_1_D123C` de `enemy_ctrl_c.c` charge une texture de visage dans un bloc NULL quand le tas est plein : DMA vers 0x20 à la deuxième course à `61a6c7b99`

- HEAD de la décomp : `61a6c7b99` · Statut : corrigée dans `a74aac418` (la cause était le tas des visages : `fn_1_D123C` effaçait le drapeau « possédé » de la table de modèle à l'offset PowerPC, donc chaque échange de visage perdait un fichier modèle ; confirmée à `3415d496f` : sur Ryujinx le menu de reprise lance une deuxième course sans la faute de DMA)
- Symptôme : sur Ryujinx (même run), après l'écran RETIRED le jeu lance une autre course depuis son
  menu de reprise et fait une faute à 12 min : `Invalid memory access` à `0x20` dans `memmove`
  (`ARStartDMA`) ← `fn_1_458A0` ← `fn_1_D123C` ← `fn_1_D2404` ← `fn_1_407C`. `fn_1_D123C` appelle
  `fn_1_45D0(lbl_801A6410, ((size + 0x1F) & ~0x1F) + 0x20, ...)`, reçoit 0 et charge dans
  `(0 + 0x3F) & ~0x1F` = `0x20`. Le jeu d'origine ne voit jamais une allocation échouer ici. Le tas
  `lbl_801A6410` est plein à la deuxième course : la première a laissé sa mémoire allouée, ou sa taille
  est trop petite pour LP64 (M-105 et M-066 étaient de cette famille).
- Correction proposée : trouver ce que la première course laisse alloué (comparer `OSCheckHeap` ou la
  taille libre du tas avant et après une course), ou la taille réelle dont la course LP64 a besoin ;
  le résultat non contrôlé reste comme dans l'original.
- Vérification : deux courses de suite sur Ryujinx sans faute.

### M-125 · les 30 pilotes chargent « gazelle » (et `(null).skl`) : les six portraits du classement sont identiques à `61a6c7b99`

- HEAD de la décomp : `61a6c7b99` · Statut : corrigée dans `7820bc838` (la table `lbl_1_rodata_8180` était lue en natif ; vérifié à `3365aa20e` : plus d'ouverture de `gazelle_100` et six portraits différents ; les 19 recherches `(null).skl` étaient le `%s` MSL d'un NULL : corrigé dans `rob.c` de la décomp et dans le `vsprintf` du port, aucune à `5c60fe8ff`) · Preuves côté port seulement
- Catégorie : données de pilote par voiture lues à 0 (forme inconnue) ; peut-être la même mise en place que M-123
- Symptôme : sur Ryujinx (port `780eeaf`), pendant la mise en place de la course le log contient, pour les 30
  pilotes, 30 ouvertures de `chara/gazelle_100.tpl` et 29 de `gazelle_100.gma` (plus `Warning: ARCOpen():
  file 'gazelle_100.tpl' was not found under /chara/`, 58 fois) et 38 `Warning: ARCOpen(): file
  '(null).skl' was not found under /motion/`. En course, les six portraits du classement à gauche
  montrent le même casque (les six draws de visage ont les mêmes 198 + 330 sommets). `fn_1_D123C(arg0)`
  de `enemy_ctrl_c.c` construit le nom avec `v4 = lbl_1_data_20D1C[(s16)fn_1_12C930(v1)]` et
  `v1 = fn_1_12C7B8(fn_1_86690(sid))` ; `lbl_1_data_20D1C` (`rob.c:3658`, `char *[45]`) commence par
  « gazelle », donc tous les pilotes tombent sur l'index 0, et les `(null).skl` suggèrent un pointeur de
  nom NULL ailleurs.
- Pistes : `fn_1_86690(sid)` renvoie `lbl_1_bss_6D838[sid].unk_6`, posé en `car.c:6765`
  (`car->unk_6 = items[i].type`) ; vérifier que les voitures existent, et que `unk_6` contient le type du
  pilote, quand `fn_1_D2404` charge les visages (il tourne à chaque frame et charge une fois par entrée),
  et que la table de types remplie par `game.c` (`lbl_1_bss_523C`, `lbl_1_bss_525C.entries[idx].unk_6`)
  est lue avec la disposition hôte.
- Vérification : sur Ryujinx le log ouvre un `chara/<pilote>_100.tpl` différent par pilote et les six
  portraits diffèrent.

### M-126 · `AXARTRemoveSound` de `axart.c` retire un son qui n'est pas dans la liste : `prev` vaut NULL, une faute dans le thread audio pendant la deuxième course à `3415d496f`

- HEAD de la décomp : `3415d496f` · Statut : corrigée dans `9739a3b3d` (vérifié à `905dbc081` : sur Ryujinx le jeu tient plus de 11 minutes et plusieurs courses de suite sans la faute audio)
- Catégorie : une enveloppe de son périmée ou libérée deux fois (forme inconnue)
- Symptôme : sur Ryujinx (build heapcheck, port `768954b` + décomp `3415d496f`, piloté par `auto_input`), vers 385 s,
  pendant la deuxième course : `Invalid memory access` à 0 dans `AXARTRemoveSound` (`axart.c:154`) ←
  `fn_8005CBF4` ← `fn_8005FDE0` ← `fn_80067974` ← `fn_1_9FF58`, sur le thread audio
  (`fzgx_ax_render_frame`). Le son n'est pas `__AXARTSoundList` et son `prev` vaut NULL, donc
  `prev->next = next` déréférence NULL : le son n'est pas dans la liste. L'appelant de cette famille est
  `sasnd_voice.c:448`, `AXARTRemoveSound(lbl_801A6C80->voice[v3].env)`.
- Même faute sur la console (port `43391ce`, décomp `3415d496f`, `auto_input` jusqu'à la course), dans la PREMIÈRE course : `AXARTRemoveSound` ← `fn_8005CBF4` ← `fn_8005FDE0` ← `fn_80067974` ← `fn_1_9FF58`, environ 30 frames après le début de la dernière étape du script (frame ~3300, la course vient de commencer et les machines tombent). Une deuxième course n'est donc pas nécessaire : c'est le premier retrait de son après le début de la course.
- Pistes : une voix dont l'enveloppe a déjà été retirée (ou jamais ajoutée) sans être remise à zéro ; un
  emplacement `env` ou un lien d'`AXART_SOUND` lu à un offset ou avec un pas de 4 octets ; les voix de la
  première course laissées dans un état que la mise en place de la deuxième ne réinitialise pas (le crash
  n'a lieu que dans la deuxième course).
- Vérification : deux courses de suite sur Ryujinx, avec le menu de reprise entre elles, sans faute.

### M-127 · `fn_1_3F8C` trouve la liste libre des tâches vide (tête NULL) quand le film d'intro du mode histoire enregistre ses tâches, après plusieurs courses et menus à `3365aa20e`

- HEAD de la décomp : `3365aa20e` · Statut : corrigée dans `0cc840f95` (la cause n'est pas une liste libre vide : `static u8 sRelInfo[8]` de `movie.c` reçoit deux pointeurs, 16 octets en LP64, et déborde sur `sHeap3`, donc `lbl_1_bss_DAC` valait 0 ; maintenant `void *sRelInfo[2]` ; vérifié à `da5c2835a` : le mode histoire atteint les écrans des chapitres et des machines et ouvre le film d'intro sans faute) · Preuves côté port seulement
- Catégorie : un pool de tâches qui s'épuise (une fuite, ou un pool dimensionné pour des enregistrements 32 bits), ou une lecture de `entry->...` avant le test de liste vide
- Symptôme : sur la console (port `8c41f03`, `auto_input` jusqu'à la course, puis le propriétaire a joué jusqu'au
  mode histoire, environ 150 s après le début de la course, frame ~7200) : data abort à l'adresse 0 dans
  `fn_1_3F8C` (`_prolog_b.c`, l'enregistrement de tâche) ← `fn_5_169C` (`movie.c`, la mise en place du lecteur
  de film, qui appelle `fn_1_3F8C("movie_mpeg_play_main", ...)` puis `("movie_mpeg_play_disp", ...)`) ←
  `fn_1_ECC`. La lecture fautive est `ldr x4, [x5]` avec `x5 = lbl_1_bss_DAC->head` = 0 : la liste libre des
  entrées de tâche est vide, et la lecture a lieu avant le `if (entry == 0) return -1` de la source. Le log juste
  avant contient `DVDConvertPathToEntrynum: no 'stage/selst00.tpl.lz'` et `selst00.gma.lz` (le circuit 0
  n'existe pas sur le disque ; le jeu d'origine pose la même question et l'ignore).
- Deuxième run console (port `1fe99d9`, `auto_input` des menus seulement, aucune course jouée) : le même
  plantage, mêmes frames (`fn_1_3F8C` ← `fn_5_169C`), vers la frame 1290, 64 s après le lancement. Le pool
  est donc vide sans course avant : ce n'est pas une fuite au fil des courses. Avant le plantage le temps
  de frame monte de 50 ms (190 draws) à 110 ms (247 draws, frame 1237) puis 236 ms (222 draws), temps GPU,
  avec les mêmes recherches `selst00` juste avant.
- Pistes : les entrées du pool de tâches `lbl_1_bss_DAC` ne sont pas rendues (les courses, le menu de reprise,
  les écrans de sélection enregistrent et libèrent chacun des tâches ; `fn_1_3CF0(..., 20)`/M-066 avait déjà
  dimensionné des pools à la taille PowerPC), ou le pool contient trop peu d'entrées sur l'hôte ; et
  `fn_1_3F8C` devrait renvoyer -1 sur une liste vide au lieu de lire à travers NULL (vérifier l'ordre des
  lectures compilé).
- Vérification : le mode histoire lance son film d'intro (ou le saute) sans faute ; le nombre d'entrées de
  tâche libres au début de chaque écran reste constant au fil des courses répétées.
### M-128 · SELECT MODE n'affiche que GRAND PRIX : `fn_10_13ECC` de `sel_b.c` lit sa table de boutons comme des paires de `s16`, à `3365aa20e`

- HEAD de la décomp : `3365aa20e` · Statut : corrigée dans `0cc840f95` (`FZGX_S16_PAIR` dans `fzgx_endian.h` ; vérifié à `5c60fe8ff` : neuf boutons sur Ryujinx, comme sur la GameCube) · Preuves côté port seulement
- Catégorie : table d'octets lue en mots natifs (la famille de M-117/118)
- Symptôme : sur Ryujinx et sur la console l'écran SELECT MODE dessinait un bouton, GRAND PRIX, là où l'original
  en dessine neuf (grille 3x3, capture de référence du propriétaire). La table de neuf entrées de 16 octets
  contient des mots écrits `0x00010000...` et la fonction les lisait comme des paires de `s16` (`lha`) : en
  little-endian chaque `unk_0` valait 0, donc seul le bouton d'id 0 trouvait une entrée.
- Vérification : neuf boutons dans les captures des frames 720 et 840 du run Ryujinx à `5c60fe8ff`. Non prouvé : la
  navigation du curseur et le verrouillage à la sélection (`fn_10_E45C`, `fn_10_E600`).
### M-129 · le film d'intro du mode histoire ne lit jamais son fichier : écran noir après l'ouverture de `movie/story00.sfd`, à `da5c2835a`

- HEAD de la décomp : `da5c2835a` · Statut : corrigée selon la décomp (sa note du 2026-12-17 : son statut ouvert était périmé, l'image a été confirmée sur la console le 2026-12-08 ; l'historique ci-dessous reste) ; ancien statut : ouverte (à `488a48720` : le correctif du flux lit cinq blocs de 1 Mio du fichier, puis plus rien : l'anneau est plein et le consommateur ne le vide pas, toujours noir ; à `69e8ccefa` : le démultiplexeur vide maintenant l'anneau, six blocs de 1 Mio sont lus et le décodeur MPV tourne jusqu'à appeler un mauvais pointeur, voir M-130 ; à `a3d98353b` : tout le fichier est lu et décodé, toujours noir, voir M-131) · Preuves côté port seulement
- Catégorie : lecture du film (Sofdec) non démarrée
- Symptôme : sur Ryujinx (script : titre, SELECT MODE, STORY, chapitre, puis appuis sur A) le jeu ouvre
  `fze.movie.rel`, `fze.movie_module.rel` et `movie/story00.sfd` (`DVDFastOpen(2147)` = 0x216a800 octets),
  puis la boucle de frames tourne à 60 fps avec un seul draw par frame : un quad de 6 sommets avec une
  texture CMPR de 8x8 (un rectangle de fondu, `trace 2400: 0 tri n6 ... tex1:002fdba0 8x8 f14`) et aucun
  quad du film. Le port logue chaque lecture DVD de 4 Ko ou plus : il n'y en a aucune après l'ouverture, donc
  le flux n'est jamais alimenté (les lectures précédentes sont les paquets et banques de sons). Déjà corrigé
  côté port : la liste d'affichage lue trop tard (`unknown command 0x3b`, mémoire écrasée par une lecture de
  6 Mo) et le décodeur qui s'arrêtait pour de bon.
- Pistes : la création du handle Sofdec après la correction 0x4000 vers 0x4628 (réussit-elle ?), l'appel de
  démarrage/préparation, l'alimentation en lecture (MWSST_StartSj, les callbacks sj, `DVDReadAsync` du .sfd),
  l'état de la tâche du film dans `movie.c`.
- Vérification : des lectures de `movie/story00.sfd` apparaissent dans le log et les frames dessinent le quad
  du film.

### M-130 · le décodeur MPV du film du mode histoire appelle l'adresse `0x100000000` : `fn_12_11254` lit son callback avec une disposition de struct à pointeurs 32 bits, à `69e8ccefa`

- HEAD de la décomp : `69e8ccefa` · Statut : corrigée dans `c0d81a397` (vérifiée à `a3d98353b` : plus de faute à `0x100000000`, le fichier du film est lu jusqu'à sa fin) · Preuves côté port (run Ryujinx, registres et pile du guest) et lecture du source
- Catégorie : disposition de struct figée pour des pointeurs 32 bits (famille M-127)
- Symptôme : sur Ryujinx (script du mode histoire, chapitre, écran de machine, puis A) `movie/story00.sfd` est lu en
  six blocs consécutifs de 1 Mio (offsets disque `0x16521f90` à `0x16a21f90`), puis l'émulateur s'arrête avec
  `InvalidMemoryRegionException: Not mapped: va=0x100000000` pendant que le JIT traduit la cible d'un appel.
  Registres à la faute : `PC = 0x100000000`, `X22 = 0x100000000`, `LR` dans `fn_12_11254`, `X0` le contexte du
  film. Frames : `fn_12_8F80` (`mpv_dec.c:277`) jusqu'à `fn_12_3AB00` (`mwsfdsvr.c`) et `fn_8004E7D4`.
- Cause : `src/rel/movie_module/mpv_vlc.c:1155-1180` déclare un `MovieModule` local avec la disposition retail :
  `void (*callback)(MovieModule *)` à `0x2a8`, `u8 unk_2ac[0x5c]`, `current_frame` à `0x308`, `field_314` à
  `0x314`. Avec des pointeurs LP64 la lecture du callback prend le mot de `0x2a8` et celui de `0x2ac` (ici 1), et
  les deux `s32` sont à de mauvais offsets. C'est la jumelle de `fn_12_78C0` (`mpv_cdec.c:66`), qui utilise
  `MPVContext_u1` (`motion_skipped`, `macroblock_index`, `cbp_mask`) avec le même corps.
- Correction proposée : donner à `fn_12_11254` la signature `MPVContext_u1 *` et les champs de `fn_12_78C0` ;
  garder `ninja` à `16 files OK`. Chercher d'autres fonctions de `movie_module` qui déclarent une struct privée
  contenant un pointeur.
- Vérification : le run du mode histoire passe la première frame décodée (pas de faute à `0x100000000`), et des
  quads `sTexY` / `sTexUV` apparaissent dans la trace de frame.

### M-131 · le film du mode histoire se décode mais aucune image n'arrive à `movie.c` : `sFrame.valid` reste à 0, écran noir, à `a3d98353b`

- HEAD de la décomp : `a3d98353b` · Statut : **close, aucune modification de la décomp nécessaire** (le décodeur, la file et le convertisseur marchent ; l'image était perdue par la découpe en profondeur d'un draw orthographique côté port, corrigée dans le port `abbee18` et confirmée sur la console le 2026-12-08 : l'intro de la mission 4 montre l'image) · Preuves côté port (run Ryujinx avec les patchs `mpv_trace` du pair)
- Catégorie : file d'affichage du film (Sofdec), probablement une autre largeur de case LP64 (ce n'en était pas une)
- Symptôme : sur Ryujinx le script du mode histoire lit tout `movie/story00.sfd` (30 lectures, la dernière de 444416
  octets, de 60 s à 129 s du log, à 22 à 37 fps avec 15 ms d'enregistrement par frame) et ne dessine que le quad
  de fondu (2 draws, 12 sommets par frame) ; les captures sont noires. Le décodeur est sain sur les images tracées :
  en-têtes 640x336, 40x21 macroblocs, `ne=0`, trois plans distincts de strides 640 et 320, tranches I, P et B,
  vecteurs de mouvement plausibles, `fn_12_11254` appelée avec un `macroblock_index` sain et restauré, et chaque
  sortie de `27478` porte un pointeur de frame. Ensuite `movie.c` affiche `sFrame.valid=0 rate=0 frame=0
  buffer=0x0` à chacun de ses 12 premiers appels, et les points de trace `dec-frame-out` (`fn_12_33C78`, après
  `fn_12_33A44`) et `dec-sframe-valid` (l'appel du convertisseur dans `movie.c`) ne sont jamais atteints en 10
  minutes.
- Piste : dans `fn_12_33C78` (`mwsfdfrm.c:398`) `movie` vaut encore 0 après `fn_12_2B25C(module, &movie)`
  (`sfd_ply.c:309`), donc la fonction met `out->unk_00 = 0` et rend la main. Cet appel efface `*(uptr *)data` et
  demande à `fn_12_2F210(module, 6, 11, data, 0)` (callback 11 de l'interface de transport 6) la prochaine image
  affichable ; le côté dépôt est `fn_12_2B1E8` (`6, 12`). Soit le décodeur ne met rien en file, soit le callback
  écrit l'adresse de la frame dans une case de 4 octets que la lecture sur 8 octets rate.
- Console (propriétaire, 2026-12-06, port à `d606030`, décomp `73231ba33`) : les sous-titres du film du mode
  histoire s'affichent maintenant, pas l'image. Les sous-titres passent par le chemin de texte du jeu, ils ne disent
  rien de la file d'affichage : M-131 reste ouverte.
- Console (propriétaire, 2026-12-08, builds du port de `b46a585` à `d95d676` avec les traces jetables, décomp `65a1dc000` ; missions 3 et 4
  de l'histoire) : la piste ci-dessus est périmée. La file d'images marche : `movie.c` reçoit des images valides (`dec-sframe-valid` a atteint son
  plafond de 40 lignes dans deux runs sur trois : numéros 0, 1, 2, 3, 5, ... à 40 à 260 ms d'intervalle, de plus en plus lents, le lecteur saute donc
  des images pour suivre l'horloge) et appelle le convertisseur `lbl_1_bss_E4` vers `sPlaneY` / `sPlaneUV` à chaque fois ; `getState` vaut 2 et le cas de
  dessin de `fn_5_2E00` s'exécute (`m131-draw`, `sFade` va de 0 à 1). L'image reste noire, avec le son et les sous-titres. La faute est donc après la file
  du décodeur : la sortie du convertisseur (plans laissés à leur 0 / 0x80 initial, ou remplis dans une disposition que le port lit autrement) ou le
  dessin (`sTexY` I8 et `sTexUV` IA8 par trois étages TEV, `fn_800729B0`, `fn_8003726C`). Mesuré sur la console le même soir (port `d5fc6e2`, trace
  `m131-conv` après une conversion sur quatre de l'intro de la mission 4) : **les plans contiennent une image**. Tous les octets Y sont non nuls
  (215 040 sur 215 040), la moyenne va de 53 à 86 et suit la scène (min 11 à 20, max 205 à 237), 96 500 à 104 900 des 107 520 octets UV
  diffèrent du 0x80 initial, et les octets du milieu du plan changent d'une image à l'autre (`33 36 2e 28 ...`, puis `84 84 83 82 ...`),
  sur 45 conversions (images 0 à 118). Ni le décodeur ni le convertisseur ne sont en cause : l'image se perd entre les plans et l'écran, dans la
  gestion par le port de `sTexY` (I8) et `sTexUV` (IA8) écrites par le CPU (`fn_80036058` lie un objet texture à chaque plan à chaque image
  convertie, après `GXInvalidateTexAll`) ou dans la passe YUV à trois étages TEV. Cette partie est côté port ; aucune modification de la
  décomp n'est demandée pour elle.
- Vérification : `dec-frame-out` et `dec-sframe-valid` se déclenchent, `sFrame.valid` passe à 1 et la trace de
  frame montre des quads `sTexY` / `sTexUV`.

### M-132 · une sauvegarde F-ZERO GX d'origine (big-endian) est jugée corrompue : « The F-ZERO GX Game Data on the Memory Card in Slot A is corrupted and must be deleted », à `a3d98353b`

- HEAD de la décomp : `a3d98353b` · Statut : **corrigée dans `b68b64521`** (l'image de sauvegarde est big-endian comme en rétail ; vérifié à `08ba58524` sur Ryujinx : « The Game Data has been loaded from the Memory Card in Slot A », le menu du mode histoire montre le chapitre 9 et le meilleur temps du propriétaire). La seconde cause n'était pas l'endianness : une sauvegarde d'origine est liée au numéro de série de sa carte (le jeu compare le u64 qu'il y stocke, 0x89166863C2BA136D ici, à `CARDGetSerialNo`), donc la carte du port doit porter ce numéro : `gci_import --serial HEX16` · Preuves côté port (Ryujinx, capture du propriétaire, trace des appels CARD)
- Catégorie : données de sauvegarde lues dans l'ordre natif des octets (famille M-117/118), et disposition du tampon en LP64
- Symptôme : la vraie sauvegarde du propriétaire (un `.gci` exporté d'une carte GameCube / Dolphin : `GFZE 8P
  f_zero.dat`, 4 blocs, `32832` octets avec son entrée de `0x40`) a été mise dans l'image de carte du port
  (`tools/gci_import` ; blocs de données et champs de l'entrée vérifiés octet par octet). Le jeu affiche alors le
  dialogue « is corrupted and must be deleted » (`lbl_1_data_3906C`, `memcard.c`) avec `A ... Delete file`. La trace
  des appels CARD du port (`card: <appel> -> <résultat>`) montre que chaque appel rend 0 jusqu'à `CARDReadAsync` du
  fichier entier (`fn_1_AC704` : `unk_C` octets à l'offset 0 dans `unk_24->unk_94`), puis plus aucun appel CARD : le
  contrôle du jeu sur le tampon échoue. Une sauvegarde que le jeu du port a créée lui-même sur la même carte (4
  blocs, même nom) passe par les mêmes appels, puis `CARDDeleteAsync` -> -4 (pas de fichier) et le jeu continue
  vers l'écran titre sans le dialogue.
- Cause (pas encore lue dans le source) : le contrôle ou les chargements de champs lisent le tampon dans l'ordre
  natif (little-endian), donc seule une sauvegarde écrite par le port lui-même passe. L'exigence du propriétaire est
  que les sauvegardes restent échangeables avec les `.raw` / `.gci` de Dolphin : le fichier doit donc être lu et
  écrit dans la disposition d'origine.
- Correction proposée : trouver le contrôle qui rend ce verdict et les chargeurs qui copient des champs du tampon,
  les lire avec `FZGX_BE32_LOAD` / `FZGX_BE16_LOAD` (et les écrire de même, somme de contrôle comprise) ; garder
  `ninja` à `16 files OK`.
- Vérification : la sauvegarde d'origine (`cards/MemoryCardA.USA.raw.new`, faite du `.gci` du propriétaire) se
  charge sans le dialogue, une sauvegarde écrite par le port se relit, et une écriture suivie d'une lecture garde
  l'ordre d'octets d'origine.
### M-133 · CUSTOMIZE : le texte de confirmation de sauvegarde est inversé dans chaque groupe de 4 octets, à `6c850dd13`

- HEAD de la décomp : `6c850dd13` · Statut : **corrigé dans `b0a3ccf25`** (`FZGX_BE32_WORD` sur les mots de texte de `customize/_prolog.c`, `toolkit.c`, `operation.c`, `ghost.c`, `background.c`, `title.c` et des chaînes de debug du DOL ; pas encore relu sur la console)
- Catégorie : littéraux de texte big-endian gardés dans des `static u32[]` (famille M-117/118)
- Symptôme : le propriétaire, dans le menu CUSTOMIZE sur la console, a vu le texte de la sauvegarde écrit à
  l'envers après avoir construit une machine.
- Cause (côté décomp, prouvée par objet) : `customize/_prolog.c` dessine le dialogue de confirmation
  (« Selected parts and pilot. / Save and return to / the previous screen. OK? ») depuis un `static u32[]` initialisé
  avec des mots big-endian (`0x53656C65` = « Sele ») ; sur un hôte little-endian les octets donnent « eleS » etc.
  D'autres textes du même genre sont recherchés (bannière de carte mémoire, choix de ghost, `background.c`).
- Correctif proposé : `FZGX_BE32_WORD(...)` sur les mots de texte (identité sous MWCC) ; `ninja` à `16 files OK`.
- Vérification : le dialogue affiche « Selected parts and pilot. » sur la console / Ryujinx.

### M-134 · CUSTOMIZE : la console gèle quand on pose un emblème, `GXInitTexObj` écrit à l'adresse `0x24`, à `a3d98353b`

- HEAD de la décomp : `a3d98353b` · Statut : **corrigé dans `6c850dd13`** (pas encore essayé sur la console)
- Catégorie : déclaration contre définition d'un même objet de données (`uptr` contre `uptr[2]`) et struct lue à ses
  offsets PPC
- Symptôme : poser un emblème dans CUSTOMIZE gelait la console. `fn_1_FD3A8` (`bg_cas_c.c`) passait
  `lbl_1_data_3EFA8 + 0x20` comme `GXTexObj *` à `GXInitTexObj`, `GXInitTexObjLOD` et `fn_80073778` ; le mot valait
  4, l'objet était donc à `0x24`. `bg_cas.h` déclare le symbole comme un `uptr` scalaire alors que la définition
  hôte était `uptr[2]`.
- Correctif dans la décomp : un `static u8 fd3a8_texobj[0x20]` aligné sur 32, réservé à l'hôte, sert d'objet texture
  (le retail réutilisait la texture périmée de la dernière pièce ; `fn_1_FD844` reconstruit l'objet de chaque pièce à
  chaque image) ; `fn_1_FD324` lisait la machine à ses offsets PPC 0x390/0x3A0/0x3A4 (0x3F4/0x410/0x418 en LP64),
  maintenant par `Car *` ; `lbl_1_data_3EFA8` est un seul `uptr`. La valeur 4 n'est pas expliquée : la carte de lien
  du port place `lbl_1_data_3EFB0` (8 octets, compteur d'octets) à `0x1654c10`, juste avant `lbl_1_data_3EFA8` à
  `0x1654c18` : un indice de compteur égal à 8 écrirait dans le premier octet du pointeur (hypothèse H1 de la
  décomp, non prouvée).
- Vérification : on peut poser un emblème sur la console ; `sizeof(GXTexObj)` vaut 32 dans le port.
### M-135 · CUSTOMIZE : quitter l'écran « Apply Emblem » plante dans la libération du tas, `fn_3_12B14` parcourt par pas de 4 octets un tableau de pointeurs de 8 octets, à `6c850dd13`

- HEAD de la décomp : `6c850dd13` · Statut : **corrigé dans `5aa8e4b5d`** (`fn_3_12B14` indexe `pool->items[k]` ; `fn_3_11FF0` allouait aussi `banks[i].unk_8` à 0x200 octets pour 128 pointeurs, maintenant `0x80 * sizeof(void *)` ; l'emblème non dessiné est aussi corrigé : `FD844_Slot` avait ses deux champs d'échelle à 0x4100/0x4104 au lieu de 0x4104/0x4108 en LP64, donc la passe de texture projective 128x128 dessinait avec un frustum dégénéré ; pas encore relu sur la console)
- Catégorie : tableau de pointeurs parcouru avec un pas de 4 octets (famille `ptr_int_cast`, M-117/118)
- Symptôme (console, 2026-12-04, build de trace de `6c850dd13`) : après avoir posé un emblème dans le Garage (écran
  « Apply Emblem ») et l'avoir quitté, le jeu sauvegarde le garage (`CARDCreateAsync`, `CARDWriteAsync`,
  `CARDRenameAsync` à 0, carte démontée) puis meurt : `CRASH exception 0x101: far 0x0de7ce9fffffffc8, esr 0x92000004`,
  dans `fn_80009AA8` (`heap.c`, la libération du tas : elle lit l'en-tête du bloc à `ptr - HEADERSIZE`), appelée par
  `fn_3_12B14` (`customize/emb_paste_editor.c`, l'arrêt de l'éditeur), elle-même appelée par `fn_1_ECC`. Même famille
  que M-123 : le pointeur donné à la libération est fait de deux moitiés de pointeurs différents.
- Cause : dans la boucle `for (k = 0; k < 0xEE; k++)`, `off = k * 4` et `*(void **)((u8 *)pool->items + off)`
  parcourent le tableau de pointeurs du pool par pas de 4 octets ; le tableau est alloué à `0xF0 * sizeof(void *)`
  (`fn_3_11FF0`, `emb_paste_editor.c:2645`), donc en LP64 ses entrées font 8 octets. La boucle lit, teste et libère
  des pointeurs à cheval sur deux entrées et les efface moitié par moitié. (À vérifier aussi : `Pool` et la vue
  `banks[]` du même objet `lbl_3_bss_87000` décrivent la même disposition en LP64.)
- Correctif proposé : indexer le tableau : `pool->items[k]` (identité sous MWCC, où un pointeur fait 4 octets) ;
  `ninja` à `16 files OK`.
- Vérification : quitter « Apply Emblem » sur la console ne plante plus après la sauvegarde du garage.
- Aussi vu : sur cet écran l'emblème n'est pas dessiné sur la machine (le tampon d'aperçu de `fn_1_FD3A8`, dessiné
  avec le `fd3a8_texobj` hôte de M-134), et les traces montrent un pointeur sain dans `lbl_1_data_3EFA8`
  (`0x2976de3a00`, posé par `fn_1_FCFA4`) avec son compteur d'octets à 0 : la valeur 4 de M-134 ne s'est pas produite.
### M-136 · départ de course : `fn_1_818BC_move` construit un nom de fichier de texture avec un argument `%d` manquant (« darks_cv1918985263.tpl »), la recherche échoue et le jeu meurt sur un pointeur nul, à `5aa8e4b5d`

- HEAD de la décomp : `5aa8e4b5d` · Statut : **corrigé dans `6c553de75`** (le `%d` vaut `(u8)to`, que le retail lisait dans r6 ; 30 sites `sprintf(buf, fmt, buf, ...)` passent par une copie ; vérifié sur Ryujinx à `6c553de75` : la course démarre, le compte à rebours se dessine et la machine accélère ; pas encore sur la console)
- Catégorie : appel variadique avec moins d'arguments que de conversions, et tampon de destination qui est aussi
  une source `%s`
- Symptôme (console, 2026-12-04, build de `5aa8e4b5d`) : écran noir au départ d'une course (le moteur d'affichage
  présente des images vides, les threads du jeu dorment), puis `DVDConvertPathToEntrynum: no 'darks_cv1918985263.tpl'`
  et `CRASH exception 0x101: far 0x10, esr 0x92000005` dans `fn_1_818BC_move` (`car.c`), appelée par `fn_1_818BC`,
  `fn_1_82724`, `game_start_burner` (`game.c`), `fn_1_39420`. `1918985263` vaut `0x7261642f`, les octets de « /dar ».
- Cause : `sprintf(buf, lbl_1_data_2053C, buf)` avec `lbl_1_data_2053C = "%s_cv%d.tpl"` (`car.c:6261`, aussi
  `5939` et `6053`) : le format a deux conversions et l'appel passe un argument ; sur PPC le `%d` lisait ce que le
  registre r5 contenait (la build identique ne le charge jamais), sur l'hôte il lit n'importe quoi. Les appels
  voisins (`lbl_1_data_20530`, `buf, (u8)to - 4`) le passent. La source est le même tampon que la destination dans
  tous ces appels (`sprintf(buf, fmt, buf, ...)`, 23 sites dans `main_rel`) : la bibliothèque C peut écraser
  l'argument `%s` pendant le formatage (le cas de memcard.c du lot de M-133).
- Correctif proposé : côté hôte seulement : passer `(u8)to` en second argument aux trois sites (la valeur que
  tenait le registre retail), et formater dans un second tampon puis recopier à chaque site
  `sprintf(buf, ..., buf, ...)` ; `ninja` à `16 files OK`.
- Vérification : une course démarre sur la console (plus de ligne `no '..._cv...tpl'`, le compte à rebours se dessine).
### M-138 · course (histoire, Ryujinx) : `fn_1_158984` écrit la position du classement à l'offset retail 0xC d'un `ColiSub54`, sur la moitié haute du pointeur `model`, et `fn_1_9BBE4` plante dessus, à `757efa3df`

- HEAD de la décomp : `757efa3df` · Statut : **corrigé à `95b107f49`** (remplissage de `RankingModel` calculé avec `LAYOUT_OFFSETOF(ColiSub54, pos)`, même motif dans `DispObject` de `sel_static_disp_c.c` et `DrawRecord` de `bg_cas.c`, et `Display151054` (`fn_1_151054`, l'écran de sélection) à `af37513ec` ; vérifié sur Ryujinx à `95b107f49` : la course du mode histoire tourne 420 s sans faute ; pas encore sur la console)
- Catégorie : vue de structure écrite aux offsets retail sur un enregistrement dont les pointeurs font 8 octets sur l'hôte
- Symptôme (Ryujinx, 2026-12-05, `757efa3df`) : `Invalid memory access` à `0x700875000` (puis `0x900875000`, `0x600875000` : le mot haut change d'un run à l'autre), vers 170 s dans le run à entrées automatiques du mode histoire, juste après le chargement de la course. La pile invité finit dans `fn_1_9BBE4` (`background.c`, la boucle d'affichage des objets placés) via `fn_1_9CC6C` et `fn_1_9AD88` ; le PC que Ryujinx donne (`lbl_8006E13C`) n'est que le début du bloc JIT.
- Cause (trouvée avec le patch `m138_trace2` de la décomp) : les 317 premières passes de `fn_1_9BBE4` sur les 543 objets placés étaient propres ; à la passe 318 (l'écran de classement démarre), le mot haut du `model` (`obj + 0xC`) de 15 objets est devenu un flottant (0x41136927 = 9,2f, ...). `RankingModel` de `ranking_c.c` est une vue d'un `ColiSub54` aux offsets retail (position à 0xC, angles à 0x18) : sur l'hôte `model` occupe 0x08..0x0F et `pos` est à 0x10.
- Correction : faite dans la décomp (voir Statut). Vérification : `[tr2 badhi]` et `[tr2 changed]` restent à 0 ; le run histoire sur Ryujinx arrive à la course et continue d'afficher.
### M-139 · flammes de moteur non dessinées : `fn_1_983CC` lit les descripteurs de flammes de l'image `.fmi` comme des flottants big-endian retail, seules les positions des joints étaient inversées, à `95b107f49`

- HEAD de la décomp : `95b107f49` · Statut : **corrigé à `ccc9f1f22`** (`fzgx_fmi_swap` convertit maintenant aussi les descripteurs de flammes : octet de comptage à +3, puis 13 mots à `0x44 + 0x38 * i` ; vérifié sur Ryujinx à `ccc9f1f22` : la voiture adverse devant montre des feux arrière lumineux sur la capture de course ; pas encore vérifié sur la console, où le propriétaire a signalé les flammes absentes)
- Catégorie : données big-endian lues comme du little-endian hôte (les flottants de l'image du disque), non converties par la macro d'inversion partagée
- Symptôme (console, 2026-12-04, propriétaire) : les flammes des propulseurs des machines ne sont pas dessinées.
- Cause (décomp, asm retail) : `fn_1_983CC` (`burner.c`, appelée par `fn_1_82724` de `car.c` et par `ghost.c`) lit ses descripteurs de flammes directement dans l'image `.fmi` de 0x320 octets : un octet de comptage à +3, puis par descripteur (pas 0x38 à partir de 0x40) un octet de type et 13 flottants big-endian (position de l'émetteur, direction, taille, couleurs au repos et en boost). `FZGX_FMI_SWAP` ne convertissait que les 14 positions de joints à 0x208 : taille, direction et couleurs étaient du bruit sur l'hôte little-endian (dénormaux, NaN, valeurs énormes) et les flammes étaient éliminées ou dessinées sans taille.
- Correction proposée : faite dans la décomp (voir Statut). Vérification : les flammes s'affichent sur la console (couleur de boost en boost) ; si seules les flammes des fantômes restent cassées, l'origine de `*pa` (`ghost.c:4338`) et de `ghostCar[0]` (`ghost.c:5005`) est suspecte.
### M-140 · garage : les emblèmes ne sont dessinés que pour la première tranche, `fn_1_FCFA4` indexe `Manager.part[1]` jusqu'à `[3]` et GCC coupe la boucle après une itération, à `af37513ec`

- HEAD de la décomp : `af37513ec` · Statut : **corrigé à `84c9b081b`** (`union` Manager avec `part[4]`, même classe corrigée dans `car.c` (`unk_0[4]` pour les vues A88/CC0/D70 indexées par port), `customize/_prolog.c` `SelState.slot`, `winning.c` `StageInfo.unk_4C`, `paste_banks.h` `banks[3]` ; vérifié sur Ryujinx à `84c9b081b` : la course du mode histoire tourne toujours ; l'emblème du garage du propriétaire n'est pas encore vérifié sur la console)
- Catégorie : indice de tableau au-delà de sa borne déclarée (comportement indéfini : GCC `-O2` suppose que c'est impossible et raccourcit la boucle, sans avertissement)
- Symptôme (console, propriétaire, 2026-12-03 à 12-05) : l'emblème appliqué dans « Apply Emblem » du garage est invisible. Cause candidate, non prouvée : seule la tranche 0 des emblèmes était dessinée.
- Cause (décomp) : `fn_1_FCFA4` de `bg_cas_c.c` parcourait `Manager.part[1]` avec un indice allant jusqu'à 3.
- Côté port : les objets du jeu sont maintenant compilés avec `-fno-aggressive-loop-optimizations` (`src/tools/compile_game.py`), ce qui garde ces boucles entières pour le reste du code aussi ; cela masque la classe, cela ne la corrige pas.
- Vérification : appliquer un emblème dans une tranche >= 1 (`STATE->unk_15 >= 1`) sur la console.

### M-141 · course : Y (boost) change aussi la vue et X (attaque latérale) aussi, la croix directionnelle ne le fait plus : un champ de bits lu dans le mauvais ordre, à `af37513ec`

- HEAD de la décomp : `af37513ec` · Statut : **corrigé à `84c9b081b`** (`fn_1_ABAC` de `camera_b.c` et `sound.c` lisent l'octet par décalages sur l'hôte : `increase` 0x02, `decrease` 0x01, frein aérien 0x08 comme MWCC les alloue ; idem dans `sound_regional.c` ; pas encore vérifié sur la console)
- Catégorie : ordre des champs de bits (MWCC alloue depuis le bit de poids fort, GCC little-endian depuis celui de poids faible)
- Symptôme (console, propriétaire, 2026-12-05) : le boost est sur Y, qui change aussi la vue avec X ; la vue devrait être sur le stick droit ; le son du frein aérien venait avec L+R au lieu de B.
- Cause (décomp) : `ABACByteFlags { u8 pad:6; u8 increase:1; u8 decrease:1; }` posé sur l'octet « nouvellement pressé » du record de contrôle : sur l'hôte `increase` valait 0x40 (boost, Y) et `decrease` 0x80 (attaque latérale, X) ; le retail utilise 0x02 et 0x01 (Adjust View, la paire de la croix). Idem pour `b4` de `BssA88`/`BssCC0` (0x08 en retail, 0x10 sur l'hôte : L+R).
- Côté port : rien à changer, le mapping 1:1 de la manette était bon. La vue sur le stick droit est une option du jeu (Options > Controller > Adjust View, `C Stick haut/bas`), ou `lbl_1_bss_AA0[port][0].button[3] = 0x0080` après le chargement du profil.
- Vérification : sur la console, la croix haut/bas change la vue, Y ne fait que le boost, X que l'attaque latérale.

### M-142 · course : `LineEntry` de `get_line.c` est une vue de `CarProgress` aux offsets retail, donc `lbl_1_bss_86EC0` (position sur la piste, lignes) était faux, à `af37513ec`

- HEAD de la décomp : `af37513ec` · Statut : **corrigé à `84c9b081b`** (`LAYOUT_OFFSETOF` ; même version : `fn_1_FDC00` de `bg_cas_c_regional.c` à pointeurs de 8 octets, `FontViewport` de `font_b_regional.c` à 24 octets, `fn_1_4B040` / `fn_1_4B068` de `font_regional.c` renvoient `f32`)
- Catégorie : vue de structure aux offsets retail sur un enregistrement à pointeurs de 8 octets (la classe de M-138)
- Cause (décomp) : `unk_100` et `rel_xpos` étaient lus à `unk_F8` et `unk_100` sur l'hôte parce que `unk_90` / `unk_94` sont des pointeurs de 8 octets.
- Vérification : le tampon de position sur la piste est juste en course (classement, lignes).
### M-143 · ordre des champs de bits, 7 sites de plus : état enregistrement/pause des replays, vues des boutons de la manette des menus du titre et de la carte mémoire, moitiés du garage, mode de fichier MSL, à `84c9b081b`

- HEAD de la décomp : `84c9b081b` · Statut : **corrigé à `3281670bc`** (le texte MWCC est inchangé ; sur l'hôte les champs sont déclarés dans l'ordre inverse ou lus par décalages ; vérifié sur Ryujinx à `3281670bc` : la course du mode histoire tourne 330 s ; pas encore vérifié sur la console)
- Catégorie : ordre des champs de bits (MWCC alloue depuis le bit de poids fort, GCC little-endian depuis celui de poids faible), la classe de M-141
- Sites (audit de la classe entière par la décomp) : `ReplayFlags_F326C` de `replay.c` (`replay_is_recording` / `replay_is_paused` lisaient 0x80 / 0x20 / 0x10 au lieu de 0x01 / 0x04 / 0x08 : l'état d'enregistrement et de pause des replays était faux, ce qui touche les replays, le ghost et l'écran de classement) ; `fn_8_D034_Bits` de `operation_b.c` et `B40InputBits` de `memcard.c` (vues de l'u16 des boutons de la manette, lues par `.value >> n` dans le mauvais ordre : les menus du titre et de la carte mémoire réagissaient à d'autres boutons) ; `InputBits` de `memcard.c` (quartets échangés, aucun lecteur aujourd'hui) ; moitiés de `toolkit_b.c` (`.low` lisait la moitié haute du s32 : garage / customize) ; `SIComm_s` de `SIBios.c` (l'image de COMCSR écrite dans `__SIRegs[13]`) ; `setvbuf` de `buffer_io.c` et `fn_8008D92C` de `UDP_Stubs.c` (le mot de mode de fichier MSL).
- Côté port : `SIBios.c` n'est pas dans l'archive du jeu (le `pad.c` du port définit `SITransfer`, donc `__SITransfer` ne s'exécute jamais sur l'hôte) ; `mmu.c` est remplacé par `os_mmu.c`.
- Vérification (console) : la croix, Y et X et le frein aérien (M-141), puis l'écran de replay (enregistrement et pause), les menus du titre et de la carte mémoire (navigation aux boutons) et le garage.
### M-144 · course sur st38 (console) : `fn_1_DE9C4` passe `arg0->unk_16C` à `lbl_8006D7DC` et l'emplacement contient un flottant (`0x4591fc90`), accès mémoire invalide à `65a1dc000`

- HEAD de la décomp : `65a1dc000` · Statut : **probablement corrigé à `c0e413359`** (`fn_1_DFBBC` écrivait `hit_vel` sur les cases pointeur de 8 octets `unk_168` / `unk_16C` des objets de type 2, `hit_vel` passe à +0x188 sur l'hôte. Run console au port `3a9677d` (2026-12-08) : st38 est la mission 2 de l'histoire, la course a duré 139 s à 60 images/s (le plantage ci-dessus venait 42 s après le chargement) avec 30 événements manette et s'est terminée par un abandon, sans faute. Le propriétaire n'a pas noté si la machine a touché les objets de type 2 : il reste ouvert pour un essai de plus ; le `83efa46a5` de la décomp ajoute des contrôles de disposition sur `phys.c` pour lui, sans changement de comportement)
- Catégorie : vue de structure aux offsets retail sur un objet dont les emplacements de pointeurs font 8 octets sur l'hôte (la classe de M-138 / M-142), ou objet que `fn_1_E2DCC` n'a pas rempli
- Symptôme (console, 2026-12-08, build du port `85953e2`) : 42 s après le chargement de `st38`, en course, `esr 0x92000006` (faute de traduction, lecture) avec `far 0x4591fc90`, soit le flottant 4671,57 lu comme un pointeur. C'est `x0` à la première instruction de `lbl_8006D7DC` (`ldp s29, s31, [x0]` : le `Vec3 *` de `mathutil.c:2241`). Chaîne du journal, résolue sur l'ELF de ce build : `fn_1_E49D4` (`phys.c:2437`) -> `fn_1_E3C38` (`phys.c:2289`, le `fn_1_DE9C4(obj)` de la ligne 2252, pris quand `obj->unk_138 & 0x1000000000ULL`) -> `fn_1_DE9C4` (`bg_for.c:1279`, `lbl_8006D7DC(arg0->unk_16C)`). Le passage précédent sur console (`a0e8956`, même circuit, 90 s) n'a pas planté : cela dépend de ce que le circuit met en jeu.
- Lecture du source : le seul écrivain de `unk_160`..`unk_16C` que j'ai trouvé est `fn_1_E2DCC` (`phys.c:1475-1478`, `obj->unk_16C = &story->unk_2C`, les objets de type 2 construits depuis la liste `Record38` du circuit). L'objet qui a planté a un flottant dans cet emplacement : soit ce n'est pas un de ces objets, soit ses emplacements ne sont pas où `fn_1_DE9C4` les lit. Pistes : (1) le bit `0x1000000000` (bit 36 de `unk_138`, bit 4 de sa moitié haute) est posé par du code passant par une vue 32 bits sur un objet de type 0/1, qui ne reçoit jamais les emplacements ; aucun `|= 0x1000000000ULL` n'existe dans `src/rel/main_rel`, donc le poseur est une vue des moitiés de `unk_138` ; (2) `Record38` (`phys.c:1372-1382`) porte `ColiAnim *unk_10` entre des champs de 4 octets : si un enregistrement est lu directement dans le fichier du circuit, ses `unk_14`..`unk_2C` sont 4 octets plus loin que dans le fichier et le pas n'est pas 0x38 (`CHECK_SIZE_FIXED` ne couvre que `E3C38Obj` et `E5CC4Obj`) ; (3) `E3C38Obj` (`pad_15C[0x24]` sur les emplacements, puis `PHYS_HIT_CAR_SLOT`), `fn_1_E2DCC_PhysObj` et `fn_1_DE9C4_Arg0` donnent trois vues différentes des quatre emplacements.
- Correction demandée : vérifier (2) et (3) avec `LAYOUT_OFFSETOF` / `CHECK_SIZE_FIXED` sur `Record38`, `fn_1_E2DCC_PhysObj` et `fn_1_DE9C4_Arg0` ; trouver qui pose le bit de (1). Le port peut lancer un patch de trace sur Ryujinx (indice de l'objet, `unk_138`, les quatre emplacements à l'appel) sur accord du propriétaire.
- Vérification : une course sur `st38` de plusieurs minutes sans la faute ; `ninja` -> `16 files OK`.
### M-145 · mission 4 de l'histoire (st40) : écran noir après la préparation de la course, les tâches de course sont en pause et les tâches `Scenario_Main` / `Scenario_Disp` de l'histoire n'existent jamais, à `65a1dc000`

- HEAD de la décomp : `65a1dc000` · Statut : **corrigé à `c0e413359`** (les trois fichiers livecam, big-endian, étaient lus nativement et le jeu attendait en phase 0x27 `course_view` que `lbl_1_bss_26C28` atteigne 0 ; `livecam_swap.h` les échange. Vérifié sur la console au port `3a9677d` (2026-12-08) : la mission 4 joue son film d'intro, puis la course à environ 60 images/s avec 700 à 1 150 draws par image, `lbl_1_bss_26C28` décompte jusqu'à 1 et la mission finit dans le menu histoire (sous-mode 135) ; le propriétaire : « ça fonctionne »)
- Catégorie : scénario de l'histoire / séquence de départ de course, probablement un effet de largeur de pointeur ou d'ordre d'appel dans `story_mode.c`
- Symptôme (console, port `ea44494`, aucune option debug) : mode Histoire, mission 4 : le film d'intro `story04A.sfd` passe (son et sous-titres, pas d'image : M-131), `st40` se charge, les 30 machines sont créées (`wboar_e.arc.lz` 30 fois), puis l'écran reste noir aussi longtemps que le propriétaire attend (testé de 35 s à 2 min) : `0 draws` et aucun son, le thread de jeu vivant à 60 retraces par seconde. La même sauvegarde, d'autres missions et les courses `st29` / `st38` tournent.
- État lu avec GDB à l'écran noir : `game_mode_state` = mode 9 (`MD_STORY`), sous-mode 140 (`SMD_STORY_RACE`) ; les crochets du module de l'histoire sont liés (`lbl_1_bss_7168C`..`71688` = `fn_7_244`, `fn_7_25C`, `fn_7_388`, `fn_7_1544`, `fn_7_15B8`). `fn_7_1544` appelle `fn_1_3F038` à chaque image : `lbl_1_bss_3C11` = 0 (l'init de course `fn_1_36330` s'est exécutée et a rendu la main, 110 tâches enregistrées : 30 `CarCalc`, 29 `EnemyControlMain`, `DrawOrdSys`, `Effect*`, `StageCalc/Disp`, `CameraExec/Disp`, `movie_mpeg_play_main/disp`, ...), `lbl_1_bss_26C58` = 0, `lbl_1_bss_3C30` = 0x100110 (bit 2 à 0, donc `fn_1_37AA8` tourne à chaque image). `fn_1_37AA8` sélectionne trois gestionnaires de tâches par image (`fn_1_435C`) et lance `fn_1_407C` sur chacun, puis `fn_7_25C` lance les deux pools de l'histoire : le système de tâches lui-même fonctionne.
- Ce que contiennent les gestionnaires à l'écran noir : le gestionnaire de logique a son masque de pause à `0x2c3` (créneaux 0, 1, 6, 7 et 9 en pause, le 7 étant `CarCalc`), le gestionnaire d'affichage a les bits 17 et 28 en pause, et les deux pools de l'histoire (`lbl_7_bss_18`, `lbl_7_bss_1C`) ne contiennent **aucune** tâche `Scenario_Main` / `Scenario_Disp` (`fn_7_21C8`, `story_mode.c:5066`, qui les enregistre) et seulement `LightMain`. Les voitures restent donc en pause et rien ne les relance.
- Piste : qui crée la tâche de scénario ? `fn_7_21C8` est le crochet `unk_AC` posé à `story_mode.c:5044` ; pour la mission 4, `lbl_7_bss_14->triggers[2]` / `[3]` y sont lus. Soit ce crochet n'est jamais appelé après la préparation de la course (un drapeau ou une table de mission lue avec des pas de 4 octets), soit la tâche est créée puis retirée aussitôt. Merci de trouver ce qui appelle `task->unk_AC` et ce qui relance la course (les bits de pause 0, 1, 6, 7, 9 du gestionnaire de logique).
- Vérification : la mission 4 affiche la course et le compte à rebours ; la ligne `ax:` du journal montre la musique ; `ninja` -> `16 files OK`.
### M-146 · le chemin de reset logiciel `fn_1_D3474` écrit à l'adresse GameCube brute `0x80700000` (`RESET_AREA`) : data abort dans `memset` sur Ryujinx à `d4d8ded7b`

- HEAD de la décomp : `d4d8ded7b` · Statut : **corrigée à `c0e413359`** (`RESET_AREA` est un tampon privé de 32 octets hors MWCC ; vérifié à `c0e413359` sur Ryujinx : le `GP WAIT Timeout` de l'image 374 finit maintenant par la sortie `OSResetSystem` du port, `game: left main (0)` et `Shutdown complete`, au lieu du data abort). Ce qui fait réinitialiser le jeu après un arrêt du rendu reste son comportement propre
- Catégorie : une adresse matérielle littérale utilisée comme pointeur (sans `FZGX_MMU_ADDR`)
- Symptôme (Ryujinx, build heapcheck de `d4d8ded7b` trois fois et build de remise `a464e9c`, décomp `65a1dc000`, une fois : la même faute 22 s après le départ, image 374) : `Invalid memory access at virtual address 0x0000000080700000` dans `memset`, appelé par `fn_1_D3474` (`src/rel/main_rel/reset.c:123`), lui-même appelé par le `case 0x1000` du switch d'état du jeu (`game.c:4804`). La ligne est `memset(RESET_AREA, 0, 0x20)` avec `#define RESET_AREA ((u8 *)((u32)0x8070 << 16))`, la zone de 32 octets du code de reset que le jeu retail remplit juste avant `OSResetSystem` ; `OSSetSaveRegion(RESET_AREA, RESET_AREA + 0x20)` juste au-dessus prend la même adresse (celui du port ne fait que l'enregistrer), et le `memcpy` en dessous y écrit aussi. Sur le port, `0x80700000` n'est pas mappée.
- Ce qui précède : 1,5 s plus tôt le jeu a affiché `GP WAIT Timeout... (sending object 0/3)`, après une fenêtre `gx_dk: perf` de 28 images avec un enregistrement allant jusqu'à 332 ms et un intervalle maximal de 1 553 ms (image 374). Le `case 0x1000` est choisi par `fn_1_2C908` (`game.c:1603`, état 42, pris quand `fn_1_4C10()` renvoie 0). Le timeout est le déclencheur, confirmé sur la console (2026-12-08, port `cb0aac9`) : le thread de rendu a été retenu plus d'une seconde par une écriture synchrone de capture de 1,7 Mo, le log montre `GP WAIT Timeout... (sending object 0/3)` puis, 10 ms plus tard, `CRASH ... far 0x80700000` dans `memset` avec `x0 = 0x80700000`, `x2 = 0x20`. Tout arrêt du rendu au-delà de l'attente GP d'une seconde du jeu finit donc dans ce chemin (une image lourde sous Ryujinx l'a fait aussi) ; tant que la zone n'est pas atteinte par la macro d'adresse du port, une image en retard tue l'application au lieu d'être supportée.
- Correction proposée : garder les octets retail, mais atteindre la zone par la macro d'adresse du port (`FZGX_MMU_ADDR(0x80700000)`, ou le décalage d'arène de cette adresse), ou sauter les trois accès dans un build portable ; `OSResetSystem` est celui du port (il quitte vers le lanceur), aucun reset réel n'est donc nécessaire derrière.
- Vérification : le même run Ryujinx atteint `game: OSResetSystem(...)` (loggé par le port) au lieu du data abort ; `ninja` -> `16 files OK`.
### M-147 · mission 4 de l'histoire (st40), second montage du circuit : data abort dans `fn_1_1384C` (`stcoli.c`) à `far 0x200000000`, appelée par `fn_1_7ACDC`, à `d4d8ded7b`

- HEAD de la décomp : `d4d8ded7b` · Statut : **corrigée à `c0e413359`** (`LoadArgs.d` est un `uptr` ; vérifié sur la console au port `3a9677d` (2026-12-08) : la mission 4 passe son second montage et tourne)
- Catégorie : une case de liste de modèles lue comme un pointeur en LP64 (deux cases de 4 octets lues comme un pointeur de 8), dans le parcours des `Fn1_1384C_List **`
- Symptôme (console, 2026-12-08, port `d5fc6e2` avec traces jetables sur `d4d8ded7b`) : mission 4 de l'histoire, le film d'intro joue (20 s), `st40.tpl.lz` / `st40.gma.lz` et `livecam_stage_40.bin` se chargent à 3707 s, et 4 s plus tard le module story est relié de nouveau (`OSLinkFixed: module 7 (story): variables back to their initial values`), `livecam_40.bin` / `livecam_ball_40.bin` sont cherchés une seconde fois (comme à `65a1dc000`, 4,5 s après le premier passage, dans les runs de `b46a585`, qui continuaient sans faute) et le processus prend `esr 0x92000006` (faute de traduction, lecture), `far 0x200000000`, `x0 0x200000000`, dans `fn_1_1384C` (`fn_1_1384C_find` en ligne, `stcoli.c:107`). Chaîne de retour : `fn_1_7ACDC` (`screen_effect_b.c:2171`, `fn_1_1384C(&args)`) ← `fn_1_30054` ← `fn_1_36330` ← `fn_1_3F038` ← `fn_7_1544` (le hook de course de l'histoire).
- Lecture du source : la boucle parcourt `args.a`, `args.b`, `args.c` comme des `Fn1_1384C_List *` et lit `tab[0]->unk_0` (un pointeur vers une liste de modèles) au décalage 0. `0x200000000` est deux mots de 4 octets voisins, `0` puis `2`, lus comme un pointeur : la forme d'une case de table de 4 octets (`args.b = &lbl_1_bss_38460[2]`, un objet de 0x38 octets en retail, est le candidat ; `args.a = &lbl_1_bss_6D774` tient le pointeur de carte écrit par `fn_1_D3768`) lue à la largeur LP64. Laquelle des trois n'a pas été vérifié. r690 a déplacé les voisines de cette fonction (`6D600`/`6D78C` découpés aux objets retail, `lbl_1_bss_6D778` devenu pointeur, `texture_size` / `map_size` à `6D798` / `6D79C`).
- Cause trouvée (trace console, 2026-12-08, port `429f535`) : les trois arguments sont valides (`arg0` -> la liste de cartes `lbl_1_bss_6D774`, `arg1` -> `lbl_1_bss_38460[2]`, `arg2` -> `lbl_1_bss_384B4`) et la faute vient après, quand la boucle dépasse ces trois entrées. `LoadArgs` (`screen_effect_b.c:123` et `:2035`) est `{ sptr a; uptr b; uptr c; u32 d; }` et `fn_1_7ACDC` le remplit de `{0, 0, 0, 0}` comme terminateur, mais `fn_1_1384C` le parcourt comme un tableau de cases de 8 octets `Fn1_1384C_List *` (`for (tab = list; tab[0] != 0; tab++)`) : la quatrième case est le `d` de 4 octets plus 4 octets de remplissage de la structure, que `= {0,0,0,0}` n'initialise pas (le désassemblage montre `tab[0]` lu par `ldr x0, [x25]`). Le remplissage contient ce que la pile avait : `0x2` et `0x4` dans les deux plantages ci-dessus (`far 0x200000000` / `0x400000000`), 0 par chance à `65a1dc000`, d'où l'exposition par la disposition de frame différente de r690.
- Correction demandée : `uptr d;` dans les deux définitions de `LoadArgs` (4 octets sous MWCC, donc les octets MWCC ne changent pas ; 8 en LP64, plus de remplissage, terminateur entier). Le port l'a essayé dans un arbre jetable (non poussé) : voir la ligne de vérification.
- Vérification : la mission 4 passe le second montage sur la console (le log continue par des lignes `dvd: open` après `livecam_ball_40.bin`) ; `ninja` -> `16 files OK`.
### M-148 · missions de l'histoire : le compteur de distance avant l'arrivée lit `CarProgress` aux décalages retail 0xF8 / 0xFC, qui sont 0x100 / 0x104 en LP64, à `c0e413359`

- HEAD de la décomp : `c0e413359` · Statut : **corrigée en `f28e55404`** (r710 : `HudSource.unk_8` est un `CarProgress *` et `unk_C` un `Obj3C30 *`, lus par membre et épinglés par `CHECK_OFFSET` ; compile à `763f0b294`, le run Ryujinx va au même point qu'avant ; **pas essayée sur la console** : le compteur d'une mission de l'histoire est la vérification)
- Catégorie : vue de structure aux décalages retail sur un enregistrement à pointeurs de 8 octets (la classe de M-138 / M-142)
- Symptôme (console, port `3a9677d`) : dans une mission de l'histoire, le compteur de la distance restant avant l'arrivée reste à 0 alors que la course se déroule normalement.
- Cause : `fn_1_CDC8C` (`enemy_ctrl_b.c:3039-3042`, le bloc gardé par le bit 12 de `lbl_1_data_3D544[fn_1_5910()]`, qui dessine les sprites 0xBA13 / 0xBA08 et les chiffres de 0xBA04) calcule `v = *(f32 *)(HudSource.unk_8 + 0xFC) * HudSource.unk_C[4] - *(f32 *)(HudSource.unk_8 + 0xF8)` : la longueur du tour fois le nombre de tours, moins la progression totale. `HudSource.unk_8` est le `CarProgress` du joueur (case 2 de `lbl_1_bss_84`, remplie par l'action 17 du script d'histoire, `story_mode_b.c:1122-1129`, depuis `ActionCar.field49c`), et `CarProgress` a deux pointeurs (`unk_90`, `unk_94`) : sur l'hôte `unk_F8` est à 0x100, `unk_FC` à 0x104 et `unk_E8[4]` à 0xF0 (`sizeof` 520), donc les décalages bruts 0xF8 et 0xFC lisent `unk_E8[2]` et `unk_E8[3]`, qui ne contiennent rien de la progression, et `v` vaut 0 ou du bruit. `unk_C[4]` (le nombre de tours, octet 4 de la tâche de jeu `Obj3C30`) est avant tout pointeur et est juste. `unk_FC` est écrit à `car.c:8052` et `unk_F8` à `car.c:8204`, tous deux par membre.
- Correction proposée : typer `HudSource.unk_8` en `CarProgress *` et `unk_C` en `Obj3C30 *`, et lire `->unk_FC`, `->unk_F8` et `->unk_4` par membre (un contrôle `LAYOUT_OFFSETOF` sous MWCC garde 0xF8 / 0xFC / 4 retail) ; le même fichier le fait déjà à `enemy_ctrl_b.c:2504`. Les autres blocs `HudSource` de la fonction lisent le minuteur et le flottant par `unk_0` / `unk_4`, qui sont justes.
- Vérification : dans une mission de l'histoire dont le script pose le drapeau (`story_mode.c:588-590`, `1641-1642`) le compteur décompte de la longueur du circuit jusqu'à 0 à l'arrivée ; `ninja` -> `16 files OK`.
### M-149 · chargement d'une course (console) : `fn_1_7F518` indexe la table de noms `lbl_1_data_1F4FC` (41 entrées) avec le type de voiture 50 et `strcpy` lit les 8 octets `"fats"` comme un pointeur, data abort dans `strcpy`, à `08f383034`

- HEAD de la décomp : `5d8b6a715` · Statut : **corrigé dans `5d8b6a715`** (réponse du 2026-12-09 : un assistant réservé à l'hôte `fzgx_car_name(s32)` renvoie `""` pour un type de voiture hors de 0..40, appelé par `fn_1_7F518` et `fn_1_7F58C` sous `#ifndef __MWERKS__` ; octets MWCC inchangés. Selon la décomp, les types 41 et plus sont des machines personnalisées : `game.c:8279` garde le même préchargement par `car <= 40`, `fn_1_34E08` n'a pas cette garde pour le slot du joueur. Un NRO de test du port avec le même correctif de `car.c`, construit dans un arbre jetable, a fait une course sur la console sans le crash ; les builds officiels `04b2d1e` et `aa99710` ont ensuite chargé la même machine personnalisée sur la console sans le crash : confirmé)
- Catégorie : indice hors bornes sans effet sur la disposition retail (comportement indéfini), révélé par la disposition hôte des données voisines
- Symptôme (console, 2026-12-09, port `5961f97`, un run) : après le choix du circuit (`/stage/selst31.*`) et les deux `dvd: open /bmp_e/bmp_gra.tpl.lz`, en mode 1 sous-mode 16, `CRASH exception 0x101: far 0x73746160 ... esr 0x92000006` (faute de traduction, lecture). `x1` vaut `0x0000000073746166`, les octets ASCII `fats\0\0\0\0`. Chaîne résolue contre l'ELF de ce build : `strcpy` <- `fn_1_7F518` (`car.c:2080`) <- `fn_1_34E08` (`game.c:4996`, première itération, `i == 0` : `sprintf(path, "%s_p.arc.lz", fn_1_7F518(lbl_1_bss_26B5C[i], name, 0))`) <- `fn_1_ECC`. Les fichiers `vehicle_parts/parts_bdy20_02`, `parts_cpt25_02` et `parts_bst09_02` avaient été ouverts 7 s plus tôt : la machine du propriétaire était probablement une machine personnalisée (non prouvé : le log ne la nomme pas).
- Cause : `fn_1_34E08` pose `lbl_1_bss_26B5C[0] = count`, où `count` est `lbl_1_bss_8B3A0.unk_C[0].unk_2` (`game.c:4981`) ; au-dessus de 40, `count` devient 50 si `race->unk_0 & 0x40000000` (`game.c:4982-4986`). `fn_1_7F518` lit alors `((uptr *)lbl_1_data_1F4FC)[50]`, alors que la table a 41 entrées (`car.c:1330`). Sur l'hôte, l'entrée 50 (décalage 400) est exactement l'objet suivant en mémoire, `lbl_1_data_1F4AC[8] = "fats"` (`nm` de l'ELF : table à `0x4f1870`, `lbl_1_data_1F4AC` à `0x4f1a00`), donc `x1` vaut ces 8 octets. Sur la disposition retail, l'entrée 50 (décalage 200 d'entrées de 4 octets) est l'entrée 9 de la table suivante `lbl_1_data_1F5A0` (`car.c:1331`, les pointeurs de fonction par type) : une adresse de code, que `strcpy` lit comme un nom quelconque sans danger, l'archive de ce nom est introuvable, et l'exécution continue. Le port ne voit pas ce que le jeu veut faire pour une telle machine ; l'indice est du côté de la décomp.
- Correctif à demander : garder l'indice sur la branche hôte (un `car_type` hors de 0..40 donne un nom vide, ou `fn_1_34E08` saute le préchargement pour ce type), sous `#ifdef` pour que les octets MWCC ne changent pas ; décider ce que le jeu retail voulait précharger pour une machine au-dessus de 40. `fn_1_7F49C` (`car.c:2095`) et les lecteurs de `car.c:2405` à `2578` indexent la même table par `id` : aucun n'a été vu hors bornes dans ce run.
- Vérification : une course avec la même machine atteint la première image de la course sur la console (le log continue sur des lignes `vehicle/` ou sur le `dvd: open` suivant) ; `ninja` -> `16 files OK`.
### M-150 · course (console) : `fn_1_A2E5C` lit `data->unk_6C0` par un `Car::unk_3A0` nul pour une machine personnalisée, data abort à `far 0x6c0`, à `5d8b6a715`

- HEAD de la décomp : `6412a170a` · Statut : **corrigé dans `3dd44ca44` ; une seconde vue fantôme de la même classe (M-150b : `fn_1_A2E5C_SoundData` contient `CarPart unk_0[2]` à la place de `u8 unk_0[0x6C0]`) corrigée dans `83efa46a5`** (réponse du 2026-12-09, lecture (b) : sur l'hôte `offsetof(Car, unk_3A0)` vaut 0x410, pas 0x3A0 (`sizeof(Car)` 0x510), et `sound.c` / `sound_regional.c` le lisent par une vue privée `SoundObject { u8 unk_0[0x3A0]; void *unk_3A0; }` ; la branche hôte utilise maintenant `typedef Car SoundObject;` et garde `fn_1_14E9E4` et le son par `if (data != NULL)`, la branche `__MWERKS__` inchangée ; gate passée, 16 files OK sur GFZE01 et GFZP01 ; tiré à la ronde r740 (probe, abi-check et link inchangés). Confirmé sur la console : le log de `aa99710` montre deux courses (74 s et 56 s) avec la même machine personnalisée sans crash, là où `04b2d1e` avait planté deux fois ; ce que le retail joue pour une machine personnalisée dont le pointeur reste NULL n'est pas connu. Le côté décomp liste 35 autres vues « fantômes » à préfixe avec un membre pointeur (classe 48 de son `PORTABLE_BUG_CLASSES.md`), non triées)
- Catégorie : lecture par pointeur nul sur un chemin que seules les machines personnalisées atteignent (la même machine que M-149) ; ce que fait le retail à cet endroit n'est pas connu
- Symptôme (console, 2026-12-09, port `04b2d1e` lié à 15:35Z, 4:3 stretch, échelle EFB 2, `sync_decode` activé, masque debug 0x1008 ; un deuxième run à 17:12 avec le thread de décodage actif a planté au même `pc` et `far 0x6c0`) : environ 12 s après le début d'une course (mode 2 sous-mode 36, 26 à 34 fps stables, 1 400 draws), 0,7 s après le passage de la manette de `0x1` à `0x9`, `CRASH exception 0x101: far 0x6c0 ... esr 0x92000006` (faute de traduction, lecture), `x0` = 0, `pc` et `lr` tous deux dans `fn_1_A2E5C` (`sound.c`, branche `#else`). Chaîne résolue contre l'ELF de ce build (`nx/fzerogx_game.elf` de la même heure de link) : `fn_1_A2E5C` <- `fn_1_68284` (`effect_car.c`, les appels de `effect_car.c:592` et `:596`, `fn_1_A2E5C(id, 1)` / `(id, 0)`) <- `fn_1_58694` <- `fn_1_407C` <- `fn_1_37AA8` <- `fn_1_ECC`. La course avait chargé la même machine personnalisée que pour M-149 (`vehicle_parts/parts_bdy20*`, `parts_cpt25*`, `parts_bst09*` et leurs fichiers `_emb`, puis `/bmp_e/bmp_rac.tpl.lz`).
- Cause : dans la branche `fn_1_86690(arg0) > 0x28` (un type de machine au-dessus de 40, donc personnalisée), `data = (fn_1_A2E5C_SoundData *)fn_1_86854(fn_1_86690(arg0))->unk_3A0` est NULL et `fn_1_14E9E4(data->unk_6C0, local)` lit le `s16` au décalage 0x6C0 : `far 0x6c0` est exactement ce décalage depuis une base nulle. `fn_1_86854` a renvoyé un enregistrement (un retour NULL aurait fauté à 0x3A0), donc la `Car` a été trouvée et son `unk_3A0` (`CarPart *`) valait 0. Deux lectures que seul le côté décomp peut départager : (a) le pointeur n'est jamais posé pour une machine personnalisée, et le retail lit la mémoire basse à cet endroit ou n'y arrive jamais ; (b) le pointeur est posé en retail et la disposition hôte de `Car` le place ailleurs (élargissement LP64 d'un membre antérieur). Le port ne peut pas trancher.
- Correctif à demander : vérifier `offsetof(Car, unk_3A0)` sur l'hôte contre le 0x3A0 retail (un static assert), et garder la lecture sous `#ifndef __MWERKS__` (ne pas jouer le son quand `data` est NULL), pour que les octets MWCC ne changent pas ; décider ce que le retail joue pour une machine personnalisée à cet endroit.
- Vérification : une course avec la même machine personnalisée passe le premier effet de contact ou d'accélération sur la console (le log continue après le changement de manette sans `CRASH`) ; `ninja` -> `16 files OK`.
### M-152 · shop du garage (console) : `fn_1_15BB34` range un pointeur dans l'objet de 8 octets `lbl_1_bss_8FD60`, et les deux champs `u16` à +4 et +6 en écrasent la moitié haute, data abort dans `fn_1_15BBC4` à `far 0xfffff93bcf70`, à `3dd44ca44`

- HEAD de la décomp : `6412a170a` · Statut : **corrigé dans `83efa46a5`** (réponse du 2026-12-09 : les deux `u16` du curseur deviennent deux objets réservés à l'hôte, `bg_win_cursor_pos` et `bg_win_cursor_hold`, et un contrôle à la compilation vérifie que `lbl_1_bss_8FD60` contient un pointeur ; octets MWCC inchangés ; repris dans `6412a170a` ; pas encore exécuté sur la console)
- Catégorie : un emplacement de pointeur de 4 octets du retail qui partage son objet avec deux champs `u16`, élargi en LP64 (le pointeur déborde sur ses voisins)
- Symptôme (console, 2026-12-09, port `a0ca2a3` lié à 17:46Z, 4:3 étiré, échelle EFB 2, thread de décodage actif, 709 s) : dans la vue du shop du garage, juste après les deux `dvd: open /bmp_e/bmp_shop.tpl.lz`, `CRASH exception 0x101: far 0xfffff93bcf70 ... esr 0x92000004` (faute de traduction, lecture), `x0` = `0x0000fffff93bcf70`. Chaîne résolue contre l'ELF de ce build : `fn_1_15BBC4` (`bg_win.c`, la lecture du nombre d'éléments juste après sa boucle : `fn_1_15BE38` inlinée) <- `fn_3_6270` (module customize) <- `fn_1_ECC`.
- Cause : `lbl_1_bss_8FD60` est un `u32[2]` (`bg_win.c:76`) : le retail y garde un pointeur de 4 octets, puis un `u16` à +4 et un `u16` à +6. `fn_1_15BB34` (`bg_win.c:421-423`) range `(uptr)value`, 8 octets sur l'hôte, à +0, puis écrit `0xFFFF` à +4 et 0 à +6 (ses `unk_484` et `unk_486`), ce qui écrase les 32 bits hauts du pointeur : un pointeur de tas hôte de la forme `0x1_f93bcf70` devient `0x0000ffff_f93bcf70`, exactement `x0`. `fn_1_15BE38` lit ensuite `(*(ItemList **)&lbl_1_bss_8FD60)->count` à travers lui.
- Correctif à demander : sur l'hôte, donner à l'objet une disposition dont l'emplacement du pointeur fait 8 octets et mettre les deux `u16` derrière (+8 et +10), dans `fn_1_15BB34`, `fn_1_15BBC4` et chaque lecteur, sous `#ifndef __MWERKS__` (l'objet passe de 8 à 12 octets là-bas) ; MWCC inchangé. Même classe que M-148 (des décalages qui s'élargissent avec un pointeur) : un balayage des autres stockages `uptr` dans des objets `u32[N]` dont les champs suivants sont plus étroits vaut le coup.
- Vérification : ouvrir la vue du shop du garage sur la console ne plante plus ; `ninja` -> `16 files OK`.
### M-153 · écran Machine Settings en Practice (console) : la grille des machines de la sélection reste dessinée et le grand modèle de la machine manque, là où le Grand Prix montre le modèle seul, à `3dd44ca44`

- HEAD de la décomp : `3dd44ca44` · Statut : **corrigé côté port, confirmé sur la console** (trouvé le 2026-12-09 ; la cause n'est pas dans la décomp : le port associait une image de copie par l'adresse seule ; run du propriétaire du build diag v9, 2026-12-10, log `console_dec10_j.log`, « c'est bon maintenant » ; Time Attack non relancé ; aucun changement de décomp nécessaire ; la faute GPU intermittente de Machine Settings du Grand Prix, notée plus bas, reste ouverte)
- Catégorie : le même écran du module `sel` dessiné différemment selon le mode ; le retail l'affiche comme en Grand Prix dans les deux modes (propriétaire : « il devrait être comme celui du GP en Practice »), donc un défaut réservé à l'hôte est l'hypothèse de travail, non prouvée
- Symptôme (console, 2026-12-09, port `a0ca2a3`, 4:3 étiré, échelle EFB 1, thread de décodage actif ; log `console_dec09_m.log` du run du propriétaire, captures `crash/2026120919452000_s.jpg` et `crash/2026120919454800_s.jpg`, à 28 s d'écart, jamais commitées) : sur la machine nommée ACRO CANNON-G4 avec la pilote Lily, l'en-tête dit MACHINE SETTINGS et le graphe d'équilibre et son curseur sont dessinés dans les deux cas. En Practice l'écran montre aussi la grille de toutes les machines derrière la pilote, les invites disent « Change Color / Return / Enter », le curseur est au bout côté vitesse maximale et le grand modèle de la machine est absent. En Grand Prix la grille a disparu, le grand modèle (la machine personnalisée du propriétaire : `parts_bdy20_02`, `parts_cpt03_02`, `parts_bst09_02` et leurs fichiers `_emb`, avec un emblème en cœur) est dessiné à côté de la pilote, les invites disent « Change Color / Enter » et le curseur est centré.
- Ce que montre le log : les deux visites sont en mode 1 sous-mode 16 (Practice de 95967 à 95979 s, Grand Prix de 95989 à 95997 s), chacune précédée du chargement de `vehicle_parts/parts_bdy20_02`, `parts_cpt25_02` / `parts_cpt03_02`, `parts_bst09_02` et de leurs fichiers `_emb`. La visite en Practice charge `chara/arc/lily_sel.arc.lz` ; seul le chemin du Grand Prix continue avec `vehicle/*_e.arc.lz` (toutes les machines), `chara/lily_100.gma` et, à 95996,4 s, le `no '_p.arc.lz'` du nom vide de M-149. Pas d'erreur de décodeur, pas de crash. Le log ne dit pas quelle variable d'état diffère.
- Cause : inconnue. Le propriétaire a ensuite essayé Practice avec une machine de série (2026-12-09) : le même écran faux, donc l'enregistrement de la machine personnalisée n'est pas la cause et ce qui diffère est la façon dont Practice monte l'état `sel`. Deux choses à comparer dans le module `sel` : l'état qui cache la grille des machines et dessine le grand modèle à l'entrée des réglages, dans ses branches Practice et Grand Prix (un drapeau lu à un décalage retail qui a bougé en LP64, comme dans M-148 et M-152, n'apparaîtrait que dans un mode), et ce que la branche Practice lit dans l'enregistrement de la machine personnalisée que celle du Grand Prix ne lit pas.
- Correctif à demander : trouver la différence réservée à l'hôte entre les deux branches et la corriger sous `#ifndef __MWERKS__`. Ce que le propriétaire peut apporter : le même écran en Practice avec une machine de série, et en Time Attack.
- Mise à jour 2026-12-10 (console, port `f6142cf`) : le Time Attack montre le même écran qu'en Practice (grille, pas de grand modèle) ; Practice et Time Attack le partagent donc, seul le Grand Prix diffère. L'hypothèse du pair (deux états d'un même écran, avant et après un appui sur A sur la grille) n'est pas tranchée : la réponse du propriétaire sur cet appui est attendue.
- Mise à jour 2026-12-10 (décomp r760, `e1540c47c`, tirée) : le côté décomp a analysé l'écran et n'a prouvé aucune cause hôte. Il a corrigé un défaut rencontré en chemin, `fn_10_4D78` lisait `unk_B0`, `unk_C0` et `unk_D0` au-delà du pointeur de circuit élargi (maintenant aux décalages de l'hôte, `SEL_PAST_A4` ; pas exécuté sur la console, et rien ne dit que ce soit la cause de ce symptôme), et a remis au port deux patchs de trace réservés à l'hôte (`sel.c`, `sel_b.c` : lignes `[m153 SITE]` à chaque changement ; en option `archive.c`, `custom_memcard.c`). Prouvé par la lecture : les invites « Change Color / Return / Enter » (Practice) et « Change Color / Enter » (Grand Prix) viennent toutes deux de `fn_1_132774` (`custom_memcard.c:1403-1413`) et sont choisies par `lbl_1_bss_960` (2 donne « Change Color / Enter ») : c'est le comportement du retail, donc les invites seules ne montrent pas un défaut hôte, et la lecture d'un appui sur A comme cause ne les explique plus. Hypothèse restante, non prouvée : sur la branche `960 != 2` de `fn_1_12E468`, `fn_1_41488(..., "SEL_END")` puis `fn_1_933D8` échouent sur l'hôte. Toujours ouvert : si A sur la grille, en Practice et en Time Attack, montre le grand modèle (le propriétaire n'a pas répondu). Ensuite : lancer les traces sur la console et comparer une visite en Grand Prix à une visite en Practice (`prolog-entry`, `machine-init` avec `unk_94` et `lbl_1_bss_960`, `10168-flags`, `13128-grid`, `18DD0-*`, `3F54-status`, `12E468-*`, `131C08-*`, `132774-*`).
- Mise à jour 2026-12-10 (console, diag v4 `46249c6-dirty` lié à 16:20Z, log `console_dec10_e.log` ; le côté décomp l'a lu, sans changement de code) : le propriétaire dit que le vaisseau n'est toujours pas affiché en Practice et en Time Attack ; aucune visite du Grand Prix dans le log, donc aucune comparaison. Faits du log : les trois entrées de l'écran (sub 16) atteignent la fin de `fn_10_4D78`, `FF08`, `10168`, `18DD0` (kind 6, dessin à col 7 ligne 0) et `13128-grid` (19 colonnes, 6 lignes), donc `fn_10_18DD0` appelle bien `fn_1_8D3F8` avec `fn_1_131C08` ; `u94 = 20000100` à chaque entrée (les deux drapeaux `0x40000000` et `0x80000000` sont à zéro) ; Practice et Time Attack ne diffèrent que par `u0`/`u2` (3 et 2), donc la différence n'est pas dans l'état de sélection. L'écran dessine 632 draws et 34 099 sommets par image avant tout appui et 1 508 draws et 102 520 sommets après l'appui sur A du propriétaire, quand `falcon_sel.arc.lz` et les textures `bfalcon_sv1/2/3` se chargent : cette lecture était fausse (corrigée par le côté décomp, voir la mise à jour r770 ci-dessous) : c'étaient des moyennes sur 2 s à cheval sur l'entrée de l'écran. Lecture de `fn_1_131C08` (`custom_memcard.c`) : aucune différence Practice/Grand Prix sauf `lbl_1_bss_960 == 1`, qui ne choisit que la lecture de la cible de rotation, pas le dessin ; il dessine à `v7 < 0x29` par `fn_1_870BC` après 15 sorties `return 0` possibles, donc la cause est dans les données de voiture derrière `lbl_10_bss_49380`, et pourquoi les textures `bfalcon` ne se chargent qu'après A n'est pas prouvé. Ensuite : une trace réservée à l'hôte des 15 sorties et de l'appel de dessin (patch de travail du côté décomp sur `b0bbc69a`, non exécuté) ; le run doit aussi noter si le vaisseau s'affiche après A sur la grille en Practice, et une visite du Grand Prix. Sans rapport, vu dans le même log : `OSCheckHeap: Failed 0 <= hd->size in 852` toutes les 10 s depuis 178036 s (6 fois), comme les lignes `heap 2/3 failed its check` du rapport `mem:` ; expliqué par le côté décomp (r770, vérifié par le port) : les deux tas sont détruits à la fin d'un mode avec `size = -1` (`fn_80009064`) et `OSCheckHeap` signale un tas mort avec exactement ce texte, donc sans gravité, et la ligne `mem:` du port dit maintenant `heap N not created`.
- Mise à jour 2026-12-10 (console, diag v5 sur `b0bbc69ae`, stamp `46249c6-dirty` lié à 18:31Z, log `console_dec10_f.log`, trace `131C08` du côté décomp) : le propriétaire dit que le replay ne plante plus (correctif M-155 confirmé) et que le grand vaisseau n'est toujours pas affiché en Practice. La trace dit que le modèle est demandé : en Practice (`u0=3`, `960=1`, `962=16`, `u94=20000100`) `fn_1_131C08` atteint l'appel de dessin (`DRAW100`, `v7=6`, la machine d'origine) et sort par la sortie finale (`ret5`) trois fois, sans aucune sortie anticipée (`ret1` à `ret4`, `ret6` à `ret15` jamais logués). Les gardes ne sont donc pas la cause : l'appel à `fn_1_870BC` avec `Car[6]` est fait et ne dessine rien de visible ; la cause est dans ce que cet appel dessine (matrices, pièces de la voiture, textures : les textures `bfalcon` de la machine ne sont pas ouvertes avant l'appui sur A du propriétaire) et n'est pas connue. Grand Prix, même écran (`u0=1`, `u94=20400100`, le bit `0x00400000` à 1) : les mêmes `DRAW100` et `ret5`, puis le GPU a fauté (ci-dessous). Le détecteur de `fn_1_8B9B8` (`6D838 NULL while 3BE0 set`) ne s'est jamais déclenché.
- Console 2026-12-10, même log, Grand Prix, Machine Settings : `gx_dk: GPU queue in error state at the display copy of frame 11123, 1507 draws recorded (last submitted: frame 11122, 1507 draws)`, puis `ABORT 0x367` (`dkQueueAcquireImage`), 0,4 s après la première image de l'écran (image 11100 : 1 507 draws, 102 513 sommets, 502 textures, là où le même écran en Practice a 450 textures). C'est une faute du GPU, pas un plantage du jeu ; aucun `decoder error`, aucune nouvelle clef shader logguée près de là (les cinq nouvelles clefs `tev` de ce log datent de 182133 s et 182194 s). Aucun log antérieur (2026-12-09 et 2026-12-10) ne contient une visite de Machine Settings depuis le Grand Prix, donc on ne sait pas si c'est nouveau. Ouvert, cause inconnue : `gx_dk.c` du port lui-même, pas encore une demande à la décomp ; il n'existe aucun enregistrement par draw de l'image fautive.
- Mise à jour 2026-12-10 (décomp r770, lot 5, lecture seule, rien changé dans la décomp ; vérifié par le port contre `console_dec10_f.log`) : la géométrie de la machine d'origine est soumise dès l'entrée de l'écran, avant A (Practice : `DRAW100` à 182308,715 s, A appuyé à 182310,357 s, la fenêtre de perf de 182309-182311 s fait déjà en moyenne 1 507 draws et 102 515 sommets ; le Grand Prix a les mêmes chiffres), donc les données ne manquent pas, et `bfalcon_sv1..3.tpl` et `falcon_sel.arc.lz` après A sont le préchargement de course de `fn_10_B2C8`, pas les données du modèle. Aucune différence propre à l'hôte trouvée dans la disposition de `Car`, le descripteur d'archive, les lectures de mots du modèle ni le chemin Practice/Grand Prix (le bit `0x400000` ne choisit que le mode suivant). Comment le modèle arrive à l'écran : `fn_1_870BC` dessine `Car.lods[1]` et les pièces dans une fenêtre hors écran (`lbl_10_bss_517EC`, 320x224, champ de vision 55, construite par `fn_1_8D3F8`), `fn_1_8D3F8` la copie depuis l'EFB (`fn_8003526C`) et met en file un sprite (`fn_1_4FC50`, drapeaux `0x400000A`, callback `fn_10_19290`) qui compose la copie ; la grille des machines emploie le même mécanisme (fenêtre `lbl_10_bss_51788`) et est visible. Suspects côté port : la copie EFB 320x224 (le log montre `gx_dk: texture copy 320x224 at 0,0 to 0x00cc4ea0, control 0x010863, pixel format 1` 133 ms après `DRAW100`), la composition du sprite de cette copie (mélange avec la couleur que pose `fn_10_19290`, dont seul l'alpha `0x1f` semble consommé), le viewport et le scissor de cette passe, et `gx_dk: decoded textures reset (1535 slots ...)` 74 ms après `DRAW100` (la copie en est-elle perdue). Une trace réservée à l'hôte de ces points (`[m153t N]`) est dans le build diag v6. La même lecture ne trouve rien de propre au Grand Prix pour la faute du GPU : la branche de la machine personnalisée n'a pas tourné lors de la visite du Grand Prix et les images 11100 à 11122 ont dessiné les mêmes 1 507 draws sans erreur ; elle reste propre au port.
- Mise à jour 2026-12-10 (console, diag v6 `46249c6-dirty` lié à 19:03Z, log `console_dec10_g.log`, port `gx_dk.c` inchangé, traces de `fn_1_131C08` et du lot 5 de la décomp) : le propriétaire a visité Practice (première visite du log, `u0=3`) puis le Grand Prix (seconde visite, `u0=1`) : **le grand vaisseau manque en Practice et s'affiche en Grand Prix**. Les traces des deux visites sont identiques là où elles impriment : même fenêtre (`win=ac49a8c30`, tampon `2c8eb4f40`, viewport 320x224, source de copie 0,0 320x224, format 6), même appel de `fn_1_870BC` avec `Car[6]` (`kind=6`, `ntex=26`, `cv=4`, sans erreur), même sortie de `fn_1_131C08` (`DRAW100`, `ret5`), même sprite (`queued=1`, mot de couleur de `19290` à `000000ff`), même descripteur (`x=42900000 y=43b70000`, flags `0400000a`) ; seuls `u0` (3, 1) et `u94` (`20000100`, `20400100`) diffèrent. Les traces n'impriment une ligne que si son texte change : les répétitions ne sont pas comptées. Pas de faute GPU cette fois : le propriétaire est allé de Machine Settings du Grand Prix à une course et a quitté par Minus (`left main (0)`), donc la faute du log précédent ne s'est pas répétée (elle est intermittente, cause toujours inconnue). Le côté jeu, tel qu'il est tracé, se comporte donc pareil dans les deux modes et la différence est en aval, dans ce que le port fait de la copie EFB et du sprite, ou dans l'état GX des draws qui précèdent. Ouvert ; une trace côté port (lignes `[cf]` dans `gx_dk.c` : chaque grosse copie EFB et les premiers draws qui la lisent, avec blend, viewport, scissor et l'âge de la copie) est construite pour le prochain run console.
- Mise à jour 2026-12-10 (console, diag v7 `46249c6-dirty` lié à 21:02Z, log `console_dec10_h.log`, trace `[cf]` du port dans `gx_dk.c`) : le budget de 240 lignes a été épuisé dans la visite de Practice (images 917-976, 1,5 s) ; la visite du Grand Prix n'a donc aucune ligne `[cf]` et rien n'a pu être comparé. Ce que Practice montre, à chaque image de l'écran : à la commande 28 sur 1 510 une copie EFB de 320x224 depuis 0,0 vers l'image 1566 (0x00cc50a0, la fenêtre du vaisseau ; effacement actif, RVB 0, alpha 255), à la commande 1256 une copie EFB de 640x480 depuis 0,0 vers l'image 1567 (0x00b99060), puis à la commande 1445 un draw de 6 indices qui lit l'image 1566 (map 320x224 format 6, blend alpha source / inverse de l'alpha source, test z actif et écriture z coupée, viewport et scissor 0,0 640x448, TEV à 1 étage) et à la commande 1478 un draw de 6 indices qui lit l'image 1567 (même blend, même viewport et scissor). Chaque lecture suit sa copie dans la même image (`copied N times, last in frame` = l'image courante), et la map correspond à l'image (même taille, même format). Le sprite du vaisseau est donc lu depuis une copie fraîche de la bonne taille, et un sprite plein écran de la copie 640x480 est dessiné après lui (commande 1478 après 1445) avec un blend à alpha source. Les lignes `perf` montrent aussi 2 copies par image dans les visites du Grand Prix des deux runs (environ 1 500 draws) : cette paire de copies n'est donc probablement pas propre à Practice, mais seul le prochain log peut le dire. Non prouvé : si le sprite 640x480 couvre le vaisseau (son alpha vient de la copie EFB), ou si la copie du vaisseau est vide. Ouvert.
- Mise à jour 2026-12-10 (console, diag v8 `46249c6-dirty` lié à 21:09Z, log `console_dec10_i.log`, trace `[cf]` qui n'écrit une ligne que si une valeur change et un résumé toutes les 120 images) : Practice (`u0=3`, images 879-1448) et le Grand Prix (`u0=1`, images 1800-1860) sont identiques pour le port, ligne à ligne : une copie EFB de 320x224 à la commande 28 sur environ 1 510 vers l'image 1566 (0x00cc4f80), une copie EFB de 640x480 à la commande 1256 vers l'image 1567 (0x00b98f40), une lecture de 6 indices de l'image 1566 aux commandes 1447-1448 et de l'image 1567 aux commandes 1480-1481, chaque lecture après sa copie dans la même image, même blend, même viewport et même scissor ; les résumés comptent 82 à 86 copies et autant de lectures pour chacune des deux images dans chaque visite. Le côté GX ne distingue donc pas les deux modes : la différence, si elle est dans le port, est dans les texels que produisent les 28 draws avant la commande 28 (textures ou état du modèle) ou dans ce que le sprite 640x480 fait à l'image ; le build diag v9 relit les pixels des images de copie (lignes `[cf] pixels` : texels allumés, couleur moyenne, plage d'alpha, boîte). Ce que le propriétaire a vu n'est pas consigné pour ce run. Ouvert.
- Cause trouvée le 2026-12-10 (port, `gx_dk.c` ; le log du diag v8 `console_dec10_i.log` l'a montrée, le run du v9 a confirmé le correctif) : l'écran du mode 1 sous-mode 18 (le grand modèle, après l'écran de grille du sous-mode 16) copie l'EFB en 560x400 vers l'adresse 0x00b98f40 où l'instantané 640x480 de l'écran de grille avait été copié les images d'avant. `texture_handle` associait une image de copie par l'adresse seule et prenait la première image de cette adresse : le sprite de 560x400 montrait donc l'instantané 640x480 périmé de la grille (la grille qui « reste dessinée ») et la nouvelle image, qui contenait le modèle, n'était jamais lue (v8, image 1031 : `read map 0 of image 1567 ... map 560x400`, puis `+0 states read it` pour l'image 1569). Correctif : `fzgx_copy_pick` (`gx_copy.c`) prend l'image de l'adresse et de la taille de la map, sinon la plus récemment copiée à cette adresse ; son test hôte (`tests/test_gx_copy.c`, les valeurs du log) échouait avec l'ancienne règle (choisissait l'image 1, attendait la 3) et passe. Console, diag v9 (`46249c6-dirty` lié à 21:38Z, log `console_dec10_j.log`) : la même paire de copies du sous-mode 18 lit maintenant l'image 1569 (`read map 0 of image 1569 (0x00b98ea0 560x400, map 560x400 ..., copied 1 times, last in frame 938)`), dont les texels sont une forme bleue de 14 % de l'image (RVB moyen 49 43 145) qui bouge d'une image à l'autre (le modèle qui tourne), et le propriétaire dit que l'écran est juste. La fenêtre de 320x224 du sous-mode 16 n'a jamais été vide (5 à 7 % allumée, bleue) et est la même en Grand Prix, ce qui explique que les traces précédentes ne distinguaient pas les modes. Les visites du Grand Prix de ces logs ne font pas une telle paire de copies. Les lectures du côté décomp de cette entrée (géométrie soumise dès l'entrée, aucun aiguillage sur `u0` ou `unk_94`) étaient justes : rien ne manquait là.
- Vérification : l'écran des réglages en Practice montre le grand modèle et pas de grille, comme en Grand Prix ; `ninja` -> `16 files OK`.

### M-154 · sauvegarde d'un ghost en Time Attack (console) : le menu des ghosts n'arrive jamais à créer un ghost et le jeu reste sur l'écran des résultats, à `6412a170a`

- HEAD de la décomp : `6412a170a` · Statut : **corrigé côté décomp (`5e648b9c5`), confirmé sur la console** (log `console_dec10_e.log`, 2026-12-10) (trouvé le 2026-12-10, signalé le jour même au côté décomp ; cause inconnue ; analysé à `e1540c47c`, aucune cause hôte prouvée ; la première lecture du log était fausse, voir plus bas)
- Catégorie : le menu de liste des ghosts (`fn_1_EF4F8` et `fn_1_BA144`) de l'écran des résultats du Time Attack ne va pas jusqu'à créer le fichier du ghost sur l'hôte ; la sauvegarde du replay, qui marche, utilise la même opération de carte mémoire de genre 4. Ce n'est pas un blocage du pilote de carte mémoire.
- Symptôme (console, 2026-12-10, port `f6142cf` lié le 2026-12-09T19:12Z, log `console_dec10_a.log`, 383 229 octets) : après une course en Time Attack, le propriétaire a sauvé le replay (ça marche, retour au menu) puis un ghost : le son et l'image continuent, rien d'autre ne se passe, pas de retour au menu.
- Ce que montre le log : première lecture, fausse : dans `console_dec10_a.log` (port `f6142cf`) le scan de la carte mémoire semblait s'arrêter après 71 appels de `CARDGetStatus` sans aucun appel de carte ensuite ; les deux logs contiennent exactement 300 lignes `card:`, le plafond du port lui-même (`CARD_LOG_MAX`, 300 dans `game_run.c`, maintenant 3000), donc le scan n'a jamais été montré arrêté. Seconde lecture, `console_dec10_d.log` (trace v3 sur `e1540c47c`, stamp `46249c6-dirty` lié le 2026-12-10T12:40Z, le propriétaire a sauvé un replay puis essayé le ghost, et dit que la sauvegarde du ghost ne marche toujours pas) : la sauvegarde du replay crée, écrit et renomme `rep_e.bin` (172111 s) ; aucun fichier de ghost n'est jamais créé ni écrit. Le menu rescanne ensuite `emb_e.bin`, `gho_e.bin` et `rep_e.bin` : le genre 4 (`fn_1_B277C`) passe par les états 7, 25 (`2C` de 0 à 127), 19 et 26 avec le compte à rebours de 45 images et revient au repos (`kind=255`, `718B2=255`), donc le pilote n'est pas bloqué. Le jeu reste en mode 2 sous-mode 36 de 172114 s jusqu'à la sortie à 172129 s. `EF4F8` donne `status=2`, `ghost_state=13` de 172115,98 s à 172122 s, le `st22` de `BA144` passe par 1, 3, 4 (`3E=0`, `20=1`, `busy=1`) et 6, et `EF4F8` donne `status=0` à 172123,85 s (la fonction met alors l'état à 5). Le log du pad, plafonné à 400 événements (maintenant 3000), s'était arrêté à 172075 s : les appuis du propriétaire n'y sont pas. Pas de `Wrong Submode`, pas de ligne de watchdog.
- Cause : inconnue ; le côté décomp la lit comme la machine d'état du ghost, pas la carte mémoire ni `BA144`. Le `st22` 4 de `BA144` est la liste de fichiers (elle attend A, B annule avec 1), le 6 est le choix de l'opération (une seule opération possible rend 0 à l'image suivante, plusieurs attendent gauche/droite et A), et `busy=1` avec `pend=0` y est `lbl_1_bss_718B8`, sans rapport avec ces états : le second A du propriétaire à 172123,08 s donne `status=0`, le résultat normal « opération choisie ». `fn_1_EF4F8` met alors l'état du ghost à 5 et n'est plus appelée, d'où l'arrêt de son battement. L'état 5 du ghost est `fn_1_EF5E0`, dont le corps ne tourne que si `lbl_1_bss_7B188` (enregistrement actif : mis par `fn_1_E9770`, effacé par `fn_1_E9CFC` et par `fn_1_E9770` quand le mode n'est pas 9 et que le type de course n'est ni 2 ni 10) et le mot qui le suit (au moins une image enregistrée : mis par `fn_1_EEB44` à chaque image, effacé par `fn_1_E9770`, `fn_1_E9CFC` et `fn_1_ECE04`) sont tous deux non nuls ; avec l'un à zéro elle ne fait rien et reste à l'état 5, ce qui colle avec l'absence de fichier de ghost et le jeu qui reste en mode 2 sous-mode 36. Hypothèse, non prouvée : `fn_1_E9CFC` a tourné avant le menu, ou `fn_1_EEB44` n'a jamais tourné ou son écriture de la première image s'est perdue sur l'hôte. Le choix du propriétaire dans le menu manque encore au log (le plafond du pad, maintenant 3000). La trace v1 sur `6412a170a` avait montré les scans aboutir sans blocage ; le blocage intermittent était le plafond du log. La piste de l'autosauvegarde (`fn_1_C24A4` qui force l'emplacement 0) n'est pas étayée : aucune ligne `AA6D8-sel` avec `b != 0` n'a été journalisée.
- Résultat statique 2026-12-10 (côté port, à partir du build de la trace v4 sur `e1540c47c`, avant tout run console de celle-ci) : `fn_1_ECE04` (efface le mot « enregistré ») et `fn_1_EEB44` (le met à chaque image) ne sont pas dans le jeu lié, pas plus qu'aucune des 17 fonctions de la table de gestionnaires que `ghost.c:995` construit sous `#ifdef __MWERKS__` (`fn_1_ECDFC`, `ECE04`, `ECF88`, `EE3F4`, `EEB44`, `EF5DC`, ... `F0164` ; `nm` et `strings` de l'ELF) ; les 17 fonctions de `lbl_1_data_3E434` (`fn_1_ECE00`, `ECF68`, ... `EF5E0`, ... `F0168`) y sont toutes. `fn_1_E9BA8`, le lanceur à chaque image, appelle `..._pool_native_lbl_1_data_3E358_handlers[current]()` : sous MWERKS ce nom est la première table, sur l'hôte `ghost.c:997` le définit comme `lbl_1_data_3E434`, la seconde. Si cet alias est faux, l'hôte exécute la mauvaise table, `fn_1_EEB44` n'enregistre jamais d'image, le mot qui suit `lbl_1_bss_7B188` reste à 0 et `fn_1_EF5E0` attend pour toujours. Hypothèse tirée de la table des symboles et de la lecture, à confirmer par le log console de la trace v4 (`EF5E0 ... WAIT` avec `act=1 rec=0` et aucune ligne `EEB44-first-frame`) ; on demande au côté décomp de vérifier l'alias et de balayer les autres alias `#else #define ..._handlers` pour le même motif.
- Correctif 2026-12-10 (côté décomp, commit `5e648b9c5` sur `port/portable-types`, réservé à l'hôte, branche MWCC inchangée ; tiré avec la ronde qui suit `e1540c47c`, donc le sous-module est à `5e648b9c5` ; pas exécuté sur la console) : la décomp a confirmé la lecture avec l'assembleur du retail. `fn_1_E9BA8` indexe `lbl_1_data_3E358 + 0x98`, la première table (`lbl_1_data_3E3E4` plus 12 octets), et `fn_1_E9C68` indexe `lbl_1_data_3E434` ; l'alias hôte de `ghost.c:997` pointait `fn_1_E9BA8` vers la seconde, et le pointe maintenant vers la première. Un balayage des autres alias hôte `pool_native` n'en a trouvé aucun autre de faux (classe de bug 52, pas encore d'audit automatique). Les 17 fonctions de la première table sont maintenant dans le jeu lié (`nm` sur un build avec le commit appliqué par-dessus les traces), alors qu'aucune ne l'était avant. Vérification sur la console : dans une course Time Attack le log montre `E9770-init act=1 rec=0` et `EEB44-first-frame`, et après le menu des ghosts `EF5E0 ... CREATE` suivi d'un `CARDCreateAsync` du fichier de ghost et du retour au menu.
- Correctif à demander : trouver lequel des deux drapeaux du ghost est à zéro quand `fn_1_EF5E0` tourne sur l'hôte et qui l'a effacé ou ne l'a jamais mis, et le corriger sous `#ifndef __MWERKS__`. La trace v4 (`m154_trace_v4.patch` du côté décomp, `ghost.c` seul, indépendante de la v3) journalise `MC154 <pourquoi> act=<7B188> rec=<7B18C> ghost_state=.. mode960=..` à `E9770-init`, `E9770-skip`, `E9CFC-free`, `ECE04-clear` et `EEB44-first-frame`, et `MC154 EF5E0 n=.. act=.. rec=.. -> CREATE|WAIT` à chaque changement et toutes les 120 fois. Ordre sain : `E9770-init act=1 rec=0`, `EEB44-first-frame` pendant la course, `EF4F8 status=0`, `EF5E0 CREATE`. Avec `WAIT` et `act=0` ou `rec=0`, la ligne d'avant dit qui a effacé le drapeau ; pas de ligne `EEB44-first-frame` dans une course Time Attack veut dire que l'enregistreur n'a jamais tourné. Compilée avec la v3 sur `e1540c47c` (`46249c6-dirty`), pas encore lancée sur la console.
- Vérification : sauver un ghost sur la console écrit le fichier (`CARDCreateAsync`, `CARDWriteAsync`) et revient au menu comme la sauvegarde d'un replay ; `ninja` -> `16 files OK`.
- Résultat console 2026-12-10 (build de diag v4, stamp `46249c6-dirty` linké 2026-12-10T16:20Z, avec le correctif `5e648b9c5`, log `console_dec10_e.log`, le propriétaire dit que la sauvegarde du ghost marche) : confirmé par le log. Ordre sain observé : `E9770-init act=1 rec=0` (178080 s), `EEB44-first-frame` pendant la course (178165 s), `EF4F8 status=0` puis `EF5E0 n=1 act=1 rec=1 -> CREATE` (178191.3 s), `CARDCreateAsync -> 0` sur `gho_e.bin`, `CARDWriteAsync`, `CARDSetStatusAsync`, `CARDRenameAsync`, retour au menu. La sauvegarde du replay (`rep_e.bin`) passe de même. Cause confirmée : l'alias hôte de `ghost.c:997` (classe de bug 52).

### M-155 · replay en Time Attack (console) : `fn_1_862A8` prend l'indice de voiture en `u32`, la caméra live lui passe -1 et l'accès sort de la table, data abort à `far 0x64c6026625c`, à `5e648b9c5`

- decomp HEAD: `5e648b9c5` · Statut : **corrigé côté décomp (`b0bbc69ae`), confirmé sur la console** (diag v5, log `console_dec10_f.log`, 2026-12-10 : le propriétaire joue le replay Time Attack sans plantage) (trouvé 2026-12-10, signalé le jour même ; cause prouvée par les registres). Le côté décomp a ajouté `CAR_SLOT(i)` (identité sous MWCC, `((s32)(i))` sur l'hôte) aux 7 fonctions de `car.c` qui indexent `lbl_1_bss_6D838` avec un paramètre `u32` (`fn_1_862A8`, `864FC`, `8677C`, `867CC`, `8C8C4`, `8C8DC`, `8C8F4` ; classe de bug 53). Sa réponse à la question annexe : `camera->unk_6 = -1` est le comportement d'origine (`live_camera.c` `fn_1_EE44` : mode caméra 5, aucune voiture suivie, lit l'emplacement avant la table, sans effet sur la GameCube) ; sur l'hôte cette adresse est `base - 0x640 + 0x1bc`, donc un nouveau fault à ce `far` demanderait un clamp hôte de l'emplacement -1.
- Catégorie : indice 32 bits non signé employé dans une arithmétique de pointeur LP64 (famille des classes « argument 32 bits non étendu »).
- Symptôme (console, 2026-12-10, build de diag v4, stamp `46249c6-dirty` linké 2026-12-10T16:20Z, log `console_dec10_e.log`) : le propriétaire lance le replay de sa course Time Attack ; le replay tourne environ 35 s (mode 2 sous-mode 36), puis `CRASH exception 0x101: far 0x64c6026625c, pc elf+0xbe064, lr elf+0x11b6c8, esr 0x92000004` (lecture, faute de traduction).
- Symbolisation (ELF du build nommé par le stamp) : `pc` = `fn_1_862A8` (`car.c:5366`), `lr` = `fn_1_11ABC` (`live_camera.c:3613`), puis `fn_1_EE04` et `fn_1_DA6C` (`live_camera.c`), `fn_1_6394` (`alloc_b.c:404`), `fn_1_407C`, `fn_1_37AA8` (`game.c:5942`), `fn_1_ECC` (`_prolog.c:903`).
- Cause (prouvée par les registres) : `fn_1_862A8` est définie `u32 fn_1_862A8(u32 arg0, ...)` et fait `&lbl_1_bss_6D838[arg0]`. Tous les appelants la déclarent `int` ou `s32` (`live_camera.c`, `live_camera_regional.c`, `camera_b.c`, `accessory_b.c`, `bg_san_d.c`). La caméra live passe `camera->unk_6` (`fn_1_11ABC`), et le registre `x0 = 0xffffffff` montre que la valeur était -1 (le `live camera word 0x668` de la ligne `state:` du log est un autre champ, `unk_668`, que la décomp initialise à -1 : ce n'est pas l'indice de voiture) ; `w0 = 0xffffffff` est étendu par zéro en 64 bits dans l'appelé, donc l'adresse est `base + 0xffffffff * sizeof(CarBody)`. Vérification : au crash `x0 = 0xffffffff`, `x2 = 0x64c602660a0`, `x2 - 0xffffffff * 0x640 = 0xc602666e0` (le début de la table, `CarBody` de 0x640 octets en LP64) et `far = x2 + 0x1bc`, le champ `unk_1BC` que la fonction lit. Sur la GameCube l'indice -1 donne un pointeur 32 bits qui retombe juste avant la table (lecture d'un mot sans effet, sans faute) : le comportement d'origine lit une valeur sans sens, sans plantage.
- Correctif à demander : `fn_1_862A8` prend `s32 arg0` (définition `car.c:5366` et prototype `car.c:1040`) ; balayer les autres fonctions de `car.c` qui indexent `lbl_1_bss_6D838` avec un paramètre `u32` (les voisines `fn_1_862D4`, `8636C`, `863E4`, `8645C`, `864E8` prennent `int`). Le correctif ne change pas ce que lit le jeu d'origine (un mot hors table).
- Mise à jour 2026-12-10 (décomp r770, `e58bb25f4`) : le nouvel audit `uidx` de la décomp (classe 53, cette entrée) n'a trouvé aucun autre défaut hôte sur 119 lignes ; 2 lignes restent ouvertes dans `memcard.c` `fn_1_C1394` (`card.value = state->unk_16 = state->unk_1A` sur la branche `result_code == -123` ; -1 est une valeur réelle de `unk_1A`, aucun chemin montré). Si une mauvaise `card.value` apparaît un jour là, le garde hôte candidat est `if (card.value >= 2) return;` ; non appliqué, non vu sur la console.
- Question annexe au côté décomp : pourquoi `camera->unk_6` vaut -1 en replay Time Attack (aucune voiture suivie ?) ; sur matériel d'origine cela se produit-il aussi ? Sans réponse, le correctif ci-dessus suffit à ne plus planter.
- Vérification : le replay d'une course Time Attack se lit jusqu'au bout sur la console sans `CRASH` ; `ninja` -> `16 files OK`.
### M-156 · Caméra live (replay, console) : `fn_1_F3D0` lit ses positions de texte et de sprites comme des moitiés `f32` de littéraux `f64`, donc le nom de la caméra est dessiné à y 484 (en bas) au lieu de y 32, à `f0e1b64db`

- HEAD de la décomp : `f0e1b64db` · Statut : **corrigé dans `9466f1375`** (le pool hôte garde les membres `f64` et la fonction les lit par une vue typée ; un second site du même échange, les bornes 1800/9350 de `update_mode`, corrigé avec), tiré dans la ronde r810 ; **confirmé sur la console** par le propriétaire (NRO `582ec99`, 2026-12-12 : le nom de caméra est revenu en haut en replay) (trouvé le 2026-12-12)
- Catégorie : une vue `f32` sur les octets de membres `f64` d'un pool de littéraux hôte : les moitiés d'un double s'échangent avec l'endianness (la famille des vues de pool de M-016 et M-017).
- Symptôme (console, 2026-12-12, NRO `efae605`, le signalement du propriétaire avec une capture de l'original pour comparer) : en mode replay, le nom de la caméra (« AUTO CAMERA », les autres vues aussi) est dessiné tout en bas de l'écran ; sur l'original il est centré en haut, au-dessus de la barre du titre musical. Le log console du run (`console_dec12_ai.log` : mode 12 sous-modes 167 et 168, `replay.adx` ouvert) ne contient aucune ligne à ce sujet.
- Cause (établie par l'arithmétique, pas par une trace) : `src/rel/main_rel/live_camera.c:1936` convertit `&lbl_1_rodata_4E0` en `fn_1_F3D0_Rodata` (lignes 77-94) et lit des champs `f32` de +0x80 à +0x98. Dans le pool de littéraux retail, ces octets (0x560 à 0x59B) sont les moitiés de constantes `f64` : les doubles `lbl_1_rodata_558[1..4]` (8589936766.25, 5.7646086925404078e+18, 8.5027972636328591e+18, 6.6292986514893701e+18), dont les mots big-endian, lus comme deux `f32`, valent 32.0 et 484.0, 424.0 et 588.0, 443.0 et 480.0, 430.0 et 0.0. Le pool hôte (`data/lbl_1_rodata_4E0.c:111-139`) les déclare en `f64 v_558[5]`, rangés little-endian : le `f32` à +0x80 est le mot bas (484.0, là où retail lit le mot haut, 32.0), +0x84 vaut 32.0 (retail 484.0), et chaque autre paire est échangée de la même façon. `fn_1_496FC(ro->unk_8, ro->unk_80)` place donc le nom de la caméra en (320, 484) au lieu de (320, 32). La valeur dessinée ensuite (`fn_1_496FC(ro->unk_84, ro->unk_88)`, retail (484, 424)) va en (32, 588), et les deux paquets de sprites (`unk_8C`/`unk_90`, retail (588, 443) ; `unk_94`/`unk_98`, retail (480, 430)) en (424, 480) et (443, 0) : hors de l'écran visible ou dans le mauvais coin.
- Correctif à demander : dans le pool hôte, les cinq doubles à 0x558 que cette fonction lit en `f32` doivent garder l'ordre de mots retail en flottants : remplacer `f64 v_558[5]` par `f32 v_558[10]` contenant `3.66015625f, 0.0f, 32.0f, 484.0f, 424.0f, 588.0f, 443.0f, 480.0f, 430.0f, 0.0f` (mot haut d'abord, comme dans le tableau ci-dessus), en gardant le tableau `f64` `lbl_1_rodata_558` que les autres utilisateurs de ces constantes lisent comme des doubles. Les offsets de tous les membres suivants du pool ne bougent pas (les mêmes 40 octets).
- À balayer aussi côté décomp : toute autre vue `f32` ou `u32` dont les octets tombent dans un membre `f64` d'un pool hôte (le même échange), et toute lecture `f64` dont les octets sont, côté retail, deux mots `f32`.
- Vérification : le replay montre le nom de la caméra en haut et la valeur et les icônes en bas à droite, comme l'original ; `ninja` -> `16 files OK` ; le replay du propriétaire sur la console.
### M-157 · Films du mode Story (console) : la création Sofdec `fn_12_2BCF4` renvoie 0, `sPlayer` reste nul et `fn_5_20FC` plante à `far 0`, à `f0e1b64db`

- HEAD de la décomp : `f0e1b64db` · Statut : **corrigé dans `0d2b25352`**, tiré dans la seconde ronde r810 ; **confirmé sur la console** par le propriétaire (2026-12-13 : « le film du mode Story passe » ; le log de ce run, NRO `00673c3`, ouvre `movie/story05A.sfd` sans ligne `cri error` ni faute). Cause trouvée par la décomp : `fn_12_331A8(0x20, lbl_12_bss_7A50)` vide 32 handles de 24 octets en LP64 (16 sur GameCube) dans un objet de 0x208 octets, donc 0xF8 octets débordaient sur son voisin de link, qui sur le link du port est `lbl_12_bss_7E88` puis le début de la zone de travail MPS `lbl_12_bss_7E8C` (le `nm` du port) : plus d'entrée MPS libre, et la création renvoyait 0. L'objet fait maintenant 0x308 octets dans l'ELF du port (trouvé le 2026-12-12)
- Catégorie : création du handle de film (Sofdec) ; une régression depuis `76e9d1059`, où la console jouait `movie/story04A.sfd` (2026-12-09).
- Symptôme (console, 2026-12-12, NRO `c670672` et `c4b65cc`, trois runs) : l'entrée dans le film du chapitre 1 ou du chapitre 6 du mode Story (`/movie/story01Ae.txt`, `/movie/story06Ae.txt` ouverts) finit par un data abort, `far 0x0`, dans `fn_5_20FC` à `src/rel/movie/movie.c:1205` (`sPlayer->vtbl->start`) : `sPlayer` est nul.
- Établi : avec l'enveloppe du port autour de `fn_800595A4` (le puits d'erreurs CRI), le log de `c4b65cc` dit `cri error 1: E20010703C mwPlyCreateSofdec: create error` puis `cri error 2: E2012 mwPlyCreate:can't create SFD`, juste avant la faute. Donc `fn_12_2BCF4` (`src/rel/movie_module/sfd_ply.c:652`) a renvoyé 0 à `fn_12_3763C` (`mwsfdcre.c`), `fn_12_364CC` a renvoyé 0 à `movie.c:1039`, et rien ne le vérifie.
- Non établi : quel chemin de `fn_12_2BCF4` / `fn_12_2BAE0` renvoie 0 (le test `handle_memory_size < SFD_MOVIE_SIZEOF + 0x20`, une table de handles pleine, `fn_12_22954 != 0`, ou `fn_12_2F264(movie, 3) != 0`). Aucun texte E ne le nomme.
- Piste : trois commits ont touché `src/rel/movie_module` entre les deux têtes : `08f383034` (`mpv_umc.c` hissé), `5d8b6a715` (r730 : `mpv_lib`, `uty_ppc`, `dct_fsri` hissés) et `f0e1b64db` (r800).
- Demande : trouver le chemin qui renvoie 0 en LP64 et le corriger ; un patch de trace pour un run console ou Ryujinx est bienvenu si la source ne le dit pas.
- Vérification : le film d'un chapitre du mode Story se joue sur la console (run du propriétaire) ; aucune ligne `cri error` ; `ninja` -> `16 files OK`.
### M-158 · Replay (console) : `fn_1_F2820` lit `ReplayBuffer::index` par un `g_ctrl.buffer` dont l'octet 7 vaut 1, data abort à `far 0x100000cd7895e40`, à `0d2b25352`

- HEAD de la décomp : `0d2b25352` · Statut : **corrigé à `d9a66023c`, tiré ici dans la ronde du 2026-12-13 ; confirmé sur la console par un replay d'un build de test et deux replays du NRO propre `99140a4` (aucun crash)** (trouvé le 2026-12-13)
- Catégorie : le pointeur de 8 octets `unk_40` de l'objet `lbl_1_bss_7EFD8` (4 octets et un objet de 0x44 octets sur GameCube) contient un octet étranger ; l'écrivain n'est pas connu.
- Symptôme (console, 2026-12-13, NRO `c682cc6`, log `console_c682cc6_cr.log`) : environ 68 s après le lancement, en mode de jeu 12 sous-mode 168 (replay, la 21e fenêtre dans ce sous-mode), `CRASH exception 0x101: far 0x100000cd7895e40, pc elf+0x1570b0, lr elf+0x157080, esr 0x92000004` (faute de traduction, lecture). Les frames se résolvent en `fn_1_F2820` (`src/rel/main_rel/replay.c:170`), `fn_1_3308`, puis `fzgx_rel_main_rel__prolog`.
- Établi : l'instruction fautive est `ldrh w14, [x15, #160]` (`ReplayBuffer::index`, `replay.c:133`) juste après `ldr x15, [x8, #64]` (`g_ctrl.buffer`). `x15` = `0x0100000cd7895da0` ; tous les autres pointeurs du dump de registres ont un octet de poids fort à 0 (`0x0000000b...`, `0x0000000c...`) et `x21` = `0x0100000cd7895e44` est le même pointeur plus 0xA4, donc le pointeur était `0x0000000cd7895da0` et son **octet 7 (l'adresse +0x47 de l'objet) vaut 1**. Dans l'ELF du port `lbl_1_bss_7EFD8` fait 0x48 octets (`nm`) : +0x40..+0x47 est le pointeur entier. L'objet retail fait 0x44 octets (`accessory.c:7657`, `game.c:1162`), donc une écriture retail à +0x44..+0x47 tombe dans du remplissage là-bas et dans la moitié haute du pointeur ici. `replay.c` n'a pas changé entre `9466f1375` et `0d2b25352` ; les runs précédents de la même session rejouaient sans ce crash.
- Le replay (la parole du propriétaire, 2026-12-13) : une course avec une **machine personnalisée**. Run du même NRO `c682cc6` la même nuit (log `console_c682cc6_orig.log`, 2026-12-13 01:21, fini par `Shutdown complete`) : un replay du même circuit (st01, Twist Road, ouvert deux fois dans les deux logs) avec une machine d'origine a duré 94 s et 48 fenêtres en sous-mode 168 (le crash est venu à 68 s et 21 fenêtres) sans faute : un run de chaque côté, et ce replay n'était **pas un Grand Prix** (le propriétaire, 2026-12-13), donc la machine et le mode de jeu diffèrent tous deux des crashs : l'importance de la machine custom n'est pas montrée. **Il s'est répété** (console, 2026-12-13 01:24, NRO `c682cc6`, log `console_c682cc6_cr2.log`, rapport Atmosphère `01797121457`) : un replay d'une course de Grand Prix avec une voiture custom, les mêmes `pc elf+0x1570b0`, `lr elf+0x157080` et frames, `x15` = `0x0300000266137ca0` et `x21` = `0x0300000266137d44` : le pointeur est `0x0000000266137ca0` et son octet 7 vaut cette fois **3** (1 la première fois), à 63 s du run et 18 fenêtres du sous-mode 168. Les lignes d'état des trois runs ont la même suite (mode 10 sous-modes 158, 154, 156, puis mode 1 sous-mode 14, puis mode 12 sous-modes 167 et 168). Non établi : quelle écriture pose l'octet ; si c'est la machine ou le mode de jeu qui compte : les deux crashs étaient une course de Grand Prix avec une voiture custom (le propriétaire : le premier était le même circuit de Grand Prix, st01), et l'unique replay propre n'était pas un Grand Prix et avait une machine d'origine, donc les deux ne sont pas séparés (un replay de Grand Prix avec une machine d'origine, ou un replay à machine custom hors Grand Prix, les séparerait). Dans `fn_13_0` une machine personnalisée prend la branche de `replay_mode.c:284-292` (un drapeau de slot lu par `fn_1_F453C(..., 1)`) : 0x81C0 octets lus dans `fn_1_36AD0()[i]` (`i` est l'indice du slot), `TITLE_GARAGE_CONVERT`, et 12 octets copiés dans `lbl_13_bss_8[idx]` (4 entrées) ; la branche d'origine (`:293-304`) remplit `lbl_13_bss_8[idx]` champ par champ et ne lit aucun enregistrement de 0x81C0 octets. Rien ne montre que cette branche atteigne `lbl_1_bss_7EFD8`. Une piste seulement, par lecture : `fn_13_0` (`src/rel/replay/replay_mode.c:313` et `:317`) écrit `unk_3C[k]` et `unk_38[k] = ... + 1` pour `k < n`, où `n` compte les slots d'un en-tête de replay dont `count` tient sur 5 bits (`:267`) ; les tableaux ont 4 entrées (`ReplayState`, `:83-84`), donc `k = 15` sur `unk_38` (valeur 0 rangée comme 1) ou `k = 11` sur `unk_3C` écrirait +0x47. La même boucle écrit `locC[4]` et `loc8[4]`. Rien ne montre qu'un replay ait autant de slots utilisés ; `title/operation.c:294` a la même forme (`[k + 0x38]`).
- Une seconde piste, par lecture, qui colle à une valeur qui change d'un run à l'autre : `fn_1_331EC` (`src/rel/main_rel/game.c:4587-4588`, une course avec le drapeau d'enregistrement du replay `lbl_1_bss_3C30.unk_0 & 0x800000`) écrit `(&lbl_1_bss_7EFD8.unk_38)[r->unk_4] = r->unk_590` et `(&lbl_1_bss_7EFD8.unk_3C)[r->unk_4] = lbl_1_data_2B60[r->unk_4]` pour un pilote avec `r->unk_474 != -1` (une manette). `r->unk_4` est un indice de pilote `s16` (`game.c:256`) et les tableaux font 4 octets (`lbl_1_data_2B60[4]`, `game.c:939`). Si le pilote humain d'un plateau de Grand Prix occupe le slot 15, `unk_38[15]` est +0x47, l'octet de poids fort du pointeur ici et du remplissage au-delà de l'objet de 0x44 octets en retail (`unk_3C[11]` est aussi +0x47). `r->unk_590` est l'octet écrit (1 puis 3 serait une valeur d'état de `fn_1_3BB0`). Le propriétaire dit être parti dernier sur la grille dans la course du second crash. Si `r->unk_4` était le slot de grille d'un plateau de 30 pilotes, la dernière place serait 29 et l'écriture tomberait à +0x55 et +0x59, pas à +0x47 ; cette piste ne tient donc que si `r->unk_4` n'est pas la position de grille (comment `Racer::unk_4` est posé n'a pas été lu : `game.c:2421` pose celui de `GamePlayer`). Le log ne porte pas l'indice de pilote du joueur.
- La lecture de la décomp (session pair, 2026-12-13, poussé `e6adb411a`, tiré dans la ronde du 2026-12-13) : `Racer::unk_4` est `car->index`, et la valeur d'un humain est l'ordinal `i` de `fn_1_3522C` (0..3), jamais 12..15 et pas la position de grille, donc la piste de `fn_1_331EC` ne tient pas pour un humain ; `e6adb411` durcit cette écriture pour un slot >= 4 (côté hôte seulement, texte MWCC inchangé) et **ne corrige pas M-158**. Les octets 0x40..0x46 du pointeur sont intacts : l'écriture est donc un octet seul, pas une boucle sur `n` qui traverserait le pointeur. Dans le link du port, `lbl_1_bss_7EFD8` (0x48 octets, 0x1f63f90 dans l'ELF de `c682cc6`) est suivi de 8 octets de remplissage puis de `bg_cas_state` à +0x50, et `lbl_1_bss_7F01C` (le u16 que retail garde à +0x44 du même split, `.bss 0x7EFD8..0x7F020`) est 8 octets avant. D'où venait le replay (lu dans les trois logs, `console_c682cc6_cr`, `_cr2`, `_orig`) : chacun montre une série de lignes `CARDReadAsync`, une toutes les 0,1 s, dans la seconde avant le début du mode 12, aucun `CARDWriteAsync` ni `CARDCreate`, et aucune course dans la session (le seul circuit ouvert avant le replay est celui du démarrage), donc le replay a été lu sur la carte mémoire dans les trois, le propre compris, et rien n'était enregistré : le chemin de décodage (`fn_1_F3AB0`, `fn_13_0`), pas la tâche d'encodage. L'octet étranger lu aux deux crashs : 1, puis 3.
- Étape proposée par la décomp : un patch de trace côté hôte (`held_trace.patch`, journalise tout changement des octets 0x44..0x47 et tout slot >= 4 à quatre endroits d'une frame) pour un run console du même replay de Grand Prix avec une voiture custom, à construire sur `e6adb411a` : la ronde est faite sur le « go ronde » du propriétaire et le NRO de trace est construit depuis un worktree jetable pour un run console.
- Run de trace (console, 2026-12-13 16:25, NRO `ad08e43` construit avec `held_trace.patch` sur `e6adb411a`, stamp `ad08e43, linked 2026-12-13T15:06Z`, md5 `904344ab61d5d848f8500fce85d542dc`, log `console_ad08e43_m158trace.log`, 102 517 octets) : le même replay de Grand Prix avec une voiture personnalisée sur st01 a planté une troisième fois, `CRASH exception 0x101: far 0x1000003f8137b00, pc elf+0x157390, lr elf+0x157360, esr 0x92000004`, dans `fn_1_F2820` appelée par `fn_1_3308` (résolu avec l'ELF de ce build) ; 13e fenêtre du mode 12 submode 168, 26 s après le début du submode ; `x15` = `0x01000003f8137a60`, octet 7 = 1 encore. **La trace n'a rien tranché :** ses 24 lignes ont toutes été dépensées avant le replay, en mode 10 submode 156 (chargement), par le test `slot >= 4` : `331EC_begin` et `331EC_end` pour les slots 29 à 18 (12 pilotes), tous avec la valeur 0, `ptr=0000000000000000` et les octets 0x44..0x47 à 0. Aucune ligne n'a été écrite en mode 12 : ce run ne dit rien sur le moment où l'octet 7 change, il ne montre pas que rien ne l'a écrit. Ce qu'il montre : `fn_1_331EC` tourne pour les pilotes 18..29 (les autres machines du plateau) en mode 156, et le crash reste avec les écritures de slot de `fn_1_331EC` bornées côté hôte par `e6adb411a` (le patch s'applique dessus) : ces écritures ne sont donc pas l'écrivain de cet octet. La prochaine trace ne doit journaliser que le changement des octets 0x44..0x47 (retirer le test `slot >= 4`, ou lui donner son propre compte de 2 lignes), pour laisser le budget au replay.
- Second run de trace (console, 2026-12-13 16:39, NRO construit avec `held_trace2.patch` sur `e6adb411a`, stamp `9fb58ba, linked 2026-12-13T15:32Z`, md5 `42dbfaec1cdd486cc8e479ffa0af0d70`, log `console_9fb58ba_m158trace2.log`, 106 076 octets, 25 lignes `M158`) : le même replay a planté une quatrième fois, `CRASH exception 0x101: far 0x300000c06537aa0, pc elf+0x157520, lr elf+0x1574f0, esr 0x92000004`, dans `fn_1_F2820` depuis `fn_1_3308`, octet 7 du pointeur à 3 (`0x0300000c06537a00`). Cette fois la trace était vivante en mode 12 (15 lignes `mode`, jusqu'à `mode=12 sub=168`) et a journalisé deux changements des octets 0x44..0x47 : à `after_F2780` (67699.861) 00000000 -> 0c000000, la pose légitime du pointeur (un pointeur sain porte 0c 00 00 00 là, donc les lignes `dirty` sont saines), et à `331EC_begin` pour le slot 29 (67730.831, mode 12 sub 168) 0c000000 -> 0c000003, 45 ms avant le crash. L'octet est donc passé de 0 à 3 entre le dernier appel tracé et le premier pilote d'une image, et `3308_begin`, `pre_F2820` et `post_F2820` n'ont journalisé aucun changement : l'écrivain est hors des sites tracés, ou entre le dernier site de l'image précédente et `331EC_begin`. Quel appel précédait juste avant n'est pas connu (un appel sans changement ne journalise rien et le budget `dirty` de 8 lignes était épuisé à 67704.6). Une position, pas une cause. Un motif de durée dans les quatre logs de crash : le crash arrive 11 à 27 s après la seconde ouverture de `/init/crashmdl.tpl` (l'écran de fin de replay, `lbl_1_bss_26C28` à 60), 26,8 s, 19,7 s, 11,0 s et 15,3 s ; le replay lui-même était fini (le compteur est passé de 621 à 21 dans ce run). Le replay propre avec une machine d'origine est resté 75 s ou plus dans le même écran sans faute. Le crash n'est donc pas dans le replay mais dans son écran de fin ; que la machine ou le Grand Prix compte n'est toujours pas séparé.
- Troisième run de trace (console, 2026-12-13 16:54, NRO construit avec `held_trace3.patch` sur `e6adb411a`, stamp `1dc8694, linked 2026-12-13T15:48Z`, md5 `4132e77634d3d74f2b9d6f7e433ef32e`, log `console_1dc8694_m158trace3.log`, 140 214 octets, 57 lignes `M158`) : cinquième crash, `CRASH exception 0x101: far 0x100000d5e737d80, pc elf+0x157600, lr elf+0x1575d0, esr 0x92000004`, dans `fn_1_F2820`, pointeur `0x0100000d5e737ce0`, octet 7 = 1. Deux lignes `chg` : `after_F2780` (68614.732) 00000000 -> 0d000000, la pose légitime du pointeur, et `331EC_begin` pour le slot 29 (68641.482) 0d000000 -> 0d000001, 69 ms avant le crash. L'anneau des 16 appels précédents, du plus ancien au plus récent, finit par `331EC_begin/end` des slots 4..0 de l'image précédente, `3308_begin` (tick 4080558223), `pre_F2820`, `post_F2820`, `3308_mid`, `3308_end` (4080559392) et `331EC_begin slot=29` (4080570206) : aucun changement à `3308_end`, un changement à l'appel suivant, donc l'écrivain a tourné dans une fenêtre de 10 814 ticks (0,56 ms à 19,2 MHz) entre la fin de `fn_1_3308` et la première instruction de `fn_1_331EC` pour le pilote 29, sans site tracé dedans. La boucle 331EC des 30 pilotes (slots 29..0) tourne à chaque image dans l'écran de fin de replay : ce n'est pas un déclencheur qui démarre au crash (correction de la lecture après le second run). Le crash est arrivé 11,0 s après la seconde ouverture de `/init/crashmdl.tpl` (les délais des cinq logs de crash : 26,8, 19,7, 11,0, 15,3 et 11,0 s). L'octet 7 alterne dans l'ordre des runs : 1 (premier crash de `c682cc6`), 3, 1 (première trace), 3 (deuxième), 1 (troisième) ; chaque run est un lancement neuf, donc la valeur semble liée à quelque chose gardé entre les lancements, pas au tas : une observation, pas une cause. Un autre thread du port qui écrit dans la mémoire du jeu n'est pas exclu par une trace faite dans le thread du jeu. Une position, pas une cause.
- Quatrième run de trace (console, 2026-12-13 17:13, NRO construit avec `held_trace4.patch` sur `e6adb411a`, stamp `1dc8694-dirty, linked 2026-12-13T16:03Z` (l'arbre sale est celui des docs non committées ; le code est celui de `1dc8694`), md5 `f343f6aeb9a0b40226e4b41cc1fab6d3`, log `console_1dc8694dirty_m158trace4.log`, 128 444 octets, 153 lignes `M158`) : sixième crash, `CRASH exception 0x101: far 0x300000adfd37ce0, pc elf+0x157720, lr elf+0x1576f0, esr 0x92000004`, dans `fn_1_F2820`, pointeur `0x0300000adfd37c40`, octet 7 = 3 (l'octet alterne 1, 3, 1, 3, 1, 3 sur les six crashs). L'anneau tient maintenant 64 appels et nomme les tâches du planificateur. Deux lignes `chg` : `after_F2780` (69711.109) 00000000 -> 0a000000, la pose légitime du pointeur, et `task_end` de la tâche de priorité 5 (69748.942) 0a000000 -> 0a000003, 174 ms avant le crash, 22,0 s après la seconde ouverture de `/init/crashmdl.tpl`. L'appel d'avant dans l'anneau est le `task_begin` de la même tâche, sans changement : l'octet a changé entre les deux, dans une fenêtre de 103 ticks (5,4 us à 19,2 MHz). La fonction de la tâche est `a6bb1150` dans le chargement du log (image à `0x4a6aa2000`), offset ELF `0x10f150` = `fn_1_35124` (`game.c:5083` : `OSGetTick(); fn_1_A0978(); OSGetTick();`, et `fn_1_A0978`, `sound.c:1120`, revient aussitôt quand `fn_1_3F864() == 0` ou que `lbl_1_bss_6EAA5` est levé). Les autres tâches vues dans les anneaux : priorité 0 `fn_1_4E60` et `fn_1_F3AB0`, priorité 2 `fn_1_C42F4`, priorité 3 `fn_1_C4ABC` (environ 100 à 130 ticks par passage), priorité 18 `fn_1_154798`. On ne sait pas si la tâche a pris le retour anticipé : un passage de 103 ticks est de cet ordre, et alors aucune écriture du thread du jeu dans cette tâche ne peut atteindre `+0x47`, ce qui laisserait une écriture d'un autre thread du port (audio, rendu, décodage) ou asynchrone ; sinon l'écrivain est dans `fn_1_A0978` ou ce qu'elle appelle. Le log ne tranche pas entre les deux. Avec le troisième run (une fenêtre de 0,56 ms sans site tracé du thread du jeu) cela colle à une écriture hors du code du replay, non prouvé. Prochaine trace, si le propriétaire en veut une : journaliser le thread appelant dans la fonction de trace et des sites dans `fn_1_A0978` (entrée, après le retour anticipé, après chaque appel).
- Cause trouvée et un run console d'un NRO de test (2026-12-13, lecture de la session décomp de l'anneau de la trace 4, vérifiée ici avec `nm` et `sound.c`) : l'écrivain est `fn_1_A0978` (`src/rel/main_rel/sound.c:1255-1280`, lancée par la tâche du planificateur `fn_1_35124` de priorité 5). Pour chacune des voix actives `lbl_1_bss_6F2C4`, elle prend `id = slot->unk_1` (u8), indexe deux tableaux de 30 entrées `SoundPair` (2 octets, `b` est un compteur) à `lbl_1_bss_6F244 + 0x8` et `+ 0x44`, et incrémente `pair->b`. Une voix sans voiture garde `unk_1 = 0xFF` (`sound.c:1084`, `:2086`), donc l'écriture tombe 255 paires après le tableau. Dans le link du port, `lbl_1_bss_6F244 = 0x1f63f14` et `lbl_1_bss_7EFD8 = 0x1f64110` (ELF du build de trace) : `idle[255].b = 0x1f63f14 + 0x44 + 2*255 + 1 = 0x1f64157 = lbl_1_bss_7EFD8 + 0x47`, l'octet de poids fort de `g_ctrl.buffer` ; `recent[255].b = + 0x0B`, dans le même objet. L'octet qui alterne 1, 3, 1, 3, 1, 3 sur les six crashs serait le nombre de voix sans voiture (1 ou 3) ajouté en un appel, et le crash viendrait au `fn_1_3308` suivant, avant que la tâche ne repasse. Le build retail a la même écriture hors tableau, qui tombe sur d'autres objets bss. Non vérifié : le test de drapeaux `fn_1_864E8(255) & 0x2000000` de la même boucle (l'incrément n'a lieu que quand ce bit est bas). Build de test : `e6adb411a` plus le `fix_m158_sound.patch` de la décomp (garde côté hôte `if ((u32)id >= 30) continue;` juste après `id = slot->unk_1;`, `fn_1_A0978` passe de 0x110 à 0x11c octets dans l'ELF) plus `held_trace4.patch`, stamp `1dc8694-dirty, linked 2026-12-13T16:17Z`, md5 `624b4feaf6c1c1e85a87202f722d733b`, log `console_1dc8694dirty_m158fix_trace4.log`, 513 559 octets (2026-12-13 17:31) : le même genre de replay (st01, lu depuis la carte, 11 `CARDReadAsync`, aucune écriture ; le propriétaire a demandé le Grand Prix avec une voiture personnalisée, ce que le log ne montre pas) est allé sans `CRASH` et s'est fini sur `Shutdown complete`. L'octet 7 est resté à 0 : toutes les valeurs `last44..47` du log sont `00000000` ou `09000000`, et les deux seules lignes `chg` sont la pose légitime du pointeur à `after_F2780` et son effacement à la fin du replay (mode 12, sub -1). L'écran de fin de replay est resté 79 s (de la seconde ouverture de `/init/crashmdl.tpl` à 70489.7 jusqu'à 70568.9), contre 11 à 27 s avant le crash dans les cinq runs précédents. Un seul run : il appuie la cause, il ne prouve pas que le correctif soit complet. La décomp a poussé la même garde sous `d9a66023c` (au-dessus des commits PAL `fe6f680f`, `10416c4a`, `02010c76`, donc un pull les amène aussi) ; elle a été tirée ici dans la ronde du 2026-12-13 (le « go ronde » du propriétaire). `cfb377b0` ajoute la même garde à `fn_1_A3A1C` (même défaut, `lbl_1_bss_6F31C.counters[id]`) ; non tiré. Les lectures du même genre (`sound.c` `CounterPair[id]`, `idle[arg0]`) ne sont pas auditées.
- Run du NRO propre (console, 2026-12-13 18:24, NRO construit depuis le commit du port poussé `99140a4` sur `d9a66023c`, sans patch de trace, stamp `99140a4, linked 2026-12-13T16:58Z`, md5 `8e8cd45a21515bcd2fc38efe6ca75bee`, log `console_99140a4_clean.log`, 785 553 octets, 0 ligne `M158`) : aucun `CRASH`, le log se finit sur `Shutdown complete` après environ 725 s. Deux replays de `st01` (lus depuis la carte, 16 `CARDReadAsync`, aucune écriture) sont allés jusqu'à leur écran de fin : le premier est resté 94 s en mode 12 submode 168 (47 fenêtres, seconde ouverture de `/init/crashmdl.tpl` à 73327.3), le second 236 s (118 fenêtres, `/init/crashmdl.tpl` à 73513.0), contre 11 à 27 s avant le crash dans les cinq runs précédents ; le propriétaire est ensuite revenu au submode 167 et a quitté proprement. Le log ne montre ni la machine ni le mode (le propriétaire a demandé le Grand Prix avec une voiture personnalisée pour ces runs). Avec le run du build de test (un replay, 79 s), trois replays de ce genre ont traversé l'écran où les cinq replays précédents plantaient tous. Réserves : le log ne montre pas si ces runs étaient le Grand Prix avec une voiture personnalisée, seul le propriétaire peut le dire ; les écritures retail hors tableau (`idle[255]` et `recent[255]` de `lbl_1_bss_6F244`, `counters[255]` de `lbl_1_bss_6F31C`) existent toujours dans les autres builds, gardées côté hôte seulement ; `cfb377b0` (une garde dans `fn_1_A3A1C`, défensive : dans le link du port son ancienne écriture tombe dans un trou sans nom de 0x18 octets) est poussé dans la décomp, tiré ici dans la ronde du 2026-12-13 au `8556d5ac3` (sa garde est dans le link du port : `fn_1_A3A1C` passe de 0x1c8 à 0x1dc octets) et ne faisait pas partie des runs console.
- Run du NRO de la ronde `8556d5ac3` (console, log du 2026-12-13, 841 804 octets, 4 771 lignes ; NRO construit depuis le commit du port poussé `fc445f4`, stamp `fc445f4, linked 2026-12-13T20:39Z`, md5 `e76370a217e809e586eafed8a76935d1`, avec les deux gardes hôte, `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) ; déposé sur le « depose le » du propriétaire après trois lectures identiques du log précédent, un fichier `.new` et le md5 relu) : aucun CRASH, aucun fault, `Shutdown complete`, environ 644 s, terminé par le propriétaire (`pad: Minus held 3 s, quitting`). Trois chargements de l'écran de fin de replay (`/init/crashmdl.tpl` puis `/snd/adx_bgm/replay.adx`) sont restés affichés environ 79 s, 116 s et 242 s (les crashs arrivaient après 11 à 27 s) ; circuits ouverts : `st01` (deux fois) et `st05`. Le log ne montre toujours ni la machine ni le mode : la première réserve tient, et ce NRO est le premier run console de la garde de `cfb377b0` (défensive).
- Demande : trouver l'écriture (une borne sur `n`, ou un autre écrivain de +0x44..+0x47) et la corriger ; `lbl_1_bss_7EFD8` doit aussi garder une taille qui tient le pointeur de 8 octets (c'est le cas, 0x48). Un patch de trace qui journalise la première écriture des octets 0x44..0x47 de `lbl_1_bss_7EFD8` et la valeur de `n` dans `fn_13_0` est bienvenu si la source ne le dit pas.
- Vérification : le replay qui a planté va jusqu'au bout sur la console (run du propriétaire) ; `ninja` -> `16 files OK`.
### M-159 · Ghost (Time Attack, console) : `fn_1_ED540` lit des copies autonomes de l'état d'affichage du ghost que rien n'écrit, donc l'écart de temps n'est jamais dessiné, à `4dc02337c`

- HEAD de la décomp : `b34ee6931` · Statut : corrigé dans la décomp à `b34ee6931` et confirmé sur la console le 2026-12-18 (NRO `b170608`, log de 12:13 ; le propriétaire : « ça fonctionne ») (trouvé le 2026-12-17 ; lu dans le source et dans l'ELF de `fbae94a` ; prouvé à l'exécution sur la console le 2026-12-18 à `fbae94a` : le bloc tient `active`, compte et temps d'affichage à 1 pendant la course, les copies du lecteur restent à 0) · Preuve côté port et lecture du source
- Catégorie : objets de données éclatés (la famille M-043) : des objets qui sont des membres d'un seul bloc sur l'hôte (`ghost_state.h`, `lbl_1_bss_7B180`) sont définis une seconde fois comme globales simples dans le bloc de `fn_1_ED540`.
- Symptôme (console, 2026-12-17, NRO `fbae94a`, le propriétaire) : en Time Attack contre un ghost, la machine fantôme est dessinée, mais l'écart de temps rouge au-dessus de la mini-map (`+00'00"992` sur une GameCube, dessiné avec la même police et le même format que les compteurs TIME et LAP TIME, qui s'affichent) n'apparaît jamais. Vu en mode de jeu 5 (le ghost du staff, `staff_ghost/ghost1.dat`, log du 2026-12-17 21:54) et en mode 2 (le ghost du staff encore, log de 22:18) ; le jeu ne dessine l'écart qu'en mode 2 ou 9 (`ghost.c:5164`), donc le mode 5 est une seconde question.
- Établi (source) : l'écart courant n'est dessiné que si `ghostShowTime != 0`, `lbl_1_bss_960` vaut 2 ou 9 et `ghostCount != 0` (`ghost.c:5164-5207`) ; l'écart de changement de tour seulement si `ghostCount != 0 && ghostTimer != 0` (`:5208`). Les écrivains passent par le bloc : `fn_1_E9770` met 1 dans `lbl_1_bss_7C948`, c'est-à-dire `GHOST_BSS.unk_17C8` (`:975`, `:791`) ; `fn_1_EC910` met le nombre de ghosts dans `unk_174E` (`:3800`, `:3984-4035`) ; `fn_1_ECF88` met 120 dans `unk_38A8` et l'écart du tour dans `unk_3B30` (`:4541-4552`). Le lecteur, `fn_1_ED540`, déclare ses propres globales simples : `u8 ghostCount` (`:4661`), `s32 ghostShowTime` (`:4679`), `u32 ghostTimer` (`:4712`), `s32 ghostDiff` (`:4733`). L'arbre n'a aucun écrivain de `ghostShowTime` simple (sa définition, une ligne d'amorce de layout et la lecture de `:5164` sont tous ses usages), donc la condition ne peut jamais être vraie.
- Établi (ELF de `fbae94a`, `nm -S`) : `ghostShowTime` à `0x1fb46e4`, `ghostCount` à `0x1fb4581`, `ghostTimer` à `0x1fb4584`, `ghostDiff` à `0x1fb7ce8` sont des symboles séparés (4, 1, 4 et 4 octets), alors que le bloc `lbl_1_bss_7B180` fait 0x41d0 octets à `0x203dec0`.
- Non établi : que le `ghostCount` simple vaille 0 à l'exécution. Le propriétaire voit la machine fantôme, donc soit une fonction autre que `fn_1_ED540` la dessine, soit le `ghostCount` simple est écrit par un chemin non trouvé. La ligne `ghost:` du port (à chaque période de statistiques en course, dès qu'une des quatre valeurs est non nulle) affiche la valeur du bloc et celle du lecteur côte à côte : le run console qui montre `show 1` dans le bloc et `show 0` dans les globales le prouve.
- Résultat console 1 (2026-12-17, NRO `fbae94a-dirty` avec la première ligne `ghost:`, log de 23:43 ; le propriétaire a couru deux courses en mode de jeu 2 sous-mode 36, le fantôme du staff d'abord (`staff_ghost/ghost1.dat` ouvert) puis le sien, et n'a pas vu l'écart rouge) : la ligne ne s'est jamais affichée sur 29 périodes de statistiques. **Ce que cela prouve** : les globales simples que le lecteur utilise, `ghostCount` et `ghostShowTime`, valaient 0 pendant les deux courses entières, ce qui est la prémisse de cette entrée. **Ce que cela ne prouve pas** : le compte et le temps d'affichage du bloc lui-même, car ce détecteur lisait le bloc aux décalages en octets du RETAIL (`0x174E`, `0x17C8`), et la disposition de l'hôte élargit les pointeurs du bloc (`unk_174E` est à `0x1a82`, `unk_17C8` à `0x1b2c`) : il lisait d'autres membres. La première affirmation de cette entrée sur ce run (« les deux copies à 0 ») était fausse et est retirée.
- Résultat console 2 (2026-12-18, NRO `fbae94a-dirty` de 22:56Z avec la ligne `ghost2:` ; les mêmes deux courses sur st01, et le propriétaire a remarqué que seules les **flammes des réacteurs** du fantôme sont dessinées, pas son corps) : `lbl_1_data_5B7C` (le type de course) vaut **2**, donc la porte de `fn_1_E9770` est ouverte ; le `ghostActive` du bloc (`unk_8`, à `0x8` dans les deux dispositions, donc une lecture valable) vaut **1** pendant toute la course et 0 dans les menus, alors que le `ghostActive` simple que déclare le lecteur (`ghost.c:4586`, lu à `:4979`) vaut **0**, comme `ghostMode` et `ghostBonus` simples : les copies séparées sont prouvées à l'exécution pour `ghostActive`, et le lecteur voit « pas de fantôme ». Les autres champs du bloc que cette ligne affichait (`unk_16C8`, `unk_16CC`, l'id GhostCalc) étaient de nouveau lus aux décalages du retail et ne disent rien. Une correction a suivi : une sonde typée (`src/launcher/ghost_probe.c`, membres de `GhostBssState`, test `test_ghost_probe`) remplace les décalages en octets ; sous Ryujinx elle lit `unk_16C8` = -1 et `unk_16CC` = 0xFF dès la frame 7, comme les pose `fn_1_E9680` (donc cette fonction a tourné), et la nouvelle ligne `ghost watch:` journalise chaque changement par retrace. Non établi sur la console : le temps d'affichage, le compte et l'id GhostCalc du bloc pendant une course avec fantôme, et si l'image à flammes seules a la même cause (une théorie : le corps est dessiné par la tâche GhostDisp, les flammes par le code des réacteurs).
- Résultat console 3 (2026-12-18, NRO `fbae94a-dirty` de 23:17Z avec la sonde typée et la ligne `ghost watch:`, log de 00:31 ; le fantôme du staff d'abord, puis le fantôme du propriétaire, tous deux sur st01, 117 s, sans faute) : le bloc tient le bon état et les copies du lecteur ne quittent jamais 0. **Course contre le fantôme du staff** : au début de la course (retrace 5798, frame 1892, 0,19 s après le début du mode 2) le bloc passe à `active 1`, id GhostCalc 44, compte 1, temps d'affichage 1 (`unk_16C8` -1, `unk_16CC` 1 depuis le menu ; `lbl_1_data_5B7C` 2) ; il revient à `active 0` à la fin de la course. **Course contre le propre fantôme** : pareil (`unk_16CC` 0xFF, compte 1, show 1, active 1, id 44). Dans ces deux courses, dans chacune des 43 lignes `ghost:` (toutes les 2 s tant qu'un champ est non nul), les globales simples que lit `fn_1_ED540` valent `ghostCount` 0, `ghostShowTime` 0, `ghostTimer` 0, `ghostDiff` 0, `ghostTime` 0, et `ghostActive`, `ghostMode`, `ghostBonus` 0 dans les lignes `ghost2:` : **la séparation est prouvée à l'exécution pour chaque champ lu**. Le chrono de tour et l'écart restent à 0 dans le bloc parce qu'aucune des deux courses n'a atteint un changement de tour (l'écart de tour s'écrit à ce moment). Non établi : que rendre les noms simples membres de `GHOST_BSS` ramène l'écart rouge et le corps du fantôme (l'image à flammes seules est, d'après les boucles du lecteur, cohérente avec cela, sans preuve).
- Demande : sous `!__MWERKS__`, définir les noms `ghostCount`, `ghostShowTime`, `ghostTimer` et `ghostDiff` de `fn_1_ED540` comme membres de `GHOST_BSS` (`unk_174E`, `unk_17C8`, `unk_38A8`, `unk_3B30`), comme le fait chaque autre bloc de `ghost.c`, et chercher la même forme dans les autres globales simples de `:4640-4740`. Garder `ninja` à `16 files OK`.
- Vérification : le propriétaire voit l'écart rouge au-dessus de la mini-map en Time Attack contre un ghost ; la ligne `ghost:` montre des valeurs égales dans les deux colonnes.
- Correction dans la décomp (2026-12-18, `b34ee6931`, message de la session pair et commit ; non exécutée sur la console) : les 20 noms du bloc du lecteur (`ghostActive` = `unk_8`, `ghostLastFlag` = `unk_20`, `ghostKeyTable` = `unk_1600`, `ghostMode` = `unk_16C8`, `ghostBonus` = `unk_16D4`, `ghostCount` = `unk_174E`, `ghostPos` = `unk_1758`, `ghostCar` = `unk_1794`, `ghostAlt` = `unk_17A8`, `ghostTime` = `unk_17BC`, `ghostShowTime` = `unk_17C8`, `ghostFrame` = `unk_1800`, `ghostKeyCount` = `unk_1824`, `ghostShadowMtx` = `arr_18D8`, `ghostObj` = `arr_19C8`, `ghostTimer` = `unk_38A8`, `ghostMtx` = `arr_38C4`, `ghostPos2` = `unk_39B4`, `ghostTimes` = `unk_39F0`, `ghostDiff` = `unk_3B30`) sont des macros sur des membres de `GhostBssState` dans `ghost.c` et `ghost_pal44_regional.c`, sous `#ifndef __MWERKS__` ; les déclarations MWCC restent comme avant. La décomp indique : comparaison mwcc de 4 374 unités, 0 différente, `shasum` 16 sur 16 en GFZE01 et GFZP01, 850 devices, offsets contrôlés sur les déplacements de l'assembleur retail de `fn_1_ED540`. Côté port, contrôlé à `b34ee6931` : les symboles simples `ghostCount`, `ghostShowTime`, `ghostTimer`, `ghostDiff` et `ghostActive` n'existent plus dans l'ELF lié (`nm`), donc les `extern` du port ont été retirés et les détecteurs lisent les mêmes membres par la sonde typée (`ghost_probe.c`, qui a gagné `unk_17BC`, le `ghostTime` du lecteur, avec son test) ; le NRO se lie, `test_ghost_probe` passe.
- Résultat console 4 (2026-12-18, NRO `b170608`, `b34ee6931` de la décomp, stamp `b170608, linked 2026-12-18T02:00Z`, log de 12:13, 204 s, `Shutdown complete`, 41,3 à 60,8 fps, aucune faute ; deux courses Time Attack sur st01, le ghost du staff (`staff 0x1`) puis le propre ghost du propriétaire (`staff 0xFF`)) : les noms du lecteur voient maintenant l'état. Dans les deux courses le bloc passe à `active 1`, id GhostCalc 44, compte 1, temps d'affichage 1 au départ (retrace 7390, image 2393 dans la première), et `ghost:` affiche compte 1 et show 1 pendant toute la course : la ligne que l'ancien build n'imprimait jamais. L'écart de temps bouge (`time` entre -254 et 3 294 dans la course du ghost du staff, entre 169 et -6 586 dans celle du propre ghost), et à chaque changement de tour le chrono de tour est posé (108, 36, 59 et 119 dans les échantillons `ghost:` ; le code pose 120) et l'écart de tour est rangé (`diff` 546, -1 123, -3 679, -6 586) : `ghostTimer` et `ghostDiff` étaient à 0 pour toujours avant. Le propriétaire dit que ça fonctionne (« ça fonctionne »), sans plus ; ce qu'il a vu, le corps du ghost et l'écart rouge, est sa parole, pas une ligne du log. Observations, pas des défauts : le `diff` de la première course (546) est encore là au départ de la seconde ; et `ghost watch:` a atteint son plafond de 400 lignes à l'image 3 557 (le champ `time` change toutes les quelques images), donc la seconde course n'est couverte que par les lignes `ghost:`.

### M-160 · Build PAL du port (GFZP01, expérience) : ce que la décomp doit fournir pour que le code PAL du jeu se lie, à `b34ee6931`

- HEAD de la décomp : `b34ee6931` · Statut : ouvert (trouvé le 2026-12-18 ; mesuré par une expérience locale du port, pas sur la console : aucun NRO PAL n'existe encore) · Preuve côté port
- Catégorie : prise en charge des versions (`docs/NRO_REGIONS.md`, `docs/REGIONS.md`) : le port compile les fichiers que `version_manifest.py --version GFZP01` liste (3 573 fichiers `.c` sur 3 587), avec les objets USA en repli faible pour ce que la PAL n'a pas en C, et lie le jeu. C'est la première mesure du lien du jeu PAL en C sur AArch64.
- Ce qui marche (rien à faire côté décomp) : 3 562 des 3 573 fichiers compilent avec les options du port (les 11 échecs : `dol/av/mmu.c` et `dol/data/lbl_80095EC0.c`, que le port remplace comme pour la build USA, et les 9 fragments de la demande 2). Quand le jeu PAL définit un symbole deux fois (une unité de traduction qui porte encore le code des unités que la PAL ne construit pas en C, à côté des fragments `*_regional.c` / `*_pal*_r*.c` qui les remplacent), le port garde la définition de l'unité qui liste le symbole pour la version, sinon un fragment, et rend les autres faibles : 5 779 définitions dans 94 objets (plus 256 amorces `fzgx_pool_*` définies par plusieurs fragments). Les objets USA des 857 fichiers que le jeu PAL ne compile pas sont ajoutés comme membres faibles de l'archive : une fonction PAL sans C est donc prise dans l'unité de traduction USA. Avec cela, le lien du jeu PAL laisse **95 symboles non définis** et aucun doublon (le lien USA n'en a aucun).
- Demande 1, les symboles que les objets PAL référencent et que rien ne définit (95, par famille ; aucun n'est défini non plus par un objet USA) :
  - `lbl_3_data_*` : 73 (p. ex. `lbl_3_data_5868`, `lbl_3_data_5108`), référencés par les fragments customize `rel/customize/regional/data_2F64_pal62_0.c`, `data_3180_pal62_0.c`, `data_1EB4_pal62_0.c`, `data_1A70_pal62_0.c`, `data_1B24_pal62_0.c`, `data_1C04_pal62_0.c`, plus `rgn_lbl_3_data_4024` ;
  - `lbl_1_data_406C`, `lbl_1_data_40C8`, `lbl_1_data_4144`, `lbl_1_data_4198` (`camera_c_regional.c`), `lbl_1_rodata_2870` (`font_c_regional.c`), `lbl_1_rodata_3278` (`screen_effect_b_regional.c`), `lbl_1_bss_716C0`, `lbl_1_bss_718B4`, `lbl_1_bss_718B8`, `lbl_1_bss_7730A` (`memcard_pal28_regional.c`), `lbl_1_bss_960` (`memcard_pal56w_regional.c` ; le nom USA de la variable de mode de jeu que lit `ghost.c`) ;
  - fonctions : `fn_8002424C`, `fn_80027918`, `fn_1_7B2E8_bounds`, `cursor_move`, `option_draw_title`, `option_draw_caption` ;
  - vidéo PAL : `OSGetEuRgb60Mode` (appelée par `dol/av/avsystem.c`), `avEuRgb60Mode`, `avPal528Mode`. Le port tient la couche VI : pour ces trois, dire si la décomp les définit (comme des ajouts PAL du type `OSGetGbsMode`) ou si le port doit le faire (ce qu'elles tiennent : le drapeau EuRgb60 que connaît `fzgx_vi_init` du port, et le mode PAL 528 lignes).
  Merci de dire, pour chaque famille, s'il manque une définition dans la décomp (une unité de données que la PAL nomme autrement, comme le suggère `rgn_lbl_3_data_4024`) ou si le symbole est une référence résiduelle qui ne devrait pas exister.
- Demande 2, les 9 fragments PAL qui ne compilent pas avec GCC pour AArch64 (le port prend à leur place l'unité de traduction USA, qui n'est pas le code PAL) : `rel/customize/emb_paste_editor_regional.c` (redéfinition de `struct fn_800356AC_Color`), `rel/customize/toolkit_regional.c` (types en conflit pour `fn_3_1B4BC`), `rel/main_rel/font_b_regional.c` (`fn_1_4EC74`), `font_d_regional.c` (`ObjPutState` n'a pas de membre `unk_8`), `font_regional.c` (`lbl_1_data_1AEA8` contre `bitmap.h`), `load_regional.c` (redéfinition de `struct Fn464BCEntry`), `memcard_regional.c` (types en conflit pour `strcpy`), `sel_static_disp_b_regional.c` (`fzgx_pool_table1`), `sel_static_disp_c_regional.c` (redéfinition de `struct Struct_26F8`). Même traitement par gardes hôte que les 14 fragments de `b34ee6931`.
- Demande 3, propriété : la règle que le port applique (le propriétaire d'un symbole est l'unité qui le liste dans `units.json` / `regional_fragments.json` pour la version, sinon un fragment) est une supposition faite à partir de ces fichiers. Si la décomp a une meilleure source de vérité (une table par version de quel fichier compilé définit quel symbole, ou un moyen de compiler une unité de traduction sans les unités que la PAL remplace), merci de la publier avec le manifeste ; sinon, confirmer la règle ou dire où elle se trompe (les 256 amorces et les paires comme `AXARTServiceSound`, définie à la fois par `axartsound_pal42_r1.c` et `axartsound_pal66_r1.c`, sont les cas qu'elle tranche par la position, pas par la propriété).
- Demande 4, ce que le repli USA ne doit pas cacher : pour les 898 fonctions PAL sans C, le port appelle la fonction USA. Une fonction PAL peut différer de la USA par son comportement (vidéo 50 Hz, jeu de langues, textes propres à la PAL) : merci de lister, d'après les raisons du balayage (`sweep.json` : classe d'alignement, textes PAL, décisions du propriétaire), les unités dont le code PAL est connu pour différer, dans un fichier que le port peut lire, pour que le repli soit signalé unité par unité au lieu d'être supposé.
- Résultat de l'expérience, Ryujinx seulement (2026-12-18, `23b315e8b` ; pas sur la console) : avec les 121 symboles de remplacement (94 + 27 + 25 stubs de données et de fonctions, `src/compat/pal_stubs.c`), les objets USA en repli faible et un second essai côté port de `fze.` en `fzp.` dans la recherche de fichier, le NRO PAL démarre un disque GFZP01 jusqu'au titre : `GXInit` et les premières images, le REL du titre (`fze.title.rel` lu comme `fzp.title.rel`), `mode 10 submode 154` à environ 60 fps pendant 50 s, aucune faute, aucune fonction stub appelée ; la fenêtre a été fermée à 52 s par quelqu'un, pas par le jeu. Ce que cela montre pour la décomp : (a) les noms de fichiers que le code PAL demande sont ceux de l'USA, parce que le texte C les porte (`dol/data/lbl_801A63C0.c:33` `"fze.str"`, `rel/main_rel/print.c:383` et `print_pal58w_regional.c:358` `"fze.%s.rel"`, `face.c:1247` `"fze."`) : les octets retail PAL sont pris à l'édition de liens, l'hôte prend le littéral C, donc tout texte ou tableau PAL que le C ne porte pas est faux sur l'hôte ; (b) les 388 étiquettes propres à la PAL, lues à l'exécution (textes de menus, astuces, tables de langues), sont ici des stubs à zéro, donc le texte PAL manque ; (c) mon premier plantage PAL (la première écriture de `GXInit` par un `gx` nul) était un défaut de l'outil du port, pas de la décomp : `objcopy --weaken` rendait faibles les références non définies des objets USA, et une référence faible ne tire pas de membre d'archive (`gxData` n'était jamais lié) ; corrigé dans `game_archive.py`.
- Deuxième résultat, Ryujinx seulement (2026-12-19, `dfc444cd2` ; pas sur la console) : les noms de fichiers sont réglés, et les `fze.str` et `fze.sample.rel` d'avant venaient de l'édition de liens du port, pas de la décomp. Avec les fragments `fzp` de `0d0d4e81e`, le NRO PAL demande lui-même `fzp.str`, `fzp.sample.rel` et `fzp.title.rel` au disque, le second essai côté port de `fze` en `fzp` étant retiré (le NRO ne contient plus aucune chaîne `fze.`). La cause : l'archive tenait les objets USA de `dol/data/lbl_801A63C0.c` et de `dol/data/lbl_80095EA0.c` en membres de repli faibles à côté des fragments PAL forts, et ld prend un membre d'archive la première fois que quelque chose veut l'un de ses symboles : `game_main` (lui-même un membre de repli) a été tiré après que ld eut dépassé le fragment PAL dans la table des symboles, puis a demandé `lbl_80095EA0`, et la copie USA faible a été prise (la carte de lien montre `dol__data__lbl_80095EA0.o` tiré par `dol__av__game_main.o` ; les symboles finals étaient `V`, les octets `fze.str`). `game_archive.py` écrit maintenant les objets de la version dans une archive liée avec `--whole-archive` et le repli USA dans une seconde, donc les définitions fortes sont toujours là (les symboles sont `D`, les octets `fzp.str` et `fzp.sample.rel`). Lier les objets de la version en entier tire des fragments que rien ne référençait avant : 392 noms non définis de plus (233 `lbl_1_data`, 140 `lbl_3_data`, 4 `lbl_1_rodata`, 8 `fn_*`, 7 statiques `sBackground`, `sLanguage`, `sLogo`, `sMode`, `sPlayer`, `sPrevMain`, `sSubtitleText`), dont 97 sont les noms `lbl_1_data_46F58` à `47990` que `8f532c4e3` définit (pas encore tiré ici) ; tous bouchonnés dans `pal_stubs.c`. Course : le titre (`mode 10 submode 154`) pendant 110 s, aucune faute, aucun `GP WAIT` ; la fenêtre a été fermée à 125 s par quelqu'un, pas par le jeu. Quatre fonctions que ni l'ensemble PAL ni le repli USA ne définissent sont appelées, et répondues par des bouchons : `fn_8003A7C4` (12,7 s après le lancement), `fn_8006A3A4`, `fn_80061D38` et `fn_80061DA8` (16,7 s). Réponse de la décomp : aucune n'a de C dans aucune version ; elles n'existent que comme code retail PAL (neuf fonctions propres à la PAL dans quatre objets texte automatiques, 4 876 octets, que la construction PAL lie depuis l'objet retail), et les appels sont du code PAL vivant dans `sasnd_core.c` sous les branches `VERSION_PAL`, donc l'hôte les appelle et rien ne les définit. Le correctif est un travail de décomp à correspondance (du C naturel apparié aux octets PAL), non commencé et en attente du feu vert du propriétaire ; d'ici là des bouchons sont la réponse, et un bouchon vide n'est pas connu comme sûr au titre (la décomp peut lire leur assembleur PAL pour donner signatures et effets de bord quand son propriétaire le demande).
- Troisième résultat, Ryujinx seulement (2026-12-19, `8f532c4e3` ; pas sur la console) : le NRO PAL dessine maintenant le cadre de l'écran de la carte mémoire. Ce qu'il a fallu, dans l'ordre trouvé, tout dans une copie de travail ou dans les remplaçants de l'expérience, rien dans le sous-module : (1) le pas de temps du séquenceur `fn_8006A3A4` et les six gestionnaires de messages (`fn_80061D38`, `DA8`, `DF8`, `E28`, `E64`, `FB4`) n'ont pas de C dans l'ensemble PAL ; des bouchons qui ne faisaient rien bloquaient le titre après `PACK0`, et un pas de temps écrit d'après la description de la décomp, avec des gestionnaires renvoyés vers le répartiteur USA `fn_8005FDE0`, a laissé le titre charger son décor de démonstration et tous les véhicules ; (2) la scène de la carte mémoire restait en mode 10 sous-mode 154 sur un `fn_1_B7C00` USA de repli qui lisait la copie propre à `memcard.c` de l'objet `static` `lbl_1_bss_71810` (chaque unité compilée depuis `memcard.c` et `memcard_pal56w_regional.c` en a une copie privée sur l'hôte ; le `fn_1_AA590` PAL met 0xFF dans la sienne) : les cinq objets `static` `lbl_1_bss_716C0`, `716C4`, `71808`, `71810` et `718B0` rendus `MEMCARD_SHARED` dans les deux fichiers (un patch de 66 lignes, octets MWCC inchangés) donnent `fn_1_B7C00() == 0` et `title_state.unk_250 == 20`, le premier état de dessin ; (3) le décodeur GX du port journalisait `gx: decoder error ... the rest of this flush is dropped` dès 13,4 s (USA : aucune), si bien que les 105 paquets de sprites de la scène produisaient un dessin : `GXData` a une branche PAL (`include/dolphin/gx/GXPriv.h`, 0x5B0 octets contre 0x4F8) et les unités GX USA de repli étaient compilées avec `-DVERSION_GFZE01` alors que les fragments PAL utilisent `-DVERSION_GFZP01`, deux dispositions sur le seul objet `gx` ; les 16 unités GX USA recompilées avec `-DVERSION_GFZP01` (`GXInit.c` a demandé que ses deux emplois de `nextTexRgn` soient gardés, un changement de copie de travail seulement) donnent 0 erreur de décodeur, 233 dessins et 53 textures par image à l'image 600 ; (4) `fn_8003A7C4`, appelée par le `GXSetViewport` PAL (`fn_80038EEC`) pour envoyer les mots du viewport, n'a pas de C ; un bouchon qui ne faisait rien laissait tous les dessins dégénérés, une version écrite d'après `fn_80038DE8` dessine le cadre de la fenêtre de l'écran de carte, sa barre de titre et les deux barres d'emplacement (moyenne RGB environ 10 10 14 au lieu de 0). Pas encore juste : aucun texte n'est visible (les paquets de glyphes, drapeaux 0x80400005, arrivent avec alpha 0), et la fenêtre est environ 245 px trop à droite et 161 px trop bas par rapport à où `fn_1_53BD8(320, 240, 500, 300, 0.08)` devrait la mettre (les paquets portent le bord gauche à 315, pas à 70). Pour la décomp : le `GXInit` et le `__GXInitGX` PAL ont besoin de C (les USA ne peuvent pas les remplacer : la PAL n'a pas les compteurs `nextTexRgn`, enregistre `fn_80032714` comme rappel de région de texture, charge huit objets de texture IA8 4x4, pose l'échelle z 16777216.0 et le décalage 0.0 à gx+0x510 et +0x50C, et appelle `__GXSetTmemConfig(2)`), et les fonctions GX à corps USA avec une disposition PAL doivent être construites avec le define PAL ; le pas de temps du séquenceur, ses six gestionnaires, l'écrivain de viewport et les cinq objets `static` de la carte mémoire sont les autres points ouverts. Les remplaçants qui ont permis cela sont dans `src/compat/pal_stubs.c` et `pal_gx.c` du port et sont écrits d'après des descriptions, pas d'après les octets PAL.
- Quatrième résultat, Ryujinx seulement (2026-12-19, `8f532c4e3` ; pas sur la console) : le NRO PAL dessine maintenant tout l'écran de la carte mémoire avec son texte (le dialogue sur 251 blocs libres, pas de fichier de sauvegarde, OUI / NON), 0 erreur de décodeur GX. Deux causes restaient après le troisième résultat, toutes deux dans les remplaçants du port ou dans des copies de travail, aucune dans le sous-module. (1) Les autres objets `static` de portée fichier de `memcard.c` et `memcard_pal56w_regional.c` (le compteur de fondu `lbl_1_bss_77318` parmi 34 noms, de `lbl_1_bss_716C0` à `7ABB8`) sont aussi des copies privées sur l'hôte : le compteur qui avançait n'était pas celui que le dessin lisait, donc le fondu du texte restait à 0 ; rendus partagés dans une copie de travail (`#ifndef __MWERKS__` seulement, `MEMCARD_FWD` en `extern`), octets MWCC inchangés. (2) Chaque objet `.rodata` propre à la PAL que le port bouchait encore par des octets à zéro se lisait comme 0.0 : `lbl_1_rodata_27A4` (0.5, donc le `half = farg0 * 0.5` de la fenêtre valait 0 et son coin haut-gauche tombait au centre de l'écran, x 320 y 240 au lieu de 70 90), et les valeurs par défaut de la police que `fn_1_49410` charge depuis `lbl_1_rodata_FD0` à des décalages jusqu'à +0x120 (alpha 1.0, échelles 1.0, z 0.05 ; les décalages au-dessus de 0xF0 tombent dans les objets PAL `10C0`, `10D4`, `10E0`, qui sont des objets séparés sur l'hôte, donc FD0 devait être un seul bloc sur PAL 0xFD0..0x10FF) : avec des zéros, l'état de la police après chaque remise à zéro avait alpha 0 et échelle 0, ce qui ressemblait à un état écrasé. Les valeurs viennent du `.rodata` PAL par la session de la décomp ; le port les garde hors de tout commit. (Remplacé : les fragments `.rodata` de la décomp les définissent maintenant, voir l'état après la ronde de `a731bc4e0` ; le port n'a plus de fichier local.) Encore bouchés par des zéros : `lbl_1_rodata_93F0`, `970C`, `4CD0`, `4D18`, `5080` (tables mixtes de flottants, mots de couleur et doubles, à poser aux décalages PAL et non nom par nom) et `2750`, `2870`, `4CA8` (0.0). Pour la décomp : le `.rodata` PAL en fragments C à des adresses PAL explicites, comme `lbl_1_data_46EB8_palonly.c` l'a fait pour `.data`, en gardant contigus les objets dont le lien PAL ne donne pas la taille ; et les objets `static` de la carte mémoire partagés comme ci-dessus.
- État après la ronde de `e86c72736` (2026-12-19) : la décomp a poussé les 33 objets partagés de la carte mémoire (`e86c72736`, demandés ci-dessus) et 70 autres plages `.data` propres à la PAL en fragments `pal_split` (`3d4894ada`, `c1c818e4a`) ; d'après son compte, 254 des 400 noms de données que le port bouche sont maintenant définis par eux, et elle écrit les 22 noms `.rodata` propres à la PAL en fragments typés (couleurs et texte gardés en octets dans l'ordre retail, flottants et petits entiers natifs de l'hôte). Reste ouvert pour le propriétaire : les objets PAL qui portent des noms USA que d'autres sources de l'hôte définissent déjà (`sel_static_disp*.c`), et les 97 noms de données sans aucun symbole PAL. Les remplaçants du port pour les 258 noms maintenant définis seront retirés après le prochain lien PAL.
- État après la ronde de `a731bc4e0` (2026-12-19) : la décomp a poussé les 22 noms `.rodata` propres à la PAL que le port bouchait, en fragments `pal_split` typés (15 unités, 107 objets ; objets mixtes en structures `PalRo_<nom>`, couleurs en octets dans l'ordre retail), avec 0 doublon nouveau dans son analyse de lien PAL. Pas fait de son côté : les trois unités `.rodata` qui commencent à 4 mod 8 et les unités `.rodata` des autres modules (customize, option, movie, story, title, sel, replay, pilotpoint, winning). Reste ouvert pour le propriétaire : les objets PAL à noms USA que d'autres sources de l'hôte définissent déjà, et les 97 noms de données sans aucun symbole PAL. Les remplaçants du port pour ce qui est maintenant défini seront retirés dans un suivi avec un lien PAL.
- État après la ronde de `c3485e8a0` (2026-12-19) : la décomp a poussé la bibliothèque GX pour la PAL en C (`c66bf3e4d`), 175 autres objets `.rodata` propres à la PAL et les branches PAL du titre (`573edfcd3`), et les corrections de typage que le port avait signalées (`c3485e8a0` : mots de couleur en octets, paires `lfd` en `f64`). Reste à faire de son côté : les unités `.rodata` qui commencent à 4 mod 8 (`customize 8E4`, `title A8C`) et le `1000` du titre sans nom, les fonctions du titre sans jumeau USA, et les noms de données sans symbole PAL. À vérifier au prochain lien PAL : la couleur du texte de l'écran de la carte mémoire (bleu foncé au test précédent), et `lbl_1_rodata_970C`, qui n'a pas été analysé.
- État après la ronde de `4e6283bd7` (2026-12-19) : la décomp a poussé le reste du titre PAL (`b1e114414`), les cinq plages `.rodata` qui commencent à 4 mod 8 et les données PAL du titre (`6d0753e83`), et la correction de M-161 (`4e6283bd7`). Non définis sur l'hôte pour le lien PAL : `fn_1_A721C`, `rgn_fn_1_A728C` et `lbl_1_bss_7031C` (PAL `main_rel`, pas encore de C) ; `OSGetEuRgb60Mode` est à fournir par le port (`pal_stubs.c` le fait). Trou connu de son côté : la table de textes du titre `lbl_8_data_62D0` a des lignes de remplissage en allemand, français, espagnol et italien là où le `D564` de la PAL a du vrai texte (104 des 113 lignes), ce qui demande un objet de données PAL.
- État après la ronde de `48de627c9` (2026-12-20) : la décomp a poussé ses outils pour le travail PAL et `arm_files` dans le manifeste des versions (`e8f310f2c`), les données PAL de `customize` et `main_rel` en fragments typés (`f2d93f0ff`), et des branches PAL et du C réservé à l'hôte dans 9 groupes de sources, avec la correction de M-162 (`48de627c9`). M-162 est tirée ; la comparaison des vidages de `fzgx_archive_handles` entre la console et Ryujinx reste à faire. Ouvert côté port pour la PAL : compiler les 19 unités `arm_files` de GFZP01 au lieu de prendre leurs objets USA, et fournir `OSSetEuRgb60Mode`. Ouvert côté décomp, selon sa propre liste : M-043 et M-105, des fonctions PAL qui retombent encore sur l'objet USA, les objets nommés `4ACF8`, `4B804` et `4BEA0` (décision du propriétaire), et le JP, non vérifié. La décomp prévient que définir `fn_8006A3A4` amène les fragments sasnd dans le lien PAL (46 lignes de MEDIUM à HIGH, 6 non définis : `fn_8006331C`, `fn_8005C7C0`, `fn_800643F4`) ; le port dira si son propre lien PAL régresse.
- État après la ronde de `4a92599a1` (2026-12-20) : la décomp a poussé les branches PAL d'une soixantaine de fonctions de plus dont le code PAL diffère (`18ee3c911`), une correction de données (`52529ae38`) et la deuxième version de son `pal_differs.json` avec les classes `equivalent` et `equivalent_initial` (`4a92599a1` ; la seconde reste à relire, seuls ses octets initiaux sont égaux). Ouvert côté port pour la PAL : compiler les 19 unités `arm_files` de GFZP01 et vérifier le lien à 0 non défini et 0 doublon (son analyse de lien ne modélise pas `arm_files`, donc ses lignes HIGH sont contre un lien plus strict), décider qui possède les paires que ses copies d'hôte de `delay_pal36_r2.c` et `sasnd_*_pal42_r*.c` forment avec les branches de `reverb_hi.c` et `sasnd_*.c`, et fournir `OSGetEuRgb60Mode`, `OSSetEuRgb60Mode`, `OSGetLanguage`, `fn_1_4FF78` et `fn_1_50008`. Retenus volontairement de son côté : la lecture de la langue de la console PAL dans `_prolog`, la 4e ligne de langue de l'option `fn_4_A0C`, `fn_1_4A0D8`, `fn_1_BC310`, `fn_1_BA144`, `fn_80021930`, `OSInitAlarm` et `OSResetSystem` (propriétaire). M-043 et M-105 sont inchangées.
- État après la ronde de `1e7d3acd8` (2026-12-20) : la décomp a traité ses propres pendings (ronde 10 de M-160) : `pal_differs.json` en version 3, des branches PAL pour les unités option, `toolkit_b.c`, `fn_1_4FF78` / `fn_1_50008` et `profile.c`, deux audits. Sa table compte 46 fonctions sur du code USA faible sans branche : 14 retenues avec une raison et 32 non triées, qui sont des lignes nouvelles (des fonctions PAL renumérotées par rapport à l'USA, appariées comme jumelles par une ressemblance d'opcodes de 0,9 ou plus, hypothèses pas encore relues). Ouvert côté port pour la PAL : compiler les 43 unités `arm_files` de GFZP01 avec les défines GFZP01 (son manifeste en liste 43 maintenant, et non 19) et vérifier le lien à 0 non défini et 0 doublon, fournir `OSSetEuRgb60Mode` (et les symboles listés dans l'état de `4a92599a1`), et faire les comparaisons de vidages de `fzgx_archive_handles` (M-162) et des mots de lumière (M-161) entre la console et Ryujinx. Dépendances notées par la décomp : `__CARDAccess` et `CARDReadAsync` restent équivalentes par valeur seulement tant que `__CARDPermMask` est en lecture seule ; les bouchons d'hôte des tables d'option `lbl_4_data_D6C`, `DA0` et `11F4` contiennent de l'anglais là où la PAL a quatre langues de plus. Retenus de son côté : `fn_1_4A0D8`, `fn_1_BA144`, `fn_1_BC310`, `fn_1_ACA78`, `fn_1_C24A4`, `OSInitAlarm`, `OSResetSystem`, `fn_80021930`, `fn_8008C124`, la lecture de la langue dans `_prolog`, la 4e ligne de langue de `fn_4_A0C`, les objets `4ACF8`, `4B804` et `4BEA0` (propriétaire), le JP (non vérifié), M-043 et M-105.
- État après la ronde de `e774068e2` (2026-12-20) : la décomp a lu les 32 lignes qu'elle avait laissées non triées (18 branches PAL, 9 jugées sans besoin, 5 retenues) ; sa table compte maintenant 19 fonctions sur du code USA faible sans branche, toutes retenues avec une raison. Ouvert côté port pour la PAL : compiler les unités `arm_files` de GFZP01 avec les défines GFZP01 (les nouvelles branches sont dans `profile.c`, `name_entry.c`, `movie.c` et d'autres unités du même genre), partager l'état de `movie_pal64w_regional.c` avec `movie.c` (les statiques propres au fragment ne sont pas celles que lisent `fn_5_1404` et `fn_5_2E00` sur l'hôte PAL), fournir `OSSetEuRgb60Mode` et les symboles listés dans l'état de `4a92599a1`, et faire les comparaisons de vidages de `fzgx_archive_handles` (M-162) et des mots de lumière (M-161). Répondu à la décomp : `_ctors` n'est pas défini par le port et `__ppc_eabi_init.c` n'est pas dans son lien USA. Pas encore armé de son côté : `fn_1_ADD34` PAL (le chargeur de bannière) ; quatre des nouvelles branches appellent `fn_1_4A0D8`, toujours retenue. Retenues : `fn_1_4A0D8`, `fn_1_BA144`, `fn_1_BC310`, `fn_1_ACA78`, `fn_1_C24A4`, `OSInitAlarm`, `OSResetSystem`, `fn_80021930` et les données AXOut (`fn_800227FC`), `fn_8008C124`, `fn_3_18AC4`, `fn_4_5538`, `fn_5_1468`, `fn_16_3BF4`, la lecture de la langue dans `_prolog`, les objets `4ACF8`, `4B804` et `4BEA0` (propriétaire), le JP (non vérifié), M-043 et M-105.
- État après la ronde de `55c51fd49` (2026-12-21) : la ronde 12 de M-160 de la décomp a armé les aides de texte PAL, le chargeur et le callback de la carte mémoire, les fonctions de l'option, de customize et d'AXOut et les tables de langues PAL du module option ; sa table compte maintenant 9 fonctions sur du code USA faible sans branche, toutes retenues avec une raison, aucune non triée. L'état du film PAL est défini une seule fois dans `movie.c` : le port ne doit pas définir ces 56 noms. Ouvert côté port pour la PAL : compiler les unités `arm_files` (43 dans le manifeste) avec les défines GFZP01, fournir `OSGetEuRgb60Mode` et `OSSetEuRgb60Mode`, `OSGetLanguage` et les symboles listés dans l'état de `4a92599a1`, trouver quels fragments `VI_pal42_r*` un lien PAL prend (les quatre gardent leurs propres `CurrTiming`, `CurrTvMode`, `PreCB` et `PostCB`, que l'audit `splitcopy` de la décomp laisse non triés) et faire les comparaisons de vidages de `fzgx_archive_handles` (M-162) et des mots de lumière (M-161). Pas fait côté décomp : les jumeaux PAL du film (`fn_5_1700` lit un octet à 0x1988 pour la cadence, `fn_5_2184` appelle `OSGetEuRgb60Mode`) ne lisent pas `sRefresh50`, la table de texte PAL de 120 lignes de `main_rel` n'a pas de lecteur, et les tables de customize `lbl_3_data_3C9C` et `lbl_3_data_3A3C` ne portent que l'anglais et le japonais. Risque : `fn_1_ABFD0` PAL boucle sur `CARDGetSerialNo` tant qu'il renvoie -1. Retenues : `fn_1_BA144`, `fn_1_BC310`, `fn_1_ACA78`, `fn_1_C24A4`, `OSInitAlarm`, `OSResetSystem`, `fn_8008C124`, `fn_10_25CB0` de l'option et son appelé, `fn_16_3BF4` (veut un fragment de données), la lecture de la langue dans `_prolog`, la quatrième ligne de langue de `fn_4_A0C`, les objets `4ACF8`, `4B804` et `4BEA0` (propriétaire), le JP (non vérifié), M-043 et M-105.
- État après la ronde de `fdc843ae4` (2026-12-21) : la ronde 13 de M-160 de la décomp a fermé les quatre paires de copies scindées sur l'hôte PAL (`PreCB`, `PostCB`, `CurrTiming`, `CurrTvMode` en objets `common`, `lbl_1_data_3C1E4` faible) ; le port ne définit aucun de ces noms et ne doit pas définir un des quatre noms `common` avec une autre taille. Savoir quels fragments `VI_pal42_r*` un lien PAL prend ne compte plus pour eux. Ouvert côté port pour la PAL, inchangé : compiler les unités `arm_files` avec les défines GFZP01, fournir `OSGetEuRgb60Mode` et `OSSetEuRgb60Mode`, `OSGetLanguage` et les symboles listés dans l'état de `4a92599a1`, vérifier que la couche CARD du port ne peut pas renvoyer -1 sans fin à `fn_1_ABFD0` PAL, et faire les comparaisons de vidages de `fzgx_archive_handles` (M-162) et des mots de lumière (M-161). Pas fait côté décomp : quatre fonctions de customize (`fn_3_12D4`, `fn_3_5500`, `fn_3_8A90`, `fn_3_A12C`) lisent des valeurs PAL que le texte USA n'a pas et n'ont pas de branche (annoncé pour la prochaine ronde), et `fn_1_4F734` est retenue (capacité de paquet de sprites 0x600 en PAL, 0x400 en USA). Retenues comme dans l'état de `55c51fd49` : `fn_1_BA144`, `fn_1_BC310`, `fn_1_ACA78`, `fn_1_C24A4`, `OSInitAlarm`, `OSResetSystem`, `fn_8008C124`, `fn_10_25CB0` de l'option et son appelé, `fn_16_3BF4`, la lecture de la langue dans `_prolog`, la quatrième ligne de langue de `fn_4_A0C`, les objets `4ACF8`, `4B804` et `4BEA0` (propriétaire), le JP (non vérifié), M-043 et M-105.
- État après le travail PAL du port du 2026-12-21 (décomp `fdc843ae4` ; Ryujinx seulement, rien lancé sur une console) : le port compile maintenant les 48 `arm_files` avec les défines GFZP01, fournit `OSGetEuRgb60Mode` et `OSSetEuRgb60Mode` (un drapeau stocké), `PPCMfwpar`, et ne définit plus de noms que les objets PAL de la décomp définissent (122 bouche-trous retirés), et le lien PAL réussit sans symbole indéfini ; aucun des quatre fragments `VI_pal42_r*` n'atteint le lien (le recensement a modélisé leur éviction par le conflit avec le `platform/vi/vi.c` du port ; l'ELF n'a ni `PreCB` ni `CurrTiming`), donc la fusion des symboles communs de la décomp n'est pas exercée. Le NRO PAL n'a pas tourné. Demandes et faits pour la décomp : (1) `font_b_regional.c:1511` déclare `lbl_1_rodata_27B0`, l'étiquette USA ; l'objet PAL est `lbl_1_rodata_2A98` (`lbl_1_rodata_F88_palonly.c`), et le port garde un `--defsym` pour elle tant que la branche PAL ne nomme pas l'étiquette PAL ; (2) le repli USA fournit encore 134 objets et 299 symboles au lien PAL, dont 36 fonctions de `OSAlarm.c` (`OSInitAlarm`), `trk/targimpl.c` (`fn_8008C124`), `main_rel` `camera_c`, `face`, `print`, `rep_memcard`, `rob`, `screen_effect_b`, `spline_e` et `sprite`, et `title/data/lbl_8_data_8420.c` (13 noms `title_data_*`), c'est-à-dire du code PAL qui appelle du code ou des données en disposition USA : ce sont les objets dont une définition PAL remplacerait du texte USA ; (3) `dol/av/mmu.c` (asm en ligne) et `dol/data/lbl_80095EC0.c` (`assets/lbl_80095EC0.inc` absent) ne compilent ni en PAL ni en USA, comme avant ; (4) la boucle de `fn_1_ABFD0` PAL sur `CARDGetSerialNo` a sa réponse côté port : la couche CARD livre maintenant une fin en attente après 4 096 réponses `BUSY` d'affilée ; (5) le titre PAL force `OSSetEuRgb60Mode(0)` au démarrage et le règle de nouveau selon le choix du joueur : avec le VI du port à 60 Hz la table 50 Hz tournerait sous une cadence 60 Hz (non mesuré). Ouvert côté port : un run Ryujinx du NRO PAL, les comparaisons de vidages de `fzgx_archive_handles` (M-162) et des mots de lumière (M-161).
- État après la ronde de `a945a2e00` (2026-12-21 ; rondes 14 et 15 de M-160 tirées ensemble) : le lien PAL mesuré sur cette tête réussit sans symbole indéfini et sans le `--defsym lbl_1_rodata_27B0` du port (retiré : `font_b_regional.c` nomme `lbl_1_rodata_2A98`), 3 709 sources PAL sur 3 711 compilent, et l'archive de repli USA fournit 122 membres (134 à `fdc843ae4`). Réponses aux questions de la décomp : (1) les 36 noms de code ayant le rôle d'hôte `weak_usa_fallback` ou `foreign_only` dans `pal_fallback_units.json` sont ceux que le lien prend dans l'archive USA, par nom : 31 identiques, `OSInitAlarm` et `fn_8008C124` retenues, `fn_1_FA1D8` relue, `fn_1_53830` équivalente, et `fn_1_51564` `differs_without_arm` (un immédiat diffère, `sth r3,-32676(r9)` contre `sth r3,12380(r9)`), la seule des 36 sans verdict ; (2) les 122 membres USA liés définissent 2 742 noms globaux et le fichier en liste 336, donc dites si les autres (étiquettes de données et petites fonctions) sont listés ailleurs ou hors du champ du fichier ; (3) le port donne lui-même 64 noms `lbl_1_data_*` comme bouchons dans `src/compat/pal_stubs.c` (`STUB_DATA`, de `lbl_1_data_42478` à `lbl_1_data_4C63C`), les seuls noms `lbl_*` qu'il définit : quand `usalabel_audit.py` en liste un, c'est le bouchon du port et non une définition manquante. Le programme USA change avec `fn_1_C24A4_string` (correction pour toutes les versions) : un run Ryujinx du NRO heapcheck a atteint une course à l'image 24 900 sans marqueur de faute ; le changement lui-même n'est pas vérifié sur une console. Ouvert côté port, inchangé : un run Ryujinx du NRO PAL, les comparaisons de vidages de `fzgx_archive_handles` (M-162) et des mots de lumière (M-161), et le titre PAL qui force `OSSetEuRgb60Mode(0)` sous le VI à 60 Hz du port. Pas fait côté décomp, d'après son message : 40 lignes `differs` non triées sur les hôtes `usa_block` (main_rel, interview), les remplaçants allemands, français, espagnols et italiens d'interview, six objets PAL à nom USA de `sel_static_disp` (décision du propriétaire), le corps PAL de `fn_1_5233C` encore en texte JP, et 32 fragments PAL qui reprennent des données USA par `FZGX_OWNER`.
- État après la ronde de `3443539d8` (2026-12-21) : M-163 (`fn_1_7AA50`, le plantage de la console en mode histoire du NRO `96c52d0`) est corrigé dans la décomp à `f86b7f99f` et, pour le jumeau PAL, à `3443539d8` ; le run de la console avec le NRO de cette ronde (`ccadb0d`) passe les étapes du mode histoire qui plantaient avec `96c52d0` (`no 'livecam_43.bin'` et `no 'livecam_44.bin'` toujours absents, deux fois chacun). La cause de la courbe vide (et des lignes `no 'livecam_44.bin'`) n'est expliquée d'aucun côté. La décomp dit que les autres sites `[count - 1]` de `screen_effect_b.c` sont signés, et que ses audits n'ont pas été relancés sur tout l'arbre pour le motif `u32` count dans les autres branches PAL : cela reste ouvert jusqu'à la prochaine ronde. Le reste de 1 277 noms que le port a mesuré sur les membres de repli USA (listés par aucun rapport de la décomp et définis par aucune unité PAL) reste à la décomp pour la prochaine ronde (un outil qui compare adresse et octets PAL et USA par nom). Ouvert côté port, inchangé : les comparaisons de vidages de `fzgx_archive_handles` (M-162) et des mots de lumière (M-161), le titre PAL qui force `OSSetEuRgb60Mode(0)` sous le VI à 60 Hz du port, et un run Ryujinx du NRO PAL qui dure (celui de `a945a2e00` s'est arrêté à 28 s de temps émulé sur une demande de terminaison sans marqueur de faute). Ouvert côté décomp, inchangé : les 40 lignes `differs` non triées des hôtes `usa_block`.
- État après les comparaisons de vidages du 2026-12-21 (console contre Ryujinx, rapportées par la session online-determinism) : M-161 (les mots de lumière) et M-162 (`fzgx_archive_handles`, `lbl_1_bss_8B56C`) sont vérifiés au tick 3560 du script VS avec les NRO `96c52d0` (décomp `a945a2e00`) et `e087ceb` (décomp `3443539d8`) : l'arène est identique (0 tranche sur 512), le tableau des lumières et la table des handles d'archive n'ont aucun mot différent. Limites : un script, un tick de vidage, jugé sur les vidages et non sur une ligne de log dédiée. Ce qui diffère encore entre les deux machines n'est pas dans ces entrées : les objets de la file GX (`lbl_8019E18C`, `FifoObj`, `lbl_801A6CD8`), `fzgx_ord_tbl_pool` et `axrna_obj` ; un détecteur pour les objets de la file est ajouté sur la branche online-determinism, et rien n'est envoyé à la décomp pour eux pour l'instant.
- État après la ronde de `919588c0a` (2026-12-21) : M-164 (la table de sous-modes PAL) et M-165 (les pointeurs de la file) sont corrigés dans la décomp ; le lien PAL du port prend la nouvelle table et le run PAL ne s'arrête plus au sous-mode 165, mais il fait une faute après la scène du logo : M-167, le fragment PAL `title_pal46_regional.c` définit la table de scènes du titre `lbl_8_data_318` avec les 12 enregistrements de l'USA alors que la scène `sel50_60` en lit un treizième (demande : donner au fragment la disposition PAL, vérifier les autres fragments PAL du module title). Répondu à la décomp : le port ne lit ni les tables AX `lbl_80164D60` ni l'image DSP `lbl_80126240` (les sources qui lisent la première sont remplacées par les fichiers AX du port et aucune source du port ne nomme l'une ou l'autre), donc aucun fragment PAL n'est nécessaire pour elles côté port. La question 50 / 60 Hz (le titre PAL force `OSSetEuRgb60Mode(0)` sous le VI à 60 Hz du port) ne se mesure qu'une fois l'écran de choix en marche. Retenus pour le propriétaire, inchangés : les objets PAL à nom USA `4ACF8`, `4B804`, `4BEA0` et les six de `sel_static_disp`. Le commit M-166 de la décomp (`fdd1b514c`) n'est pas tiré.
- État après la ronde de `22d7b12f8` (2026-12-21) : M-167 (la table de scènes du titre PAL a le 13e enregistrement) et M-166 sont corrigés dans la décomp ; le run PAL de cet arbre ne saute plus vers `NINTENDO` et fait une faute plus loin, à l'entrée de `fn_1_545B8` (`ord_tbl.c`, prise dans le membre de repli USA) sur un pointeur `lbl_801A66CC` qui ne ressemble pas à une adresse : M-168 (demande : trouver qui écrit la valeur qui ressemble à un flottant dans `lbl_801A66CC` dans le lien PAL, et donner au code `ord_tbl` PAL sa propre unité ou son fragment si la zone de travail PAL diffère). L'écran 50 / 60 Hz n'a toujours pas été montré, donc la question du VI à 60 Hz sous `OSSetEuRgb60Mode(0)` reste ouverte.
- État après la ronde de `9e803249d` (2026-12-21) : les définitions en double de M-168 et M-169 (le remplissage SJCK de `axrna_obj`) sont corrigées dans la décomp et récupérées ; le lien PAL ne tire plus l'`ord_tbl.o` de l'USA, et le run PAL fait une faute au même endroit (`fn_1_545B8`, adresse 0x3F800000), donc M-168 reste ouvert pour la faute, avec la nouvelle ligne de journal `work block` dans l'entrée ; la réponse à la question de la décomp : la ligne de journal donne les bornes de l'arène, `OSGetArenaHi()` comparé à la fin de la zone mappée du port n'a pas été lu, et `0xa5c2ca0` (le bloc de travail) n'est pas la valeur de pointeur que la faute implique. M-169 revient à la vérification console contre Ryujinx de la session online-determinism. L'écran 50 / 60 Hz n'a toujours pas été montré.
- État après la ronde de `2a82aac14` (2026-12-21) : M-168 est corrigé (`GXInit.c` définit `gxData` à 0x5B8 octets comme le PAL, trouvé avec un run du stub GDB sous Ryujinx 1.4.0 : les mots de viewport PAL débordaient sur `lbl_801A66CC`), et un run PAL dépasse maintenant 17,8 s jusqu'au module SELECT et au chargement d'une banque de sons, où M-171 (`fn_800686C4` copie vers une destination 32 bits 0x2f0260) est la nouvelle faute. M-170 (blocs de tas rendus non remis à zéro) est corrigé à `d320513f3`, un commit plus récent de la décomp que cette ronde ne tire pas. L'écran 50 / 60 Hz n'a toujours pas été montré.
- État après la ronde de `a980f8503` (2026-12-21) : M-170 (blocs de tas mis à zéro) et M-171 (adresses de banques de `fn_800678E4` à la largeur d'un pointeur) sont corrigés dans la décomp et récupérés ; le run PAL traverse maintenant les menus jusqu'à une course et la sélection de voiture pendant 337 s sans faute invitée, et les runs USA atteignent une course sans marqueur de faute. Il ne reste aucune entrée PAL ouverte dans la liste du port ; l'écran 50 / 60 Hz n'a toujours pas été regardé, et les images PAL n'ont pas été comparées à la référence du propriétaire.
- État après la ronde de `db735dc8e` (2026-12-22) : la ronde 17 de la décomp (M-172) ajoute quatre audits et des correctifs réservés à l'hôte et n'ouvre aucune entrée dans la liste du port ; M-168 à M-171 restent corrigés. Un run Ryujinx USA (481 s, une course à l'image 24 900) et un run PAL sans entrée (422 s, titre et démo d'attente) ne montrent aucune faute. L'écran 50 / 60 Hz n'a toujours pas été regardé, et les images PAL n'ont pas été comparées à la référence du propriétaire ; les points que la décomp garde pour le propriétaire sont dans son `docs/NRO_REGIONS.md`.
- État après la ronde de `b1272836e` (2026-12-22) : la ronde 18 de la décomp ajoute trois audits et des correctifs réservés à l'hôte et n'ouvre aucune entrée dans la liste du port ; M-168 à M-171 restent corrigés. Un run Ryujinx USA (481 s, une course à l'image 23 400) et un run PAL sans entrée (422 s, titre et démo d'attente) ne montrent aucune faute. L'écran 50 / 60 Hz n'a toujours pas été regardé, l'écran de langue PAL n'a pas été atteint, et les images PAL n'ont pas été comparées à la référence du propriétaire ; les points que la décomp garde pour le propriétaire sont dans son `docs/NRO_REGIONS.md`.
- État après la ronde de `047814407` (2026-12-22) : la ronde 19 de la décomp ajoute un audit des définitions en double, branche cinq audits et fait des correctifs réservés à l'hôte (origine de la manette PAL, tables de collision sur 64 bits, blocs de glyphes, tables du titre PAL) et n'ouvre aucune entrée dans la liste du port ; M-168 à M-171 restent corrigés. Un run Ryujinx USA (484 s, une course dès 91 s) et un run PAL sans entrée (420 s, titre et démo d'attente) ne montrent aucune faute. L'écran 50 / 60 Hz n'a toujours pas été regardé, l'écran de langue PAL n'a pas été atteint, et les images PAL n'ont pas été comparées à la référence du propriétaire ; les points que la décomp garde pour le propriétaire (image DSP PAL, chaînes de langue K7 et autres) sont dans son `docs/NRO_REGIONS.md`.
- État après la ronde de `85cdaeea0` (2026-12-22) : la ronde 20 de la décomp apporte l'image DSP PAL (M4), les chaînes de langue PAL (K7) et la correction de M-173 (paquets de police de `sel_static_disp.c`) ; M-173 est corrigé dans la décomp, sa vérification console contre Ryujinx est celle de la session en ligne. M-174 (couleur de texte par défaut du PAL lue au-delà de `lbl_1_rodata_FD0`, texte bleu foncé de Select Cup, reproduit sous Ryujinx) et M-175 (`fn_1_13F7F8`, ligne 20 de `lbl_1_data_414D8`, une faute invitée sous Ryujinx avec `HostMapped`) sont ouverts, et la décomp les commence sur le mot du propriétaire. Un run Ryujinx USA (482 s, une course dès 61 s) ne montre aucune faute ; le run PAL n'est pas allé au-delà du titre et de la démo d'attente avec l'`auto_input` commun. L'écran 50 / 60 Hz a été vu au démarrage dans les captures PAL (320x180, trop petit pour lire le nombre), l'écran de langue PAL n'a pas été atteint, et les images PAL n'ont pas été comparées à la référence du propriétaire.
- État après la ronde de `0f9133b65` (2026-12-22) : M-174 et M-175 sont corrigés dans la décomp. Sous Ryujinx 1.4.0 avec `HostMapped`, le NRO PAL quitte le titre, reste dans les menus jusqu'à la fin d'un run de 235 s sans faute, dessine le texte de Select Cup dans la couleur claire et dessine `Save changes`. Non exécuté sur la console. L'écran de langue PAL et une course en PAL n'ont pas été atteints, et les images PAL n'ont pas été comparées à la référence du propriétaire.
- État après la ronde de `fbc5b3c4b` (2026-12-22) : M-176 est corrigé dans la décomp, avec deux autres copies de pile (`fn_1_B277C`, `fn_10_23990`) ; sa vérification (tranche 651 de la somme réseau, console contre Ryujinx) est celle de la session en ligne. Un run Ryujinx PAL (333 s, `HostMapped`) passe par Select Mode, Story, le prologue et une sauvegarde sur carte mémoire sans faute. La barre du bas de chaque menu PAL vu dessine `Save changes` à côté de `Return` ; on n'a pas établi si le PAL d'origine le fait. Une course PAL et l'écran de langue PAL n'ont pas été atteints. Le propriétaire rapporte que Y ne fait rien en PAL dans les Options et dans la course Story (console, `1f2bd46`) : le log du port montre que Y arrive au jeu comme `PAD_BUTTON_Y` ; cause non trouvée.
- État après la ronde de `42d454bf0` (2026-12-22) : l'indication `Save changes` à côté de `Return` en PAL était un défaut de l'hôte (mots de drapeaux USA passés à `fn_1_13ABA8`), corrigé dans la décomp et vérifié sous Ryujinx. Une course PAL a été atteinte sous Ryujinx ; l'écran de langue PAL ne l'a pas été. Le bouton Y reste ouvert : la décomp n'a trouvé aucune différence PAL sur le chemin des entrées (`PADRead`, `fn_1_1304`, `fn_1_3308`, affectations par défaut identiques à l'octet en PAL et USA) et propose des points de log dans `car.c`, `input_update_buttons` et `fn_1_BC04` ; ce que Y fait en USA aux deux endroits nommés par le propriétaire n'est pas établi. Les appuis sur Y du propriétaire dans les menus étaient sur les écrans de réglages de la manette (mode 3, sous-modes 77 et 83).
- État après la ronde de `537217cfe` (2026-12-27 ; ronde 930) : la décomp a corrigé l'écran de profil PAL (l'hôte indexait la table de constantes PAL avec les numéros de mots USA : `fn_16_6834` renvoyait 0 pour chaque ligne, `fn_16_6B24` dessinait son texte à l'échelle -70 ; nouvelle référence `rgn_lbl_16_rodata_154`) et dix fonctions dont la copie n'avait pas le code PAL (movie `fn_5_4C8`, sel `fn_10_24BD0` et `fn_10_1E67C`, winning `fn_15_5460` et `fn_15_5730`, option `fn_4_40C4`, `fn_4_82A0` et `fn_4_7DEC`, main_rel `fn_1_2EBB8`, story `fn_7_3AB0`). Ouvert côté décomp : la table des chapitres du mode story répète le texte anglais dans ses cinq colonnes de langue. Lié par le port, non exécuté.
- État après la ronde de `d6e47122c` (2026-12-27) : la table des chapitres du mode story est **corrigée** côté décomp. `lbl_7_rodata_0` contient désormais le texte des cinq langues PAL (`include/story/chapters_pal.inc`, généré depuis l'objet retail, hôte seulement ; le port lie la définition de `story_mode_pal35_regional.c`). Dans l'ELF PAL lié, les cinq emplacements de titre du chapitre 1 contiennent cinq langues. Vu sous Ryujinx à `910998169` : le choix des chapitres en dessine le Prologue et le chapitre 1 en anglais ; les autres langues et les textes de missions n'ont pas été vus. Ouvert côté décomp : au chapitre 4, `triggers[3]` de la retail PAL a 3 enregistrements de moins que le tableau USA `lbl_7_data_6E40` qu'exécute le build PAL ; `palstrings.py` de la décomp signale toujours « Select a level. », « NEW! » et `lbl_7_data_13F74`, hors de cette table.
- État après la ronde de `d7054f7dd` (2026-12-27) : le `triggers[3]` du chapitre 4 PAL est **corrigé** côté décomp (les 827 enregistrements d'origine, hôte seulement). Lié, non exécuté. Rien à changer dans le port.
- Bouton Y, ouvert (2026-12-22, console, NRO PAL `d5381e8`) : le log du propriétaire montre Y arrivant au jeu, et fonctionnant sur les écrans de choix de machine et de circuit et dans une course Practice. Sur l'écran Customize de la manette (mode 3, sous-mode 83), le propriétaire est entré dans deux lignes avec A et a pressé Y ; ni gauche ni droite n'a été pressé pendant qu'une ligne était en cours de réglage. Lecture de `fn_4_6720` par la décomp (lot P6, aucun source changé) : cet écran ne lit que la croix, A et B, une affectation se choisit en faisant défiler avec gauche et droite, les lignes 0 à 3 n'acceptent pas Y et les lignes 4 à 8 l'acceptent, en USA comme en PAL. Le propriétaire rapporte que Y ne peut pas être réassigné ; que gauche et droite changent la valeur sur la console n'est pas établi.
- État après la ronde de `fdd1b514c` (2026-12-21) : M-166 (le remplissage des enregistrements de la réserve) est corrigé dans la décomp et tiré ; les rapports probe, probe_compat, link et abi sont ceux de `919588c0a` à la tête près (3 863 fichiers sur 3 865, abi-check 881). Un run Ryujinx du NRO heapcheck USA a atteint une course (mode 9, sous-mode 140) à l'image 3 600 sans marqueur de faute ; Ryujinx a ensuite noté une demande d'arrêt à 138 s, comme le run de `919588c0a` finissait à 166 s, cause non établie. M-165 et M-166 ne sont pas encore vérifiés par un run console contre Ryujinx. Ouverts, inchangés : M-167 et les points de l'état de `919588c0a`.
- Non demandé : le JP (pas d'`orig/GFZJ01` ici), le NRO multi-région de `docs/NRO_REGIONS.md` : cette expérience est un NRO par version.
- Vérification : `make game-nro FZGX_VERSION=GFZP01` du port se lie avec 0 symbole non défini et 0 doublon ; un disque PAL démarre alors sur la console (son log, avec le stamp, tranche).
### M-161 · Déterminisme (jeu en ligne) : des objets lumière locaux portent des mots non initialisés dans le tableau de lumières du jeu, donc la mémoire du jeu diffère d'une exécution et d'une machine à l'autre, à `a731bc4e0`

- HEAD de la décomp : `a731bc4e0` · Statut : corrigé dans la décomp à `4e6283bd` (`fn_1_7BB80` efface sur l'hôte les trois mots réservés de sa copie, une correction pour les quatre appelants ; objets MWCC inchangés), récupéré ici à la ronde de `4e6283bd7` (le port le compile ; la course heapcheck de cette ronde ne montre aucune faute), vérifié sur la console contre Ryujinx avec les vidages de déterminisme (au tick 3560 du script VS, le tableau des lumières, dans la tranche d'arène 320, la seule qui différait avant la correction, est identique avec les NRO `96c52d0` et `e087ceb` ; un script et un tick de vidage, jugé sur les vidages, rapporté par la session online-determinism, voir les troisième et cinquième runs console contre Ryujinx d'ARCHITECTURE) (trouvé le 2026-12-19 ; sans effet sur le dessin ; mesuré par les vidages mémoire complets du port, Switch contre Ryujinx) · Preuve côté port
- Catégorie : octets de pile non initialisés copiés dans la mémoire du jeu (déterminisme du jeu en ligne, pas un crash).
- Symptôme (2026-12-19, NRO `45d60f2`, mode déterministe, le même script VS à deux joueurs sur la console et sur Ryujinx) : au tick 3560 les blocs des concurrents et l'état aléatoire concordent, et les seuls mots de l'arène qui diffèrent sont ceux à +0x0 et +0x8 des objets lumière rangés à `arena+0x14003c0` (10 mots).
- Établi (source) : la disposition interne de `GXLightObj` commence par `u32 reserved[3]` (`src/dol/gx/GXLight.c:24`), qu'aucune fonction `GXInitLight*` n'écrit. `src/rel/main_rel/spline_d.c:117` déclare un `LightObj_F75D8 obj;` local, remplit sa couleur, sa position, sa direction et son atténuation, puis le passe à `fn_1_7BB80` (`:164`), qui copie l'objet entier dans le tableau de lumières (`src/rel/main_rel/light.c:196`, `lbl_1_bss_6D7C4[...] = *obj`). Les mots réservés valent ce que la pile contenait.
- Autres appelants de `fn_1_7BB80` avec un objet local (même forme, non mesurés) : `car_test.c:1194`, `car_colchg/car_colchg.c:802`, `customize/emb_memcard_b.c:2099`. `winning/winning.c:2961` (et ses fragments PAL) et `interview/interview.c:144970` passent des objets en bss, qui partent de zéro.
- Demande : sous `!__MWERKS__`, mettre à zéro les objets lumière locaux avant de les remplir (`= {0}` ou `memset`), ou faire effacer par `fn_1_7BB80` les trois mots réservés de sa copie sur l'hôte. Les deux laissent la build GameCube inchangée.
- Vérification : deux exécutions du même script déterministe (la console et Ryujinx) ne montrent aucun mot de lumière différent dans le vidage au tick 3560 (`state_diff.py --dumps`) : fait sur la console contre Ryujinx (2026-12-21, voir le statut) ; `ninja` -> `16 files OK`.
### M-162 · Table des handles d'archive (`archive.c`) : un écrivain parcourt `lbl_1_bss_8B56C` avec un pas de 8 octets alors que les autres utilisent les entrées de 16 octets du LP64, donc un pointeur tombe sur le handle d'une autre entrée, à `4e6283bd7`

- HEAD de la décomp : `4e6283bd7` · Statut : corrigé dans la décomp à `48de627c` (la table de l'hôte est un objet à part, `fzgx_archive_handles[12]` dans `archive.c`, que les trois vues utilisent ; en LP64 les 0x68 octets de `lbl_1_bss_8B56C` ne tenaient pas 12 entrées de 16 octets ; objet MWCC inchangé), récupéré ici à la ronde du 2026-12-20, comparé par le script de vidages, console contre Ryujinx, au tick 3560 du script VS : avec le NRO `96c52d0` la tranche de la table d'archive (634) ne diffère plus, avec `e087ceb` `fzgx_archive_handles` (0xc0 octets) et `lbl_1_bss_8B56C` (0x68 octets) ont 0 mot qui diffère ; un script et un tick de vidage, jugé sur les vidages, rapporté par la session online-determinism, voir les troisième et cinquième runs d'ARCHITECTURE ; une comparaison de vidages surveille maintenant `fzgx_archive_handles` (trouvé le 2026-12-19 par les vidages Switch contre Ryujinx du port ; aucun crash vu) · Preuve côté port
- Catégorie : un pas LP64 incohérent entre des vues d'une même table (la famille des dispositions 32 bits gardées sur une table de pointeurs).
- Symptôme (2026-12-19, NRO `58c621d`, mode déterministe, le même script VS sur la console et sur Ryujinx, vidages au tick 3 560) : le mot à `lbl_1_bss_8B56C + 0xC` vaut `7` sur la console et `0` sur Ryujinx, avec `0xffffffff` à `+0x8` des deux côtés : la moitié haute d'un pointeur (les adresses de l'image de la console sont `0x7_xxxxxxxx`, celles de Ryujinx sous 4 Gio) restée sous un handle de 32 bits.
- Établi (source) : la table compte 12 paires clé/handle. `archive.c:2564` la lit comme `{ void *key; s32 handle; }` (16 octets par entrée en LP64) et `archive.c:2269-2271` comme des paires `uptr` (`[slot * 2]`, 16 octets aussi), mais `fn_1_12D404_alloc` (`archive.c:2473-2475`) avance de `(u8 *)&lbl_1_bss_8B56C + i * 8`, la taille d'une entrée GameCube : en LP64 son entrée `i` est la moitié de l'entrée `i / 2`, donc elle peut prendre le handle de l'entrée 0 pour une clé libre, écrire un pointeur de 8 octets sur ce handle et son rembourrage (`unk_0`), et écrire `unk_4 = 0` sur la moitié basse de la clé suivante. `include/rel/main_rel/archive.h:48-52` type la table `{ uptr unk_0; u32 unk_4; ... }`.
- Demande : sous `!__MWERKS__`, donner à `fn_1_12D404_alloc` la même entrée de 16 octets que les deux autres vues (indexer le tableau `fn_1_12DAEC_Handle`, ou `[i * 2]` comme `fn_1_12D354`), et dire si la table de 0x60 octets contient encore 12 entrées sur l'hôte (12 x 16 = 0xC0). Garder `ninja` à `16 files OK`.
- Vérification : les vidages console et Ryujinx du même script déterministe ne montrent aucun mot différent dans `lbl_1_bss_8B56C` : fait au tick 3560 (2026-12-21, voir le statut) ; `ninja` -> `16 files OK`.

### M-163 · `fn_1_7AA50` (`screen_effect_b.c`) : `keys[count - 1]` avec un `count` `u32` à 0 indexe 0xFFFFFFFF entrées en LP64 (le PPC32 reboucle sur `keys[-1]`), la console plante en mode histoire, à `a945a2e00`

- HEAD de la décomp : `a945a2e00` · État : corrigé dans la décomp à `f86b7f99f` (`fn_1_7AA50` retourne en tête sur l'hôte, sous `#ifndef __MWERKS__`, quand une des cinq courbes a `count == 0` ; le texte MWCC ne change pas) et `3443539d8` (le même garde dans `screen_effect_b_pal56w_regional.c`, le seul fichier PAL qui la définit) ; vérifié par un banc natif x86-64 (l'ancien texte plante, le nouveau retourne sans toucher à l'état) et sur la console avec le NRO `ccadb0d` (journal du 2026-12-21, première ligne `v0.1.0-rc1-40-gccadb0d`) : les étapes du mode histoire qui chargeaient `fze.story.rel` avec `no 'livecam_44.bin'` (et `no 'livecam_43.bin'`) deux fois et plantaient avec `96c52d0` passent maintenant à la course (mode 9, sous-mode 140), le journal atteint l'image 10 800 et finit par `Shutdown complete` ; le journal ne dit pas si le garde a été pris
- Catégorie : arithmétique d'index non signée qui reboucle sur une adresse 32 bits et pas sur une adresse 64 bits.
- Symptôme (console, 2026-12-21, NRO `96c52d0`, stamp `v0.1.0-rc1-37-g96c52d0, linked 2026-12-21T15:44Z`) : mode histoire, le deuxième chargement de `fze.story.rel` après le film ; le journal dit `no 'livecam_44.bin'` et `no 'livecam_ball_44.bin'` deux fois chacun, puis `CRASH exception 0x101: far 0x15bcec0a10, pc elf+0x16879c, lr elf+0x168d08, esr 0x92000005`. Résolu avec l'ELF de ce build : `fn_1_7AA50`, appelée par `fn_1_79948`, `fn_1_7ACDC`, `fn_1_30054`, `fn_1_36330`, `fn_1_3F038`, `fn_7_1544`, `fn_1_ECC`.
- Établi : l'instruction qui plante est le `ldr s31, [x2, #4]` qui lit `.time` de la dernière clé d'une courbe, avec `x2 = keys + (count - 1) * 20` ; les registres donnent `keys` = 0x1bcec0a20, un pas de 0x14 et `x2` = 0x15bcec0a0c, soit un écart de 0xFFFFFFFF x 20, donc `count` vaut 0 et `count - 1` vaut 0xFFFFFFFF, étendu par des zéros. `screen_effect_b.c:1772` déclare `fn_1_7AA50_Curve { u32 count; fn_1_7AA50_Key *keys; }` et `fn_1_7AA50` (`:1777`) lit `c[i].keys[c[i].count - 1].time` pour cinq courbes. En PPC32 le décalage en octets reboucle sur `keys[-1]`, une lecture valide ; en LP64 il tombe à 85 Go. Pourquoi une courbe a `count` à 0 ici n'est pas établi ; la copie Ryujinx du disque du propriétaire n'a aucun fichier `livecam_4*`. La source de `fn_1_7AA50` n'a pas changé depuis la ronde `r840` : l'étape du mode histoire a été atteinte pour la première fois sur la console.
- Demande : indexer avec un compte signé sous `!__MWERKS__` (`(s32)c[i].count - 1`, qui lit `keys[-1]` comme le PPC32) ou garder `count == 0`, et regarder les autres locales `u32 count` qui alimentent un index `[count - 1]` (`screen_effect_b.c:695` et `:1652`).
- Vérification : l'étape du mode histoire avec cette mise en place passe `fn_1_7AA50` sur la console ; `ninja` -> `16 files OK`.

### M-164 · PAL : le titre demande le sous-mode 0xa5 (la scène de choix 50 / 60 Hz) et la table de sous-modes de l'hôte est celle de l'USA, où 0xa5 est `SMD_TITLE_BOTTOM` avec des gestionnaires vides, à `3443539d8`

- HEAD de la décomp : `3443539d8` · État : corrigé dans la décomp à `919588c0a` (le `.data` 0x820 de la PAL a 201 entrées, l'USA 200 : `SMD_OPTION_LANGUAGE` insérée à 80, `SMD_OPTION_DMY1` retirée, `SMD_TITLE_SEL50_60` insérée à 165, donc 80..84 et 165..199 de l'USA bougent de +1 ; le nouveau fragment `src/rel/main_rel/data/regional/lbl_1_data_820_palonly.c` définit `lbl_1_data_7C0[201]` ; numéros de sous-modes de l'hôte corrigés, et la scène Language de la PAL est du C hôte) ; le lien PAL du port prend le fragment (118 membres de repli USA au lieu de 122) ; le run Ryujinx de ce NRO ne reste plus au sous-mode 165 et fait une faute après la scène du logo, voir M-167
- Catégorie : une table propre à une version prise dans l'objet USA sur un lien PAL (la numérotation d'une table diffère entre versions).
- Symptôme (Ryujinx, 2026-12-21, NRO PAL lié depuis l'arbre de `3443539d8`, stamp `v0.1.0-rc1-37-g96c52d0-dirty`, disque `GFZP01`, deux runs) : le journal du jeu passe au mode 10, sous-mode 158 (`SMD_TITLE_LOGO`) vers 9 s, puis au sous-mode 165 vers 15 s et y reste jusqu'à la fin de l'émulateur, à 60 images par seconde avec un draw de 6 sommets par image (un écran vide) ; le run du 2026-12-19 sur l'ancienne décomp allait de 158 à 154 (`SMD_TITLE_MEMCARD`).
- Établi (source, journal) : `title.c:7990` (sous `VERSION_GFZP01`) met `lbl_1_bss_96A = lbl_1_bss_7031C.unk_0 != 0 ? 0xa5 : 0x99` après la scène du logo, et `title.c:8036` met `unk_0` selon que `VIGetTvFormat()` vaut 1 ou 5 ; le port renvoie 5 (`EURGB60`) pour un disque PAL à 60 Hz et 1 (`PAL`) à 50 Hz (`src/platform/vi/vi.c:84`), donc les deux prennent la branche 0xa5, comme une console PAL. Dans la table `lbl_1_data_7C0` (`src/rel/main_rel/data/lbl_1_data_7C0.c`, 200 entrées de 0x2C octets, `.data` 0x7C0 de l'USA retail) l'entrée 165 est `SMD_TITLE_BOTTOM` avec les gestionnaires vides `fn_1_12B4`, `fn_1_12FC`, `fn_1_1300`, donc le sous-mode 165 n'exécute rien. `title.c:8701-8702` dit que la table de scènes de la PAL (`lbl_8_data_318`) a une treizième entrée `sel50_60` après les douze de l'USA, et `prog.c:665` décrit cet écran (un choix avec un compte à rebours de (600 - `unk_4`) / 60 + 1). Dans le lien PAL du port `lbl_1_data_7C0` n'est pas un objet PAL : la carte de lien la montre prise dans le membre de repli USA `rel__main_rel__data__lbl_1_data_7C0.o` pour `rel__main_rel___prolog.o` ; le `symbols.txt` de la PAL la met à `.data` 0x820 sans taille, et `pal_fallback_units.json` la liste `unknown` ("bytes are not compared").
- Non établi : en quoi la table PAL diffère de celle de l'USA (l'entrée en plus à 165 et la numérotation des entrées suivantes sont une déduction de `title.c:8702`, pas lues dans les octets retail), et si la scène `sel50_60` tourne une fois la table PAL en place.
- Demande : une version hôte PAL de `lbl_1_data_7C0` (noms, pointeurs de gestionnaires, nombre) lue dans les octets retail PAL, pour que le sous-mode 0xa5 choisisse la scène `sel50_60` ; et une vérification que chaque constante `lbl_1_bss_96A` / `next_submode` des sources compilées pour la PAL utilise la numérotation PAL (`title.c`, `customize`, `interview`, `_prolog` et les autres appelants de `fn_1_ECC`), car les entrées après 165 peuvent être décalées d'un cran.
- Vérification : un run Ryujinx du NRO PAL quitte le sous-mode 165 pour l'écran de choix (un écran dessiné, pas un draw de 6 sommets) et continue vers le titre ; `ninja` -> `16 files OK`.

### M-165 · `GXSetCPUFifo` (`GXFifo.c`) range les pointeurs de FIFO dans les registres PI avec le masque `0x3FFFFFFF` du retail, les lecteurs les relisent par `FZGX_GX_CPU_POINTER` : en LP64 l'aller-retour donne NULL sur la console et une dérive sur Ryujinx, à `3443539d8`

- HEAD de la décomp : `3443539d8` · État : corrigé dans la décomp à `919588c0a` (`GXSetCPUFifo` et `GXSetGPFifo`, dans `GXFifo.c`, `GXFifo_r2.c`, `GXFifo_pal57_r1.c` et `_r2.c`, rangent la base / fin / écriture PI et les moitiés basse / haute CP par `FZGX_GX_ADDRESS` hors MWCC ; expressions MWCC inchangées ; le banc natif de la décomp avec une arène au-dessus de 4 Gio donne 0x19b39e40 contre 0x11e9b000 mappé pour l'ancien texte et des valeurs égales pour le nouveau) ; récupéré ici à la ronde du 2026-12-21, un run Ryujinx du NRO heapcheck USA a atteint une course sans faute  ; vérifié console contre Ryujinx 1.4.0 (2026-12-21, NRO `0eb425e`, décomp `fdd1b514c`, le script VS) : le détecteur de file note les mêmes mots de `FifoObj`, `lbl_8019E18C`, `lbl_801A6CD8` et de la table des images sur les deux machines à chaque tick commun (247 lignes), et les tranches 632/633 de la somme réseau ne diffèrent plus (5 ticks chacune avant) ; un seul script, voir le neuvième run console contre Ryujinx d'ARCHITECTURE
- Catégorie : une conversion pointeur vers adresse matérielle faite avec le masque du retail d'un côté et la table de la plateforme de l'autre (LP64).
- Symptôme (2026-12-21, NRO `669e8bd` sur la console et sur Ryujinx 1.4.0, mode déterministe avec le détecteur FIFO du port, le même script VS des deux côtés) : les logs se séparent au tick 2. Sur la console, la base, la fin et les pointeurs de lecture et d'écriture de `FifoObj` passent à 0 et le pointeur d'écriture de `lbl_8019E18C` à 0 (son compte vaut alors `0xe66461c0`) ; ensuite ils valent 0 ou le premier octet de l'arène. Sur Ryujinx, chaque pointeur de FIFO avance d'exactement `0x1be40` à chaque sauvegarde (`arène+0x1e9b000`, `+0x1eb6e40`, `+0x1ed2c80`). Les objets FIFO du jeu (tranches 632/633 et 648/649 de la somme réseau) diffèrent entre les deux machines à chaque période, et les deux tiennent des pointeurs faux.
- Établi (source, journal) : `GXFifo.c:109-111` et `:122-124` (`GXSetCPUFifo`) écrivent `__piReg[3]`, `[4]` et `[5]` sous la forme `(uptr)fifo->base & 0x3FFFFFFF` (et de même pour `end` et `write_ptr` avec les bits d'alignement), alors que `__GXSaveCPUFifoAux` (`:175-177`, `:182`) et `GXGetFifoPtrs` (`:210`, `:216`) les relisent par `FZGX_GX_CPU_POINTER`, qui hors MWCC est la table d'adresses GX du port (`include/dolphin/gx_platform.h:20`). Sur l'hôte le masque garde les 30 bits bas d'un pointeur 64 bits, ce qui n'est pas une adresse GX. L'arène de Ryujinx à `0x20001be40` laisse `0x1be40`, une adresse GX dans l'arène, donc un pointeur revient `0x1be40` plus loin à chaque aller-retour ; l'arène de la console (à `0x117c9ee40` dans ce run, à un autre endroit à chaque lancement) laisse `0x17c9ee40`, hors de la table GX, donc il revient NULL. Les nombres du journal correspondent exactement.
- Non établi : ce qui lit encore ces pointeurs (la comptabilité de FIFO du jeu dans `avsystem.c:241-244` utilise `lbl_801A6CD8`, qui les suit), et si d'autres sources GX rangent un pointeur avec le masque du retail là où un lecteur le relit par la table.
- Demande : dans `GXSetCPUFifo` (les deux branches), ranger `FZGX_GX_ADDRESS(fifo->base)`, `FZGX_GX_ADDRESS(fifo->end)` et `FZGX_GX_ADDRESS(fifo->write_ptr)` avec les mêmes bits d'alignement (`& 0x3FFFFFE0 & 0xFBFFFFFF` sur le pointeur d'écriture), la table que `gx_platform.h` fournit pour cela, pour que l'aller-retour soit exact sur l'hôte ; sous MWCC `FZGX_GX_ADDRESS` est le masque du retail, le code objet ne change pas. Tout autre rangement d'un pointeur de FIFO dans un registre que les lecteurs relisent par la table, de la même façon.
- Vérification : le détecteur FIFO du port note les mêmes pointeurs de `FifoObj` et de `lbl_8019E18C` à chaque tick sur la console et sur Ryujinx, et les tranches 632/633 et 648/649 de la somme réseau ne diffèrent plus ; `ninja` -> `16 files OK`.

### M-166 · `fn_1_548AC` (`ord_tbl.c`) rend la mémoire de la réserve telle que les images d'avant l'ont laissée, et le remplissage LP64 d'`ObjPutNode` après `unk_3C` garde les octets hauts d'un ancien pointeur, si bien que la réserve diffère entre deux machines, à `3443539d8`

- HEAD de la décomp : `3443539d8` · État : corrigé dans la décomp en `fdd1b514c` (`fn_1_548AC` efface la taille arrondie qu'il rend avec `__builtin_memset` sous `!FZGX_RETAIL_LAYOUT`, si bien que chaque enregistrement de la réserve part à zéro, remplissage compris ; seul allocateur de la réserve ; texte MWCC inchangé ; le harnais natif de la décomp avec une réserve préremplie de 0xAB donne 160 octets non nuls dans l'enregistrement de 0xA0 pour l'ancien texte, 0 pour le nouveau), tiré ici à la ronde de `fdd1b514c` (2026-12-21 ; un run Ryujinx du NRO heapcheck USA a atteint une course sans faute)  ; vérifié console contre Ryujinx 1.4.0 (2026-12-21, NRO `0eb425e`, le script VS) : le détecteur de réserve ne trouve aucun mot semblable à une adresse sur la console (0 aux ticks 300, 3000 et 3900 ; 9 à 3000 et 3900 avec `e54fe6a`), le détecteur de tranche aucun morceau différent de la tranche 640, et les tranches 640/641 de la somme réseau ne diffèrent plus (3 et 5 ticks avant) ; un seul script, voir le neuvième run console contre Ryujinx d'ARCHITECTURE. Avant la correction, le huitième run console contre Ryujinx d'ARCHITECTURE (NRO `e54fe6a`) a trouvé lui aussi les morceaux différents de la tranche 640 au début de la réserve (le remplissage des enregistrements 4 et 5)
- Catégorie : un remplissage non initialisé que crée une disposition plus large sur l'hôte, dans un enregistrement alloué dans une mémoire réutilisée (LP64 ; sans effet sur le jeu, une différence en mémoire entre deux machines).
- Symptôme (2026-12-21, NRO `d1fbad4` sur la console et sur Ryujinx 1.4.0, mode déterministe avec le détecteur de réserve du port, le même script VS des deux côtés) : la tranche 641 de la somme réseau (`fzgx_ord_tbl_pool`) diffère entre les machines à chaque période. Le détecteur note les mêmes 16 valeurs des deux côtés, au même tick et au même décalage de la réserve, avec les mêmes mots voisins au bit près ; un seul mot de 8 octets par enregistrement de 0xa0 octets diffère, dont les 16 bits bas valent 0 ou 1 et dont les autres octets sont les octets hauts d'une adresse de l'image ou de l'arène (`image+0x143000` sur la console pour `image+0x140000` sur Ryujinx, `arène+0xd101c1` pour `arène+0xd141c1`).
- Établi (source, compilateur, journal) : les enregistrements sont des `ObjPutNode` (`include/rel/main_rel/objput_node.h:58-66`), alloués par `fn_1_548AC(sizeof(ObjPutNode))` en `objput.c:167`, `:216`, `:330` et `:368`. Compilé pour l'hôte avec devkitA64 et l'en-tête de la décomp, `sizeof(ObjPutNode)` vaut 0xa0, `mtx` à 0x18, `unk_3C` (`u16`) à 0x48, `state` à 0x50 : les octets 0x4A à 0x4F sont du remplissage. Les appelants écrivent `unk_3C` (`objput.c:173`, `:222`, `:336`, `:374`) et les champs autour, jamais le remplissage, et `fn_1_548AC` (`ord_tbl.c`) rend les octets suivants de la réserve sans les effacer ; la réserve est rembobinée à chaque image (`fn_1_54848`). Le remplissage garde donc les octets hauts d'un pointeur qu'une allocation précédente avait rangé à cette adresse, et les pointeurs diffèrent d'une machine à l'autre. Dans les journaux du détecteur, les 6 octets sont exactement ceux d'une adresse de l'image ou de l'arène sur chaque machine.
- Non établi : si d'autres enregistrements alloués dans la réserve ont leur propre remplissage (tout enregistrement dont un champ est plus étroit que l'alignement du suivant en a), et si les 2 octets de remplissage du retail après `unk_3C` à 0x3E portent aussi des restes (sans effet sur une seule machine).
- Demande : sur l'hôte, effacer ce que rend `fn_1_548AC` (`memset` de la taille arrondie avant de rendre le pointeur, sous `!FZGX_RETAIL_LAYOUT` comme son arrondi), pour que tout enregistrement alloué dans la réserve commence à zéro quel que soit son remplissage ; ou effacer le remplissage d'`ObjPutNode` aux quatre endroits d'allocation. Sous MWCC rien ne change.
- Vérification : le détecteur de réserve du port ne note plus de mot en forme d'adresse dans les `ObjPutNode`, et la tranche 641 de la somme réseau ne diffère plus entre la console et Ryujinx ; `ninja` -> `16 files OK`.

### M-167 · PAL : la table de scènes du titre `lbl_8_data_318` de `title_pal46_regional.c` a les 12 enregistrements de l'USA, la scène `sel50_60` lit au-delà et le programme saute sur le texte « NINTENDO », à `919588c0a`

- HEAD de la décomp : `919588c0a` · État : corrigé dans la décomp à `22d7b12f8` (`title_pal46_regional.c` porte la branche hôte de `title.c` : un type à 13 enregistrements, `rgn_lbl_8_data_318` = « sel50_60 » et le treizième enregistrement avant les 23 mots de fin ; l'objet hôte fait 0x200 octets, 0x1e0 avant ; texte MWCC identique) ; le run PAL de cet arbre ne saute plus vers `NINTENDO` et fait une faute plus loin, voir M-168
- Catégorie : un fragment qui garde la disposition USA d'une table alors que le code PAL indexe un enregistrement de plus.
- Symptôme (Ryujinx 1.1.1375, 2026-12-21, NRO PAL lié depuis l'arbre de `919588c0a`, stamp `v0.1.0-rc1-64-g7b96551-dirty, linked 2026-12-21T19:35Z`) : le jeu passe au mode 10, sous-mode 158 (`SMD_TITLE_LOGO`) vers 16 s, dessine un quad (1 draw de 6 sommets par image), et vers 23 s le processeur invité saute à l'adresse 0x4F444E45544E494E, les huit octets ASCII `NINTENDO` lus comme un pointeur : `Invalid memory access` dans Ryujinx. La pile invitée, résolue avec l'ELF de ce build, est `fzgx_rel_main_rel__prolog` (l'appel de gestionnaire `lbl_1_data_7C0[...]`) avec le registre de lien dans `fn_1_ECC`.
- Établi (carte de lien, source) : dans le lien PAL `lbl_8_data_318` est définie par `rel__title__title_pal46_regional.o` seul (`pal_ownership_GFZP01.json` : un définisseur, `rel/title/title_pal46_regional.c`, un fragment), de taille 0x1e0 = 12 enregistrements de 32 octets (nom, init, update, fin) plus 96 octets de fin. `title_pal46_regional.c:632` la définit en `Data_lbl_8_data_318`, la disposition USA. `title.c:998` (sous `VERSION_GFZP01`) définit la disposition PAL `Data_lbl_8_data_318_pal`, 13 enregistrements (le treizième est `sel50_60` avec `fn_8_2454`, `fn_8_2494`, `fn_8_24DC`) et 23 mots de fin, 0x1fc octets ; `title.c` n'est pas le définisseur dans le lien PAL. L'ELF PAL à `lbl_8_data_318 + 0x180` (où le treizième enregistrement doit commencer) contient la fin : les demi-mots `0x2B200000`, `0x012C0006` et, à `+0x188`, le texte `NINTENDO`, qu'un démarrage de scène lit comme `name` et `init`. C'est cohérent avec la nouvelle table de sous-modes de la ronde 16 qui envoie le titre PAL au sous-mode 0xa5, la scène `sel50_60` (enregistrement 12) ; le saut n'est pas journalisé à cet instant (la dernière ligne `state:` avant lui indique encore le sous-mode 158).
- Demande : donner au fragment (ou à l'unité que prend le lien PAL) la disposition PAL de `lbl_8_data_318` : le treizième enregistrement `{nom "sel50_60", fn_8_2454, fn_8_2494, fn_8_24DC}` avant la fin, comme `title.c:998-1060` l'a ; et chercher les autres fragments PAL du module title qui gardent une table à la taille USA que le code PAL indexe plus loin (les noms `lbl_8_data_2B4` à `lbl_8_data_310`, les chaînes de noms de scènes).
- Vérification : un run Ryujinx du NRO PAL passe le sous-mode 165 et dessine l'écran de choix 50 / 60 Hz ; `ninja` -> `16 files OK`.

### M-168 · PAL : `fn_1_545B8` (le membre de repli USA de `ord_tbl.c`) déréférence le pointeur `lbl_801A66CC` et le run PAL fait une faute à 0x3F800000, à `22d7b12f8`

- HEAD de la décomp : `22d7b12f8` · État : les définitions en double sont corrigées dans la décomp à `835903a67` (`font_c_regional.c` définit `fzgx_ord_tbl_order` et `lbl_1_bss_64710` et porte la remise à zéro de M-166, donc le lien PAL n'a plus besoin du membre USA : vérifié, le lien de `9e803249d` ne tire plus `rel__main_rel__ord_tbl.o`) ; la faute elle-même n'est pas corrigée, la faute elle-même venait de `gxData` (la vraie cause de M-168, trouvée avec un run du stub GDB et la question de la décomp sur l'ordre du lien) : le membre de repli USA `dol__data__gxData.o` le faisait de 0x500 octets, le GXData PAL en fait 0x5B8, et les mots de viewport PAL débordaient sur `lbl_801A66B0`, `lbl_801A66C8` et `lbl_801A66CC` ; corrigé dans la décomp à `2a82aac14` et confirmé par un run Ryujinx (voir la mise à jour de la ronde de `2a82aac14`) : corrigé
- Catégorie : un objet de repli USA dont la variable de données est partagée avec du code PAL sous la même étiquette (une étiquette de données que le lien PAL traite comme un seul objet alors que le code PAL peut s'en servir pour une autre valeur).
- Symptôme (Ryujinx 1.1.1375, 2026-12-21, NRO PAL lié depuis l'arbre de `22d7b12f8`, stamp `v0.1.0-rc1-70-g0eb425e-dirty, linked 2026-12-21T20:09Z`) : le saut vers `NINTENDO` de M-167 a disparu ; le jeu passe au mode 10, sous-mode 158 vers 12 s et dessine (2 draws de 12 sommets à l'image 300, 15 s), puis vers 16,4 s le programme invité fait une faute `Invalid memory access at virtual address 0x3F800000` (un accès de données, sans trace du décodeur). Les registres invités sont ceux du début du bloc fautif : PC `fn_1_545B8` (entrée), LR dans le `_prolog` de main_rel.
- Établi (carte de lien, désassemblage) : `fn_1_545B8` vient dans le lien PAL du membre de repli USA `rel__main_rel__ord_tbl.o` (le manifeste PAL n'a pas d'unité `ord_tbl`). Ses premières instructions chargent le pointeur `lbl_801A66CC` (`ldr x0, [x20]`) et lisent `[x0 + 2360]` (0x938) et `[x0 + 2368]` ; si la première lecture est la fautive, le pointeur valait 0x3F7FF6C8, le motif de bits d'un flottant juste sous 1,0 et non une adresse. `lbl_801A66CC` est définie dans le lien PAL par le membre de données USA `dol__data__lbl_801A66C8.o` (un `COMMON` de 0x10 octets à l'emplacement de `lbl_801A66C8`) ; le `symbols.txt` de la PAL a les deux noms, en `.sbss` 0x801A9B6C / 0x801A9B70. Dans l'arbre de la décomp `lbl_801A66CC` est écrite par `dol/av/game_main.c:369` (`lbl_801A66CC = t0`) et lue comme pointeur par `ord_tbl.c` et `interview.c` ; quel écrivain met une valeur qui ressemble à un flottant dedans dans le lien PAL n'est pas établi.
- Non établi : si l'écrivain est du code PAL qui utilise 0x801A66CC / 0x801A9B70 pour une autre variable, ou une lecture non initialisée parce que le `_prolog` PAL atteint `fn_1_545B8` avant que `lbl_801A66CC` soit posée par l'init de la table ; que la première lecture soit la fautive est une hypothèse.
- Demande : identifier qui écrit le flottant dans `lbl_801A66CC` dans le lien PAL (le membre de données USA de même nom avec du code PAL, ou un ordre du démarrage PAL), et donner au code `ord_tbl` PAL sa propre unité ou son fragment PAL si la disposition PAL de la zone de travail de la table diffère (c'est le membre USA qui tourne sur la PAL maintenant) ; la liste des restes de données USA sous un nom PAL doit être vérifiée pour la paire `lbl_801A66C8` / `lbl_801A66CC`.
- Vérification : un run Ryujinx du NRO PAL passe 16 s sans l'accès à 0x3F800000 ; `ninja` -> `16 files OK`.
- Mise à jour (ronde de `9e803249d`, Ryujinx 1.1.1375, NRO PAL de stamp `v0.1.0-rc1-79-g2f36d13-dirty`, linked 2026-12-21T21:21Z) : la même faute, `Invalid memory access at virtual address 0x3F800000` vers 17,8 s, registres au début du bloc fautif PC `fn_1_545B8` (maintenant la définition de `font_c_regional.o`) et LR dans le `_prolog` de main_rel. La ligne de journal de la décomp donne `fn_800057CC: work block 0xa5c2ca0, pool base 0xa5c10a0, arena lo 0x20001be40 hi 0x201df6e40` (le run USA de la même ronde : `work block 0x93f9c40, pool base 0x93f8040`, même arène) ; `0xa5c2ca0` n'est pas le 0x3F7FF6C8 que le pointeur `lbl_801A66CC` devait contenir si la première lecture a fauté, donc le pointeur n'est pas le bloc de travail que l'init a journalisé. Dans l'ELF PAL `lbl_801A66CC` est à 0xe87f00 (8 octets, `lbl_801A66C8` à 0xe87ef8). `OSGetArenaHi()` comparé à la fin de la zone mappée du port n'a pas été lu dans ce run (la ligne de journal ne donne que les bornes de l'arène).
- Mise à jour (ronde de `2a82aac14`, Ryujinx 1.4.0 avec son stub GDB, 2026-12-21, NRO PAL de stamp `v0.1.0-rc1-88-g8bf8644-dirty`, linked 2026-12-21T22:07Z) : avant le correctif (NRO de `e766a806f`, stamp `v0.1.0-rc1-85-g20ec35b-dirty`), un point d'arrêt conditionnel sur `fzgx_work_block_check` s'est arrêté à son appel 4446 avec `lbl_801A66CC` = 0x3f800000 là où l'appel 1 avait 0xa5c2ca0, et les mots autour étaient les flottants du viewport : 0x44200000 (640.0) à 0x9387ef4, 0x43e00000 (448.0) à 0x9387ef8 où le compteur de frames `lbl_801A66C8` valait 0x128, 0x3f800000 (1.0) à 0x9387f00 (base de chargement 0x8500000, adresse ELF 0xe87f00 pour `lbl_801A66CC`, `gxData` à 0xe879f0 de taille 0x500). Après le correctif `gxData` fait 0x5B8 octets à l'adresse ELF 0xd790e0 dans la carte du lien, la liste de repli USA a 116 membres au lieu de 117, et le run PAL dépasse l'ancienne faute : pas d'`Invalid memory access` à 0x3F800000, pas de ligne `fzgx_work_block_check`, et le point d'arrêt ne se déclenche jamais sur 17 739 évaluations de sa condition. Le run atteint le mode 10 sous-mode 158 à 13 s, puis 156, ouvre `/fzp.sel.rel` à 124,8 s et s'arrête à 126,4 s sur une autre faute (M-171).

### M-169 · `axrna_transfer` et `axrna_flash` (`ax_rna.c`) copient des `SJCK` entiers depuis des locales de pile dont rien n'écrit le remplissage LP64 après `len`, si bien qu'`axrna_obj` diffère d'une machine à l'autre, à `22d7b12f8`

- HEAD de la décomp : `22d7b12f8` · État : corrigé dans la décomp à `9e803249d` (`axrna_transfer`, deux écritures, et `axrna_flash`, une, rangent le morceau membre par membre sur l'hôte, donc le remplissage après `len` reste à 0 ; texte MWCC inchangé ; l'exemple `fnharness` de la décomp montre 0xAB dans le remplissage pour l'ancien texte et 0 pour le nouveau) ; récupéré ici à la ronde du 2026-12-21, un run Ryujinx du NRO heapcheck USA a atteint une course à l'image 6 000 ; la vérification des six mots par vidages console contre Ryujinx revient à la session online-determinism
- Catégorie : un remplissage non initialisé que crée une disposition plus large sur l'hôte, dans une structure copiée entière depuis la pile (LP64 ; sans effet sur le jeu, une différence en mémoire entre deux machines, comme M-166).
- Symptôme (2026-12-21, NRO `0eb425e` et `48562ea` sur la console et sur Ryujinx 1.4.0, mode déterministe, le même script VS des deux côtés) : après M-165 et M-166, la tranche de la somme réseau qui contient `axrna_obj` (648 dans `0eb425e`, 632 dans `48562ea`) diffère entre les machines à chaque période. Dans les dumps du tick 3560, ses seuls mots différents sont six mots d'`axrna_obj` : +0x8c et +0x9c du handle 0, +0x6c, +0x7c, +0x8c et +0x9c du handle 1, `3` sur la console et `0` sur Ryujinx. Le détecteur `axrna_obj` du port (run de `48562ea`) note les mêmes handles (0 et 1), ticks et valeurs de `len` sur les deux machines une fois ces mots masqués ; seuls ces mots diffèrent (la console `a` dans les morceaux de tampon à partir du tick 382, les deux `30000000` dans les morceaux d'entrée au tick 384).
- Établi (source, compilateur) : `AXRNAHandle` (`src/dol/adx/ax_rna.c:45-80`) contient `SJCK input_chunks[2]` à +0x60 et `buffer_chunks[2]` à +0x80 sur l'hôte ; un `SJCK` (`ax_rna.c:15-18`, un pointeur et un `int len`) fait 16 octets en LP64 (vérifié avec devkitA64), donc les six mots sont les 4 octets qui suivent chaque `len`. Ils sont écrits par les affectations de structure entière `ax_rna.c:309` et `:310` (`axrna_transfer`, `handle->input_chunks[channel] = input_chunk;`) et `:339` (`axrna_flash`), depuis les locales déclarées en `ax_rna.c:278-281` et `:321`. Rien n'écrit le remplissage de ces locales : le `get_chunk` du tampon circulaire (`src/dol/adx/sj_rbf.c:211-233`) et celui du flux mémoire (`src/dol/adx/sj_mem.c:172-193`) n'écrivent que `len` et `data`, et `fn_800589BC` (`src/dol/SJ_SearchTag.c:55`) copie le morceau sur lui-même et écrit `len` et `data` du reste. Le remplissage porte donc les octets précédents de la pile, qui diffèrent d'une machine à l'autre.
- Non établi : si d'autres copies de `SJCK` depuis des locales de pile dans les sources ADX (`adx_stmc.c`, `adx_sjd.c`, `adx_tlk.c` et les autres appelants de `get_chunk`) atteignent de la même façon un objet hashé.
- Demande : sur l'hôte, mettre à zéro les locales `SJCK` d'`axrna_transfer` et d'`axrna_flash` avant que `get_chunk` les remplisse (`= {0}` ou `memset`, sous `!__MWERKS__`), ou n'affecter que `data` et `len` en `ax_rna.c:309`, `:310` et `:339` ; et de même pour toute autre locale `SJCK` copiée entière dans un objet statique. Sous MWCC rien ne change.
- Vérification : le détecteur `axrna_obj` du port note `0` dans les quatre mots de remplissage de chaque handle sur la console et sur Ryujinx, et la tranche de la somme réseau d'`axrna_obj` ne diffère plus ; `ninja` -> `16 files OK`.

### M-170 · `fn_80009830` (`heap.c`) rend les blocs des tas du jeu tels que leurs utilisateurs précédents les ont laissés, si bien que des mots périmés propres à chaque machine font différer l'arène entre deux machines, à `9e803249d`

- HEAD de la décomp : `9e803249d` · État : corrigé dans la décomp à `d320513f3` (`fn_80009830` met à zéro le bloc qu'elle rend sur l'hôte ; exemple fnharness ; texte MWCC inchangé), récupéré ici à la ronde de `a980f8503` ; un run Ryujinx du NRO heapcheck USA de `d320513f3` (220 s, image 5 400 dans une course) et un de `a980f8503` (111 s, image 4 200 dans une course) ne montrent ni marqueur de faute ni plainte du heapcheck ; vérifié sur la console (2026-12-22, NRO `10962d2`, décomp `047814407`, le même script VS sur la Switch et sur Ryujinx 1.4.0) : la tranche 309 de l'arène ne diffère plus aux ticks 961 et 1613
- Catégorie : une mémoire réutilisée rendue sans être effacée (déterminisme pour le jeu en ligne, pas un plantage ; la famille de M-166, pour les tas du jeu).
- Symptôme (2026-12-21, NRO `2d79f3e`, décomp `9e803249d`, mode déterministe, le même script VS sur la console et sur Ryujinx 1.4.0, dumps au tick 961) : après M-161 à M-169, la seule tranche de la somme réseau qui diffère dans les 961 premiers ticks est la tranche 309 de l'arène, au tick 961, dans des enregistrements espacés de 0x108 octets depuis arena+0x135b7c0. Leur seul mot de données différent est une valeur de 32 bits à +0x4 qui contient la moitié basse d'une adresse du tas de chaque machine (`0x435069f0` sur la console, `0x081019f0` sur Ryujinx, toutes deux dans la plage du tas de leur machine) ; les enregistrements contiennent aussi, à des décalages alignés sur 4 octets, des valeurs de 64 bits hashées pareil sur les deux machines (une adresse de retour dans `fn_1_407C`, `lbl_1_bss_D7C`, `__OSBusClock`, des adresses du tas).
- Établi (détecteur du port, source) : le détecteur d'allocation du port (`src/debug/alloc_watch.c`, une enveloppe de lien de `fn_80009830` et `fn_80008E34`) note les mêmes blocs aux mêmes ticks sur les deux machines : tas 1, 0x6590 octets à arena+0x135b700 au tick 374 (`src/rel/main_rel/avline.c:288`, 100 `AvLine`), puis tas 1, 0x16e3dc0 octets à arena+0x6e0400 au tick 675 (`src/rel/sel/sel.c:2015`, `lbl_10_data_578`, tout le tas 1 moins 0x10000). Au tick 961, les enregistrements sont dans le bloc de `sel.c`. `AvLine` (`avline.c:48-52`) ne contient aucun pointeur et fait 0x104 octets : le tableau avline ne les a pas écrits. `fn_80009830` (`src/dol/os/heap.c:329`) rend la cellule en `heap.c:394` sans l'effacer, et `fn_80008E34` (`heap.c:65`) passe par lui : un bloc contient ce que la mémoire contenait avant.
- Non établi : quel code a écrit les enregistrements (l'utilisateur du bloc de `sel.c` ou un propriétaire précédent de cette mémoire), et si le champ de 32 bits est un pointeur que le jeu relit (ce serait un bug LP64 à part).
- Demande : sur l'hôte, effacer le bloc que rend `fn_80009830` (`memset` de la taille demandée avant `heap.c:394`, sous `!__MWERKS__` ou `!FZGX_RETAIL_LAYOUT`), pour que chaque bloc des tas du jeu parte à zéro, comme M-166 le fait pour la réserve de l'ordering table. Sous MWCC rien ne change. Dire ce que coûte l'effacement du bloc de 0x16e3dc0 octets de `sel.c` (alloué une fois par scène).
- Vérification : la tranche 309 de l'arène ne diffère plus au tick 961 entre la console et Ryujinx (les détecteurs de tranche et d'allocation du port) ; `ninja` -> `16 files OK`.

### M-171 · PAL : `fn_800686C4` (`sasnd_core`) copie la banque de sons `PACK2.tbl` vers une destination de 0x2f0260, la moitié basse d'une adresse de l'arène, et l'invité fait une faute à 0x2F0000, à `2a82aac14`

- HEAD de la décomp : `2a82aac14` · État : corrigé dans la décomp à `a980f8503` (`fn_800678E4` garde chaque adresse de banque dans un `end` à la largeur d'un pointeur, dans `sasnd_core.c` et les six fragments `sasnd_core_pal42_r*` ; l'exemple fnharness de la décomp donne la banque 1 à 0x2f0280 pour l'ancien texte et 0x2002f0280 pour le nouveau), récupéré ici à la ronde de `a980f8503` et confirmé par un run Ryujinx : corrigé
- Catégorie : un pointeur 64 bits gardé ou calculé sur 32 bits (LP64) sur un chemin propre au PAL, probablement (non montré).
- Symptôme (Ryujinx 1.4.0, 2026-12-21, NRO PAL de stamp `v0.1.0-rc1-88-g8bf8644-dirty`, linked 2026-12-21T22:07Z, stub GDB attaché) : à 124,8 s après le démarrage le jeu ouvre `/fzp.sel.rel`, `/snd/normal_se/PACK2.bin` et `PACK2.tbl` (la lecture fait 0x5620 octets), puis `Invalid memory access at virtual address 0x2F0000` à 126,4 s. Registres au début du bloc fautif : PC dans `memcpy` (ELF 0x441a28), LR dans `fn_800686C4` (ELF 0x6f0b4), `memcpy(x0 = 0x2f0260, x1 = 0x2008956c0, x2 = 0x5620)` ; `x24` vaut aussi 0x2f0260. La source `x1` est une adresse de l'arène (arène lo 0x20001be40, hi 0x201df6e40) et le nombre est la taille du fichier qui vient d'être lu. Cadres invités en dessous : `fn_1_A0D7C`, `fn_1_A0680` (sound.c), `fzgx_rel_sel__prolog`, `fn_1_A5AA0`, `fn_1_A96FC`, `fn_1_ECC`.
- Établi : l'appel est `src/rel/main_rel/sound.c:1704`, `fn_800686C4(buf_b1, buf_a1, 0)`, et la copie est le `memcpy((void *)dst, data, ...)` de `fn_800686C4` (`src/dol/sasnd/sasnd_core.c:1156`, et `regional/sasnd_core_pal42_r1.c:1129`), avec `dst = lbl_801A6C80->unk_104[arg2]`. 0x2f0260 est la moitié basse 32 bits d'une adresse de l'arène (0x2002f0260 est entre ses bornes) ; que ce soit `unk_104[0]`, je ne l'ai pas lu.
- Non établi : d'où vient la valeur 32 bits : la table d'adresses de banques `unk_104[]` (écrite à `sasnd_core.c:440-451` et ses équivalents PAL, par `uptr`), sa taille dans le `SndState` de la variante PAL, ou un paramètre `s32`/`u32` en chemin (une fonction `sound_pal*_regional.c` propre au PAL). Pas lu dans la décomp : seulement le site d'appel et les adresses de cadres.
- Demande : trouver quelle fonction du lien PAL range une valeur 32 bits dans `lbl_801A6C80->unk_104[0]` (ou `dst`) et lui faire porter l'adresse entière sur l'hôte ; un test modèle dans la décomp si un assistant change.
- Vérification : un run Ryujinx du NRO PAL ouvre `/fzp.sel.rel` et `PACK2.tbl` et continue au-delà de 127 s sans l'accès à 0x2F0000 ; `ninja` -> `16 files OK`.
- Mise à jour (ronde de `a980f8503`, Ryujinx 1.4.0 avec son stub GDB, 2026-12-21) : la cause n'était pas au site d'appel. `fn_800678E4`, la fonction qui dispose les réserves des banques, gardait chaque adresse de banque dans un `u32 end` et la rangeait dans la table `uptr` `unk_104[]`, donc toute entrée à partir de l'indice 2 perdait sa moitié haute. Un run de `d320513f3` (avant le correctif) a lu la table au premier appel de `fn_800686C4` : `0x2002e0000`, `0x2002e0000`, puis `0x2f0000`, `0x300000`... Avec le correctif (NRO PAL de stamp `v0.1.0-rc1-90-g5d15f44-dirty`, linked 2026-12-21T22:44Z) la table donne `0x2002dfec0`, `0x2002dfec0`, `0x2002efec0`, `0x2002ffec0`... et `fn_800686C4` est appelée quatre fois (arg2 0, 0, 1, 1) sans faute ; le run continue 337 s sans faute invitée : modes 10, 1, 2, 9 (sous-mode 135 à 146 s), 8, 5 puis retour au 1 (sous-mode 16), image 6 300 à 307 s, `/stage/selst05.*` ouvert à 307,9 s.

### M-173 · `fn_1_13A460` (`sel_static_disp.c`) passe un paquet de pile de 0x58 octets que `fn_1_4FC50` copie comme un `FontDrawPacket` de 0x68 octets, si bien que 16 octets au-delà sur la pile arrivent dans le tampon de paquets de `sprite.c`, à `047814407`

- decomp HEAD : `047814407` · État : corrigé dans la décomp à `85cdaeea0` (`struct fn_1_13A460_Loc` et cinq autres structures de l'unité finissent par `FONT_PACKET_HOST_TAIL`), vérifié sur la console (2026-12-22, NRO `da1d08b`, décomp `85cdaeea0`, contre Ryujinx 1.4.0 avec le `config.ini` et la carte mémoire de la Switch) : la tranche 646 de la somme réseau ne diffère plus au tick 1950, et le détecteur de paquets ne journalise aucun appelant
- Catégorie : une structure de copie mot à mot à la taille du jeu original passée comme un `FontDrawPacket` de l'hôte sans `FONT_PACKET_HOST_TAIL` (une lecture hors limites sur la pile de l'hôte ; pour le jeu en ligne, de la mémoire qui diffère entre deux machines).
- Symptôme (2026-12-22, NRO `10962d2`, le mode déterministe, le même script VS sur la Switch du propriétaire et sur Ryujinx 1.4.0 avec le `config.ini` et la carte mémoire de la Switch, dumps au tick 1950) : après M-170, les sommes par tick ne diffèrent plus qu'aux ticks 1950 (tranche 646 de la somme réseau) et 2027 (tranche 71). Dans la tranche 646, les quatre premiers paquets de `lbl_1_bss_4E6D0` (`sprite.c:1104`, 0x400 paquets de 0x68 octets sur l'hôte) diffèrent à +0x58..+0x68 : `vertex_callback` contient une valeur de 32 bits dont la moitié haute est nulle (0x6029f4c0 sur la console, 0x081034c0 sur Ryujinx), et +0x60 contient une adresse à 0xb0 octets dans `fn_1_407C`, une adresse de retour laissée sur la pile.
- Établi (détecteur du port, source) : le détecteur de paquets du port (`src/debug/packet_watch.c`, une enveloppe au link de `fn_1_4FC50` et `fn_1_4F734`) journalise un seul appelant sur la console, au tick 1680 (NRO `ac58fc0`) : `fn_1_4FC50` appelée par `fn_1_8D3F8` (`car.c:9705`, `fn_1_4FC50(arg1, ...)`), elle-même appelée par `fn_1_13A460`. `fn_1_13A460` construit `arg1` dans une variable locale `struct fn_1_13A460_Loc` (`sel_static_disp.c:176`, 0x58 octets : `a0`, cinq `f32`, `pad_18[0x18]`, `n_30`, `pad_34[0x24]`) à partir du modèle (`sel_static_disp.c:3577`, `loc = (*((const struct fn_1_13A460_Loc *)&lbl_1_rodata_26F8));`). `fn_1_4FC50` copie `sizeof(FontDrawPacket)`, 0x68 octets sur l'hôte (`sprite.c:1174`), et lit donc 16 octets au-delà de `loc`. Le modèle lui-même fait 0x68 octets avec des zéros à cet endroit. Les quatre variantes PAL `sel_static_disp_pal28/29/37/56_regional.c` déclarent la même structure de 0x58 octets.
- Non établi : si le jeu appelle `vertex_callback` pour ces paquets (drapeaux 0xa), ce qui ferait des octets périmés une cible d'appel.
- Demande : terminer `struct fn_1_13A460_Loc` par `FONT_PACKET_HOST_TAIL` (`font_packet_tail.h`, comme le fait `name_entry.c:970`), dans `sel_static_disp.c` et les quatre variantes PAL, pour que la copie du modèle couvre les 0x68 octets du paquet de l'hôte. Sous MWCC rien ne change. D'autres structures à la taille d'origine passées à `fn_1_4FC50`, `fn_1_4F734` ou `fn_1_8D3F8` peuvent avoir besoin du même membre.
- Vérification : la tranche 646 de la somme réseau ne diffère plus au tick 1950 entre la console et Ryujinx, et le détecteur de paquets du port ne journalise aucun appelant ; `ninja` -> `16 files OK`.
### M-174 · PAL : `fn_1_49410` (`font_regional.c`) lit les valeurs par défaut du texte de 0xF0 à 0x124 octets dans `lbl_1_rodata_FD0`, que l'hôte PAL définit sur 0xF0 octets, si bien que la couleur de texte par défaut est (0, 0, 122, 68), bleu foncé, à `047814407`

- decomp HEAD : `047814407` · État : corrigé dans la décomp à `0f9133b65` (l'hôte PAL lit les six valeurs par leur nom) ; vérifié sous Ryujinx, non exécuté sur la console
- Catégorie : un objet rodata du jeu original lu au-delà de sa définition côté hôte (les octets en lecture seule voisins de l'hôte sont lus à la place des voisins d'origine), PAL seulement.
- Symptôme (2026-12-22, NRO PAL `v0.1.0-rc1-99-g366eb11`, lié le 2026-12-22T10:43Z, décomp `047814407`) : sur la Switch du propriétaire (log de 11:54, `GFZP01.iso`, mode 2 sous-mode 36) et sous Ryujinx 1.4.0 (mon run, le même NRO, le dossier de disque `GFZP01`), le texte des écrans Select Cup est bleu foncé là où le build USA le dessine en blanc : `[ PRACTICE ]`, le nom de la coupe `[ RUBY CUP ]`, `[ NOVICE CLASS ]`, la ligne d'aide (`Return`, `Please wait a moment.`) et les deux légendes `Select a Cup` en haut à droite. Le titre SELECT CUP (une texture), les médaillons des coupes et les boutons de SELECT MODE sont justes. Les deux builds étaient pilotés par le même `auto_input` (titre, puis Practice) ; le build USA sous Ryujinx 1.1.1375 dessine les mêmes écrans en blanc (`[ AX CUP ]`, `Select a Cup.`, `Return` / `Enter`). Aucun shader ne manque : le log de la console dit `0 unknown keys logged, 0 states drawn with the all-divides variant`.
- Établi (source, carte de lien, octets de l'ELF) : `fn_1_49410` (`src/rel/main_rel/font_regional.c:106`) remet l'état de la police à zéro et prend ses valeurs par défaut dans `lbl_1_rodata_FD0` par `struct fn_1_49410_lbl_1_rodata_FD0` (0x124 octets, ligne 58) : `unk_F0` (les trois échelles `unk_3C`, `unk_40`, `unk_50`), `unk_100` (`unk_38`), `unk_104` (`unk_1C` à `unk_28`), `unk_118` (la couleur du texte `unk_10`), `unk_11C` (la couleur ajoutée, `unk_14`) et `unk_120` (`unk_18`). L'hôte PAL définit `lbl_1_rodata_FD0` comme `f32[60]`, 0xF0 octets (`data/regional/lbl_1_rodata_F88_palonly.c:342` ; la carte de lien et `nm -S` de l'ELF PAL donnent 0xF0), alors que le fichier le déclare `extern u8 lbl_1_rodata_FD0[]` (ligne 27) : toute lecture à partir de +0xF0 est donc au-delà de l'objet. Dans la source USA ces champs sont des objets séparés : `font.c:987-988` définit `lbl_1_rodata_10E8` comme `{0xFF, 0xFF, 0xFF, 0xFF}` et `lbl_1_rodata_10EC` comme des zéros (0xFD0 + 0x118 et + 0x11C), et `fn_1_49410` (`font.c:990`) les lit par leur nom. Dans l'ELF PAL du NRO ci-dessus les octets à +0x118 sont `00 00 7a 44` (l'objet suivant, 1000.0f), ce qui, lu comme un `FontColor`, donne r 0, g 0, b 122, a 68 : le bleu foncé des captures. Les autres lectures donnent 0.34f (+0xF0), 0.0f (+0x100), 2.0f (+0x104) et 0.0f (+0x120), eux aussi ce qui se trouve à côté de l'objet.
- Non établi : les octets du PAL d'origine à FD0 + 0xF0..0x124 (la décomp les a, le port non), et si d'autres fragments régionaux PAL lisent un objet rodata d'origine par un `extern u8 sym[]` ou une structure castée plus grande que sa définition côté hôte (`palextent` ne les voit pas : il voit la taille déclarée de la définition, pas les décalages qu'un cast de structure lit).
- Demande : faire lire à `fn_1_49410` de l'hôte PAL ses valeurs par défaut dans des objets qui portent les octets du PAL d'origine (par exemple en définissant dans les données régionales PAL les équivalents des voisins `lbl_1_rodata_10C0` à `10F0` de l'USA et en les lisant par leur nom, comme `font.c`, ou en donnant à `lbl_1_rodata_FD0` sa longueur d'origine avec les octets d'origine), et chercher le même motif ailleurs dans les fragments PAL (un cast de structure sur un `extern u8 []` ou un `extern T sym[N]` lu au-delà de `N`), que l'audit `palextent` ne juge pas.
- Vérification : avec le même `auto_input` l'écran Select Cup du PAL dessine son texte en blanc comme le build USA (Ryujinx 1.4.0 avec `capture_frames`), et un test du harnais de la décomp sur `fn_1_49410` de l'hôte PAL donne à `lbl_1_bss_4B9CC` la couleur `{0xFF, 0xFF, 0xFF, 0xFF}` ; `ninja` -> `16 files OK`.
### M-175 · PAL : `fn_1_13ABA8` dessine le libellé du texte d'identifiant 20 (`DRAW_CASE_PAL(4, 20, ...)`), et `fn_1_13F7F8` lit `lbl_1_data_414D8[20][lang]` au-delà des 20 lignes (0x3C0 octets) de cet objet, si bien que `fn_1_4B1D4` reçoit autre chose qu'un pointeur et que l'invité plante, à `85cdaeea0`

- decomp HEAD : `85cdaeea0` · État : corrigé dans la décomp à `0f9133b65` (table de 21 lignes propre au PAL) ; vérifié sous Ryujinx, non exécuté sur la console
- Catégorie : une ligne de texte PAL au-delà de la table de l'hôte à la taille USA (la classe de M-174 : l'hôte PAL garde l'étendue USA d'un objet que le PAL d'origine a plus grand ou indexe plus loin).
- Symptôme (Ryujinx 1.4.0, 2026-12-22, NRO PAL `v0.1.0-rc1-100-gbea6783-dirty` lié le 2026-12-22T11:56Z, décomp `85cdaeea0`) : environ 44 s après le démarrage, quand le jeu quitte le titre (`mode 1`, recherche de `/bmp/bmp_carname.arc`), l'émulateur s'est arrêté avec son mode mémoire par défaut `HostMappedUnsafe` (événement Windows 1000, `Ryujinx.exe`, exception 0xC0000005 dans `ARMeilleure.Translation.Translator.Execute` ; son propre log s'arrête à 44 s de jeu), et avec `memory_manager_mode` à `HostMapped` il a rapporté la faute invitée : `Invalid memory access at virtual address 0x643000`, PC `fzerogx_game:0x14b1b0` (`fn_1_4B1D4`, sa première instruction), LR `0x1a98a0` (`fn_1_13ABA8`, 0x1F0 après son début, l'instruction après `bl fn_1_4B068`), appelants `fn_1_407C` (0xb1b80), `_prolog` (0xafab8), puis le démarrage du port. `x1`, l'argument `text`, vaut `0x3f80000000643125` : pas une adresse, mais une lecture de 8 octets d'une valeur de 4 octets (0x00643125) suivie du `f32` 1.0. Le run du propriétaire sur la console avec la même décomp (log de 11:54) n'a jamais atteint cet écran.
- Établi (source, ELF du NRO ci-dessus) : le bras PAL de `fn_1_13ABA8` (`src/rel/main_rel/sel_static_disp.c:3898-3912`) a 16 cas, et le cas 4 dessine le texte d'identifiant 20 (`DRAW_CASE_PAL(4, 20, lbl_1_data_41B24, 0xc)`, ligne 3907), un cas que l'USA n'a pas (le commentaire de la ligne 3861 dit que le nouveau du PAL est « bit 4, text id 20 »). Les deux appels d'un cas passent par `fn_1_13BA28` ; le texte est `fn_1_13F7F8(id, lang)` (`sel_static_disp_pal_regional.c:969`, `sel_static_disp.c`), qui renvoie `((uptr (*)[6])&lbl_1_data_414D8)[id][lang]`. `lbl_1_data_414D8` est la table USA (`src/rel/main_rel/data/lbl_1_data_414D8.c:51`) et `nm -S` de l'ELF PAL lui donne 0x3C0 octets, soit 20 lignes de 6 pointeurs de 8 octets : les lignes 0 à 19. La ligne 20 commence à la fin de l'objet, et sa première cellule (l'anglais) est formée des 8 premiers octets de l'objet suivant. L'hôte PAL n'a aucune ligne pour l'identifiant 20. Les appelants qui posent ce bit sont dans `customize/emblem.c` (lignes 393-403, `PAL_VALUE`).
- Non établi : si la table du PAL d'origine a 21 lignes ou garde l'identifiant 20 dans un autre objet, les textes de cette ligne dans les six langues (la décomp les a), quel écran dessinait (l'éditeur Customize, d'après les appelants et l'ouverture de `bmp_carname`, non montré), et si d'autres identifiants de cas propres au PAL dans l'unité lisent au-delà d'une table à la taille USA.
- Demande : donner à l'hôte PAL un `lbl_1_data_414D8` avec les lignes du PAL, identifiant 20 compris, avec les octets d'origine des six langues (ou lire le libellé là où le PAL d'origine l'a), et vérifier les autres tables qu'indexent des identifiants propres au PAL (`palextent` juge la taille des définitions, pas les lignes qu'un bras PAL indexe).
- Vérification : le NRO PAL traverse cet écran sous Ryujinx 1.4.0 avec `HostMapped` sans la faute à `0x643000` (un `auto_input` qui atteint Customize n'est pas écrit ; le `START` répété de mes runs y est arrivé tout seul), et un test du harnais de `fn_1_13F7F8(20, 0)` sur l'hôte PAL renvoie la chaîne PAL ; `ninja` -> `16 files OK`. Non exécuté sur la console : le run du propriétaire n'a pas atteint l'écran, une faute d'accès au même endroit y est attendue.
### M-176 · `fn_1_32A40` (`game.c`) passe un `RacerStatus` de pile dont la branche `else` ne remplit que `unk_0`, si bien que `fn_1_1566F8` copie des octets de pile périmés, dont des pointeurs hôtes, dans `ranking_entries`, à `85cdaeea0`

- decomp HEAD : `85cdaeea0` · État : corrigé dans la décomp à `ad8504993` ; vérifié sur la console (2026-12-22, NRO `968f14c` avec la décomp `42d454bf0`) : la tranche 651 est égale au tick 2607 entre la console et Ryujinx
- Catégorie : une structure de pile copiée entière alors qu'une partie seulement est remplie (octets de pile périmés ; sur l'hôte ils contiennent des pointeurs hôtes de 64 bits, donc pour le jeu en ligne une mémoire qui diffère entre deux machines).
- Symptôme (2026-12-22, NRO `95e4d24`, le mode déterministe, le même script VS sur la Switch du propriétaire et sous Ryujinx 1.4.0 avec le `config.ini` et la carte mémoire de la Switch) : dans trois runs les sommes par tick ne diffèrent qu'au tick 2607 (tranche 651 de la somme réseau, la dernière tranche du bss du jeu) et au tick 2027 (tranche 71) ; la tranche 651 est égale aux ticks 651, 1303, 1955, 3259 et 3911. Le détecteur de tranche du port place la différence dans `ranking_entries`+0x38..+0xb8, et des dumps au tick 2607 sur les deux machines la réduisent à 12 octets : `unk_34`+4..+0xc de l'entrée 0.
- Établi (dumps, source) : `ranking_entries` (`include/rel/main_rel/ranking_entries.h:38`, `RankingEntry` de 0x58 octets sur l'hôte) reçoit à `unk_34` les 0x1c octets que `fn_1_1566F8` (`src/rel/main_rel/ranking.c:823`) copie depuis le `RacerStatus` que `fn_1_32A40` construit sur sa pile (`src/rel/main_rel/game.c:4373`, passé à `game.c:4430`). `RacerStatus` (`game.c:249`) fait six `f32`, `flags` et `unk_19`, 0x1a octets complétés à 0x1c. Quand le coureur prend la branche `else` (`game.c:4428`, `status.unk_0 = 0.0f;`), `unk_4`..`unk_10` ne sont jamais remplis. Au tick 2607, `unk_4`..`unk_C` de l'entrée 0 contiennent la moitié haute d'un pointeur hôte (0xb sur la console, 0x2 sous Ryujinx) et l'adresse non alignée de `lbl_1_bss_6D84A` (le même décalage d'image des deux côtés, une adresse différente sur chacun). Les deux octets de complément ne sont remplis dans aucune branche ; ils sont égaux dans ces runs.
- Non établi : quel appel antérieur a laissé ces mots sur la pile, et si d'autres appelants de `fn_1_1566F8` passent un état en partie rempli (`game.c:4430` et son jumeau PAL sont les seuls appels trouvés).
- Demande : sur l'hôte, remplir tout le `RacerStatus` avant les branches de `fn_1_32A40`, dans `game.c` (`game.c:4373`) et dans `game_pal32k_regional.c` (`:4356`, `else` à `:4411`), par exemple en le mettant à zéro sous `#ifndef __MWERKS__`, pour que la copie n'emporte aucun octet de pile. Sous MWCC rien ne change.
- Vérification : la tranche 651 de la somme réseau ne diffère plus au tick 2607 entre la console et Ryujinx (le même script VS, la config et la carte de la Switch) ; `ninja` -> `16 files OK`.

### M-177 · `fn_1_12A7C4` (`archive.c`) copie 0x320 octets pour un fichier `.fmi` de 0x2a0..0x2dd octets ; pour le dernier fichier de `vehicle_sel.arc` la copie lit 0x40 octets après le bloc de l'archive, dont des pointeurs hôtes, dans la `Car` 40, à `42d454bf0`

- decomp HEAD : `42d454bf0` · État : corrigé dans la décomp à `818ad51fc` (branche archive seulement ; le reste de la taille est mis à zéro) ; vérifié sur la console (2026-12-23, NRO `6b02af7`) : la tranche 71 est égale au tick 2027 entre la console et Ryujinx, et aucun des 3 151 ticks communs ne diffère. La branche DVD, laissée alors de côté, est corrigée à `3846619fe` (sur l'hôte le reste de `size` après la longueur du fichier est mis à zéro, et tout `size` quand le fichier manque) ; non exécuté sur la console
- Catégorie : une lecture après la fin d'un fichier (sur l'hôte les octets qui suivent le bloc de tas de l'archive contiennent des pointeurs hôtes de 64 bits, donc pour le jeu en ligne une mémoire qui diffère entre deux machines).
- Symptôme (2026-12-22, NRO `968f14c`, le mode déterministe, le même script VS sur la Switch du propriétaire et sous Ryujinx 1.4.0 avec le `config.ini` et la carte mémoire de la Switch) : sur 3 952 sommes par tick, seul le tick 2027 diffère (tranche 71 de la somme réseau, arena+0x47a680..0x47a740, dans `lbl_10_bss_49380` de `sel.c` : la dernière `Car`, d'indice 40, +0x2e0..+0x31f). Le détecteur d'arène du port montre que les deux machines écrivent ce morceau aux mêmes ticks (9, 11, 375, 676, 1390, 2161, 2166) et que seuls des mots écrits au tick 1390 diffèrent : à +0x2e0, +0x2e8, +0x308 et +0x310, des adresses de tas de chaque machine dont la moitié haute a ses octets retournés (`0x06000000...` sur la console, `0x02000000...` sous Ryujinx).
- Établi (source, disque du propriétaire mesuré sur le PC) : au tick 1390 `fn_10_924C` (`src/rel/sel/sel.c:6151`) charge les 41 machines par `fn_1_80C18` (`src/rel/main_rel/car.c:2825`), et `fn_1_80294` copie le `.fmi` de chaque machine dans sa `Car` par `fn_1_12A7C4(fmi, car, 0x320)` (`car.c:2794`). Dans la branche archive, `fn_1_12A7C4` copie `size` octets quelle que soit la longueur du fichier (`src/rel/main_rel/archive.c:694`, `fn_80008BA8(dest, result, size);`). Les 41 fichiers `.fmi` de `vehicle/vehicle_sel.arc` font 0x2a0 à 0x2dd octets. Le dernier fichier des données de l'archive est le `.fmi` qui va dans la `Car` 40, 0x2dd octets au décalage 0x4aa5a0 de l'archive (ses octets +0x2a0..+0x2d8, après l'échange des joints, sont ceux que le détecteur journalise au tick 1390), et le bloc de l'archive finit à 0x4aa880 (sa taille 0x4aa87d arrondie à 0x20) : la copie déborde de 0x40 octets après le bloc, exactement `Car` 40 +0x2e0..+0x31f. Les 40 autres machines lisent après leur fichier dans le fichier suivant de l'archive, les mêmes octets sur les deux machines. `fzgx_fmi_swap` (`include/rel/main_rel/fmi_swap.h:21`) retourne ensuite les joints 11..13 (à partir de +0x2e4), d'où la moitié haute de l'adresse à +0x2e0 lue retournée et pas sa moitié basse.
- Non établi : ce que contiennent les 0x40 octets après le bloc de l'archive (le début d'une autre allocation ou l'en-tête de bloc du tas). On ne connaît aucun lecteur des octets après la fin d'un fichier : dans les 41 fichiers les joints comptés (0 à 3, le s8 à 2) et les flammes (1 à 5, le s8 à 3) finissent dans le fichier, et celui de la `Car` 40 compte 3 joints ; les lecteurs de `unk_208` n'ont pas tous été lus.
- Demande : sur l'hôte, dans la branche archive de `fn_1_12A7C4` (`archive.c:694`), ne copier que la longueur du fichier au plus (`fn_8006A9AC(work)`, `src/dol/arc.c:241`) et mettre à zéro le reste de `size`, par exemple sous `#ifndef __MWERKS__`. Sous MWCC rien ne change. La même fonction sert `fn_1_14D728` (`src/rel/main_rel/sel_static_disp_c.c:3802`, 0x320 aussi) et les copies de ces appels dans les unités PAL.
- Vérification : la tranche 71 de la somme réseau ne diffère plus au tick 2027 entre la console et Ryujinx (le même script VS, la config et la carte de la Switch) ; `ninja` -> `16 files OK`.

### M-178 · `fn_1_581AC` (`avline.c`) copie 16 sommets depuis le tableau de pile de 12 entrées de `fn_1_59EE4` (`effect.c`), si bien que 0x40 octets du cadre de pile de l'appelant, dont des pointeurs hôtes, arrivent dans la réserve de lignes, à `e918c15a7`

- decomp HEAD : `e918c15a7` · État : corrigé dans la décomp à `3846619fe` (sur l'hôte `fn_1_581AC` copie le nombre reçu, 16 au plus, et met les autres emplacements à zéro), tiré avec `69f61a34d` le 2026-12-24 ; non exécuté sur la console, et aucun run n'a comparé deux machines depuis
- Catégorie : une lecture après la fin d'un tableau de pile (sur l'hôte les octets qui le suivent sont des registres sauvés, des pointeurs hôtes de 64 bits, donc pour le jeu en ligne une mémoire qui diffère entre deux machines).
- Symptôme (2026-12-23, NRO `90117c1`, le mode déterministe, `assets/auto_input_vs_race.example` sur la Switch du propriétaire et sous Ryujinx 1.4.0 avec le `config.ini` et la carte mémoire de la Switch) : sur 17 755 sommes par tick, 20 diffèrent, les ticks 3579 à 15967 tous les 652, toutes de la tranche 319 de la somme réseau (arena+0x13f0000..0x1400000). Dans les deux dumps du tick 13035, les seuls mots de l'arène, des données et du bss du jeu qu'aucun pointeur vers le même endroit n'explique sont 49 mots de cette tranche, un tous les 0x104 octets à partir d'arena+0x13f9ec4 : la même adresse de pile à chaque fois, `0x110b8680` sur la console et `0x08103680` sous Ryujinx.
- Établi (source, désassemblage du build, dumps) : le bloc est la réserve de lignes `lbl_1_bss_6C840`, 100 `AvLine` de 0x104 octets (`src/rel/main_rel/avline.c:288` ; `AvVertex verts[16]`, `:51`). `fn_1_581AC` copie tout `verts` quel que soit `count` (`avline.c:312`, `sizeof(lbl_1_bss_6C840->verts)`). Son seul appelant, `fn_1_59EE4`, passe `Fn59EE4Vertex verts[12]` (`src/rel/main_rel/effect.c:3828`, appel à `:3950` avec un compte de 12). Dans le build du port ce tableau finit à la fin du cadre de 480 octets de la fonction, donc les entrées 12 à 15 sont les 0x40 premiers octets du cadre de l'appelant : son x29 sauvé (l'adresse de pile), son adresse de retour (dans `fn_1_407C`, après l'appel par pointeur), puis ses registres sauvés, des pointeurs dans l'arène et l'image, que la somme reconnaît.
- Effet : aucun connu sur le jeu. La réserve n'est nommée que dans `avline.c`, et son seul lecteur, `fn_1_58248`, dessine `line->count` sommets. Pour le jeu en ligne c'est une fausse alerte : une somme qui couvre cette tranche diffère entre deux machines dont les courses sont les mêmes.
- Demande : sur l'hôte, dans `fn_1_581AC` (`avline.c:312`), copier `count` sommets (16 au plus) et mettre à zéro le reste de `verts`, par exemple sous `#ifndef __MWERKS__`. Sous MWCC rien ne change.
- Vérification : la tranche 319 de la somme réseau ne diffère plus (ticks 3579 + 652k) entre la console et Ryujinx avec le même script, la config et la carte de la Switch ; `ninja` -> `16 files OK`.
### M-179 · scène de victoire à deux : un flottant atterrit dans la moitié haute du pointeur de modèle du placement `WINNER01` et `fn_1_9AF80` le suit, à `d6e47122c`

- HEAD décomp : `d6e47122c` · Statut : corrigé dans la décomp à `572c1dec7`, tiré le 2026-12-27 ; à vérifier sur la console avec une course VS à deux
- Trouvé côté décomp : `fn_15_27D4` (`src/rel/winning/winning.c`, et `winning_pal64w_regional.c` parmi les fragments PAL) écrivait `info->unk_4C[k]->pos` à travers `StageDst { u8 pad_0[0xC]; Vec3 pos; }` ; `rob->unk_A8.x` vaut 1,0 + le x du vainqueur, `0xC3AD0007` pour `WINNER01`, la valeur du plantage. Les écritures n'ont lieu qu'en VS.
- Catégorie : disposition hôte (une écriture à un décalage PowerPC dans un `ColiSub54` élargi).
- Symptôme (2026-12-27, NRO `7e5a0a2`, course VS en ligne par la gateway, la Switch du propriétaire en joueur 1 et Ryujinx 1.4.0 en joueur 2, délai 3, un joueur par écran) : 10 800 ticks comparés, aucun différent ; environ 1,5 s après le chargement de la scène de victoire (`st50`, mode 14, `livecam_stage_50_2p`) la Switch subit un data abort dans `fn_1_9AF80` (depuis `fn_1_407C`) et Ryujinx meurt au même moment sur une violation d'accès dans son JIT, sans adresse. Des scènes de victoire en solo sur `st50` étaient passées sur la console.
- Établi (registres du plantage, désassemblage du build, disque) : l'enregistrement fautif est le 383 des 388 objets placés de `COLI_COURSE50` (`src/rel/main_rel/background.c:4409` les parcourt), `WINNER01`, à x = -347,0 sur le disque. Son `unk_8` porte `0xC3AD0007` dans sa moitié haute, un flottant proche de -346,0. Dans le `ColiSub54` hôte ces quatre octets sont au décalage 0x0C, le `pos.x` d'origine. `fn_1_15B70C` (`bg_win.c`) lit les placements par `LAYOUT_OFFSETOF`, et les lecteurs trouvés de `StageObject.table_a`, `table_b` et `table_c` n'écrivent que des mots de drapeaux. Aucun des douze défauts hôte de `d7054f7dd` ne touche ces fichiers.
- Demande : chercher le code de la scène de victoire qui range une position dans un placement (`WINNER01` à `WINNER04`, `StageObject.held`) à des décalages PowerPC ; la décompilation amont a peut-être un correctif hôte pour cela.
- Vérification : une course VS à deux passe la scène de victoire et revient aux menus sur la console.
<!-- manual:end -->

## Entrées automatiques

<!-- auto:begin -->
Aucune.
<!-- auto:end -->

## Corrigées (plus signalées par le probe)

<!-- fixed:begin -->
- P-2fbf7a · `src/dol/av/mathutil.c` — corrigée à `29f94a5a2`
- P-0737cb · `src/dol/runtime/strtold.c` — corrigée à `29f94a5a2`
- P-f211e2 · `src/rel/main_rel/bg_cas.c` — corrigée à `29f94a5a2`
- P-5ce1d8 · `src/rel/main_rel/bg_lig.c` — corrigée à `29f94a5a2`
- P-28a966 · `src/rel/main_rel/bg_lig_b.c` — corrigée à `29f94a5a2`
- P-39a2c2 · `src/rel/main_rel/burner.c` — corrigée à `29f94a5a2`
- P-90e022 · `src/rel/main_rel/cloth.c` — corrigée à `29f94a5a2`
- P-25b511 · `src/rel/main_rel/effect_car.c` — corrigée à `29f94a5a2`
- P-f5dc0d · `src/rel/main_rel/face.c` — corrigée à `29f94a5a2`
- P-6dc464 · `src/rel/main_rel/mdlload.c` — corrigée à `29f94a5a2`
- P-4f576b · `src/rel/main_rel/ranking_d.c` — corrigée à `29f94a5a2`
- P-0bcf79 · `src/rel/movie_module/fn_12_A374.c` — corrigée à `29f94a5a2`
- P-d5232c · `src/rel/main_rel/ranking_b.c` — corrigée à `02a6d0302`
- P-ca7581 · `src/rel/movie_module/mpv_get.c` — corrigée à `02a6d0302`
- P-b5140f · `src/rel/movie_module/mwsfdsl.c` — corrigée à `02a6d0302`
- P-79089b · `src/rel/movie_module/sfd_con.c` — corrigée à `02a6d0302`
- P-634137 · `src/rel/movie_module/sud_lib.c` — corrigée à `02a6d0302`
- P-9acfcf · `src/dol/av/avsystem.c` — corrigée à `7530104a4`
- P-4dfbd2 · `src/rel/movie_module/mpv_dec.c` — corrigée à `7530104a4`
- P-a79105 · `src/dol/adx/adx_fs.c` — corrigée à `cc36288dc`
- P-6e9101 · `src/dol/adx/adx_sje.c` — corrigée à `cc36288dc`
- P-4bd4d3 · `src/dol/adx/adx_tsvr.c` — corrigée à `cc36288dc`
- P-157702 · `src/dol/adx/sj_mem.c` — corrigée à `cc36288dc`
- P-ad70e4 · `src/dol/av/avdisp_mat.c` — corrigée à `cc36288dc`
- P-f35a60 · `src/dol/ax/AXAlloc.c` — corrigée à `cc36288dc`
- P-b424cc · `src/dol/fn_800433A4.c` — corrigée à `cc36288dc`
- P-a3e998 · `src/dol/runtime/alloc.c` — corrigée à `cc36288dc`
- P-dc29c6 · `src/rel/main_rel/bg_san.c` — corrigée à `cc36288dc`
- P-9d46e8 · `src/rel/main_rel/custom_memcard.c` — corrigée à `cc36288dc`
- P-0a7ce0 · `src/rel/main_rel/game_b.c` — corrigée à `cc36288dc`
- P-9fd0e5 · `src/rel/main_rel/motasglist_b.c` — corrigée à `cc36288dc`
- P-5d5332 · `src/rel/main_rel/ranking.c` — corrigée à `cc36288dc`
- P-c2e1c3 · `src/rel/movie_module/mps_lib.c` — corrigée à `cc36288dc`
- P-cb149f · `src/rel/movie_module/mpv_lib.c` — corrigée à `cc36288dc`
- P-d73558 · `src/rel/movie_module/mwsfdsst.c` — corrigée à `cc36288dc`
- P-3f043c · `src/rel/movie_module/sfd_tim.c` — corrigée à `cc36288dc`
- P-a82538 · `src/rel/movie_module/sfh_main.c` — corrigée à `cc36288dc`
- P-b7aac7 · `src/rel/movie_module/sfx_lib.c` — corrigée à `cc36288dc`
- P-4d7eda · `src/rel/option/name_entry.c` — corrigée à `cc36288dc`
- P-176ea7 · `src/dol/adx/lsc_err.c` — corrigée à `5515fbcce`
- P-b86c21 · `src/dol/gx/GXInit.c` — corrigée à `5515fbcce`
- P-b28723 · `src/rel/customize/toolkit.c` — corrigée à `5515fbcce`
- P-1db7ff · `src/rel/main_rel/background.c` — corrigée à `5515fbcce`
- P-b5c559 · `src/rel/main_rel/bg_for.c` — corrigée à `5515fbcce`
- P-ae9cd6 · `src/rel/main_rel/get_line.c` — corrigée à `5515fbcce`
- P-3c9c21 · `src/rel/main_rel/som.c` — corrigée à `5515fbcce`
- P-d1584b · `src/rel/movie_module/mpv_cdec.c` — corrigée à `5515fbcce`
- P-708467 · `src/rel/movie_module/mpv_umc.c` — corrigée à `5515fbcce`
- P-846d20 · `src/rel/title/operation_c.c` — corrigée à `5515fbcce`
- P-97381a · `src/rel/main_rel/camera_b.c` — corrigée à `2282402c0`
- P-3c1613 · `src/rel/main_rel/camera_c.c` — corrigée à `2282402c0`
- P-54178f · `src/rel/movie_module/sfd_lib.c` — corrigée à `2282402c0`
- P-dc78f2 · `src/dol/OSError.c` — corrigée à `cfd21e501`
- P-142b73 · `src/dol/adx/adx_dcd5.c` — corrigée à `cfd21e501`
- P-a6cdde · `src/dol/ar/ar.c` — corrigée à `cfd21e501`
- P-ca72f3 · `src/dol/gx/GXFifo.c` — corrigée à `cfd21e501`
- P-ecd154 · `src/dol/os/OSArena.c` — corrigée à `cfd21e501`
- P-74157d · `src/dol/os/OSContext.c` — corrigée à `cfd21e501`
- P-5115f3 · `src/dol/runtime/mem.c` — corrigée à `cfd21e501`
- P-bca79a · `src/dol/runtime/mem_funcs.c` — corrigée à `cfd21e501`
- P-50b1f7 · `src/dol/trk/targimpl.c` — corrigée à `cfd21e501`
- P-53c310 · `src/rel/main_rel/font.c` — corrigée à `cfd21e501`
- P-06ee2d · `src/rel/main_rel/phys.c` — corrigée à `cfd21e501`
- P-c84846 · `src/rel/main_rel/replay.c` — corrigée à `cfd21e501`
- P-1d67eb · `src/rel/main_rel/shadowmap.c` — corrigée à `cfd21e501`
- P-057f97 · `src/dol/OS.c` — corrigée à `d23526cd5`
- P-8c7df9 · `src/dol/adx/ax_rna.c` — corrigée à `d23526cd5`
- P-cbc69f · `src/dol/adx/cri_cvfs.c` — corrigée à `d23526cd5`
- P-ed9fc8 · `src/dol/adx/sj_rbf.c` — corrigée à `d23526cd5`
- P-c27de2 · `src/dol/av/avdisp_tail.c` — corrigée à `d23526cd5`
- P-971d07 · `src/dol/perf/perf.c` — corrigée à `d23526cd5`
- P-ea2c68 · `src/dol/sasnd/sasnd_core.c` — corrigée à `d23526cd5`
- P-40627d · `src/rel/customize/_prolog.c` — corrigée à `d23526cd5`
- P-3f1fbf · `src/rel/customize/editor.c` — corrigée à `d23526cd5`
- P-d00b54 · `src/rel/customize/emblem.c` — corrigée à `d23526cd5`
- P-d10c2f · `src/rel/interview/interview.c` — corrigée à `d23526cd5`
- P-33aade · `src/rel/main_rel/_prolog_b.c` — corrigée à `d23526cd5`
- P-ce8b02 · `src/rel/main_rel/accessory.c` — corrigée à `d23526cd5`
- P-3515df · `src/rel/main_rel/accessory_b.c` — corrigée à `d23526cd5`
- P-b02690 · `src/rel/main_rel/background_c.c` — corrigée à `d23526cd5`
- P-ddc78e · `src/rel/main_rel/bg_cas_b.c` — corrigée à `d23526cd5`
- P-7a2975 · `src/rel/main_rel/bg_cas_c.c` — corrigée à `d23526cd5`
- P-71248f · `src/rel/main_rel/coli.c` — corrigée à `d23526cd5`
- P-96ceea · `src/rel/main_rel/coli_b.c` — corrigée à `d23526cd5`
- P-250bcf · `src/rel/main_rel/driver.c` — corrigée à `d23526cd5`
- P-9ebde6 · `src/rel/main_rel/enemy_ctrl.c` — corrigée à `d23526cd5`
- P-8aa534 · `src/rel/main_rel/enemy_ctrl_c.c` — corrigée à `d23526cd5`
- P-c7296a · `src/rel/main_rel/game.c` — corrigée à `d23526cd5`
- P-c92f79 · `src/rel/main_rel/live_camera.c` — corrigée à `d23526cd5`
- P-32e80d · `src/rel/main_rel/memcard.c` — corrigée à `d23526cd5`
- P-4fc904 · `src/rel/movie_module/mpv_err.c` — corrigée à `d23526cd5`
- P-00e4f4 · `src/rel/movie_module/mwsfdfrm.c` — corrigée à `d23526cd5`
- P-b4eb4c · `src/rel/movie_module/mwsfdlib.c` — corrigée à `d23526cd5`
- P-dcd649 · `src/rel/movie_module/mwsfdset.c` — corrigée à `d23526cd5`
- P-8c2dcf · `src/rel/movie_module/sfd_aoap.c` — corrigée à `d23526cd5`
- P-f89d3d · `src/rel/movie_module/sfd_buf.c` — corrigée à `d23526cd5`
- P-529bef · `src/rel/movie_module/sfd_mem.c` — corrigée à `d23526cd5`
- P-70ab08 · `src/rel/movie_module/sfd_mps.c` — corrigée à `d23526cd5`
- P-178c16 · `src/rel/movie_module/sfd_mpv.c` — corrigée à `d23526cd5`
- P-8ffb79 · `src/rel/movie_module/sfd_pl2.c` — corrigée à `d23526cd5`
- P-62fbb8 · `src/rel/movie_module/sfd_ply.c` — corrigée à `d23526cd5`
- P-b484e1 · `src/rel/movie_module/sfd_trn.c` — corrigée à `d23526cd5`
- P-2289e2 · `src/rel/movie_module/sfd_vom.c` — corrigée à `d23526cd5`
- P-a398ba · `src/rel/title/title.c` — corrigée à `d23526cd5`
- P-be3158 · `src/dol/adx/adx_sugc.c` — corrigée à `200ed9bb9`
- P-6c832c · `src/dol/os/heap.c` — corrigée à `200ed9bb9`
- P-21c3a5 · `src/dol/sasnd/sasnd_ctrl.c` — corrigée à `200ed9bb9`
- P-0a942a · `src/dol/thp/THPDec_mcu.c` — corrigée à `200ed9bb9`
- P-317344 · `src/rel/customize/customize.c` — corrigée à `200ed9bb9`
- P-55b446 · `src/rel/customize/emb_memcard.c` — corrigée à `200ed9bb9`
- P-1eef47 · `src/rel/customize/emb_paste_editor.c` — corrigée à `200ed9bb9`
- P-6cbfde · `src/rel/customize/toolkit_b.c` — corrigée à `200ed9bb9`
- P-8e4c84 · `src/rel/main_rel/archive.c` — corrigée à `200ed9bb9`
- P-34538c · `src/rel/main_rel/bg_cas_d.c` — corrigée à `200ed9bb9`
- P-50d0e7 · `src/rel/main_rel/bg_common.c` — corrigée à `200ed9bb9`
- P-d4fb1c · `src/rel/main_rel/bitmap.c` — corrigée à `200ed9bb9`
- P-080bd3 · `src/rel/main_rel/car.c` — corrigée à `200ed9bb9`
- P-6f30ff · `src/rel/main_rel/effect.c` — corrigée à `200ed9bb9`
- P-f610d2 · `src/rel/main_rel/enemy_ctrl_b.c` — corrigée à `200ed9bb9`
- P-6f4950 · `src/rel/main_rel/ghost.c` — corrigée à `200ed9bb9`
- P-1f9905 · `src/rel/main_rel/load.c` — corrigée à `200ed9bb9`
- P-a5fb3d · `src/rel/main_rel/rob.c` — corrigée à `200ed9bb9`
- P-7e4a88 · `src/rel/main_rel/screen_effect.c` — corrigée à `200ed9bb9`
- P-024381 · `src/rel/main_rel/screen_effect_b.c` — corrigée à `200ed9bb9`
- P-a76ad2 · `src/rel/main_rel/sel_static_disp.c` — corrigée à `200ed9bb9`
- P-7fe77a · `src/rel/main_rel/sel_static_disp_b.c` — corrigée à `200ed9bb9`
- P-f608fc · `src/rel/main_rel/sel_static_disp_c.c` — corrigée à `200ed9bb9`
- P-8a8328 · `src/rel/main_rel/sound.c` — corrigée à `200ed9bb9`
- P-43c9ec · `src/rel/main_rel/spline.c` — corrigée à `200ed9bb9`
- P-71a34d · `src/rel/movie_module/fn_12_2A6FC.c` — corrigée à `200ed9bb9`
- P-8263ca · `src/rel/movie_module/sfd_adxt.c` — corrigée à `200ed9bb9`
- P-c4ef42 · `src/rel/movie_module/sfx_cnv.c` — corrigée à `200ed9bb9`
- P-4c2bdd · `src/rel/profile/profile.c` — corrigée à `200ed9bb9`
- P-a53c7b · `src/rel/sel/sel.c` — corrigée à `200ed9bb9`
- P-3cd004 · `src/rel/sel/sel_b.c` — corrigée à `200ed9bb9`
- P-11c012 · `src/rel/title/_prolog.c` — corrigée à `200ed9bb9`
- P-91f309 · `src/rel/title/operation.c` — corrigée à `200ed9bb9`
- P-9b3ce6 · `src/dol/os/OSLink.c` — plus sondée à partir de `200ed9bb9` : remplacée par le port (`src/platform/os/os_module.c`)
- P-9acfcf · `src/dol/av/avsystem.c` — corrigée à `62b2be4de`
- P-6d9b88 · `src/dol/fn_8002123C.c` — corrigée à `62b2be4de`
- P-25c1bd · `src/dol/fn_8008580C.c` — corrigée à `62b2be4de`
- P-34f8be · `src/dol/runtime/ansi_files.c` — corrigée à `62b2be4de`
- P-833cda · `src/dol/runtime/buffer_io.c` — corrigée à `62b2be4de`
- P-ea2c68 · `src/dol/sasnd/sasnd_core.c` — corrigée à `62b2be4de`
- P-b4d14a · `src/dol/trk/serpoll.c` — corrigée à `62b2be4de`
- P-3f1fbf · `src/rel/customize/editor.c` — corrigée à `62b2be4de`
- P-55b446 · `src/rel/customize/emb_memcard.c` — corrigée à `62b2be4de`
- P-d00b54 · `src/rel/customize/emblem.c` — corrigée à `62b2be4de`
- P-6cbfde · `src/rel/customize/toolkit_b.c` — corrigée à `62b2be4de`
- P-080bd3 · `src/rel/main_rel/car.c` — corrigée à `62b2be4de`
- P-8a8328 · `src/rel/main_rel/sound.c` — corrigée à `62b2be4de`
- P-00e4f4 · `src/rel/movie_module/mwsfdfrm.c` — corrigée à `62b2be4de`
- P-70ab08 · `src/rel/movie_module/sfd_mps.c` — corrigée à `62b2be4de`
- P-62fbb8 · `src/rel/movie_module/sfd_ply.c` — corrigée à `62b2be4de`
- P-176ea7 · `src/dol/adx/lsc_err.c` — corrigée à `76d4bf790`
- P-33aade · `src/rel/main_rel/_prolog_b.c` — corrigée à `76d4bf790`
- P-50d0e7 · `src/rel/main_rel/bg_common.c` — corrigée à `76d4bf790`
- P-b5c559 · `src/rel/main_rel/bg_for.c` — corrigée à `76d4bf790`
- P-250bcf · `src/rel/main_rel/driver.c` — corrigée à `76d4bf790`
- P-024381 · `src/rel/main_rel/screen_effect_b.c` — corrigée à `76d4bf790`
- P-a76ad2 · `src/rel/main_rel/sel_static_disp.c` — corrigée à `76d4bf790`
- P-d1584b · `src/rel/movie_module/mpv_cdec.c` — corrigée à `76d4bf790`
- P-708467 · `src/rel/movie_module/mpv_umc.c` — corrigée à `76d4bf790`
- P-54178f · `src/rel/movie_module/sfd_lib.c` — corrigée à `76d4bf790`
- P-ab77da · `src/dol/adx/adx_errs.c` — corrigée à `b7653b012`
- P-ad70e4 · `src/dol/av/avdisp_mat.c` — corrigée à `b7653b012`
- P-c27de2 · `src/dol/av/avdisp_tail.c` — corrigée à `b7653b012`
- P-c7feb0 · `src/dol/av/avfile.c` — corrigée à `b7653b012`
- P-96cac5 · `src/dol/av/avload.c` — corrigée à `b7653b012`
- P-ebd489 · `src/dol/fn_800206FC.c` — corrigée à `b7653b012`
- P-f927e9 · `src/dol/fn_8004ED18.c` — corrigée à `b7653b012`
- P-1f00bb · `src/dol/fn_80070E1C.c` — corrigée à `b7653b012`
- P-50b1f7 · `src/dol/trk/targimpl.c` — corrigée à `b7653b012`
- P-410926 · `src/rel/car_colchg/car_colchg.c` — corrigée à `b7653b012`
- P-40627d · `src/rel/customize/_prolog.c` — corrigée à `b7653b012`
- P-317344 · `src/rel/customize/customize.c` — corrigée à `b7653b012`
- P-3f1fbf · `src/rel/customize/editor.c` — corrigée à `b7653b012`
- P-d00b54 · `src/rel/customize/emblem.c` — corrigée à `b7653b012`
- P-b28723 · `src/rel/customize/toolkit.c` — corrigée à `b7653b012`
- P-90e022 · `src/rel/main_rel/cloth.c` — corrigée à `b7653b012`
- P-06ee2d · `src/rel/main_rel/phys.c` — corrigée à `b7653b012`
- P-56ffd1 · `src/rel/main_rel/ptclput.c` — corrigée à `b7653b012`
- P-7e4a88 · `src/rel/main_rel/screen_effect.c` — corrigée à `b7653b012`
- P-8a8328 · `src/rel/main_rel/sound.c` — corrigée à `b7653b012`
- P-178c16 · `src/rel/movie_module/sfd_mpv.c` — corrigée à `b7653b012`
- P-a112c8 · `src/rel/replay/replay_mode.c` — corrigée à `b7653b012`
- P-3cd004 · `src/rel/sel/sel_b.c` — corrigée à `b7653b012`
- P-eb6f4c · `src/rel/story/story_mode.c` — corrigée à `b7653b012`
- P-9298ee · `src/rel/winning/winning.c` — corrigée à `b7653b012`
- P-2f5c20 · `src/dol/trk/gdev/main.c` — corrigée à `555aac3ae`
- P-71248f · `src/rel/main_rel/coli.c` — corrigée à `555aac3ae`
- P-c7296a · `src/rel/main_rel/game.c` — corrigée à `555aac3ae`
- P-1f9905 · `src/rel/main_rel/load.c` — corrigée à `555aac3ae`
- P-602488 · `src/rel/main_rel/prog.c` — corrigée à `555aac3ae`
- P-c84846 · `src/rel/main_rel/replay.c` — corrigée à `555aac3ae`
- P-446aad · `src/rel/movie/movie.c` — corrigée à `555aac3ae`
- P-003cfc · `src/rel/pilotpoint/pilotpoint.c` — corrigée à `555aac3ae`
- P-a53c7b · `src/rel/sel/sel.c` — corrigée à `555aac3ae`
- P-a398ba · `src/rel/title/title.c` — corrigée à `555aac3ae`
- P-5d5332 · `src/rel/main_rel/ranking.c` — corrigée à `b57f8d4d6`
<!-- fixed:end -->
