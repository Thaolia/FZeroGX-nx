> English version: [DECOMP_REQUESTS.md](DECOMP_REQUESTS.md)

# Demandes pour la décomp — sources à convertir dans `port/portable-types`

Transmission du port Switch vers [fzero-gx-decomp](https://github.com/Thaolia/fzero-gx-decomp), branche `port/portable-types`. Le port ne modifie jamais la décomp : chaque changement listé ici se fait dans le dépôt de la décomp.

Chaque changement doit garder le build matching : `python3 configure.py --version GFZE01 && ninja` affiche `16 files OK`, et `tools/portable/mwcc_objs.py compare AVANT APRES` rapporte 0 objet différent (voir `docs/PORTABLE_TYPES.md` dans la décomp).

Généré par `python3 src/probe_build.py --requests` à partir du dernier probe. La liste automatique contient les erreurs AArch64 absentes du run PPC32, les warnings de cast pointeur/entier et les pointeurs dont la cible fait 64 bits d'un côté et 32 de l'autre (`ptr_width`) : ce que le modèle de données LP64 casse. Les entrées manuelles (bugs à l'exécution, endianness) vont entre les marqueurs `manual` et survivent à la régénération. Les sources que le port remplace (`PORT_REPLACED` dans `src/probe_build.py`, par exemple `src/dol/os/OSLink.c`) ne sont pas sondées.

## Résumé

- HEAD de la décomp: `e0b5ac7bf`
- fichiers concernés: 26, sites: 60
  - `ptr_width`: 60
- Erreurs communes à PPC32 et AArch64 (dialecte CodeWarrior, TU collapse ; suivies par le travail R1 de la décomp, non listées ici): 973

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

- HEAD de la décomp : `e0b5ac7bf` · Statut : ouverte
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

- HEAD décomp : `e0b5ac7bf` · Statut : ouvert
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

- HEAD décomp : `e0b5ac7bf` · Statut : ouvert
- Catégorie : link (construction propre au système de build ; trouvée par `make link-game` dans le
  port)
- Symptôme : 17 fichiers déclarent `extern` des symboles nommés `OWNER__fzgx_offset_HEX` (par
  exemple `rel/movie_module/mpv_hdec.c:120`, `rel/profile/profile.c:609`) et les utilisent dans des
  tables. Rien ne les définit : le build matching réécrit la relocation en `OWNER + 0xHEX` dans
  l'objet (pool binding), si bien que tout autre compilateur et éditeur de liens laisse 324
  références non définies. La plupart sont dans `sel_static_disp_c.c` (155), `title/operation.c`
  (34), `profile/profile.c` (31), `enemy_ctrl.c` et `phys.c` (22 chacun), `spline.c` (20),
  `mpv_hdec.c` (18), `emb_paste_editor.c` (10).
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

- HEAD décomp : `e0b5ac7bf` · Statut : ouvert
- Catégorie : link (outillage de matching dans les sources du jeu)
- Symptôme : les amorces que le build matching compile dans `.fzgxpool` (une section que mwld
  ignore) sont des fonctions globales, et deux noms sont définis dans plusieurs fichiers :
  `fzgx_pool_primer` (`dol/adx/adx_tlk.c:213`, `rel/main_rel/sel_static_disp_c.c:5749`,
  `rel/movie_module/fn_12_3D624.c:18`) et `fzgx_bss_primer`
  (`rel/customize/emb_paste_editor.c:2506`, `rel/main_rel/effect_car.c:5678`). D'autres sont
  appelés mais jamais définis : `fzgx_sink`, `fzgx_sinkf`, `fzgx_int` (`adx_tlk.c:185-187`),
  `fzgx_touch` (`emb_paste_editor.c`), `fzgx_pool_use` (`sel/name_entry_b.c`),
  `primer_c`/`primer_d`/`primer_f`, `pool_f32`/`pool_f64`, `fn_8_89B8_primer_c` et
  `fn_8_8E00_pool_color` (`title/operation.c`). Un port qui lie tous les modules dans un seul
  exécutable obtient des définitions en double et des références non définies.
- Correction proposée : ne compiler les amorces et leurs puits que pour MWCC (`#ifdef __MWERKS__`),
  ou les rendre `static` avec des noms privés ; elles ne produisent aucun code que le jeu exécute.
- Vérification : `ninja` → `16 files OK` ; `mwcc_objs.py compare` → 0 objet différent ; plus aucun
  symbole `fzgx_*`/`*primer*` dans le rapport `make link-game` du port.

### M-018 · données initialisées définies à la fois dans une source et dans son unité de données

- HEAD décomp : `e0b5ac7bf` · Statut : ouvert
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
<!-- manual:end -->

## Entrées automatiques

<!-- auto:begin -->

### P-6d9b88 · `src/dol/fn_8002123C.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×12
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/dol/fn_8002123C.c:154` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:159` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:162` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:165` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:168` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:171` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:177` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:180` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:185` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:190` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:195` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/dol/fn_8002123C.c:201` `ptr_width` (warning): incompatible pointer types passing 'unsigned long *' to parameter of type 'u32 *' (aka 'unsigned int *')

### P-6cbfde · `src/rel/customize/toolkit_b.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×7
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/customize/toolkit_b.c:3523` `ptr_width` (warning): incompatible pointer types assigning to 'const unsigned long *volatile' from 'const u32[1]' (aka 'const unsigned int[1]')
  - `src/rel/customize/toolkit_b.c:3524` `ptr_width` (warning): incompatible pointer types assigning to 'const unsigned long *volatile' from 'const u32[1]' (aka 'const unsigned int[1]')
  - `src/rel/customize/toolkit_b.c:3525` `ptr_width` (warning): incompatible pointer types assigning to 'const unsigned long *volatile' from 'const u32[1]' (aka 'const unsigned int[1]')
  - `src/rel/customize/toolkit_b.c:3526` `ptr_width` (warning): incompatible pointer types assigning to 'const unsigned long *volatile' from 'const u32[1]' (aka 'const unsigned int[1]')
  - `src/rel/customize/toolkit_b.c:3527` `ptr_width` (warning): incompatible pointer types assigning to 'const unsigned long *volatile' from 'const u32[1]' (aka 'const unsigned int[1]')
  - `src/rel/customize/toolkit_b.c:3528` `ptr_width` (warning): incompatible pointer types assigning to 'const unsigned long *volatile' from 'const u32[1]' (aka 'const unsigned int[1]')
  - `src/rel/customize/toolkit_b.c:3529` `ptr_width` (warning): incompatible pointer types assigning to 'const unsigned long *volatile' from 'const u32[1]' (aka 'const unsigned int[1]')

### P-d00b54 · `src/rel/customize/emblem.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×5
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/customize/emblem.c:179` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')
  - `src/rel/customize/emblem.c:211` `ptr_width` (warning): incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') from 'uptr *' (aka 'unsigned long *')
  - `src/rel/customize/emblem.c:229` `ptr_width` (warning): incompatible pointer types passing 'uptr *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/rel/customize/emblem.c:230` `ptr_width` (warning): incompatible pointer types passing 'uptr *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/rel/customize/emblem.c:529` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')

### P-34f8be · `src/dol/runtime/ansi_files.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×3
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/dol/runtime/ansi_files.c:56` `ptr_width` (warning): incompatible function pointer types initializing 'IOProc' (aka 'int (*)(unsigned int, unsigned char *, unsigned long *, void (*)(void))') with an expression of type 'int (uptr, u8 *, size_t *, void (*)(void))' (aka 'int (unsigned long, unsigned char *, unsigned long *, void (*)(void))')
  - `src/dol/runtime/ansi_files.c:59` `ptr_width` (warning): incompatible function pointer types initializing 'IOProc' (aka 'int (*)(unsigned int, unsigned char *, unsigned long *, void (*)(void))') with an expression of type 'int (uptr, u8 *, size_t *, void (*)(void))' (aka 'int (unsigned long, unsigned char *, unsigned long *, void (*)(void))')
  - `src/dol/runtime/ansi_files.c:62` `ptr_width` (warning): incompatible function pointer types initializing 'IOProc' (aka 'int (*)(unsigned int, unsigned char *, unsigned long *, void (*)(void))') with an expression of type 'int (uptr, u8 *, size_t *, void (*)(void))' (aka 'int (unsigned long, unsigned char *, unsigned long *, void (*)(void))')

### P-ea2c68 · `src/dol/sasnd/sasnd_core.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×3
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/dol/sasnd/sasnd_core.c:451` `ptr_width` (warning): incompatible function pointer types passing 'void (uptr)' (aka 'void (unsigned long)') to parameter of type 'ARQCallback' (aka 'void (*)(unsigned int)')
  - `src/dol/sasnd/sasnd_core.c:490` `ptr_width` (warning): incompatible function pointer types passing 'void (uptr)' (aka 'void (unsigned long)') to parameter of type 'ARQCallback' (aka 'void (*)(unsigned int)')
  - `src/dol/sasnd/sasnd_core.c:1200` `ptr_width` (warning): incompatible function pointer types passing 'void (uptr)' (aka 'void (unsigned long)') to parameter of type 'ARQCallback' (aka 'void (*)(unsigned int)')

### P-70ab08 · `src/rel/movie_module/sfd_mps.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×3
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/movie_module/sfd_mps.c:662` `ptr_width` (warning): incompatible pointer types assigning to 'sptr *' (aka 'long *') from 's32 *' (aka 'int *')
  - `src/rel/movie_module/sfd_mps.c:696` `ptr_width` (warning): incompatible pointer types assigning to 'sptr *' (aka 'long *') from 's32 *' (aka 'int *')
  - `src/rel/movie_module/sfd_mps.c:1389` `ptr_width` (warning): incompatible pointer types passing 'uptr *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')

### P-62fbb8 · `src/rel/movie_module/sfd_ply.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×3
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/movie_module/sfd_ply.c:469` `ptr_width` (warning): incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') from 'uptr[137]' (aka 'unsigned long[137]')
  - `src/rel/movie_module/sfd_ply.c:578` `ptr_width` (warning): incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') from 'uptr[137]' (aka 'unsigned long[137]')
  - `src/rel/movie_module/sfd_ply.c:625` `ptr_width` (warning): incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') from 'uptr *' (aka 'unsigned long *')

### P-833cda · `src/dol/runtime/buffer_io.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×2
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/dol/runtime/buffer_io.c:88` `ptr_width` (warning): incompatible pointer types passing 'u32 *' (aka 'unsigned int *') to parameter of type 'size_t *' (aka 'unsigned long *')
  - `src/dol/runtime/buffer_io.c:109` `ptr_width` (warning): incompatible pointer types passing 'u32 *' (aka 'unsigned int *') to parameter of type 'size_t *' (aka 'unsigned long *')

### P-55b446 · `src/rel/customize/emb_memcard.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×2
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/customize/emb_memcard.c:268` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')
  - `src/rel/customize/emb_memcard.c:280` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')

### P-33aade · `src/rel/main_rel/_prolog_b.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×2
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/main_rel/_prolog_b.c:386` `ptr_width` (warning): incompatible pointer types passing 'uptr *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/rel/main_rel/_prolog_b.c:2045` `ptr_width` (warning): incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') from 'uptr *' (aka 'unsigned long *')

### P-024381 · `src/rel/main_rel/screen_effect_b.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×2
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/main_rel/screen_effect_b.c:1182` `ptr_width` (warning): incompatible pointer types passing 'uptr *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')
  - `src/rel/main_rel/screen_effect_b.c:1196` `ptr_width` (warning): incompatible pointer types passing 'uptr *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')

### P-54178f · `src/rel/movie_module/sfd_lib.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×2
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/movie_module/sfd_lib.c:184` `ptr_width` (warning): incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') from 'uptr *' (aka 'unsigned long *')
  - `src/rel/movie_module/sfd_lib.c:305` `ptr_width` (warning): incompatible pointer types passing 'uptr (*)[137]' (aka 'unsigned long (*)[137]') to parameter of type 'u32 *' (aka 'unsigned int *')

### P-176ea7 · `src/dol/adx/lsc_err.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/dol/adx/lsc_err.c:17` `ptr_width` (warning): incompatible pointer types initializing 'uptr *' (aka 'unsigned long *') with an expression of type 'u32[]' (aka 'unsigned int[]')

### P-9acfcf · `src/dol/av/avsystem.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/dol/av/avsystem.c:402` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')

### P-25c1bd · `src/dol/fn_8008580C.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/dol/fn_8008580C.c:39` `ptr_width` (warning): incompatible pointer types passing 'size_t *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')

### P-b4d14a · `src/dol/trk/serpoll.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/dol/trk/serpoll.c:147` `ptr_width` (warning): incompatible pointer types passing 'uptr *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')

### P-3f1fbf · `src/rel/customize/editor.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/customize/editor.c:530` `ptr_width` (warning): incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') from 'uptr *' (aka 'unsigned long *')

### P-50d0e7 · `src/rel/main_rel/bg_common.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/main_rel/bg_common.c:2311` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')

### P-b5c559 · `src/rel/main_rel/bg_for.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/main_rel/bg_for.c:1364` `ptr_width` (warning): incompatible pointer types initializing 'uptr *' (aka 'unsigned long *') with an expression of type 'u32 *' (aka 'unsigned int *')

### P-080bd3 · `src/rel/main_rel/car.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/main_rel/car.c:6263` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')

### P-250bcf · `src/rel/main_rel/driver.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/main_rel/driver.c:1035` `ptr_width` (warning): incompatible pointer types initializing 'uptr *' (aka 'unsigned long *') with an expression of type 'u32 *' (aka 'unsigned int *')

### P-a76ad2 · `src/rel/main_rel/sel_static_disp.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/main_rel/sel_static_disp.c:5888` `ptr_width` (warning): incompatible pointer types initializing 'uptr *' (aka 'unsigned long *') with an expression of type 'u32 *' (aka 'unsigned int *')

### P-8a8328 · `src/rel/main_rel/sound.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/main_rel/sound.c:2678` `ptr_width` (warning): incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') from 'uptr *' (aka 'unsigned long *')

### P-d1584b · `src/rel/movie_module/mpv_cdec.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/movie_module/mpv_cdec.c:702` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')

### P-708467 · `src/rel/movie_module/mpv_umc.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/movie_module/mpv_umc.c:655` `ptr_width` (warning): incompatible pointer types assigning to 'uptr *' (aka 'unsigned long *') from 'u32 *' (aka 'unsigned int *')

### P-00e4f4 · `src/rel/movie_module/mwsfdfrm.c`

- HEAD de la décomp: `e0b5ac7bf` · Statut: ouverte
- Catégorie: `ptr_width` ×1
- Correction proposée (`ptr_width`): la cible d'un pointeur fait 64 bits (`uptr`/`sptr`) d'un côté et 32 bits (`u32`/`s32`) de l'autre : en LP64 les accès lisent ou écrivent des mots de 8 octets sur des données de 4 (ou l'inverse) ; donner au pointeur la largeur des données qu'il parcourt, `u32 *` sur des mots de 32 bits et `uptr *` seulement sur de vrais emplacements d'adresse

  - `src/rel/movie_module/mwsfdfrm.c:543` `ptr_width` (warning): incompatible pointer types passing 'uptr *' (aka 'unsigned long *') to parameter of type 'u32 *' (aka 'unsigned int *')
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
<!-- fixed:end -->
