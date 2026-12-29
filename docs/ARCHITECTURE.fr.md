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
| `src/launcher/` | point d'entrée NRO : les lignes et réglages du menu (`menu_model.c`), son image (`menu_view.c`, le peintre `paint.c`, les bitmaps Lato `font_data.c`), scan des disques, le buffer d'écran deko3d (`ui.c`), log, handler d'abort ; démarrage du jeu (`game_run.c`, avec `ord_pool.c`, le lecteur de la réserve de la table d'ordre de ses détecteurs, compilé côté jeu seulement, et `cpu_drive.c`, le mot de script `CPU` et le pilote CPU) |
| `src/compat/` | ce dont le code du jeu a besoin hors CodeWarrior : intrinsics MWCC, hooks `fzgx_platform_*` de la décomp, runtime CodeWarrior (`mwcc_runtime.c`) |
| `src/platform/os/` | bibliothèque OS du SDK : arène, heure et calendrier, reports/panics, modes, reset (`os_core.c`) ; threads (`os_thread.c`) ; modules REL (`os_module.c`) ; interruptions, caches, registres PPC et le reste (`os_sdk.c`) |
| `src/platform/dvd/` | bibliothèque DVD du SDK : FST et chemins, lectures depuis un dossier extrait ou une ISO, thread d'E/S (`dvd_fs.c`, `dvd.c`) |
| `src/platform/vi/` | bibliothèque VI du SDK : cadence des retraces, état du frame buffer pour le renderer (`vi.c`) |
| `src/platform/gx/` | GX : réceptacle FIFO, décodeur du flux de commandes, décodeur de textures, ubershaders TEV et XF, enregistreur et file de frames, thread de rendu deko3d, carte des adresses GX et vues MEM1, objets texture, palettes et listes d'affichage (`gx_fifo.c`, `gx_gp.c`, `gx_texture.c`, `gx_tev.c`, `gx_xf.c`, `gx_frame.c`, `gx_dk.c`, `gx_addr.c`, `gx_api.c`, synchronisation et PE (`gx_misc.c`), chemin de rendu du jeu (`gx_game.c`), `shaders/`) |
| `src/platform/pad/` | bibliothèques PAD et SI du SDK : un état de manette par port, lu par PADRead et par les appels SI bruts (`pad.c`), backend libnx (`pad_nx.c`) |
| `src/platform/net/` | la session en ligne : protocole, transport UDP, échange des manettes (voir Jeu en ligne, étape 2) |
| `src/platform/ar/` | bibliothèques AR et ARQ du SDK : l'ARAM en tampon hôte de 16 Mio, allocateur en pile, ARQ synchrone (`ar.c`) |
| `src/platform/ax/` | AX, MIX, AXFX et AI du SDK : mixeur de voix en C (`ax.c`), niveaux MIX (`mix.c`), API des effets (`axfx.c`), thread de sortie et rééchantillonnage 32→48 kHz (`ax_out.c`) |
| `src/platform/mtx/` | les fonctions MTX du SDK que la décomp n'a qu'en assembleur paired-single : identité, échelle, quaternion, projections de lumière (`mtx.c`) |
| `src/platform/card/` | carte mémoire : image `.raw` compatible Dolphin (`gcmc.c`) |
| `src/tools/dksh_info.py`, `dksh_mesa_schedule.py` | en-têtes de programmes DKSH et contrôle du scratch ; control words réécrits selon les règles d'émission de Mesa |
| `src/tools/fzgx_disc.py` | outil PC : image disque → arborescence, conversion little-endian |
| `src/tools/gen_cpu_rates.py` | les niveaux les plus hauts du pilote ordinateur, lus dans `enemy_ctrl.c` de la décomp vers `BUILD_DIR/include/cpu_rates.h` à la compilation (valeurs du jeu, jamais commitées) |
| `src/tools/check_third_party.sh` | échoue si le sous-module est modifié ou pas au commit épinglé |
| `src/tools/compile_game.py`, `link_game.py`, `game_archive.py` | toutes les sources de la décomp compilées pour la Switch, l'analyse d'édition de liens (doublons, références non définies, objets retail découpés en plusieurs copies), l'archive du jeu pour `make game-nro` |
| `src/tools/abi_check.py`, `wrap_trace.py` | incohérences de déclarations d'un fichier à l'autre (`make abi-check`) ; le traceur d'appels de `make trace-nro` |
| `src/tools/make_icon.py`, `assets/icon_{USA,PAL,JPN}.jpg` | l'icône du NRO, une par région (JPEG 256x256, une image originale : une piste néon et une machine en vol stationnaire, la région dans un bandeau en bas) ; le Makefile tire l'icône (`APP_ICON`) et le titre (`FZeroGX-nx (PAL)`) de `FZGX_VERSION`, et `python3 -I src/tools/make_icon.py PAL assets/icon_PAL.jpg` en redessine une |
| `src/tools/gen_font.py`, `assets/fonts/` | rend les cinq polices du launcher depuis Lato (SIL OFL 1.1) dans `src/launcher/font_data.c`, 4 bits de couverture par pixel ; le fichier généré est versionné, donc construire le portage ne demande ni Pillow ni la police ; le texte de licence de la police |
| `third_party/uam/` | le compilateur de shaders de devkitPro (sous-module, licence zlib, MIT de Mesa pour `mesa-imported/`), construit pour le PC par le paquet devkitPro et pour la Switch par `make` (`libuam_nx.a`), non modifié |
| `src/platform/uamc/` | l'unique point d'entrée C du build Switch d'uam : `fzgx_uam_compile` (texte GLSL et étage en entrée, fichier DKSH en sortie), sur la classe `DekoCompiler` d'uam |
| `src/platform/gx/gx_spec_build.c` | ce qui transforme une clé de shader en module d'un pack sans PC : la source spécialisée d'une clé, la réécriture des control words d'un DKSH, la lecture et l'écriture d'un pack ; du C simple, jumeau de `tev_spec.py` et `dksh_mesa_schedule.py` |
| `src/launcher/shader_build.c` | la ligne Shaders du launcher : compte les clés en attente sur la carte SD et les compile dans les packs de la SD |
| `src/tools/spec_build_host.c` | frontal hôte de `gx_spec_build.c`, que `tests/test_spec_build.py` tient aux outils Python octet pour octet |
| `src/tools/uam_switch.cross`, `uam_cflags.py`, `meson_shim/` | le build Switch d'uam : le fichier cross de meson, les options d'inclusion et de définition de son build pour l'enveloppe, et un remplaçant du module `distutils` que demande le fichier de build d'uam (disparu de Python 3.12) |
| `src/tools/ui_preview.c` | outil hôte (`make ui-preview`) : dessine les écrans du launcher en fichiers PPM avec le code que la console exécute |
| `src/launcher/state_hash.c`, `src/tools/state_diff.py` | le test de déterminisme pour le jeu en ligne : hash par page de la mémoire du jeu enregistrés pendant un run (option de debug `state_hash`), et l'outil PC qui compare deux runs |
| `assets/shader_keys/` | les clés TEV et XF dont sont construits les packs de shaders spécialisés (`make spec-keys` ajoute les clés des logs et des fichiers `*_keys_new.txt` d'une console) |
| `assets/demo.gif` | l'illustration en haut des README : un enregistrement de 24 s au téléphone du portage sur une Switch (menu d'accueil, lanceur, logos, écran titre, choix du mode), fait depuis les pixels non tournés de la vidéo (sa balise de rotation la faisait afficher couchée par les lecteurs), 480 px de large, 10 fps, 64 couleurs, 9,2 Mo |
| `src/debug/heap_check.c` | `make heapcheck-nro` : l'`OSCheckHeap` du jeu avant et après chaque opération de tas |
| `src/debug/cri_error.c` | dans `game-nro` (`-Wl,--wrap=fn_800595A4`) : écrit chaque texte d'erreur des bibliothèques CRI (ADX, Sofdec) sous la forme `cri error N: …` |
| `src/debug/alloc_watch.c` | dans `game-nro` (`-Wl,--wrap=fn_80009830`, `fn_80008E34`) : en mode déterministe, écrit les blocs des tas du jeu qui recouvrent une fenêtre surveillée de l'arène, avec la chaîne des cadres, sous la forme `alloc watch: …` |
| `src/debug/packet_watch.c` | dans `game-nro` (`-Wl,--wrap=fn_1_4FC50`, `fn_1_4F734`) : en mode déterministe, journalise une fois par appelant un paquet de police dont le `vertex_callback` n'est ni 0 ni une adresse de l'image, avec la chaîne des appelants, sous la forme `packet watch: …` |
| `src/debug/tev_stages.c` | dans `game-nro` (`-Wl,--wrap=fn_80073678`) : journalise un nombre d'étages TEV supérieur à 8 (`tev stages: N …`, les drapeaux de couleur multiply/add, le hook matériau, la chaîne de trames) pour repérer une demande de 16 étages (438 clés de shader de ce type viennent d'un run d'un build transitoire le 2026-12-05 et ne sont pas revues ; elles sont retirées du fichier de clés) |
| `src/probe_build.py` | probe LP64 de la décomp, écrit `docs/DECOMP_REQUESTS*.md` |
| `tests/` | tests host (`make test`) |
| `.github/workflows/release.yml` | release des NRO du jeu USA et PAL, lancée à la main avec un tag et une case prerelease (modèle de BO-Zombies_switch : l'étape de release crée le tag sur le commit construit). `make test` tourne sur le runner Ubuntu 24.04 nu ; `make game-nro LTO=1` tourne dans l'image Docker de devkitPro épinglée par digest (devkitA64 r29.2, GCC 15.2.0 ; les serveurs de devkitPro refusent les runners GitHub avec un 403), seccomp non confiné pour le `setarch -R` d'uam : l'USA d'abord, puis le PAL (`FZGX_VERSION=GFZP01`, un `BUILD_DIR` à lui, `USA_GAME` les objets du build USA, son dossier de travail des shaders et sa bibliothèque uam) ; chaque stamp de build doit nommer un commit propre et se trouver dans son NRO. La release contient un zip par région sur le modèle de BO-Zombies_switch, fait par `src/tools/package_release.sh usa|pal` (entrées datées par le commit : un même commit donne la même archive) : l'arborescence de carte SD (`switch/fzerogx/fzerogx.nro` ou `switch/fzerogx_pal/fzerogx.nro`), `tools/fzgx_disc.py`, `LICENSE`, et les instructions `README.txt` et `LISEZMOI.txt` de `docs/release/` (tag, stamp de build et valeurs de la région remplis), avec le SHA-256 du zip ; les ELF restent un artefact de workflow de 90 jours pour résoudre les crashs |
| `docs/` | constats, demandes à la décomp, ce fichier |
| `docs/reports/` | un `probe_<head>.md`, `probe_compat_<head>.md`, `link_<head>.md` et `abi_<head>.md` par ronde de la décomp (chiffres bruts de `make probe`, `link-game` et `abi-check`), liés depuis `FINDINGS.fr.md` |

Prévu : lier le jeu dans le NRO. Son démarrage appelle `fzgx_os_init`, puis
`fzgx_gx_addr_set_arena` sur la même arène, `fzgx_ax_start`, et une fois par retrace sur le
thread du jeu `fzgx_dvd_pump`, `fzgx_card_pump` et `fzgx_pad_poll`.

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

## Couche de compatibilité (`src/compat/`)

- `mwcc_intrinsics.h` est inclus de force (`-include`) dans chaque unité de traduction de la
  décomp. Il définit, hors `__MWERKS__`, les intrinsics CodeWarrior qu'appelle la décomp, avec les
  prototypes exacts de ses déclarations locales (`extern f64 __fabs(f64);` reste valide après
  lui) : `__fabs`, `__fabsf`, `__abs`, `__fmadds` (fusionné), `__frsqrte`, `__cntlzw`,
  `__rlwinm`, `__rlwnm`, `__rlwimi` (numérotation de bits PowerPC, masques qui bouclent),
  `__lwbrx`/`__lhbrx`/`__stwbrx` (accès little-endian à base + offset), `__dcbz` (met à zéro tout
  le bloc de 32 octets : le code s'en sert pour effacer la mémoire), `__dcbt` (prefetch), `__sync`
  (barrière complète). Uniquement des builtins du compilateur, aucun header libc.
- `fzgx_platform.c` fournit les hooks que déclarent les headers portables de la décomp : GQR0-7
  par thread (`include/gqr.h`), et la time base à 40,5 MHz (`include/ppc_ops.h`), tirée du
  compteur système à 19,2 MHz (× 135 / 64, exact) sur Switch et de `CLOCK_MONOTONIC` sur un host.
- `python3 src/probe_build.py --compat` mesure la décomp comme le port la compile : header inclus
  de force, et l'appel d'une fonction non déclarée redevient une erreur (le `-Wno-everything` du
  probe simple les cache, et un `int` implicite tronque un pointeur renvoyé en LP64). Les blocs
  asm ne sont pas couverts ici : ceux du SDK disparaissent avec la couche plateforme, ceux du jeu
  demandent du C dans la décomp.

## Cœur de l'OS (`src/platform/os/os_core.c`)

Les fonctions OS du SDK qu'appelle le jeu et qui ne touchent pas aux threads, avec les types du
SDK (le `dolphin/os/OSArena.h` de la décomp déclare ceux de l'arène depuis la correction de la
demande M-006) :

- Arène : `OSGetArenaLo/Hi`, `OSSetArenaLo/Hi`, `OSAllocFromArenaLo/Hi`. `fzgx_os_init()` donne à
  l'OS un bloc de mémoire du host (l'arène MEM1 de la console). Les allocations arrondissent le
  début et la taille à l'alignement, comme le SDK ; un manque de place est un `OSPanic`.
- Heure : `OSGetTime` est la time base à 40,5 MHz plus un décalage qui la fait compter depuis le
  2000-01-01 00:00 heure locale (donnée à `fzgx_os_init`, comme l'IPL de la console la réglait
  depuis la RTC) ; `OSGetTick` ses 32 bits bas. `OSTicksToCalendarTime` convertit avec les
  conventions du SDK (mois 0-11, jours de l'année depuis 0, dimanche = 0, msec/usec), testé contre
  la bibliothèque C de 1990 à 2090.
- `OSReport` et `OSPanic` passent par un hook (`fzgx_os_set_report`, stderr par défaut) ; après
  un panic un autre hook arrête le jeu (`fzgx_os_set_exit`, `abort` par défaut).
- `OSGet/SetProgressiveMode` (réglé par le launcher), `OSGet/SetEuRgb60Mode` (un bit stocké comme dans le mot SRAM du SDK ; le launcher règle sa valeur de départ par `fzgx_os_set_eurgb60`, 1 pour un disque PAL à 60 Hz), `OSGetSoundMode` (stéréo), `OSGetResetCode`
  (0 : toujours un démarrage à froid), `OSSetSaveRegion` (rien ne survit à un redémarrage),
  `OSResetSystem` (hook de reset, `exit` par défaut).
- Ce que `dolphin/hw_regs.h` de la décomp déclare hors MWCC pour que le port le définisse :
  `__OSBusClock` (162 MHz, donc `OS_TIMER_CLOCK` vaut la time base à 40,5 MHz) et
  `fzgx_platform_locked_cache`, le locked cache de 16 Kio du Gekko (`LC_BASE`), où le moteur garde
  ses matrices de travail : un buffer aligné sur 32 octets (demande M-023, corrigée).

## Threads de l'OS (`src/platform/os/os_thread.c`)

La console a un seul CPU : le thread prêt de plus haute priorité tourne, un thread moins
prioritaire seulement pendant que tous les plus prioritaires attendent. Le port garde cette règle.
Chaque `OSThread` est un thread du host (avec sa propre pile de 256 Kio ou plus ; le buffer de pile
du jeu est trop petit pour du code 64 bits), mais seul le thread qui détient le « CPU » exécute du
code de jeu ; les autres sont garés.

- Le CPU change de mains aux points d'ordonnancement : `OSResumeThread` d'un thread plus prioritaire
  (il tourne avant le retour de l'appel), `OSYieldThread` (même priorité, ordre FIFO), la fin ou
  l'annulation du thread en cours, et `fzgx_os_block_begin`/`fzgx_os_block_end` autour des attentes
  host de la couche plateforme (vsync, DVD), là où le thread principal de la console dormait.
- Pas de préemption entre ces points : un thread qui devient prêt pendant qu'un moins prioritaire
  tourne attend le prochain point d'ordonnancement de celui-ci. Le jeu crée un seul thread
  (`bg_common.c`, priorité 30, détaché, un travail par resume) contre 16 pour le thread principal,
  donc le thread principal attend au plus la fin d'un travail.
- `OSCancelThread` marque tout de suite le thread comme terminé et libère l'`OSThread` du jeu pour
  qu'il le réutilise (le jeu recrée son worker dans la même structure) ; le thread host garé se
  termine à son réveil. Un thread détaché finit avec l'état 0, un autre avec `MORIBUND` et son
  résultat dans `val`.
- Les threads du host sont mis en commun (32 workers au plus, `fzgx_os_thread_workers()`) : un thread
  du jeu qui se termine ou est annulé rend son thread host (un `longjmp` hors du point d'entrée du
  jeu), et le `OSCreateThread` suivant réutilise un worker libre dont la pile suffit. Le jeu crée un
  thread par image JPEG de portique (`bg_common.c`), et un pthread détaché chacun a épuisé la mémoire
  de la console (`ENOMEM`) après quelques dizaines : plus de chiffres du compte à rebours, un
  accélérateur sans effet (FZeroGX-nx, console, 2026-12-04). Un create qui ne trouve aucun worker
  échoue et journalise la taille du pool.
- Le pool est rejoint quand le jeu quitte `main` (`fzgx_os_thread_shutdown`, appelé par `game_run.c` avant l'arrêt du
  rendu, du son et du disque, pour que la dernière attente d'un thread soit encore servie). libnx prend la pile d'un
  thread dans le tas du processus et la prête au noyau jusqu'au join du thread, et hbloader donne le même tas au NRO
  suivant : avec les workers laissés en attente, le deuxième lancement sans fermer hbmenu plantait sur ces pages
  (console, 2026-12-22, `_malloc_r`, à environ 396 Mio dans le tas). Le lanceur journalise `heap at start` /
  `heap at exit` avec le nombre de blocs qui ne sont pas en lecture-écriture : sous Ryujinx 4 blocs de 266 240 octets
  sans l'arrêt, 0 avec. Corrigé, non exécuté sur la console.
- Fonctions utilisées par le jeu : `OSCreateThread`, `OSResumeThread`, `OSCancelThread`,
  `OSIsThreadTerminated` ; fournies en plus : `OSGetCurrentThread`, `OSYieldThread`. La décomp
  déclare les quatre premières dans `dolphin/os/OSThread.h` (demande M-007, corrigée).
- `tests/test_os_thread.c` tourne sous ThreadSanitizer : ordre d'exécution par priorité, exécution
  pendant une attente plateforme, annulation avant et après le resume, réutilisation de
  l'`OSThread`, yield, suspension, changements de priorité et verrou du scheduler.
- Aussi pour le jeu lié : `OSSuspendThread` (un thread qui se suspend cède le CPU),
  `OSSetThreadPriority` (un point d'ordonnancement), `OSGetThreadPriority`, `OSDisableScheduler`/
  `OSEnableScheduler` (aucun changement de thread tant qu'il est coupé) et `__OSReschedule`.

## OS : le reste du SDK (`src/platform/os/os_sdk.c`)

Le reste des bibliothèques OS, PPC et cache du SDK qu'appelle le jeu lié, là où le matériel de la
console n'a plus rien à faire :

- Interruptions. La seule « interruption » qui exécute du code du jeu est le callback de frame
  audio, sur le thread audio : `ax.c` appelle `fzgx_os_irq_enter/leave` autour. Sur un thread du
  jeu, `OSDisableInterrupts` attend la fin d'un callback en cours et tient le suivant à l'écart
  jusqu'à `OSRestoreInterrupts`/`OSEnableInterrupts` ; dans le callback, les interruptions sont déjà
  coupées. Les threads du jeu ne s'attendent jamais entre eux ici (le scheduler n'en exécute qu'un à
  la fois) : un thread qui cède le CPU interruptions coupées ne fait que retarder l'audio. Les
  handlers passés à `__OSSetInterruptHandler` sont enregistrés et jamais appelés ; les contextes
  (`OSClearContext`, `OSSetCurrentContext`, `OSGetCurrentContext`) sont ceux du thread host.
- Caches : les appels `DC*` sont des barrières complètes (les caches de la Switch sont cohérents,
  rien ne lit la mémoire du jeu par DMA derrière eux). Le locked cache est
  `fzgx_platform_locked_cache` : `LCLoadBlocks` et `LCStoreBlocks` copient n blocs de 32 octets
  (0 vaut 128, comme dans le champ matériel) et sont terminés à leur retour.
- Registres PPC : `PPCSync` est une barrière, `PPCMfhid2` indique paired singles, write gather et
  locked cache actifs, les compteurs de performance (mesures de THP) lisent 0.
- `OSInit` ne fait rien (la glue du launcher l'a fait), `OSRegisterVersion` logue, les fonctions de
  reset ne sont pas gardées (un reset termine le jeu), rien ne survit à un redémarrage, mémoire de
  24 Mio, encodage de police ANSI, le bouton reset n'est jamais pressé. La police ROM n'est pas sur
  le disque : `OSInitFont` renvoie 0 et les glyphes n'ont pas de largeur, donc les écrans d'erreur
  disque n'affichent pas de texte.
- `lbl_80095EC0` : un buffer de 0x8C000 octets des données de main.dol que `game_main.c` dessine
  comme une image CMPR 640x480. Le port le définit à zéro, et le launcher copie ses octets depuis le
  `main.dol` de l'utilisateur quand le disque est la version dont le code est compilé (GFZE01) ;
  l'unité de la décomp, construite depuis l'asset extrait, n'est jamais compilée.
- `src/compat/mwcc_runtime.c` : les helpers CodeWarrior (`__cvt_fp2unsigned` saturant, qui prend un
  double comme le déclare la décomp, `__div2i`,
  `__shl2i`, `__cvt_sll_dbl`) et les fonctions MSL que le jeu appelle par adresse (`vsprintf`,
  `atof`, `fread`) au-dessus de newlib. `vsprintf` suit MSL : un `%s` NULL n'écrit rien, et non le
  « (null) » de newlib (le jeu teste qu'un chemin formaté vaut juste `.skl`/`.mta` pour sauter
  l'ouverture d'une partie absente, d'où les recherches `(null).skl`).
- `tests/test_os_sdk.c` (ThreadSanitizer) : interruptions face à un thread de callback,
  imbrication, handlers, copies du locked cache, helpers du runtime.

## Modules REL (`src/platform/os/os_module.c`)

La console charge le code du jeu par modules : `main.rel` (décodé depuis `enemy_line/line__.bin`
par le module `sample`) et les fichiers `fze.*.rel`, lus sur le disque et relogés en place par
`OSLink`, après quoi le jeu appelle le `_prolog` du module via l'en-tête relogé. Le port lie tous
les modules dans l'exécutable.

- Le build enregistre chaque module (`fzgx_os_register_module`) avec son id REL et ses points
  d'entrée : main_rel 1, customize 3, option 4, movie 5, story 7, title 8, car_colchg 9, sel 10,
  movie_module 12, replay 13, pilotpoint 14, winning 15, profile 16, interview 17, sample 18 (ids
  lus dans les en-têtes REL, conformes aux préfixes de symboles `fn_<id>_` de la décomp). Chaque
  module définit `_prolog`/`_epilog`/`_unresolved` : le build du port les renomme par module.
- Le jeu lit toujours le fichier REL (ses tailles de buffer et de bss en viennent). `OSLink` et
  `OSLinkFixed` lisent l'en-tête en big-endian, refusent un id inconnu, une version REL au-delà de
  3 ou une image liée deux fois, mettent le bss à zéro et enregistrent l'image ; `OSUnlink`
  l'oublie.
- `fzgx_platform_module_entry(image, which)` donne la fonction prolog, epilog ou unresolved d'une
  image liée. Le jeu l'appelle hors MWCC via `FZGX_MODULE_ENTRY` (le `rel_module.h` de la
  décomp, demande M-008, corrigée) : les champs 32 bits de l'image ne peuvent pas contenir une
  adresse 64 bits.
- Retail relie à nouveau chaque module sauf main_rel (1) et l'amorce `sample` (18) à chaque entrée dans son mode (le REL est
  relu, `OSLink` met son bss à zéro, `.data` revient du fichier), donc les variables d'un module repartent de leurs valeurs
  initiales à chaque fois. Dans le port elles vivent dans l'exécutable et garderaient les valeurs de la visite précédente
  (compteurs de fondu et de récompense de pilotpoint, état des écrans option et customize, graine aléatoire de l'interview).
  `game_archive.py` écrit donc une copie du script d'édition de liens de libnx (`dkp/libnx/switch.ld` dans le dossier de build du
  jeu ; les éditions de liens du jeu tournent avec `DEVKITPRO` pointant là, ce que lit `switch.specs`, car un script `INSERT` est
  refusé après le script complet de libnx) qui rassemble le `.data*` de chaque module relié dans une section de sortie et son
  `.bss*`/`COMMON` dans une autre, avec `fzgx_reldata_<module>_start/_end` et `fzgx_relbss_<module>_start/_end` autour (aucune
  variable n'est partagée entre modules : vérifié sur les objets). `game_run.c` met les plages dans le registre
  (`fzgx_module.data_*`, `bss_*`). `OSLink` copie la plage `.data` (environ 1,7 Mio en tout) au premier lien d'un module, puis à
  chaque lien suivant la remet en place et met la plage bss à zéro ; main_rel et `sample` n'ont pas de plage. Les sections bss
  des modules sont placées avant le `.bss` propre de libnx, que seul le code de démarrage du chargeur efface : le premier
  `OSLink` du module les met à zéro, et aucun code du module ne tourne avant.
  `tests/test_os_module.c` le couvre. Pas corrigé par cela, et un bug de retail aussi : `fn_14_80B4` puis `fn_14_2AFC` de
  pilotpoint utilisent un bloc libéré.

## Fenêtres MMU (`src/platform/os/os_mmu.c`)

La version retail construit une table de pages PowerPC et y mappe des buffers à des adresses
virtuelles (`src/dol/av/mmu.c` dans la décomp, de l'assembleur autour de C). Le jeu utilise une
fenêtre : `_prolog.c` mappe la table des voitures décompressée (24 Kio) à 0x23800000, et `car.c` /
`sel_static_disp_c.c` la lisent par `FZGX_MMU_ADDR` (`include/mmu_addr.h`) de la décomp, qui
appelle `fzgx_platform_mmu_address` hors MWCC.

- `fn_800074C4` enregistre une fenêtre (base virtuelle, buffer hôte, taille arrondie à des pages
  de 4 Kio, comme la version retail mappe des pages entières) ; mapper de nouveau la même base la
  remplace. Quatre fenêtres au plus, aucune sur la plage des handles.
- Le mot 0 d'un descripteur de voiture est l'adresse 32 bits de son nom : une adresse de fenêtre
  pour une machine intégrée, un pointeur hôte pour la machine personnalisée, trop large pour 32
  bits sur la console. Le jeu stocke ce dernier sous la forme `FZGX_MMU_HANDLE(p)`
  (`include/mmu_addr.h`), qui appelle `fzgx_platform_mmu_handle` hors MWCC : le pointeur entre
  dans une table de 64 et son handle vaut 0xFFFF0000 + son indice (le même pointeur reçoit toujours
  le même handle, NULL vaut 0).
- `fzgx_platform_mmu_address` renvoie base + décalage dans une fenêtre, le pointeur d'un handle,
  et toute autre adresse inchangée.
- L'initialisation VM (`fn_800071B8`, qui réserve la table de pages dans l'arène) et le changement
  de protection (`fn_800075AC`, qui renvoie 0) ne font rien : le port n'a pas de table de pages.
- Les trois fonctions sont déclarées une seule fois par `include/mmu.h` de la décomp, que
  `os_mmu.c` inclut (M-013, corrigée dans `e0b5ac7bf`). Les structures qui lisent les descripteurs
  gardent leur disposition retail sur toutes les cibles depuis `62b2be4de` (M-014), avec le handle
  ci-dessus.

## DVD (`src/platform/dvd/`)

- `fzgx_dvd_mount(chemin)` prend un dossier écrit par `fzgx_disc.py` ou une image ISO/GCM brute.
  L'en-tête du disque (magic vérifié) et le FST sont validés comme le fait l'outil d'extraction
  (règles de noms, imbrication, fichiers à l'intérieur de l'image). Les numéros d'entrée sont les
  index FST du disque.
- Toute lecture est une lecture à un offset du disque. Une image est lue directement. Un dossier
  est une table triée de régions : `sys/boot.bin`, `bi2.bin`, `apploader.img`, `main.dol`,
  `fst.bin` à leurs offsets disque, et chaque fichier à son offset FST. Les octets hors région se
  lisent à zéro, et une lecture qui dépasse la fin d'un fichier renvoie les octets qui suivent sur
  le disque, comme sur la console. Le test lit tout un disque synthétique des deux façons et
  obtient les mêmes octets.
- Copies little-endian : un fichier listé dans `le/files.txt` (écrit par `convert-le`) est lu
  depuis `le/files/...` s'il a la taille du fichier du disque ; sinon le fichier du disque est
  gardé.
- Chemins : relatifs au répertoire courant (`DVDChangeDir`), `/` depuis la racine, `.` et `..`,
  insensibles à la casse. Les quelques fichiers qu'une lecture de dossier touche restent ouverts
  dans un cache de 8 entrées (chaque ouverture est un IPC sur la console).
- Un thread d'E/S fait toutes les lectures, par priorité (0 d'abord, FIFO à priorité égale), avec
  le `DVDCommandBlock` du jeu comme nœud de file. Il n'exécute jamais de code de jeu. Les callbacks
  tournent sur le thread du jeu depuis `fzgx_dvd_pump()`, à chaque retrace et à chaque
  `DVDGetDriveStatus()` (le jeu interroge l'état jusqu'à ce qu'un callback de lecture remette son
  drapeau à zéro, comme le faisait l'interruption du lecteur) ; une lecture synchrone attend avec
  `fzgx_os_block_begin/end`, donc les autres threads du jeu tournent pendant ce temps.
  `DVDCancelAsync` retire un bloc en file et marque annulé un bloc en cours (son callback reçoit -3,
  puis le callback d'annulation 0).
- Fonctions : `DVDOpen`, `DVDFastOpen`, `DVDClose`, `DVDConvertPathToEntrynum`,
  `DVDConvertEntrynumToPath`, `DVDChangeDir`, `DVDGetCurrentDir`, `DVDRead(Prio)`,
  `DVDReadAsync(Prio)`, `DVDReadAbsAsyncPrio`, `DVDGetCommandBlockStatus`, `DVDGetDriveStatus`,
  `DVDGetTransferredSize`, `DVDCancel(Async)`, `DVDGetCurrentDiskID`, `DVDCheckDisk`, `DVDInit`.
  Les fonctions `DVDLow*` appartiennent au code SDK que le port remplace.
- Chaque lecture vérifie que sa destination est une mémoire mappée et inscriptible
  (`fzgx_platform_writable`, `svcQueryMemory` sur la console) et la refuse sinon : `DVD: read of N
  bytes at disc offset X into P refused: not writable memory`, puis la chaîne de frames. Une
  destination que le jeu a mal calculée (un pointeur tronqué à 32 bits) atteindrait sinon le
  service FS, qui sur Ryujinx arrête l'émulateur dans le service (`Not mapped` dans
  `MapBufferFromClientProcess`) sans rien dans le log du jeu (M-057).

## VI (`src/platform/vi/vi.c`)

- `fzgx_vi_init(disque_pal, refresh_hz)` règle le format TV que voit le jeu : NTSC pour un disque
  USA ou JAP, EURGB60 pour un disque PAL à 60 Hz (par défaut), PAL à 50 Hz si c'est le choix fait
  dans le launcher. `__OSTVMode` (le mode TV de la console en mémoire basse, que
  `dolphin/hw_regs.h` demande au port) vaut PAL pour un disque PAL quelle que soit la fréquence,
  NTSC sinon.
- `VIWaitForRetrace` dort jusqu'à la prochaine échéance d'une horloge à cadence fixe sur la time
  base à 40,5 MHz, en donnant le CPU aux autres threads du jeu (`fzgx_os_block_begin/end`), comme
  le thread principal de la console dormait jusqu'à l'interruption de retrace. Une trame en retard
  compte toutes les échéances manquées ; l'horloge ne dérive jamais. Un renderer qui présente sur
  le vrai vsync remplace l'horloge avec `fzgx_vi_set_waiter`.
- À chaque retrace, sur le thread du jeu : le callback pre-retrace du jeu, le passage au frame
  buffer validé depuis le dernier retrace (`VISetNextFrameBuffer` + `VIFlush`), le callback
  post-retrace, puis le hook de retrace du port (où les completions DVD et CARD seront
  distribuées).
- `fzgx_vi_get_state` donne au renderer le frame buffer courant, l'indicateur d'écran noir
  (`VISetBlack` ; noir depuis `VIInit` jusqu'à ce que le jeu allume l'image), le format TV et les
  tailles de `VIConfigure`.
- `VIGetDTVStatus` annonce un câble composante, donc le jeu peut proposer le balayage progressif ;
  `VIGetNextField` vaut 1 en progressif et alterne sinon ; `VIGetCurrentLine` est calculé depuis le
  temps écoulé depuis la dernière échéance (525 ou 625 lignes).
- Les prototypes viennent du `dolphin/vi.h` de la décomp (demande M-009, corrigée : `avsystem.c`
  passait l'adresse du frame buffer en `u32`).

## GX (`src/platform/gx/`), première partie

F-Zero GX dessine surtout par flux de commandes, pas par appels de fonctions GX : le jeu écrit la
FIFO directement dans une douzaine de fichiers, et les modèles lus sur le disque contiennent des
display lists au format de commandes de la console. Le port décode donc ce format, le seul endroit
par où passe chaque draw ; le renderer (shaders TEV, deko3d, son propre thread) consommera les
draws décodés.

- `gx_fifo.c` : le write-gather pipe. `fzgx_platform_gx_write_u8/u16/u32/f32` ajoutent la valeur
  en big-endian à un buffer qui grandit, comme le pipe de la console l'envoyait au GPU. Hors MWCC,
  les `GX_WRITE_*` de la décomp les appellent (`dolphin/gx_wgpipe.h`, demande M-010, corrigée).
  Onze fichiers du jeu écrivent encore eux-mêmes à l'adresse matérielle `GX_FIFO_BASE` :
  demande M-011.
- `gx_gp.c` : le décodeur de commandes. Écritures BP (avec le registre de masque `0xFE`), CP, XF
  et les quatre chargements XF indexés, appels de display lists, primitives (quads, triangles,
  strips, fans, lignes, points). Les sommets sont décodés d'après le VCD et les huit formats VAT :
  position, normale (N, NBT, NBT à trois index : la binormale et la tangente sont gardées, le
  vecteur i d'une normale NBT3 lu i * 3 composantes plus loin dans sa propre entrée), deux couleurs (565, 888, 888x, 4444, 6666, 8888),
  huit coordonnées de texture, index de matrices (depuis CP MATINDEX_A/B quand le sommet n'en
  envoie pas) ; en direct ou indexés (8 ou 16 bits) ; formats
  entiers mis à l'échelle par leurs bits de fraction. Les bases de tableaux sont des pointeurs host
  fournis par le port, jamais les adresses 32 bits de la console. Une commande incomplète en fin de
  données est laissée pour l'appel suivant, puisque la FIFO arrive par morceaux. Une commande
  inconnue ou un tableau manquant arrête le décodage avec une erreur.
- `gx_texture.c` : textures GameCube vers RGBA8 : I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8, C4, C8,
  C14X2 (palettes IA8, RGB565, RGB5A3) et CMPR (sous-blocs DXT1, couleurs big-endian, interpolées
  à 5/8 et 3/8, l'entrée transparente gardant la couleur moyenne). Les données
  de texture sont lues telles qu'elles sont stockées sur la console (tuiles, big-endian), donc les
  textures n'ont pas besoin de conversion little-endian. Les composantes s'élargissent en répétant
  leurs bits hauts, comme le matériel. Les tests vérifient chaque format contre un encodeur
  indépendant, y compris des tailles qui ne tombent pas sur des tuiles entières.

### TEV : un seul ubershader

deko3d n'a pas de compilateur de shaders à l'exécution : uam compile le GLSL au build du port. Les
combinaisons TEV que le jeu posera ne sont pas connues à ce moment-là, donc le fragment shader est
un **ubershader** qui lit les registres TEV dans un uniform block et les interprète par pixel. Des
shaders spécialisés pour les combinaisons fréquentes pourront venir plus tard comme optimisation,
jamais comme condition.

- `gx_tev_core.inc` contient l'évaluation, écrite dans le sous-ensemble commun à C99 et GLSL 4.60
  (entiers et fonctions). `gx_tev.c` l'inclut comme modèle de référence que vérifient les tests
  host (`fzgx_tev_eval`) ; le build le concatène entre `shaders/tev_pre.glsl` et
  `shaders/tev_main.glsl` pour produire `tev.frag`. Le shader et le modèle testé sont donc le même
  code.
- Couvert : 1 à 16 étages, combineurs couleur et alpha (toutes les entrées, bias, soustraction,
  échelle, clamp, registre de destination), les huit modes de comparaison, couleurs et fractions
  konstantes, les quatre tables de swap, ordres TEV (texture map, coordonnée, canal de couleur),
  l'alpha test avec ses deux comparaisons et son opération logique, le brouillard, le texturage
  indirect, le bump alpha et le z texturing.
- Z texturing (`tev_ztex`, mots 92-93, BP 0xF4-0xF5 ; encodage tiré de `GXSetZTexture` dans la
  décomp) : le texel du dernier étage, plus le biais sur 24 bits, remplace la profondeur du pixel
  ou s'y ajoute, modulo 2^24. Comme profondeur 8 bits, le texel est son alpha (I8 / Z8 ont la
  valeur dans chaque composante), sur 16 bits alpha puis rouge (Z16 stocké comme IA8), sur 24 bits
  rouge, vert, bleu (Z24X8 comme RGBA8) : un modèle à vérifier sur des captures console. Le
  brouillard utilise toujours la profondeur rasterisée. Un shader qui écrit `gl_FragDepth` perd
  les tests de profondeur anticipés : le build fait donc une seconde variante de l'ubershader avec
  `TEV_ZTEX` défini (`tev_z_fsh.dksh`, 138 registres), que le renderer ne lie que pour les états
  dont le z texturing est actif (`fzgx_tev_ztex`). Le jeu lui-même n'active jamais le z texturing
  (seul `GXInit` le désactive).
- Texturage indirect (`tev_texcoord`) : la coordonnée de chaque étage est en virgule fixe, en
  1/128 de texel de sa map (la taille vient de TX_SETIMAGE0, mots 84 à 91), comme sur le
  matériel. Un étage dont la commande indirecte (BP 0x10 + étage, mots 65 à 80) est nulle lit sa
  map directement. Sinon :
  - l'étage indirect qu'il désigne lit sa propre map et sa coordonnée (IREF, BP 0x27) divisée
    par 2^n (BP 0x25-0x26), et donne S tiré de l'alpha, T du bleu et U du vert ;
  - le format en garde les 8, 5, 4 ou 3 bits bas ; les bits au-dessus (5 au plus) sont le bump
    alpha que l'étage peut choisir ;
  - le biais ajoute -128 (8 bits) ou +1 (autres formats) ;
  - le décalage est une matrice statique fois (S, T, U) (coefficients s1.10, BP 0x06-0x0E) ou une
    matrice dynamique (la coordonnée de l'étage fois S ou T, >> 8), mis à l'échelle de
    2^(exposant - 17) ;
  - la coordonnée de l'étage est repliée (256 à 16 texels, ou zéro), puis on ajoute le décalage
    et, au choix, la coordonnée de l'étage précédent. Avec `utcLod` l'échantillonneur prend son
    niveau de détail sur la coordonnée non modifiée (`textureGrad`).

  Les étages indirects au-delà du nombre de GENMODE lisent zéro, et l'enregistreur lie leurs maps
  avec celles des étages. Les encodages des champs ont été vérifiés dans `GXBump.c` et les enums
  de la décomp. Choix du modèle à vérifier sur des captures console : le bump alpha va dans les
  quatre composantes de la couleur rasterisée (le canal 6 recopie ses 3 bits hauts en dessous),
  et un étage indirect n'est lu que si son résultat sert (une matrice ou un bump alpha).
- Le brouillard (`tev_fog`, après l'alpha test, couleur seulement) lit BP 0xEE-0xF2 dans les mots
  50 à 55 du bloc : A et C comme les 20 bits hauts d'un float, la mantisse et le décalage de B,
  la projection et la fonction, la couleur. L'encodage vient de `GXSetFog` du SDK : en
  perspective la fraction de profondeur vaut `a * 2^24 / (b_m - (z >> b_s)) - c`, en
  orthographique `a * z / 2^24 - c`, avec `z` la profondeur fenêtre sur 24 bits. Linéaire prend
  la fraction ; exp, exp2, backexp et backexp2 sont en base 2 avec un facteur 8, un modèle à
  vérifier sur des captures console. La couleur va vers celle du brouillard de
  `round(fog * 256) / 256`.
- Modèle arithmétique : a, b et c sur 8 bits, d et les registres sur 11 bits signés ; la sortie
  garde le résultat du dernier étage (quelle que soit sa destination) réduit à ses 8 bits bas.
  L'arrondi des fractions intermédiaires, la texture désactivée qui lit 0 et la sortie 8 bits sont
  des choix du modèle, à vérifier contre des captures sur console.
- `fzgx_tev_pack` copie les registres BP dans l'uniform block (`fzgx_tev_uniforms`, 512 octets,
  std140 : 96 mots de configuration, puis les registres de couleur et konstants). Les registres de couleur et konstants partagent les adresses BP 0xE0-0xE7 (le bit 23
  choisit), donc `fzgx_tev_regs_bp` les suit depuis le callback `bp_written` du décodeur.
- Aucun tableau n'est indexé par une valeur connue à l'exécution dans le shader : une première
  version le faisait et demandait 18 Kio de mémoire scratch par warp, ce que deko3d ne vérifie
  jamais pour un shader graphique. Les registres sont maintenant des scalaires derrière des
  chaînes de if. `make shaders` lance uam sans randomisation d'adresses (sa sortie est alors
  identique d'un build à l'autre) et `src/tools/dksh_info.py --max-scratch 0` fait échouer le build
  si du scratch revient. Le shader utilise 134 registres et 65 Ko de code (128 et 56 Ko avant le
  texturage indirect), le prix d'un ubershader ; l'occupation reste à mesurer sur console.
- `romfs:/shaders/tev_fsh.dksh` est livré dans le NRO.

#### Comparaison avec Aurora

[Aurora](https://github.com/encounter/aurora) (MIT, `f77492f`, 2026-11-05) est une couche SDK
GameCube pour ports de décomps, sur WebGPU (Dawn) et SDL3. Ni l'un ni l'autre n'existent sous
libnx, donc il ne peut pas remplacer cette couche, mais son GX est une seconde lecture du même
matériel. Comparé le 2026-12-03 :

- CMPR : il interpole à 5/8 et 3/8 et garde la couleur moyenne dans l'entrée transparente, comme
  Dolphin ; `gx_texture.c` utilisait le 2/3 et 1/3 de DXT1 et un noir transparent. Corrigé.
- Formats indirects 5, 4 et 3 bits : Aurora garde les bits *hauts* de chaque composante 8 bits
  (`floor(v / 8)`, etc.) ; `tev_texcoord` garde les bits bas (`v & 31`), comme le rendu logiciel
  de Dolphin. Conservé, à trancher par une capture sur console.
- Fog : Aurora borne la fraction de profondeur à 0-1 *avant* les fonctions exp/exp2/backexp,
  `tev_fog` borne le résultat après. Ils ne diffèrent que si la fraction sort de 0-1 (l'exp d'une
  fraction supérieure à 1 donne au plus 1 - 2^-8 contre 1). Ouvert, capture sur console.
- Combineur TEV : Aurora calcule en flottants (`mix`, puis bias et scale) et borne le chemin non
  clampé à -4..4 ; le modèle entier d'ici donne la même plage (11 bits signés) avec l'arrondi
  8 bits du matériel. Pas de changement.
- Bump alpha (masques 0xF8/0xE0/0xF0/0xF8, `BUMPN` étendu à 0-255), modes de comparaison et
  sélections konstantes concordent.
- L'ajustement de fog par plage (BP 0xE8-0xED) n'est pas modélisé ici : dans la décomp, seul
  `GXInit` du SDK appelle `GXSetFogRangeAdj`, pour le désactiver.

### XF : l'ubershader de sommets

Même construction que le TEV : `gx_xf_core.inc` est écrit dans le sous-ensemble C/GLSL,
`gx_xf.c` l'inclut comme référence (`fzgx_xf_eval`), le build le concatène entre
`shaders/xf_pre.glsl` et `shaders/xf_main.glsl` pour produire `xf.vert`.

- Couvert : position par la matrice de position du sommet (XF 0x000-0x0FF), normale par sa
  matrice de normales (XF 0x400, normalisée), projection perspective et orthographique (registres
  0x1020-0x1026 ; la sortie est l'espace de clipping GX, w = -z en perspective), les deux canaux de
  couleur avec contrôles couleur et alpha séparés (matériau et ambiante depuis les registres ou le
  sommet, huit lumières avec diffus none/sign/clamp, atténuations spot et spéculaire), les huit
  texgens (ST ou STQ, AB11 ou ABC1, sources position, normale, coordonnées de texture 0-7,
  texgens de couleur) avec la double transformation de texture (normalisation, matrices post à
  XF 0x500).
- Texgens bump (emboss) : S, T, Q de la texgen source (calculée avant dans le même sommet), plus
  la direction du sommet vers la position de la lumière (espace vue, normalisée) projetée sur la
  tangente pour S et sur la binormale pour T. La binormale et la tangente passent par la matrice
  de normales et sont normalisées, comme la normale. Quel vecteur décale quelle coordonnée, et le
  format NBT3, sont des choix du modèle à vérifier sur des captures console. Le jeu utilise une
  texgen bump (`GX_TG_BUMP0` dans `avdisp_mat.c`). Les encodages ont été vérifiés dans
  `GXSetTexCoordGen2` de la décomp ; les sources de texgen comprennent aussi la binormale et la
  tangente.
- L'éclairage est calculé en flottants, pas dans la virgule fixe de la console.
- Choix du modèle, à vérifier contre des captures sur console : une couleur que le sommet ne
  porte pas se lit en blanc ; la normale est normalisée après la matrice de normales.
- Un index de matrice que le sommet n'envoie pas vient de CP MATINDEX_A/B (`gx_gp.c` le
  remplit), donc le shader lit toujours des index par sommet (`fzgx_xf_vertex.idx`).
- `fzgx_xf_pack` construit l'uniform block (`fzgx_xf_uniforms`, 3 312 octets : les quatre plages
  de la mémoire XF, les registres, le VCD bas du CP, le nombre de lumières, puis deux mots que le
  renderer remplace : 826 l'échelle horizontale des projections perspective et 827 la taille des
  points en pixels). `fzgx_xf_vertex`
  (132 octets : position, normale, binormale, tangente, couleurs, coordonnées de texture, index de
  matrices) est le format de sommet que lit le shader.
- Les boucles de lumières et de texgens prennent leurs bornes dans l'uniform block : avec des
  bornes constantes, le compilateur de shaders les déroulait et le vertex shader atteignait 200 Ko
  de code ; il fait 67 Ko, 62 registres, sans mémoire scratch.
- Le fragment shader TEV reçoit maintenant S, T et Q et divise par Q avant d'échantillonner.
- `romfs:/shaders/xf_vsh.dksh` et `tev_fsh.dksh` sont livrés dans le NRO (`*_vsh` sommets,
  `*_fsh` fragments), avec les shaders de diagnostic `dbg_*`.

### Chemin de rendu : enregistreur, file de frames, thread deko3d

- `gx_frame.c` se branche sur le décodeur : les sommets de chaque primitive sont emballés une seule fois
  au format de sommet XF et une liste d'indices (32 bits, absolus dans les sommets de la frame) nomme les triangles (quads,
  strips avec leur sens, fans), les lignes des line strips et les points ; le moteur de rendu les dessine indexés. Un draw
  d'une frame de course emballe environ moitié moins de sommets que les listes de triangles (68 499 dessinés pour 35 813
  emballés sur Ryujinx à la frame 3000), et le cache de draws décodés garde ses sommets et ses indices relatifs à eux.
  Chaque draw porte son état : uniform blocks TEV et XF, état raster (culling, z, blend/logique,
  masques d'écriture, viewport, scissor avec son décalage ; ce décalage, BP 0x59, déplace aussi le
  viewport : les menus dessinent chaque élément à l'origine de son propre décalage), les texture maps lues par les étages
  actifs et les palettes chargées en TMEM. Un état égal à celui du draw précédent n'est pas
  stocké de nouveau, et les draws consécutifs d'un même état et d'un même type fusionnent. L'état
  raster porte aussi la largeur des lignes et la taille des points (BP 0x22, en sixièmes de
  pixel). Les copies EFB (avec leur clear et le format de pixel du PE) sont des commandes ; une
  copie d'affichage termine la frame. Les encodages de
  registres ont été vérifiés dans la bibliothèque GX de la décomp (le SDK échange culling avant et
  arrière en écrivant GENMODE).
- `fzgx_fq` transporte les frames entre le thread du jeu (acquire, submit) et le thread de rendu
  (next, release) ; une attente du thread du jeu passe par les hooks bloquants de la couche OS.
- `gx_dk.c` est le thread de rendu (cœur 1). Il possède le device, un swapchain 1280x720, une
  render target EFB au double de la résolution de la console (1280x1056, RGBA8 et Z24S8 ;
  `efb_scale = 1` dans `config.ini` garde les 640x528 de la console),
  quelques gros blocs mémoire (images, données écrites par le CPU, code des shaders, commandes ;
  jamais un bloc par ressource) et deux frames en vol. Par frame : les sommets et les uniform
  blocks de chaque état vont dans l'anneau du slot, les textures pas encore résidentes sont
  décodées (`gx_texture.c`) et uploadées dans un pool de 96 Mo avec leur sampler, puis les draws
  s'exécutent. Les copies vers texture ont leur propre pool de 64 Mo ; 2048 descripteurs sont
  partagés (textures décodées sous 1536, copies au-dessus, l'EFB et sa profondeur en dernier). Un
  pool plein est vidé et la passe préalable de la frame réenregistrée (`gx_dk: decoded textures reset` /
  `EFB copy images reset` dans le log) ; vider les textures décodées garde les copies. Une texture dont
  les octets source ont changé depuis son décodage (texels animés ou réécrits à la même adresse, taille
  et format) est décodée de nouveau dans son propre slot et sa propre image, derrière une barrière
  complète par frame, sauf si la frame l'a déjà dessinée : sinon l'écran SELECT MACHINE prenait un
  nouveau slot à chaque frame et remplissait les 1535 slots en ~600 frames (3 min sur Ryujinx). Le jeu invalide le cache de
  textures à chaque frame, donc chaque texture résidente qu'une frame utilise est revérifiée en hachant ses octets source
  (toute la chaîne de mips et la palette) : sur la console environ 336 contenus et 2,5 Mo par frame, 3 à 4 ms du thread de
  rendu. Le hachage (`fzgx_tex_hash`) fait tourner quatre chaînes indépendantes (2,7 fois la vitesse de la chaîne unique
  qu'il remplace sur un hôte x86, 3,7 contre 1,4 Go/s ; pas mesuré sur la console) et lit toujours chaque octet, donc un
  texel modifié est toujours vu. Un
  reset au milieu d'une frame garde les uploads déjà enregistrés (le GPU les exécute dans l'ordre) ;
  vider le command buffer à cet endroit laissait vides les textures résolues après le reset. Une
  copie d'affichage blitte le rectangle EFB copié vers l'écran et présente ; son clear efface le
  rectangle de l'EFB. Les adresses de textures et de palettes sont celles de la console ; `resolve` les
  transforme en octets host, lus seulement si le noyau les déclare mappés et lisibles
  (`svcQueryMemory`) : la table d'adresses peut renvoyer une plage au-delà de la mémoire que le jeu a
  vraiment (un objet texture saisi à moitié écrit déclare une taille que le tas n'a pas), et la lire
  faisait planter le thread de rendu sur la console pendant le calcul du hash. Une telle map est dessinée
  avec le texel blanc et loguée (`texture source ... is not mapped memory`).
- La liste de commandes de chaque frame écrit un timestamp GPU au début et à la fin
  (`dkCmdBufReportCounter`, lu une fois la fence du slot signalée ; ticks à 614,4 MHz). Au plus
  toutes les 2 s, le thread de rendu logue `gx_dk: perf:` (frames et fps, attente du slot, temps
  d'enregistrement CPU et temps GPU, moyenne/max, pire intervalle, draws, sommets et copies par
  frame), et `gx_dk: slow frame` pour une frame dont le temps GPU ou d'enregistrement dépasse
  100 ms (20 lignes, puis une sur 50), et `gx_dk: light frame` pour une frame présentée dont les draws sont sous le quart de la moyenne glissante (40 lignes, puis une sur 20 ;
  ajoutée pour les frames noires d'environ 0,1 s du propriétaire en course à l'échelle EFB 2, où les 65 fenêtres `perf:` du log console de `56dfed3` ne montraient aucune fenêtre de course
  avec un intervalle au-delà de 30 ms : les frames noires sont des images présentées, pas des trous, donc la ligne donne le numéro de frame, ses draws, sommets, copies et l'intervalle
  depuis l'image précédente). « Enregistrement » est du temps mur et inclut l'acquisition de
  l'image de la chaîne d'échange, qui bloque sur l'affichage : la ligne suivante, `gx_dk: render thread per
  frame:`, le ventile (envoi des sommets et uniformes, puis vidage de leur cache CPU, résolution des
  textures, boucle de commandes avec acquisition, copie d'affichage et copies EFB, soumission+présentation+flush).
  Le temps `gx decode` du fil de jeu, dans la ligne `vi:`, inclut l'attente d'une frame libre (`N of them waiting
  for the renderer`) : seul le reste est du décodage.
  Sur la console (2026-12-06, horloges boostées, frame de course stable à 30 FPS : 853 draws, 89 000 sommets), le
  thread de rendu passait 8,8 de ses 16,6 ms à copier les sommets de la frame (132 octets chacun) et les blocs
  d'uniformes (3 840 octets par état), environ 15 Mo, dans de la mémoire non mise en cache côté CPU (1,7 Go/s),
  alors que le GPU n'avait besoin que de 13,4 ms : le GPU n'était pas la limite. Ces deux plages sont maintenant
  dans `fr_mem`, un bloc mis en cache côté CPU, vidé (`dkMemBlockFlushCpuCache`) avant que le GPU ne le lise ; le
  chiffre `cache flush` de la ligne en est le coût.
  Le fichier SD `frame_uncached` remet `fr_mem` en mémoire non cachée (sans vidage) : un interrupteur A/B pour une
  faute GPU. Une file en état d'erreur (faute GPU : `dkQueueAcquireImage` abandonne ensuite avec 2359-0001,
  `diagAbortWithResult`) est journalisée par `render` juste après le vidage, avant la frame suivante ou avant l'acquisition de la copie d'affichage, avec la
  dernière frame soumise. Le fichier SD `gpu_profile` active un profil GPU : un horodatage GPU tous les quelques draws
  (groupes d'au moins 16, au plus 96 par frame, `PROF_GROUPS`), et toutes les 2 s un ajustement par moindres carrés
  du temps GPU des groupes sur 1 par groupe, draws, 1000 sommets, changements de shader, changements de jeu de
  textures et copies EFB (`gx_dk: GPU profile …` : coefficient en µs × nombre par frame = ms par frame, et R2). Il
  dit de quoi le temps GPU d'une frame est fait ; les horodatages ralentissent un peu le GPU : run de diagnostic
  seulement. Depuis `87c0908` l'ajustement n'a plus de constante par groupe (ses groupes contiennent 16 draws chacun, elle
  était colinéaire avec les draws, d'où les coefficients négatifs du premier run) : chaque frontière entre groupes relève aussi
  les compteurs du GPU lui-même, exécutions de fragment shader et de vertex shader (`DkCounter_FragmentShaderInvocations` et
  `DkCounter_VertexShaderInvocations`, compteurs cumulatifs de 32 bits), et les régresseurs sont les draws, 1000 exécutions
  de vertex shader, 1 M d'exécutions de fragment shader, les changements de shader, de jeu de textures et les copies EFB ;
  le « x N » de chaque terme de la ligne de log est son compte par frame, donc les exécutions de fragment par frame disent
  combien de pixels la frame ombre (l'EFB à l'échelle 1 en compte 0,34 M). Run console de `a110fd5` (2026-12-07, horloges système :
  GPU 307 MHz, EFB à l'échelle 1, 4:3 stretch, R2 0,76 à 0,90) : à Green Plant: Intersection (st10, 39 fenêtres de course) le GPU
  dépense 12,3 ms par frame, dont 1,3 M d'exécutions de fragment shader coûtent 10,1 ms (environ 8 ns chacune : 82 %) et 30 000
  exécutions de vertex shader 2,4 ms (20 %) ; les draws eux-mêmes (700 par frame), les changements de shader et les copies EFB
  sortent à environ zéro, les changements de jeu de textures à 2,2 ms. À Mobius Ring (st11, 8 fenêtres) 2,5 M de fragments coûtent
  12,3 ms sur 15,3 (environ 5 ns chacun). La frame ombre 3,8 à 7 fois les pixels de l'EFB : le GPU est limité par les fragments
  (le recouvrement et le coût de chacun), pas par les sommets, les draws ou les changements d'état. Une frame sur 300
  (`PROF_SAMPLE_EVERY`) est maintenant profilée draw par draw au lieu de l'être par groupes : une frontière après chaque draw
  (horloge du GPU, exécutions de fragment shader, échantillons passés par le test de profondeur), et le log donne les totaux de
  cette frame (fragments ombrés et passés, ceux avec test de profondeur coupé, avec mélange et sans écriture de profondeur) et les
  12 configurations TEV (hash des mots TEV de l'état, z test/écriture, mélange, cull) qui ombrent le plus de fragments
  (`gx_dk: draw profile frame N`). Sur Ryujinx le compteur de fragments lit 0 et celui des échantillons passés fonctionne. Pas
  encore lancé sur la console. Run console de `a08643d` (st05, st14, st17, st29, 59 frames échantillonnées ; les hashs changent d'une
  frame à l'autre, seule la forme est fiable) : une frame de course ombre 1,0 à 1,7 M de fragments et 90 à 95 % passent le test de
  profondeur, le rejet précoce ne gaspille donc pas beaucoup ; aucun n'a le test de profondeur coupé (les frames à 2 à 3,5 M de
  fragments, dont 2 à 2,6 M test coupé, sont les écrans de menu et de résultats) ; les 12 plus grosses configurations TEV d'une frame
  tiennent 70 à 80 % de ses fragments, chaque draw couvrant 30 à 60 % de l'EFB (la piste, le ciel, les machines), à 5 à 17 ns le
  fragment (un à 17 ns : 92 k fragments en 1,55 ms). À 307 MHz 10 ns font 3 cycles GPU pour 256 voies, environ 800 opérations par
  fragment, ce qui ressemblait à du travail ALU ; le run suivant (plus bas) montre que non. La ligne de log donne maintenant aussi, pour chaque configuration, le nombre d'étages TEV et de textures, si
  l'ubershader était lié, les facteurs de mélange et les nanosecondes par fragment, pour voir ce que coûte un étage. Run console de `bbf150e`
  (425 configurations de 5 k fragments ou plus, aucun ubershader) : 89 % des fragments passent dans des shaders à un étage (une
  texture : 26,4 M des 29,6 M échantillonnés, à 5,5 ns chacun ; deux étages 7,5 ns ; quatre étages 14,6 ns), et un ajustement
  pondéré donne ns par fragment = 0,8 + 0,65 par étage TEV + 1,5 par texture + 2,1 pour un draw qui écrit la profondeur + 1,2 pour
  un draw mélangé + 0,7 pour le cull des faces avant (R2 0,40, 365 configurations). Dans la même classe de shader (un étage, une
  texture, mélangé) : 4,5 à 4,8 ns sans écriture de profondeur, 6,1 à 7,8 ns avec. Le nombre d'étages, la part ALU, est donc le
  plus petit terme ; 52 % du temps de draw est dans des draws qui écrivent la profondeur, et 88 % de tous les fragments sont
  dessinés avec le mélange actif alors que la plupart appartiennent à des surfaces opaques (le jeu met SRC_ALPHA / INV_SRC_ALPHA
  presque partout). Les coûts sont ceux des opérations de raster et de la lecture de texture. Pour savoir lesquels, le fichier
  `draw_filter` accepte maintenant `ab noblend`, `ab nozwrite` ou `ab nocolor` (une fenêtre de perf sur deux tourne avec le
  mélange, les écritures de profondeur ou de couleur coupés pour chaque draw : l'image est fausse exprès, le temps GPU qui baisse
  est ce que coûte cette part ; la ligne de perf dit `[blending off]` ou `[blending as the game set it]`). Run console de `7fd6bda`
  avec `ab nocolor` (Port Town: Aero Dive, st07, 33 fenêtres de course) : GPU 9,27 ms par frame avec les écritures de couleur comme
  le jeu les a réglées (16 fenêtres, 1 044 draws, 105 k sommets) et 10,15 ms avec elles coupées (17 fenêtres, 1 115 draws, 112 k
  sommets : la scène diffère un peu d'une fenêtre à l'autre, et le temps suit ses sommets), donc le travail de raster sur la
  couleur, lecture et écriture du framebuffer et mélange, ne coûte rien de mesurable : le GPU est limité par le fragment shader. La
  taille du code dit la même chose : les shaders TEV spécialisés ont une médiane de 6 144 octets de code et 13 registres ; un shader
  d'un étage déroulé a déjà 4 352 octets (environ 408 instructions), puis 480 (deux étages), 600 (trois), 696 (quatre), 816 (six),
  donc un étage vaut environ 70 instructions et le reste, environ 340, est payé par chaque fragment. À 256 voies et 307 MHz, 408
  instructions font 5,2 ns par fragment, ce que le profil de draws a mesuré (5,5 ns pour un étage et une texture). En retirant des
  morceaux d'un shader à un étage du pack (uam, octets de code) : avec l'appel `tev_fog()` 4 096, sans lui 3 072, donc le
  brouillard, quand la clé l'active (linéaire : une soustraction entière et un décalage, une division flottante, le clamp, trois
  mélanges de couleur), est un quart du code ; avec la couleur finale rendue constante 3 584 (l'étage lui-même vaut 512) ; le test
  alpha et le z texturing ne coûtent rien dans cette clé. Les leviers sont donc le nombre d'instructions du cœur TEV (le
  brouillard d'abord, puis la partie fixe de `tev_stage` : la couleur rastérisée arrondie en entiers, l'échantillon de texture
  converti en 8 bits, la conversion finale), vérifiés contre la référence C avec les images du selftest, pas le nombre de draws ni
  l'état de raster de la couleur. Les runs `ab nozwrite` et `ab noblend` n'étaient pas nécessaires pour cela et ne sont pas lancés.
  Le code du brouillard s'est révélé présent dans chaque shader, brouillard actif ou non : un shader spécialisé lit un mot
  partiellement spécialisé (les nombres d'étages de GENMODE, les fonctions et la logique du test alpha, le mode de brouillard, le
  mode du z texturing) comme `(tev_word(i) & ~mask) | key`, et uam ne voit pas qu'un champ à l'intérieur du masque ne dépend pas
  de l'uniform, si bien que `fsel != 2 && fsel < 4` restait un test à l'exécution et que tout le bloc de brouillard, les fonctions
  alpha et le z texturing étaient compilés (un shader à un étage sans brouillard : 3 648 octets bruts, 2 496 sans l'appel). Le cœur
  lit maintenant ces champs par `TEV_STRUCT(i)` : le mot lui-même dans l'ubershader et la référence C, une constante pure de la clé
  dans un shader spécialisé (`tev_key_spec`, `tev_spec.py` ; seuls des champs à l'intérieur du masque sont lus ainsi,
  `tests/test_tev_spec.py`). Code brut de quatre shaders échantillons : 3 648 à 1 024, 3 904 à 1 984, 3 200 à 1 408, 3 904 à
  1 920 octets ; le pack de 1 008 shaders passe de 6,7 à 4,4 Mo, la médiane du code de 6 144 à 3 584 octets (registres inchangés,
  médiane 13). Sur Ryujinx les paires de captures A/B (ubershader d'abord, puis le shader spécialisé, `capture_frames` `20 ab`)
  montrent les mêmes écarts que le pack précédent dans les frames de course (environ 1 000 pixels sur 57 600 aux frames 400 à
  640, 3 à 11 ensuite ; les frames qui diffèrent largement sont des transitions d'écran, où les deux passes voient des frames
  différentes), donc les shaders repliés dessinent ce que dessinaient les autres (quelques dizaines de pixels de plus qu'avant
  diffèrent aux frames 660 à 700, 42 à 47 contre 3 à 6 sur 57 600, ce qu'explique l'arrondi flottant du brouillard dans un code
  replié autrement ; l'ubershader et les shaders spécialisés différaient déjà d'environ 1 000 pixels là). Les vertex shaders XF
  avaient le même défaut : un registre gardé en partie (les nombres de couleurs et de texgens, les contrôles de transformation
  double, les bits de couleur de VCD low) était fusionné avec l'uniform et ses options coupées restaient compilées. Un shader XF
  spécialisé reçoit maintenant les bits masqués d'un tel registre comme constante pure (`gx_xf_spec_mask.inc` dit que le shader
  ne lit que ces bits) : code de douze shaders échantillons 1 344 à 1 024, 3 200 à 1 856, 12 416 à 10 944 octets et ainsi de suite
  (20 à 45 % de moins), le pack de 322 shaders de 2,2 à 1,6 Mo, médiane du code 4 096 octets. Run console de `37f9660`
  (Big Blue: Drift Highway, st14, 59 fenêtres de course, toutes les options debug coupées, horloges système, EFB à l'échelle 1,
  4:3 stretch) : le GPU demande 8,8 ms par frame (13,9 avant, 62 k sommets, 885 draws), 59,1 fps dessinés (56,4), 2,1 % des frames
  non dessinées (5,3 %), le thread de décodage occupé 1 034 ms sur 2 s (1 084) : 37 % de moins de temps GPU par la seule taille
  des shaders, sans rien changer d'autre.
  Ce que coûte un étage maintenant (code du pack, octets médians : un étage 1 792, deux 2 816, trois 3 840, quatre 4 608, cinq
  5 248 ; le brouillard ajoute environ 500) : environ 1 000 octets, 90 instructions, par étage, et environ 170 instructions par
  shader quel que soit son nombre d'étages. En retirant des morceaux de shaders échantillons (uam, octets de code bruts) : la
  division de S et T par q (`tev_st`, 12 instructions) est le plus gros morceau, 128 octets par lecture de texture (384 sur les
  3 000 d'un shader à trois étages) ; l'arrondi à 8 bits de l'échantillon de texture 0 à 128 octets ; l'arrondi de la couleur
  rastérisée, les gradients de lod et la conversion finale rien de mesurable. Le vertex shader écrit q = 1 pour un texgen
  géométrique 2x4, donc la division n'est plus compilée que pour les texgens qui peuvent avoir un autre q : le mot 94 de la
  configuration TEV (bit i : le texgen i est STQ, un texgen de bump, ou un texgen matriciel dont la matrice post de double texture peut donner un autre q), que l'enregistreur de frames pose d'après les
  registres XF (`state_from`), fait partie de la clé de spécialisation (masque 0xFF), et `tev_st` le lit par `TEV_STRUCT`. Les
  clés déjà collectées ont le mot 94 à 0, ce qui est juste pour tout état à texgens simples ; un état à texgen projectif logue une
  nouvelle clé (et dessine avec l'ubershader jusqu'au prochain pack : 4 au premier run Ryujinx). Code du pack : médiane de 3 584 à
  3 328 octets, moyenne de 3 729 à 3 400 (une version qui testait le bit à l'exécution le faisait passer à 4 352 et a été
  abandonnée). Paires A/B Ryujinx : 12 sur 15 identiques, les autres une transition d'écran et 18 et 42 pixels sur 57 600. Le
  temps GPU de la console n'est pas encore mesuré.
  Run console de ce build (`df0cec1`, 2026-12-08, 4:3 étiré, EFB à 1, horloges système, `gpu_profile` et `state_stats` actifs) :
  la démo de st01 tourne à 60 fps, st10 à **4,6 fps** (GPU de 213 à 226 ms par frame, 1 416 draws, 92 000 sommets). Le profil de
  draws des frames 1650 et 1950 montre des draws marqués UBERSHADER à 238 à 625 ns le fragment contre 1 à 6 ns pour les
  spécialisés (36 et 40 ms pour un seul draw chacun), et le log contient 74 nouvelles clés TEV, **toutes avec le mot 94 égal à
  255**. Le test de l'enregistreur était faux : `bits(tg, 4, 7)` prend 7 bits (4 à 10, le type et une partie de la ligne source)
  alors que le `xf_bits(g, 4, 7)` du vertex shader a 7 pour masque (3 bits) ; le drapeau était donc levé pour tout texgen dont la
  source n'était pas la position (les lignes de coordonnées de texture 5 à 12, les plus courantes), et aucun état ne retrouvait
  les clés collectées (mot 94 à 0). Avec le mot à 0, les 74 clés sont déjà toutes dans le pack : il n'avait aucun trou. Le
  drapeau suit maintenant exactement le vertex shader : bit STQ, bump de type 1, ou texgen matriciel avec la transformation à
  double texture active (bit 0 du registre XF 0x12) dont le bit de normalisation est levé ou dont la ligne 2 de la matrice post ne
  donne pas 1 à partir de (s, t, 1, 1). Une première correction qui levait tous les texgens dès que la transformation était
  active donnait encore 255 : le jeu l'active avec des matrices post identité, qui laissent q à 1. Le test couvre les lignes
  source, le type couleur et les cas de double texture (rien de chargé, identité, normalisation). Le test du drapeau n'avait
  essayé que les autres bits du registre, ce qui explique que rien ne l'ait attrapé. Les 52 clés fusionnées depuis le run Ryujinx
  venaient du défaut et sont retirées ; avec le drapeau corrigé, le run Ryujinx de l'intro du mode histoire logue 82 clés TEV
  (mot 94 de 2 à 15 : texgens 1 à 3 en STQ ou en bump), qui sont réelles et fusionnées (1 090 clés TEV). A/B Ryujinx (`20 ab`,
  38 paires) : 15 identiques, les autres de 1 à 1 263 pixels sur 57 600, de la même taille que le build d'avant le mot 94
  (`new_struct2` : 47 sur 100 identiques, jusqu'à 1 047 pixels), ce qui est la différence habituelle entre le shader spécialisé
  et le générique.
  Run console du drapeau corrigé (`be2b350`, 2026-12-08, sans option de debug, horloges système, GPU à 307,2 MHz tout du long) :
  st10 deux fois à 6,5 à 8,8 fps, 114 à 154 ms de GPU par frame pour seulement 180 à 335 draws et 20 000 à 36 000 sommets, et
  97 clés TEV loguées (mot 94 de 2 à 15 : texgens 1 à 3 en STQ ou en bump). Avec le mot 94 à zéro, les 97 clés tombent à 64
  distinctes, toutes dans le pack : il manquait leurs clés exactes, parce que le drapeau fait d'un vrai état projectif une
  autre clé, et chacun de ces états dessinait avec l'ubershader (250 à 600 ns le fragment, contre 2 à 6). Deux changements : les
  97 clés sont fusionnées (1 187 clés TEV), et un état dont la clé n'est pas dans le pack est maintenant cherché une seconde fois
  avec le mot 94 à 0xFF (la division compilée pour les huit texgens, qui donne les mêmes pixels puisque x / 1,0 est exact), et
  seulement ensuite dessiné avec l'ubershader. `tev_spec.py build` ajoute cette variante pour chaque clé dont le mot 94 est 0
  (`with_fallbacks`, testé) : le pack contient 2 195 shaders, 8,5 Mo (1 090 avant), le NRO 16,4 Mo. La dernière ligne du log
  compte les états dessinés avec la variante. Ryujinx avec un pack sans les clés projectives (1 008 clés et leurs variantes) :
  112 clés inconnues loguées, aucun draw marqué UBERSHADER dans les profils de draws, A/B 52 paires identiques sur 100 (47 sur
  100 avant le mot 94). `make` ne reconstruit pas le pack quand seul le fichier de clés est plus vieux que lui (un build de
  test avec un autre `TEV_KEYS` a laissé en place un pack de 2 016 shaders) : toucher le fichier de clés.
  Run console du build avec le repli (`543013b`, 2026-12-08, toutes les options de debug off, horloges système, EFB à 1, 4:3
  étiré ; st09, st10 et st14, fenêtres de 300 draws ou plus et 20 000 sommets ou plus) : st10 57,2 fps et 7,0 ms de GPU par
  frame (41 fenêtres, 665 draws, 61 k sommets ; 4,6 fps et 213 à 226 ms avec le premier drapeau, 6,5 à 8,8 fps avec le drapeau
  corrigé), st14 56,3 fps et 7,9 ms (33 fenêtres, 980 draws, 65 k sommets ; 8,8 ms, 885 draws et 62 k sommets avant le
  changement du drapeau, sur un ensemble de fenêtres choisi autrement), st09 49,1 fps et 9,7 ms (5 fenêtres, 872 draws, 72 k
  sommets). Les fenêtres sous 54 fps sont les survols d'intro (1 400 à 1 650 draws, 94 k à 103 k sommets) : l'enregistrement du
  thread de rendu y prend 15 à 16 ms contre 9 à 10 ms de GPU, elles sont donc limitées par l'enregistrement, pas par le GPU. Le
  log contient 220 clés exactes inconnues (servies par la variante à toutes les divisions : aucune trace de l'ubershader dans les
  temps de frame) ; le run s'est terminé sans la ligne de fin du pack (le compte des états servis par la variante). Fusionnées avec
  les 19 d'un run Ryujinx : 1 426 clés TEV, 323 XF, un pack de 2 434 shaders TEV (8,1 Mo de code) et 323 XF. Ryujinx avec ce pack :
  A/B 53 paires identiques sur 99, sans faute.
  Les survols d'intro (st10 et st14, `543013b` ; 1 440 à 1 650 draws, un état chacun, 94 k à 103 k sommets, 45 fps et 23 à 31 % des
  frames non dessinées) ne sont pas limités par un seul thread : le thread principal du jeu travaille 14,4 à 15,2 ms par tick (91 %
  occupé), le thread de décodage 1,3 à 1,4 s sur 2 s, le thread de rendu 14,5 à 15,3 ms (upload 2,3, textures 4,8 avec 396
  contenus hachés par frame, 4,4 Mo, boucle de commandes 6,5, environ 4,4 us par état) ; les trois cœurs sont presque pleins,
  donc l'un d'eux seul gagne peu. Deux coûts du thread de rendu sont réduits à cette étape, sans changer ce qui est dessiné. (1) Le
  hash d'une clé de spécialisation était un FNV-1a sur les octets : 384 multiplications en chaîne pour une clé TEV, environ 2 us à
  1 GHz, payées à chaque état dont la configuration diffère de la précédente, soit l'essentiel des 4,4 us par état de la boucle si
  l'estimation tient. `gx_spec_hash.h` a maintenant quatre voies de xor-et-multiplication sur les mots (24 multiplications par
  voie), repliées et avalanchées ; `tev_spec.py` calcule la même chose (`key_hash`), le pack est en version 2, et les lecteurs
  acceptent encore les hashs de version 1 des anciens logs et fichiers de clés, qu'ils recalculent (testé) : aucune clé n'est
  perdue ; C et Python sont épinglés sur les deux mêmes vecteurs. (2) Le hash de contenu d'une texture (revalidé une fois par
  frame pour chaque texture utilisée après une invalidation) passe par quatre vecteurs de 128 bits (16 voies de 32 bits : NEON sur
  la console, SSE sur l'hôte, types vecteur de GCC) au lieu de quatre chaînes de multiplications 64 bits ; chaque bit de chaque
  taille de 1 à 260 octets est testé pour changer le hash. La ligne `render thread per frame` du log dit maintenant quelle part du
  temps des textures est du hachage et quelle part de la boucle de commandes est de la recherche de shaders, pour que le prochain
  run console dise si l'estimation tenait. Ryujinx avec les nouveaux hashs : pack de 2 434 shaders chargé, 25 clés TEV inconnues
  (l'intro du mode histoire varie d'un run à l'autre), A/B 46 paires identiques sur 94, sans faute.
  Run console de `8a35194` (2026-12-08, toutes les options de debug off, 4:3 étiré, EFB à 1 ; st10 et st14, mêmes fenêtres que plus
  haut) : l'enregistrement passe de 7,3 à 5,6 ms (st10, 41 fenêtres) et de 9,5 à 6,6 ms (st14, 44 fenêtres) ; dans les fenêtres
  de 1 200 draws ou plus, de 14,7 à 10,4 ms (st10, 4 fenêtres, 1 416 draws) et de 13,3 à 10,7 ms (st14, 4 fenêtres, 1 550 draws). Par
  frame dans la première fenêtre lourde : boucle de commandes 3,4 ms (6,5 avant ; les recherches de shaders en prennent encore 2,0,
  environ 1,3 us par état : la clé est construite puis hachée, le hash n'était donc pas tout le coût), textures 4,2 (4,8 ; hachage
  2,6, puis 1,8 à 2,1 dans les fenêtres suivantes : 4 à 5 Mo en 2 ms font environ 2 Go/s, ce qui ressemble aux lectures en mémoire
  plus qu'à l'arithmétique : non mesuré à part), upload 2,2, flush 0,9. Les fps bougent peu là où ils étaient bas (st10 57,2 à 57,5, st14
  56,3 à 58,6 sur toutes les fenêtres ; les lourdes 43,9 à 47,6 et 49,2 à 46,1) parce que le thread de rendu n'est plus ce qui
  tient le rythme : le thread principal du jeu travaille encore 14,2 ms par tick avec 36 frames sur 120 non dessinées, et le 1,56 s sur
  2 s du thread de décodage comprend ses attentes du rendu (la ligne de profil d'un run `gpu_profile` donne son travail propre :
  4,2 ms dans une frame de 12 000 sommets, le reste est de l'attente). Le prochain levier est le thread du jeu, qui demande un profil
  à lui. 61 nouvelles clés TEV (36 de ce log, 25 d'un run Ryujinx) sont fusionnées : 1 487 clés TEV.
  Profil CPU des threads du jeu (option de debug `cpu_profile`, `src/launcher/nx_cpuprof.c` ; demandé parce que les survols d'intro
  sont tenus par le thread principal du jeu, 14 ms par tick, et que le temps occupé du thread de décodage comprend ses attentes) : un
  thread, de priorité 0x24 sur le cœur 2, met en pause tour à tour les threads du jeu, du décodage et du rendu environ toutes les 2 ms
  chacun (`svcSetThreadActivity`, puis `svcGetThreadContext3`, les appels que le chien de garde fait déjà en cas de blocage), lit pc, lr
  et, là où le noyau dit que la mémoire est lisible (`svcQueryMemory`), les adresses de retour des deux premiers enregistrements de
  pile, relance le thread et compte le n-uplet dans une table fixe (`cpuprof_table.c`, testée sur l'hôte) ; rien n'est logué ni
  alloué pendant qu'un thread est en pause, puisqu'il peut tenir le mutex du log ou un verrou newlib. Environ 4 000 à 5 000
  échantillons par thread toutes les 10 s ; chaque fenêtre logue les 40 n-uplets les plus comptés en offsets `elf+0x...` (`cpuprof
  <thread> : <n> pc ... lr ... ra ... ra2 ...`, l'adresse de l'image sur sa première ligne). `python3 src/tools/cpuprof_report.py --elf
  <fzerogx_game.elf du même build> <log> [--thread game] [--lines 12]` nomme les fonctions avec `nm` (les stubs svc de libnx, sans
  taille, vont jusqu'au symbole suivant), et donne la part par fonction (où est le pc), par fonction et appelant, par chaîne d'appels,
  et avec `--lines` les lignes source des pc les plus chauds (l'ELF est `nx/fzerogx_game.elf` du répertoire de build ; garder celui de
  chaque NRO livré). Un thread qui attend apparaît à son attente (`svcSleepThread <- VIWaitForRetrace` est le thread du jeu au repos
  jusqu'au retrace, `svcWaitProcessWideKeyAtomic <- ... <- flush_async` le thread du jeu bloqué dans un flush), donc travail et attente
  se distinguent. L'échantillonnage coûte au thread en pause quelques dizaines de microsecondes à chaque fois (moins de 1 % de lui),
  ce qui explique que ce soit une option de debug. Ryujinx (60 s, `Config.json` restauré) : 565 lignes avec la chaîne, le thread du jeu
  71,6 % dans `VIWaitForRetrace`, 9,6 % dans `flush_async` et 6,8 % dans `fzgx_os_block_end` : l'outil y marche, les parts de l'émulateur
  ne veulent rien dire pour la console.
  Run console de `0be5d69` (2026-12-08, `gpu_profile` actif, masque de debug 0x4 : l'option demandée, `cpu_profile`, est le bit 10 de
  la vue et n'a pas été activée, le log n'a donc pas de lignes `cpuprof` ; st14, st10, st14) : le profil de décodage des fenêtres
  d'intro lourdes (1 300 à 1 600 draws, 49 k à 58 k sommets packés par frame) donne le travail propre du thread de décodage, ses
  attentes du rendu étant de 0,0 à 0,5 ms : 16,1 à 19,9 ms par frame, 12,0 à 13,6 dans les plus légères. Par frame dans la fenêtre
  st10 : décodage des sommets 4,0, construction d'état 2,2 (1 452 constructions, 1 431 d'états nouveaux), pack 1,7, format 1,1, BP 0,9
  (23 800 écritures), XF 0,8 (5 300 mots), copie de succès du cache 0,7, recherche dans le cache 0,5, comparaison d'état 0,5, et
  3,1 ms d'« autre » (la boucle de commandes autour des feuilles, 8 600 draws GX par frame). Le thread est occupé 1,2 à 1,5 s toutes
  les 2 s à 40-44 fps dessinés, donc à 60 fps dessinés il lui faudrait 1,95 s : il n'a plus de marge, ce qui explique que les gains du
  thread de rendu ne se voient pas dans les fps. Les 13,5 à 14,9 ms par tick du thread du jeu (`vi:` thread 0, 31 à 46 frames sur 120
  non dessinées) restent inexpliqués : travail et blocage dans un flush y sont mêlés. 11 nouvelles clés TEV fusionnées (1 502).
  Premier run console du profil CPU (`0be5d69`, 2026-12-08, masque de debug 0x400, st09, st14, st10, 32 fenêtres de 10 s à environ
  4 900 échantillons par thread) : dans la fenêtre d'intro lourde de st14 (1 349 draws, 44 fps) le **thread du jeu** passe 27,0 % de ses
  échantillons bloqué dans `flush_async` sur une condition (`svcWaitProcessWideKeyAtomic <- ... <- flush_async`), 23,2 % endormi
  jusqu'au retrace (`svcSleepThread <- VIWaitForRetrace`) et le reste, environ la moitié de son temps, à travailler, réparti sur
  beaucoup de petites fonctions (les plus grosses 1 % chacune : `fn_1_4EDAC`, `set_su_scale`...) ; dans la fenêtre st10 (888 draws,
  49 fps) 22,2 % bloqué dans `flush_async` et 38,1 % endormi. Le **thread de décodage** attend du travail (`svcWaitProcessWideKeyAtomic
  <- ... <- decode_main`) 34,6 % et 53,8 % du temps, le **thread de rendu** 57,7 % et 69,6 % (son travail : `hash_part` 7,9 %, `memcpy`
  6,4 %, `render` 4,2 %, le flush du cache 3,5 %). Aucun thread n'est donc occupé tout le temps à 44-49 fps : le jeu se bloque
  pendant que le décodeur traverse une rafale de flushes (la file de jobs en tenait 4, à peu près les flushes d'une frame), puis le
  décodeur est à sec pendant que le jeu calcule, ce qui est une bulle dans le pipeline et non un manque de CPU, et le saut de
  frames lit ensuite le retard du jeu. La file contient maintenant 16 jobs (`JOBS`, `gx_game.c` ; `BACKLOG_JOBS` suit) et la ligne `vi:`
  dit combien de temps le thread du jeu a été bloqué par une file pleine et combien de fois (`game thread blocked in a flush by a full
  job queue: X ms, N times`) : à mesurer sur la console. L'attente de fin de dessin du jeu lui-même (`GXDrawDone` et la boucle sur le
  drapeau en fin de boucle) le garde au plus une frame devant le décodeur, donc plus de jobs ne lissent que les rafales à l'intérieur
  d'une frame. `cpuprof_report.py` donne maintenant ses parts sur tous les échantillons (le log garde les n-uplets les plus comptés d'une
  fenêtre, 57 à 91 % d'entre eux) et prend `--from` et `--to` (heures du log) pour regarder une fenêtre.
  Passage sur console de `a0e8956` (16 jobs, 2 542 shaders TEV, `cpu_profile` actif, 8 min, st08/st14/st10/st38) : les survols
  d'intro de st14 et st10 (1 429 à 1 575 draws) tiennent maintenant 53 à 60 fps (enregistrement 11,2 ms, GPU 9 à 13 ms, aucune
  attente de slot), contre 44 à 49 avant, et les menus et les courses restent à 60. Le compteur du thread de jeu bloqué n'a pas pu
  être lu : la ligne de 512 octets du journal coupait la ligne `vi:` avant lui (portée à 1 024 octets). La session s'est terminée
  dans st38 à 18 à 30 fps avec seulement 233 à 353 draws et un GPU à 53 à 57 ms : 24 clés TEV vues pour la première fois (fusionnées,
  1 558 clés) retombent sur l'ubershader (11 d'entre elles apparaissent 8 s avant le ralentissement), limité par les fragments : cause confirmée par le passage suivant.
  Passage sur console de `85953e2` (les 24 clés dans le pack, journal à 1 024 octets, 7 min, st29 puis st38) : le thread de jeu n'a
  jamais été bloqué par une file de jobs pleine (`0 ms, 0 times` sur chaque ligne `vi:`, donc les 16 jobs ont supprimé les 27 % des
  survols d'intro), la médiane est à 60 fps, et st38 tourne maintenant à 60 fps avec 247 à 315 draws et un GPU à 7 ms là où
  l'ubershader donnait 55 ms. 15 clés TEV de plus sont apparues (st29, st38 ; fusionnées, 1 573 clés). Le passage s'est terminé 42 s
  après le début de la course st38 par un accès mémoire invalide dans `lbl_8006D7DC`, dont `fn_1_DE9C4` prend l'argument dans
  `arg0->unk_16C`, qui contient un flottant (M-144, ouvert). Le rapport de plantage du journal (registres et frames) a servi à le
  résoudre sur l'ELF de ce build.
  Le propriétaire a entendu la musique plus faible que les effets en course, les effets saturant. Le journal porte maintenant une
  ligne `ax:` toutes les 2 s (`fzgx_ax_take_stats`, `ax.c`) : par classe de voix, les voix de flux (la musique ADX, `AXRNA`) et les
  voix normales (effets), le plus grand nombre de voix en cours, la moyenne et le pic de ce que chacune ajoute au bus principal
  gauche et droit, puis le pic du bus principal et le nombre d'échantillons de sortie coupés par l'écrêtage. Les niveaux du prochain
  journal du propriétaire diront quelle classe est fausse, au lieu d'une supposition.
  Les premiers journaux n'ont montré aucune voix de flux et au plus trois voix normales en course, une seule voix ajoutant jusqu'à 48 468 au bus (au-dessus de la pleine échelle : ses
  volumes d'enveloppe et de mixage dépassent l'unité) et 8 000 à 12 000 échantillons de sortie sur 38 400 écrêtés en 2 s : la musique ADX n'est pas du type « flux » ici, les classes ne
  la distinguent donc pas des effets. Une ligne `ax voices` suit maintenant la ligne `ax:` : les huit voix les plus fortes de la fenêtre une par une (emplacement, format d'échantillon
  ADPCM / PCM16 / PCM8, type, rapport de source, volume d'enveloppe, volumes gauche et droit du bus principal, images jouées, moyenne et pic), d'où l'on lit à part la musique (voix
  PCM16 de longue durée, probablement une paire gauche / droite) et les gains des effets (`fzgx_ax_voice`, testé sur l'hôte).
  Le log de course du build `f26323e` (2026-12-08) le lit : la musique est faite de deux voix PCM16 (rapport 1,378, enveloppe 0x32f5, tout à gauche et tout à droite à l'unité, pic
  d'environ 13 000), les effets de 20 à 30 voix ADPCM dont les volumes du bus principal valent 0xFF65 des deux côtés (l'écrêtage +6 dB de `MIX`) avec des pics de 39 000 à 52 000,
  un pic du bus principal de 143 000 à 186 000 et 18 000 à 30 000 échantillons écrêtés par 400 images. Fader, pan et span ne peuvent atteindre cet écrêtage que si un argument du jeu est
  hors plage (les tables de fader de `sasnd` vont de -900 à 0 et `region->fader` est un `u8` qui indexe 16 entrées) : une ligne `mix at the +6 dB clamp` liste donc les arguments bruts de
  `MIXInitChannel` / `MIXUpdateSettings` (mode, entrée, envois aux, pan, span, fader, niveau cumulé) des six premières voix de chaque fenêtre qui l'atteignent
  (`fzgx_mix_take_hot`, `mix.c`, testé sur l'hôte).
  La ligne l'a trouvé sur la console (build `cb1b825`, 2026-12-08) : les voix à l'écrêtage avaient `fader 65446` et `65506`, soit 0xFFA6 (-90) et 0xFFE2 (-30) lus comme non signés.
  `sasnd` déclare `MIXSetFader` (et `MIXSetPan`, `MIXSetSPan`, ainsi que le pan et le span de `MIXInitChannel`) avec des paramètres `s16`, AArch64 laisse la moitié haute d'un tel
  argument non étendue, et le MIX du port lisait un `s32` entier : tout fader négatif devenait environ +6 500 dixièmes de dB et tombait sur l'écrêtage +6 dB. `mix.c` coupe désormais
  ces quatre arguments à 16 bits (test hôte : un 0xFFA6 étendu par des zéros fait descendre la voix, et aucune voix n'est signalée à l'écrêtage).
  Confirmé sur la console (build `56dfed3`, 2026-12-08, course du propriétaire) : 65 fenêtres de 2 s, pic du bus principal de 32 236 au plus et aucun échantillon écrêté, contre un pic de 313 151 et
  1 291 301 échantillons écrêtés sur 99 fenêtres du log précédent (`f26323e`) ; aucune ligne `mix at the +6 dB clamp`. Les volumes du bus principal des effets lisent maintenant 0x1fc9 à 0x4027
  (environ -6 à -12 dB) et les deux voix PCM16 de la musique restent à l'unité avec un |s| moyen de 2 300 à 3 600, au niveau des voix d'effets les plus fortes (1 500 à 3 800). La ligne
  `mix at the +6 dB clamp` reste comme garde-fou.
  L'option de debug `keep_logs` (launcher, « Keep each run's log as fzerogx.log.N (always) » ; ou un fichier SD de ce nom) fait que
  chaque démarrage renomme le `fzerogx.log` précédent en `fzerogx.log.1`, puis `.2`, `.3` et ainsi de suite (le plus petit numéro libre ;
  40 gardés, le plus ancien part ensuite ; un log de moins de 8 Kio, une visite au menu qui n'a pas lancé le jeu, n'est pas gardé), pour
  qu'une séance de tests laisse un fichier par run à copier d'un coup ; `make spec-keys LOGS="crash/fzerogx.log*"` (les motifs sont
  acceptés) les fusionne tous. Elle est lue dans `config.ini` avant l'ouverture du log : la mettre sur `always` (un `once` est consommé
  par le Start qui suit). Test hôte de la rotation (`test_log_rotate`) ; sur Ryujinx trois runs ont laissé `fzerogx.log`, `.1`, `.2` et `.3`
  comme prévu.
  Premier run console avec lui (2026-12-06, horloges boostées, 4:3, build `3d72ce6`) : l'ajustement explique peu (R2 de
  0,06 à 0,5, coefficients négatifs pour les draws et les changements de jeu de textures), il ne répartit donc pas le temps
  GPU ; les chiffres par thread, si. Dans la course à 29 bots (1 340 à 1 450 draws, 114 000 à 117 000 sommets, 30 FPS
  stables) le GPU a besoin de 16,3 ms, juste sous les 16,6 ms d'un rafraîchissement, alors que le thread de rendu enregistre
  pendant 22,3 ms (envoi 7,6 + vidage 0,8, textures 9,1, boucle de commandes 4,7) et que le thread du jeu travaille 23 à
  24 ms, dont environ 20,5 ms de décodage GX (1 230 ms en 2 s) : en boost la course est limitée par les deux threads CPU,
  puis par le GPU. Un second palier à 30 FPS (1 483 draws, 102 000 sommets, 2 copies EFB, scène non identifiée) est limité
  par le GPU : 27,5 ms de GPU pour 20,5 ms d'enregistrement. Les 9,1 ms de résolution des textures venaient de
  `texture_handle`, qui parcourait tous les emplacements résidents (1 046 à ce moment) pour chaque map de chaque état ;
  les emplacements se trouvent maintenant par un hachage des champs qu'ils doivent égaler (adresse, taille, format,
  palette, échantillonneur), l'ordre des emplacements et donc le choix de l'emplacement étant inchangés, et la ligne du
  thread de rendu est suivie de `gx_dk: texture lookups per frame:` (appels, emplacements comparés, contenus hachés et
  leurs octets). Sur Ryujinx (les scènes de l'histoire, 500 draws) la phase textures est passée de 27 ms à 4 ms avec
  environ un emplacement comparé par appel et les mêmes images ; le chiffre console n'est pas encore mesuré. L'envoi
  (7,6 ms : environ 15 Mo de sommets et de blocs d'uniformes par frame) et le décodage GX sont les deux coûts suivants.
  Le même fichier SD `gpu_profile` chronomètre aussi le décodage du thread du jeu (`gx_gp.h`, `fzgx_dp_*`) : toutes les
  2 s, après la ligne `vi:`, `gx decode profile per frame` donne les millisecondes de la passe par frame réparties entre
  l'attente du moteur de rendu, le balayage du cache de draws, le format des sommets, le rassemblement des attributs
  indexés, la recherche dans le cache, la copie d'un succès du cache, le décodage des sommets, la triangulation, la
  construction de l'état (`state_from`) et sa comparaison et sa copie, l'empaquetage des sommets, l'insertion dans le
  cache, et les écritures BP, XF et CP (avec leur nombre), puis `other` (ce qu'aucun seau ne couvre), les draws, les
  succès du cache, les sommets décodés et empaquetés, et ce que coûtent les chronomètres eux-mêmes (un couple début-fin
  est mesuré au démarrage du profil : l'horloge est `cntpct_el0`, 19,2 MHz). Les seaux ne se recouvrent pas : une copie
  d'affichage exécute l'attente et le balayage à l'intérieur d'une écriture BP, et ils sont retirés du temps BP.
  `make bench-gx-decode 1400 100 30 0 1` affiche les mêmes seaux sur le PC, pour une frame synthétique que le cache de
  draws sert presque entièrement (1 353 succès sur 1 400 draws).
  Premiers chiffres console (2026-12-06, boost, build `01ec86b`, la course à 29 bots, 30 FPS) : le thread du jeu décode
  pendant 21,9 ms par frame (24,8 ms de travail avec le jeu lui-même) pour 13 500 commandes de draw d'environ quatre
  sommets, que le moteur de rendu fusionne en 1 350 draws GPU : décodage des sommets 9,1 ms (58 000 sommets, 157 ns
  chacun), empaquetage des sommets 2,8, format des sommets 2,7 (environ 200 ns par draw : dix divisions pour les échelles
  en virgule fixe et un memset de 400 octets), construction d'état 1,4 et comparaison+copie 1,0, copie d'un succès du
  cache 1,3 (le cache ne sert que 374 de ces draws), rassemblement 0,6, recherche 0,4, BP 0,3 (14 900 écritures), autre
  1,9. Le thread de rendu (15,4 ms après le changement de recherche de textures) et le GPU (15,5 ms) sont juste sous
  un rafraîchissement là ; le thread du jeu est la limite, et dans la scène de type garage de 12 à 18 s (GPU 7,5 ms,
  130 000 sommets) il est le seul. `gx_gp.c` garde maintenant, par VAT, le format analysé, la taille du sommet dans le
  flux, les opérations de rassemblement et le sommet modèle tant que les sept registres CP dont ils viennent ne changent
  pas, et décode un sommet par une courte liste d'opérations construite avec eux (`vfmt_entry`, `decode_vertex_fast`) ;
  `decode_vertex` reste la référence, et les tests hôte sont compilés avec `FZGX_GP_VERIFY`, qui décode chaque sommet
  des deux façons et s'arrête à la première différence. Sur le PC (13 000 draws de quatre sommets) le format est passé de
  3,3 à 0,8 ms et le décodage des sommets de 7,9 à 4,1 ; sur Ryujinx les mêmes seaux de 10,2 à 2,4 et de 74 à 33. Le
  chiffre console n'est pas encore mesuré.
  Le décodage des sommets écrit ensuite directement dans la disposition que le recorder garde (`fzgx_gp_pvertex`, qu'est
  maintenant `fzgx_xf_vertex` ; `draw_packed` dans `gx_gp.h`) : le programme d'un format a un convertisseur par attribut
  (`cvt_fn` : format et nombre de composantes fixés, donc pas de switch par composante) et le décalage où il écrit, les
  tableaux des attributs indexés sont cherchés une fois par draw, les indices de matrice sont écrits comme octets de `idx`,
  et le sommet décodé de 132 octets, sa copie du modèle et la passe d'empaquetage séparée disparaissent : le recorder copie
  les sommets du draw depuis le tampon du décodeur en un seul `memcpy`. `fzgx_gp_vertex_pack` (déplacée de `gx_xf.c`) reste
  la référence et sert aux draws NBT3, `decode_vertex` la vérification de `FZGX_GP_VERIFY`, et `test_gx_gp` fait maintenant
  passer chaque flux par les deux chemins et compare les sommets empaquetés. Sur le PC (13 000 draws de quatre sommets
  indexés, trois runs de chaque build) décodage + empaquetage passent de 6,2 à 3,9 ms par frame (décodage 3,7-4,0 à
  2,6-2,9, empaquetage 2,1-2,5 à 1,1-1,3) ; les 7 images du selftest sur Ryujinx sont identiques et le run histoire dessine
  la course pendant 150 s (frame 3 600) sans faute. Run console de `ce31fda` (st14, toutes les options debug coupées, 37 fenêtres de course, sans profil) : le thread de décodage occupé 1 182 ms sur 2 s contre 1 242 avant (`570bb72`), 6,3 % des frames non dessinées contre 8,6 %, 56,8 fps dessinés contre 54,5 ; la st09, non mesurée avant, donne 1 316 ms, 15,6 % et 49,7 fps. 2 nouvelles clés TEV et 7 XF viennent du même log (1 007 / 317).
  Construction d'état (`state build` 1,9 ms et `state compare+copy` 1,3 ms par frame du thread de décodage sur st14, pour
  environ 1 100 constructions) : un micro-banc PC des morceaux met une construction entière à environ 230 ns (le pack TEV
  40-65, le raster 15, les textures 7 chacune, le pack du bloc XF 70-85 pour ses 3 312 octets, la comparaison et la copie
  de l'état 25-35, celles du bloc XF 50-60), donc ce sont le nombre de constructions et la taille du bloc XF qui comptent.
  Deux changements : `gx_gp.c` ne fait avancer `state_serial` (et `xf_serial`) que lorsqu'une écriture change la valeur
  d'un registre, si bien qu'un jeu qui remet le même mode de mélange, le même étage TEV ou la même matrice avant chaque
  draw ne fait plus construire un état au recorder (les callbacks voient toujours chaque écriture BP) ; et le recorder met
  son bloc XF à jour à partir des mots écrits depuis son dernier pack (`xf_dirty_lo/hi` dans le décodeur,
  `fzgx_xf_pack_range`, que `fzgx_xf_pack` appelle aussi maintenant) au lieu d'effacer et de copier les 828 mots
  (les builds `FZGX_GP_VERIFY` comparent le résultat à un pack complet à chaque pack, `test_pack_range` avec des écritures
  aléatoires). Sur le banc PC (une matrice à chaque draw) la frame passe d'environ 26 à 17 ms et la construction d'état de
  7,0 à 4,5 ms. La ligne de profil donne maintenant aussi les états créés par frame (les autres constructions égalaient
  l'état précédent), les écritures BP qui ne changent rien, et les mots XF écrits et ceux qui sont inchangés. Le chiffre
  Run console de `87c0908` (st14, `gpu_profile` actif, 37 fenêtres de course) : le thread de décodage occupé 1 084 ms sur 2 s (1 182 avant), 5,3 % des frames non dessinées (6,3 %), 56,4 fps dessinés (56,8 : le GPU est la limite maintenant) ; la st17 donne 1 131 ms, 6,5 % et 56,2 fps ; la st10, non mesurée avant, 1 569 ms, 29,7 % et 42,3 fps. Le profil des fenêtres de course de la st14 (27 fenêtres au-dessus de 8 ms ; le profil du run précédent venait d'autres fenêtres, la comparaison est donc approximative) donne : construction d'état 1,3 ms par frame (1,9 avant), comparaison+copie 0,3 (1,3), décodage des sommets 2,9 (4,0), pack 1,1 (1,3), environ 350 constructions d'état par frame dont 96 % ajoutent un nouvel état, et 4,5 % des écritures BP (environ 200 par frame) réécrivent une valeur. Le saut des écritures inchangées économise donc peu (le jeu ne réécrit pas beaucoup de registres) ; le gain vient du pack incrémental du bloc XF et de la copie plus petite. Aucune nouvelle clé ne vient du log.
  Le temps propre du thread de rendu dans cette course (`upload 6.1 ms + cache flush 0.8, textures 2.3, command loop
  3.5`) était surtout la copie des sommets de la frame (15 Mo) et des blocs d'uniformes dans la mémoire visible du GPU.
  Un thread de copie sur le cœur 2 (`copier_*` dans `gx_dk.c` ; les threads du jeu sont sur le cœur 0, le thread de
  rendu sur le cœur 1, le thread audio du cœur 2 demande peu) copie maintenant les sommets d'une frame de 512 Ko ou
  plus pendant que le thread de rendu copie les blocs d'uniformes et résout les textures ; il n'attend la copie qu'avant
  le vidage du cache. La ligne `render thread per frame` donne `upload X ms (+ Y waiting for the copy thread)` : Y
  proche de 0 veut dire que la copie est cachée. Sur Ryujinx (200 s, aucune faute, captures inchangées) le chiffre n'est
  pas représentatif de la console ; le chiffre console n'est pas encore mesuré.
  Le décodeur GX tourne maintenant sur un thread à lui (`gx_game.c`, cœur 2, avec le thread audio, plus prioritaire). Aux
  points de flush (`GXFlush`, `GXSetDrawSync`, `GXSetDrawDone`, chaque retrace) le thread du jeu copie le FIFO dans l'un de
  quatre travaux et continue ; le thread de décodage exécute `gp_run` dessus dans l'ordre, en gardant pour le travail suivant
  la fin d'un flush qui s'arrêtait au milieu d'une commande. C'est le pipeline de la console elle-même : le GP tourne derrière
  le CPU, et le jeu (la boucle de `_prolog.c`, `avsystem.c`) pose un marqueur de fin de dessin au début de sa boucle
  (`fn_8006FD1C`) et boucle sur son drapeau à la fin (`fn_8006FDEC`, une seconde au plus), donc une frame se décode pendant
  que la suivante se construit. Le jeton PE et le rappel de fin de dessin s'exécutent sur le thread de décodage après les
  octets qui les précèdent (`fzgx_gx_misc_event` ; le seul rappel de fin de dessin que le jeu pose, `fn_800700F4`, range un
  drapeau ; un rappel de synchronisation, posé seulement par le profileur de débogage de `perf.c`, fait attendre le décodeur
  à un jeton et s'exécute sur le thread du jeu) ; `GXDrawDone` attend le décodeur. `GXAbortFrame` abandonne les travaux en
  file. Les tableaux de sommets et les display lists que lit le décodeur sont donc lus jusqu'à une frame plus tard
  qu'avant, ce que retail permet aussi (ils sont en double tampon ou au repos jusqu'au drapeau de fin de dessin). Le
  fichier SD `sync_decode` revient au décodage sur le thread du jeu à chaque flush, pour distinguer les deux. Le thread de
  copie du thread de rendu est passé sur le cœur 0, à une priorité au-dessus des threads du jeu, puisque le thread du jeu ne
  décode plus. Les chiffres `gx decode` de la ligne `vi:` comptent maintenant le temps occupé du thread de décodage. Sur
  Ryujinx (200 s, aucune faute, captures inchangées, la course démarre et le chrono tourne) les chiffres ne sont pas
  représentatifs de la console ; le chiffre console n'est pas encore mesuré.
- Formats de texture natifs et mip maps (`gx_texture.c`, `texture_handle` et `upload` dans `gx_dk.c` ; mesuré sur Ryujinx
  le 2026-12-07 à la décomp a2b798a98) : une texture décodée n'est plus toujours en RGBA8. CMPR est reconditionné en BC1
  (ses blocs réordonnés, les octets d'index inversés par paires, 4 bits par texel au lieu de 32), I4 et I8 en R8 et IA4 et
  IA8 en RG8, chacun lu par un swizzle de la vue (R, R, R, R ou R, R, R, G) pour que le shader voie les quatre canaux que
  donnait le décodage RGBA8 : R8 et RG8 sont identiques bit à bit (test hôte contre le décodeur), BC1 non. La console
  interpole CMPR à 3/8 et 5/8 là où BC1 prend 1/3 et 2/3, donc les deux couleurs du milieu d'un bloc diffèrent d'au plus
  1/24 de son contraste (11 niveaux au plus dans le dégradé rouge vers bleu de l'auto-test ; les blocs unis sont
  identiques), et son entrée transparente garde la couleur moyenne là où celle de BC1 est noire : une texture dont un bloc
  utilise cette entrée (c0 <= c1 et un index 3) est uploadée en RGBA8 entière (le compte `CMPR kept RGBA8` : 56 textures
  CMPR sur 903 dans un run de course sur Ryujinx). RGB565, RGB5A3, RGBA8 et les formats à palette restent en RGBA8. À la
  dernière ligne `mem:` de chaque run (pas au même point de la course) le pool contenait 1 178 textures dans 20,0 Mio là où
  le chemin RGBA8 en tenait 793 dans 42,8 Mio, et le dernier log console 1 159 dans 65 Mio (son pool a été vidé une fois
  plus tard). Mip maps : le filtre min de la map (GX 1, 2, 5 et 6 utilisent
  les mips) et son LOD max donnent la longueur de la chaîne (`levels`, avec le LOD min et le biais de LOD enregistrés dans
  `fzgx_fr_texture`), chaque niveau est décodé et copié (`mipLevelOffset` de la vue de la copie) et le sampler porte le
  filtre de mips, les bornes de LOD et le biais de GX ; 91 % des textures tracées dans les draws détaillés demandaient des
  mips et aucune n'en avait avant. Le layout d'une chaîne reçoit `DkImageFlags_CustomTileSize` avec la plus petite hauteur
  de bloc où le niveau 0 tient (la règle switch-homebrew sur les chaînes de mips) ; BC1 ne tient que les niveaux dont les
  côtés sont des multiples de 4 ; une chaîne dont la mémoire n'est pas toute lisible, ou qui ne tient pas dans la mémoire
  de staging de la frame, est uploadée en niveau de base. L'auto-test le vérifie (plus bas). À l'échelle d'EFB 2, Ryujinx
  choisit des niveaux inférieurs d'un cran à la formule GL pour la taille d'un quad (une chaîne de 32 texels sur des quads
  de 16, 8, 4, 2 et 1 pixels d'EFB de large lit les niveaux 0, 0, 1, 2 et 3, pas 0, 1, 2, 3 et 4) ; aucun biais de LOD
  n'est ajouté pour l'échelle d'EFB. Premier run console (2026-12-07, st29 puis st14) : aucune faute, BC1, R8, RG8 et les
  chaînes s'affichent (3 363 uploads : 2 157 BC1, 582 R8, 89 RG8, 535 RGBA8, 1 563 avec mips, 175 CMPR gardées en RGBA8 ;
  1 192 textures dans 11,3 Mio là où le log précédent en avait 1 159 dans 65 Mio). Sur st14, la course que les deux logs
  partagent, le temps GPU d'une frame est passé de 22,4 à 21,7 ms (médiane 22,4 à 21,0) et l'attente d'un slot de 4,8 à
  1,9 ms, un petit gain : le GPU n'était pas limité par les textures ; l'enregistrement du thread de rendu est resté à
  13 ms, son étape de textures est passée de 3,3 à 3,8 ms (les chaînes sont hachées aussi : 2 020 à 2 543 Ko par frame, 336
  contenus par frame, car le jeu invalide le cache de textures à chaque frame). Les frames non dessinées sont passées de 24
  à 32 % avec le déclencheur par retard alors que le thread principal gardait 59 ticks par seconde, donc là il n'a coûté
  que des images dessinées (45 à 41 fps ; un second run de `1aaa2f4` sur st14 : 30 % non dessinées, 41,9 fps, 60,1 ticks par seconde de nouveau), donc le déclencheur par file engorgée est désactivé par défaut (option de debug `backlog_skip`) ; le run `scissor` (`237d63d`, console, st14, 18 fenêtres de chaque sorte) a dessiné 1/4 de la largeur : le GPU, 21,5 ms par frame (16,3 à 29,8), est tombé à 15,8 ms (10,6 à 23,6), soit 5,8 ms de moins en appariant chaque fenêtre à sa voisine, et les images dessinées sont passées de 47,3 à 52,6 fps, avec les mêmes ~1 000 draws et 62 000 à 63 000 sommets par frame et l'enregistrement inchangé (11,9 ms). Un quart des pixels achète 26 % du temps GPU : environ 7,7 ms des 21,5 sont du travail par pixel, les ~14 autres sont les mêmes quel que soit le nombre de pixels (draws, changements de shader, travail de sommets et de setup, clears et copies de l'EFB ; environ 14 us par draw). Le fill-rate fait donc un tiers du temps GPU sur st14, et le nombre de draws et de changements d'état la plus grande part ; st09 a donné le même signe (27,8 à 23,3 ms, 3 et 2 fenêtres). L'option de debug `state_stats` ajoute une ligne `gx_dk: state changes per frame` à chaque fenêtre de perf : binds d'état, ceux qui changent la paire de shaders, les parties qui diffèrent de l'état lié précédent (raster = cull, profondeur, blend, viewport, scissor ; uniformes de sommets ; uniformes TEV ; handles de textures), et les draws qui gardent l'état lié. Sur la scène de menu de Ryujinx (pas les chiffres de la console) : 416 à 441 binds pour 418 draws, chaque draw avec son propre état (aucun ne garde l'état lié, et moins de 5 par frame ne changent rien), 120 avec une autre paire de shaders ; les uniformes de sommets diffèrent dans 58 % des binds, les uniformes TEV dans 67 %, les textures dans 53 %, le raster dans 37 %, alors que `bind_raster` écrit ses sept morceaux, les deux tampons d'uniformes et la table de textures à chacun. Sur la console (`37bb8ba`, st14, 48 fenêtres) : 984 draws, 978 binds, dont 328 avec une autre paire de shaders ; les uniformes TEV diffèrent dans 92 % des binds, les textures dans 72 %, le raster dans 57 %, les uniformes de sommets dans 35 % ; aucun draw ne garde l'état lié, donc deux draws ne peuvent pas être fusionnés tels quels. Sauter les binds des parties inchangées n'a pas payé : un A/B d'une fenêtre de 2 s sur deux sur la console (`4a87bdb`, st14, 31 fenêtres à l'échelle EFB 2, images identiques sur le selftest de Ryujinx) a donné un GPU de 52,6 ms avec le saut contre 50,7 ms sans, et l'enregistrement du thread de rendu 14,1 ms contre 12,4 (les comparaisons des blocs d'uniformes coûtent plus que les écritures évitées) ; en appariant avec la fenêtre voisine, le GPU différait de 0,2 ms au plus. Ce ne sont donc pas les écritures de registres qui consomment les ~14 ms de GPU indépendants du nombre de pixels (le code de l'expérience a été retiré). Le même run montre ce que coûtent les pixels : l'échelle EFB 2 (4 fois les pixels de l'échelle 1) a fait passer le GPU de 21,5 à 50,7 ms par frame sur st14 (20 fps), ce qui concorde avec ~7,7 ms de travail par pixel à l'échelle 1 en plus des ~14 ms fixes. L'expérience `cost` de `draw_filter` (`ed1d2f0`, console, st14, 10 à 12 fenêtres de chaque sorte avec 170 à 1 670 draws par frame selon la scène) ajuste le temps GPU d'une frame aux draws : comme dessinée 14,5 us par draw + 7,6 ms (R2 0,65 : le travail par pixel bouge avec la scène), avec le fragment shader constant 13,4 us par draw + 0,1 ms (R2 0,95), avec un triangle par draw 9,9 us par draw + 4,0 ms (R2 0,83). Quand les shaders TEV, les lectures de texture, les sommets ou les pixels sont retirés, il reste donc ~10 à 13 us par draw, environ 4 fois ce que devrait coûter un draw sur ce GPU ; les draws et les binds de shader gardent un rapport fixe (environ 0,3 par draw), donc l'ajustement ne distingue pas un coût par draw de ~37 us par bind de shader. Une quatrième sorte de fenêtre, un triangle par draw avec une seule paire de shaders fixe pour tous (`a35b8e5`, console, st14, 17 fenêtres de chaque sorte), les départage : son temps GPU est de 2,0 ms pour 747 draws (1,1 us par draw + 1,2 ms), contre 11,9 ms pour 732 draws et 218 binds de shader avec les paires du jeu (un triangle par draw) et 10,9 ms pour 755 draws et 194 binds avec le fragment shader constant (seuls les vertex shaders changent alors). L'écart est d'environ 45 us par bind de shader dans les deux cas (9,9 ms sur 218 binds, 8,9 ms sur 194), et la sorte à fragment constant, dont le fragment shader ne change jamais, coûte autant que celle avec ceux du jeu : ce sont les changements de vertex shader qui coûtent, ~200 à 330 par frame, soit 9 à 15 ms des ~21 de la frame sur st14. Les vertex shaders spécialisés sont gros : les 310 shaders XF du pack ont une médiane de 45 Ko (7,5 à 103 Ko) contre 6 Ko (3 à 10) pour les 1 001 shaders TEV, ce qui irait avec un coût qui serait la lecture des instructions d'un programme qui vient de ne pas tourner (~45 Ko en ~45 us) ; la cinquième sorte de fenêtre, un triangle par draw en échangeant deux copies d'un minuscule vertex shader (1 Ko) à chaque changement de paire du jeu (`c88be57`, console, st14, 14 fenêtres de chaque sorte), tranche : 489 draws et 140 échanges coûtent 1,5 ms de GPU, autant que la paire unique (1,8 ms pour 568 draws et 5 binds), contre 10,4 ms pour 638 draws et 192 binds avec les shaders du jeu : un changement ne coûte rien en lui-même, les ~45 us sont ceux du gros vertex shader. D'où venait la taille : chaque lecture de matrice XF (`xf_memf`) passait par les plages d'adresses de `xf_mem`, un modulo et le choix de composante à quatre voies de `xf_word`, une douzaine de fois par texgen. Les rangées des matrices de position, de texture et post sont maintenant une seule lecture d'une unité de 16 octets du bloc (`XF_ROWDOT`, l'indice de rangée étant le seul indice d'exécution) et les mots de la matrice normale évitent le modulo, ce qui fait passer le shader XF médian de 45,5 à 6,5 Ko (le pack de 15,4 à 2,2 Mo, le code XF que le GPU charge de 14,8 à 2,0 Mo, l'ubershader de 67 à 41 Ko), avec les sept images du selftest Ryujinx identiques au bit près et les tests du modèle C inchangés (un indice de matrice au-delà de 63, que les champs de 6 bits de GX ne peuvent pas envoyer, ne lit plus les mots de la plage suivante). Sur la console (`adb1b1c`, échelle EFB 1, aucune option de debug) : st14 est passée de 21,1 à 22,3 ms de GPU par frame à 15,3 ms (94 fenêtres), les images dessinées de 41,9 à 45,2 fps à 51,2, les frames non dessinées de 25 à 30 % à 13 % avec les 60 ticks par seconde du jeu gardés ; st21 est passée de 28,8 ms et 34 fps (le run précédent, `no_backlog_skip`) à 11,0 ms et 51 fps, avec à peu près les mêmes draws par frame. L'enregistrement du thread de rendu (12,7 ms sur st14) est maintenant le plus long des deux : upload 2,9 ms (environ 4 Mo de blocs d'uniformes par frame, 1 070 états de 3,3 Ko de mots XF et 0,5 Ko de TEV), flush 0,7, textures 3,1, boucle de commandes 5,7 (5,4 us par draw), soumission 0,3 ; le profil du thread de décodage d'un run précédent donne décodage des sommets 3,8 ms, construction des états 1,8, comparaison et copie des états 1,2, pack 1,2 sur ses 13 ms. Le frame contient maintenant un bloc XF pour chaque suite d'états consécutifs dont les mots XF et la taille de point sont pareils (les deux tiers des binds, mesurés, les répètent ; les blocs TEV, pareils dans 8 % des cas, restent un par état) : l'enregistreur ne reconditionne les mots XF que si `gp->xf_serial` dit qu'une écriture XF ou une écriture de CP VCD est venue depuis, n'ajoute un bloc que si les mots diffèrent de celui du dernier du frame, et un état tient l'indice du bloc au lieu de ses 3,3 Ko (le mot 827 du bloc contient la taille de point du raster, que le moteur de rendu convertit en pixels), ce qui sort aussi la copie de ces mots de la construction et de la comparaison des états du thread de décodage. Le thread de rendu ne lie l'état de raster, le bloc d'uniformes de sommets et la table de textures que s'ils diffèrent de l'état lié précédent (un état après une copie ou un clear de l'EFB lie tout), cherche un shader une fois par bloc XF et réutilise le fragment shader de l'état précédent quand les mots de configuration TEV sont pareils, et donne à un état le handle de texture de la carte identique de l'état précédent sans recherche ; la zone d'uniformes est les blocs TEV, les blocs XF, puis ceux des copies de textures, et seule la partie utilisée est vidée du cache. Les images du selftest Ryujinx sont inchangées (son image `wide` alterne entre deux variantes d'un run à l'autre, comme avant). Sur la console, st14 (33 fenêtres chacune) : avec les binds sautés et les shaders et textures réutilisés (`7ca480d`, 1 032 draws par frame) la boucle est passée de 5,7 à 4,3 ms et l'enregistrement de 12,7 à 11,5 ms, mais l'upload de 2,9 à 3,5 (le thread de rendu lisait tout le tableau d'états de 4,6 Mo que le thread de décodage venait d'écrire, d'un cœur à l'autre) ; avec les blocs XF partagés dans le frame (`d490721`, 946 draws par frame, un passage plus léger de la piste) l'enregistrement est de 9,0 ms (upload 1,3, flush 0,5, textures 2,8, boucle 4,1), les images dessinées de 56,0 fps (52,7 et 51,2 avant), les frames non dessinées de 7 % (12 %), le travail du thread de jeu de 8,9 ms (10,4) et le temps occupé du thread de décodage de 1 138 ms sur 2 s (1 227) ; par draw l'enregistrement est passé de 11,8 à 9,5 us. Les options de debug `no_native_tex` (toutes les
  textures en RGBA8) et `no_mips` (le niveau de base seul) coupent chaque moitié pour un run A/B ; la ligne `mem:` compte
  les uploads par format et les 24 premiers sont journalisés (`gx_dk: texture 0x… format F WxH -> TYPE, n of m levels`).
- Saut de frames (ligne « Frame skip » du lanceur, `config.ini` `frame_skip` : `off` par défaut, `auto`, `half`,
  `third`) : le travail propre du jeu est léger (3 ms des 14 du thread principal dans le dernier log console) ; ce
  qu'une frame coûte, c'est le décodage de ses dessins (6 à 9 ms), leur enregistrement, le thread de rendu et le GPU, et
  sous 60 fps les ticks du jeu ralentissent avec eux (un tick par frame). Une frame sautée garde son tick et perd son
  dessin : le décodeur lit les primitives sans les décoder (`gp->skip_draws` ; les écritures de registres, les
  chargements et les display lists s'exécutent quand même, donc l'état GX reste celui que le jeu a fait), l'enregistreur
  n'enregistre ni ses copies d'EFB (un EFB vide écraserait des textures) ni sa copie d'affichage (l'écran garde la
  dernière frame dessinée ; le drapeau d'invalidation de la mémoire de textures attend dans la frame ouverte), et rien
  n'arrive au thread de rendu ni au GPU. La décision est prise dans `vi.c` après chaque attente du thread principal du
  jeu (le premier à attendre) : avec un mode de saut actif, ce thread tient son propre calendrier (un tick par frontière
  de 60 Hz) au lieu de dormir jusqu'à la frontière suivant une frame en retard, si bien qu'une frame sautée, courte,
  rembourse la frame qui a duré ; les deux autres threads qui attendent continuent de dormir sur l'horloge, ce qui donne
  toujours le même `VIGetRetraceCount` à tous. `auto` saute la frame suivante quand le thread principal est arrivé avec
  plus d'un quart de retrace de retard sur son calendrier, au plus deux de suite (20 images par seconde au minimum), et aussi tant que la file du thread de décodage
  est engorgée (3 de ses 4 jobs en attente : le thread de rendu attend le GPU, ou le décodeur est lent, et le thread du
  jeu va bloquer à son prochain flush), au plus six de suite, seulement quand l'option de debug `backlog_skip` est active (désactivée par défaut : sur la console elle a coûté 3 à 4 images dessinées par seconde sans gagner de ticks, voir les runs console de st14 dans l'entrée des formats de texture).
  Une frame dessinée coûte ce que demande le GPU, quel que soit le retard du thread principal : cela garde les 60 ticks
  par seconde du jeu avec moins d'images dessinées au lieu de le ralentir ; sur Ryujinx (200 s, le même script, pas les
  chiffres de la console) la politique au seul retard a sauté 26 % de 4 545 ticks (22,7 ticks par seconde, 16,8 images),
  le seuil de 2 jobs 62 % de 7 527 (37,6 ticks par seconde, 14,3 images) et le seuil de 3 retenu 56 % de 6 788 (33,9 ticks par
  seconde, 15,1 images). Si la console saute trop souvent dans une scène légère, ses logs le diront ;
  `half` dessine 1 frame sur 2, `third` 1 sur 3, avec le même calendrier. Au-delà de 4 retraces de retard (un chargement,
  un à-coup), le calendrier repart de zéro. Le drapeau voyage avec le travail du thread de décodage (`job.skip`), posé
  depuis le crochet de retrace après le dernier flush de la frame. La ligne `vi:` gagne `frames not drawn: N of M` quand
  un mode est actif. Désactivé, rien ne change (le chemin de l'horloge est l'ancien). Sur Ryujinx (auto, 170 s, aucune faute, captures de course et de menu justes) le thread principal a tourné à environ 22 ticks par seconde, 1 frame sur 3 non dessinée et 14,8 images par seconde, contre environ 10 ticks sans mode de saut dans les runs précédents (pas les chiffres de la console). Pas encore mesuré sur la console.
- Copies vers texture : la première copie vers une adresse crée dans le pool de textures une
  image RGBA8 à la taille de la copie (divisée par deux si le bit 9 du contrôle le demande), et
  une texture map dont l'adresse est la destination d'une copie échantillonne cette image avant
  toute texture décodée, quel que soit le format qu'elle déclare. Chaque copie est une passe de
  rendu dans cette image : `copy.vert` la couvre, `copy.frag` lit l'EFB (`texelFetch`, moyenne
  2x2 pour une copie en demi-taille) et écrit ce que l'unité de texture de la console rend pour
  les données copiées lues dans le format de la copie (`gx_copy_core.inc`, partagé avec la
  référence C `fzgx_copy_convert` que vérifient les tests hôte) :
  - d'abord le format de pixel du PE : RGB8 et RGB565 n'ont pas d'alpha (255), RGBA6 garde
    6 bits par composante, RGB565 5, 6 et 5 ;
  - puis le format de copie (bits 4-6 et 3 du contrôle) : I4, I8, IA4, IA8 (intensité, bit 15 :
    Y BT.601 en plage studio), R4, RA4, RA8, A8, R8, G8, B8, RG8, GB8, RGB565, RGB5A3, RGBA8 et
    YUVA8, quantifiés et étendus comme `gx_texture.c` les décode.

  Les encodages viennent de `GXFrameBuf.c` dans la décomp (`fn_80034BB8` et `fn_8003526C`,
  `GXSetTexCopyDst` et `GXCopyTex` du SDK). Le
  jeu copie en I4 (shadow map, effets), RGB565, RGB5A3, Z8 et des formats tirés de ses données.
  Choix du modèle à vérifier sur des captures console : les coefficients YUV, et RG8 / GB8 relus
  comme IA8 avec la première composante en intensité. Une map qui lit une copie utilise son propre
  wrap et son propre filtre : les 64 clés de sampler ont leurs descripteurs de sampler
  (MAX_TEX + clé), et le handle de texture associe l'image de la copie au sampler de la map qui la
  lit. Chaque nouveau mot de contrôle de copie est logué une fois avec son rectangle, sa
  destination et son format de pixel.
- Copies de profondeur : pour un format Z, le SDK passe le format de pixel du PE à Z24 (3), et la
  passe lit alors la profondeur de l'EFB (descripteur 254, l'image Z24S8 non compressée, moyennée
  en 2x2 pour une copie en demi-taille) au lieu de sa couleur. Z4 et Z8 gardent l'octet haut de
  la profondeur, Z8M celui du milieu, Z8L l'octet bas, relus en I4 / I8 ; Z16 et Z16L gardent deux
  octets relus en IA8 avec le plus haut en alpha ; Z24X8 se relit en RGBA8 (rouge l'octet haut).
  C'est cohérent avec le modèle du z texturing : une copie de profondeur utilisée comme texture z
  redonne la même profondeur ; l'ordre des octets des formats 16 et 24 bits est un modèle à
  vérifier sur console. Le jeu fait une copie Z8 (`bg_cas_c.c`).
- Une profondeur de 1,0 est convertie en 24 bits avec une borne : `1.0 * 16777215 + 0.5`
  s'arrondit à 2^24 en float, dont l'octet haut vaut 0. La passe de copie et `tev_depth` du shader
  TEV (brouillard, z texturing) l'avaient tous les deux ; la copie de profondeur de l'auto-test
  l'a trouvé, la profondeur effacée s'y lisant en noir.
- Lignes et points : la largeur et la taille vont au rasterizer en pixels de la render target
  (sixièmes fois l'échelle de l'EFB, au moins 1). Les points prennent leur taille dans le vertex
  shader (`gl_PointSize` tiré du mot XF 827) : `dkCmdBufSetPointSize` seul dessinait des points
  d'un pixel sur Ryujinx. Les coordonnées de texture le long des lignes et des points (décalages
  de texture des lignes et points de GX) ne sont pas générées.
- 16:9 (`fzgx_dk_set_wide`) : la copie d'affichage remplit les 1280 pixels et les projections
  perspective reçoivent une échelle X de 0,75 (mot 826, appliqué quand XF 0x1026 indique une
  perspective) : la vue 3D s'élargit sans être étirée. Le dessin orthographique (HUD, menus) est
  étiré en 16:9. En 4:3 la copie est blittée centrée, en 960x720. Le 4:3 étiré (`FZGX_DK_ASPECT_4_3_STRETCH`, config
  `aspect = 4:3 stretch`) laisse les projections perspective telles que le jeu les a faites et blitte la copie 4:3 sur tout
  l'écran 1280x720 : l'image est étirée d'un tiers en largeur et ne montre pas plus que la console (l'image `_stretch` du
  selftest). Cette image n'a l'air juste qu'avec l'option Wide Screen du jeu activée (le jeu dessine alors du 16:9 dans la copie 4:3) : dans ce mode la couche carte
  rend la sauvegarde avec cette option activée (voir API CARD).
- Espace de clipping : deko3d (valeurs par défaut du device : profondeur 0..1, origine en haut à
  gauche) met le NDC +1 sur la ligne du haut, comme GX, et mesure le sens des triangles avec la
  même orientation : pas d'inversion de Y, face avant dans le sens horaire. Le vertex shader ne
  fait que ramener la profondeur NDC de GX, -1..0, à 0..1 (`z + w`).
- `src/tools/dksh_mesa_schedule.py` réécrit au build les control words de chaque shader selon
  les règles d'émission de Mesa (`.claude/rules/switch-homebrew.md`) ; la sortie d'uam est
  gardée en `*.uam`.
- **Ubershaders sur Ryujinx 1.1.1375 :** une composante de vecteur choisie par un index connu à
  l'exécution (`v[i & 3]`), un tableau de samplers ou un tableau d'entrées indexé à l'exécution
  lisent tous l'élément 0. Les shaders choisissent composantes, samplers et coordonnées de
  texture avec des index constants (`tev_word`/`xf_word`, `tev_sample`/`tev_coord`, `pick4`).
  Le GPU de la console partage-t-il ce comportement ? Ce n'est pas mesuré ; la sélection est
  correcte sur les deux.
- Auto-test : avec `gx_selftest` sur la carte SD, le launcher dessine une scène synthétique par
  tout le chemin (couleurs de sommets, une texture RGB565 multipliée par la couleur, une couleur
  konstante, un blend à 50 %, élimination des faces arrière, des copies vers texture du triangle
  coloré en RGBA8 et en I8 redessinées en vignettes (celle en I8 grise, son fond à 46 comme
  prévu, lue deux fois côte à côte par un sampler en répétition), une copie de profondeur Z8 redessinée (128 là où un quad a écrit la moitié de la plage
  de profondeur, 255 pour la profondeur effacée), un quad dans le brouillard, un line strip, des points, un carré
  sous une projection perspective, le damier décalé par bandes par un étage indirect, un quad dont
  la profondeur vient d'une texture z devant un autre, le damier décalé d'une case par une texgen
  bump avec des sommets NBT, une chaîne de mips I8 32x32 de cinq niveaux gris dessinée à cinq tailles pour lire les niveaux
  0 à 4 (gris 20, 70, 120, 170, 220), une texture CMPR 16x16 de blocs unis et dégradés (uploadée en BC1) et une 8x8 avec
  l'entrée transparente (gardée en RGBA8) ; lancé avec `no_native_tex` et `no_mips` puis comparé avec `compare -metric AE`,
  seuls les quads de mips et les colonnes de dégradé BC1 diffèrent) pendant 90 frames et écrit des captures `gx_selftest*.ppm` :
  la frame normale, la même frame en 16:9 et des frames avec shaders de diagnostic
  (`fzgx_dk_debug` : texture seule, rouge constant, position tirée de l'attribut, et un dump des
  deux uniform blocks tels que le GPU les lit, 16 bits par case de 8x8). Le log donne la
  référence C du premier sommet et les mots que le dump doit montrer. Sur Ryujinx la frame
  normale montre chaque forme comme attendu, la frame 16:9 garde la largeur du carré en
  perspective pendant que les formes orthographiques s'élargissent, les bandes indirectes sont là
  où le modèle C les place, le quad en z texturing apparaît dans les rayures que sa texture met
  devant, le quad bump commence par la case que le décalage prédit, et le dump correspond sur les
  924 mots.

## API GX et adresses (`src/platform/gx/gx_api.c`, `gx_addr.c`)

- La mémoire du jeu est disposée comme la MEM1 de la console. L'arène OS est l'adresse physique 0
  (`fzgx_gx_addr_set_arena`, base alignée sur 32 octets, taille sous 512 Mio - 64 Kio), que le CPU
  voit aussi à 0x80000000 (cachée) et à 0xC0000000 (non cachée).
  - Un pointeur de l'arène a pour adresse GX `p - arène` et pour handle MMU `0x80000000 + offset`
    (`fzgx_platform_mmu_handle`), si bien que l'arithmétique 32 bits `base + offset` des chargeurs
    reste valide.
  - `fzgx_platform_mmu_address` résout dans l'ordre : fenêtres MMU, table de handles (pointeurs
    hors arène uniquement), puis les trois vues. NULL reste NULL.
- Toute autre mémoire lue par le GPU reçoit des régions au-dessus de l'arène, sous 512 Mio (un
  champ de registre de 24 bits contenant adresse >> 5) : des blocs enregistrés
  (`fzgx_gx_addr_add`), ou la plage alignée sur 1 Mio autour d'un pointeur isolé, rognée sur ses
  voisines. Les régions ne se chevauchent jamais et ne bougent jamais, gardent les 5 bits bas du
  pointeur, et sont cherchées par recherche binaire sous mutex : un octet hôte garde une seule
  adresse, mémoire libérée et réutilisée comprise. Une plage qui dépasse la fin d'une région reçoit
  0, et l'échec est compté (`fzgx_gx_addr_failures`).
- Après `GXInvalidateTexAll` (BP 0x66), le rendu recalcule le hash des octets source et de la
  palette d'une texture en cache avant de la réutiliser : une mémoire réutilisée à la même adresse
  est décodée de nouveau.
- `gx_api.c` remplace `GXTexture.c` et `GXDisplayList.c` de la décomp : objets texture (GXTexObj
  reste à 32 octets et contient adresse >> 5), palettes, régions TMEM, échelles de coordonnées de
  texture, et listes d'affichage (le FIFO écrit dans le tampon de la liste, complété à 32 octets).
  Il partage l'état fantôme `GXData` de la décomp. `GXGetTexObjAll` (`fn_80036070`) rend l'adresse
  GX, que le jeu convertit en adresse cachée puis lit via `FZGX_MMU_ADDR` (`screen_effect_b.c`). Le
  reste de la bibliothèque GX de la décomp est gardé tel quel. Là où le retail masquait un pointeur
  pour un registre (`GXSetArray`, `GXCopyTex`, `GXCopyDisp`, `GXCallDisplayList`), elle appelle
  `fzgx_platform_gx_address` (`dolphin/gx_platform.h`), à laquelle `gx_platform.c` répond avec la
  même carte ; la mise en place matérielle de `GXInit` appelle `fzgx_platform_gx_map_registers`,
  qui fait pointer les bases des registres CP, PE, PI et de l'interface mémoire vers de la mémoire
  ordinaire (le décodeur lit le flux de commandes, pas ces registres ; le registre d'état CP se
  lit vide et au repos, 0x000E, puisque la FIFO est consommée à mesure qu'elle est écrite, et le jeu
  attend cet état avant de changer de FIFO), et
  `fzgx_platform_gx_init_write_gather`, qui n'a rien à faire.
- Le décodeur résout CALL_DL et les registres de tableaux CP (0xA0-0xBF) avec la même carte, et
  `gx_dk` l'utilise quand sa configuration ne donne pas de `resolve`.
- `tests/test_gx_api.c` (ASan et TSan) : allers-retours API → FIFO → décodeur → état enregistré, vue
  cachée d'images de l'arène et statiques, carte d'adresses (alignement, unicité, rognage,
  épuisement, résolution concurrente), palettes, TMEM, listes d'affichage, tableaux CP.

## Synchronisation GX et PE (`src/platform/gx/gx_misc.c`, `gx_game.c`)

`gx_misc.c` remplace `GXMisc.c` de la décomp, dont les attentes dorment jusqu'à ce que le GPU lève
les interruptions de jeton et de fin du PE. Le « GPU » du port, pour cela, est le décodeur, qui
tourne sur le thread du jeu à chaque flush (`gx_game.c`) : `GXFlush` (après l'état en attente,
`__GXSetDirtyState`) décode tout ce que contient le FIFO dans la frame enregistrée. Un jeton de
synchronisation (`GXSetDrawSync`) et un marqueur de fin de dessin (`GXSetDrawDone`, `GXDrawDone`)
entrent dans le flux comme sur la console et sont atteints au retour de ce flush ; ce que faisaient
alors les handlers d'interruption se fait tout de suite : le registre de jeton du PE, le callback de
synchronisation ou de fin (interruptions coupées). `GXAbortFrame` jette ce que contient le FIFO. Les
fonctions poke configurent l'accès du CPU à l'EFB, que le port n'a pas : elles ne changent rien, et
les peek lisent un EFB effacé (couleur 0, profondeur maximale). Le thread deko3d peut encore
dessiner des frames précédentes après `GXDrawDone` : la mémoire qu'une frame lit au moment du dessin
(textures) n'est pas encore libre, contrairement à la console.

`gx_game.c` est le chemin de rendu du jeu : le thread deko3d avec deux frames, le décodeur et son
enregistreur ; une file de frames pleine attend via les crochets bloquants de la couche OS. Chaque
retrace fait aussi un flush, pour qu'une frame atteigne le renderer même si le jeu ne flushe pas.

- Le décodeur reçoit la carte des adresses GX comme `resolve` (`fzgx_gx_addr_resolve`) : sans elle,
  chaque CALL_DL et chaque tableau de sommets indexé échouait, ce que rien n'a montré avant que les
  modèles du menu appellent la première display list.
- Un flush décode une copie privée du FIFO. L'attente d'une frame libre laisse tourner les autres
  threads du jeu ; l'un d'eux pouvait ajouter au FIFO (ce qui peut le déplacer en mémoire) ou
  flusher à son tour et faire un `memmove` sous le décodeur : le logo AV décodait alors des
  flottants comme des commandes et ne dessinait plus rien. Un flush qui commence pendant un autre
  rend la main tout de suite ; ce qui a été écrit entre-temps attend le suivant.
- Quand le décodage s'arrête, le log dit pourquoi (`FZGX_GP_ERR_*` : commande inconnue, tableau non
  défini, display list non mappée, mémoire épuisée), sur quoi (octet, slot, ou adresse et taille),
  où (FIFO ou profondeur de liste, décalage, les 16 octets à partir de là) et, dans le FIFO, les
  128 octets qui précèdent.

## PAD (`src/platform/pad/`)

Les bibliothèques PAD et SI du SDK. Un seul état de manette par port alimente à la fois le
`PADRead` du jeu et les appels SI bruts du pilote de volant du SDK (`dol/si/SISteering.c`,
`dol/fn_800137C4.c`) : les deux chemins voient toujours la même manette.

- Un backend (`pad_port.h`) fournit un instantané neutre par port : drapeau de connexion, boutons
  GameCube, deux sticks (-32768..32767, haut positif), deux gâchettes (0..255).
  `fzgx_pad_set_backend` l'installe ; la version Switch démarre avec celui de libnx, les tests
  hôtes installent un faux.
- `PADRead` prend un échantillon frais et remplit `PADStatus` comme le SDK : bits de boutons de la
  manette (jamais le bit « use origin » 0x0080), sticks relatifs à leur origine (ceux de l'hôte
  sont calibrés : origine 0) avec la déflexion maximale à +-100 comme la butée d'un vrai stick,
  gâchettes 0..255. Les zones mortes et la butée octogonale sont le travail de `PADClamp`, que le
  jeu appelle lui-même (`dol/ClampStick.c` de la décomp). La fonction renvoie le masque des ports
  lus avec un moteur de vibration.
- Erreurs : pas de manette, ou `PADInit` pas encore appelé : `PAD_ERR_NO_CONTROLLER`. Une manette
  qui vient d'être branchée, ou un port passé à `PADReset`/`PADRecalibrate` : `PAD_ERR_NOT_READY`
  une fois, car le SDK lit d'abord l'origine. Tous les champs sont mis à zéro dans les deux cas.
- Vibration : `PADControlMotor` passe, comme dans le SDK, par la commande de scrutation du canal
  (`SISetCommand` + `SITransferCommands`) ; le crochet moteur de l'hôte n'est appelé qu'au
  changement d'état, et une manette qui revient après une déconnexion repart immobile.
- SI : chaque port connecté est une manette standard avec moteur (type 0x09000000), un port vide ne
  répond rien. Les transferts se terminent aussitôt et les callbacks s'exécutent avant le retour de
  l'appel. `SIGetResponse` donne la réponse de la manette à la scrutation en mode analogique 3, une
  fois par échantillon, pour les canaux activés par `SIEnablePolling` ; `SITransfer` ne répond
  qu'à la commande type/reset.
- `fzgx_pad_poll()`, appelé une fois par retrace sur le thread du jeu, remplace la scrutation SI
  de la console : il prend un échantillon et appelle les gestionnaires de scrutation
  (`SIRegisterPollingHandler`, quatre places).
- Chaque connexion et déconnexion est journalisée avec son heure ; le backend libnx ajoute le style
  de la manette et indique si elle est en mode portable.
- Correspondance Switch (`pad_nx.c`, dessinée dans [controls.fr.svg](controls.fr.svg)), par étiquette imprimée, placée là où est celle de la
  GameCube : A vers A, B vers B, X vers X, Y vers Y (B et Y ont été échangés du 2026-12-08 au 2026-12-09 à la demande du propriétaire, puis remis), Plus vers Start, R vers Z, ZR/ZL vers les gâchettes R/L
  (numériques sur la Switch : analogique 255 plus le bit de clic de fin de course), croix vers
  croix, stick gauche vers le stick principal, stick droit vers le stick C ; L ne sert pas. Moins n'est pas un bouton de la
  GameCube : maintenu 3 secondes sur n'importe quelle manette (menus du lanceur comme jeu) il quitte l'application par le chemin de la
  fermeture de HOME (`fzgx_minus_poll` dans `main.c`, alimenté par les menus et par le sondage de `pad_nx.c` ; le minuteur pur est
  `quit_hold.c`, testé sur l'hôte ; le journal dit `pad: Minus held 3 s, quitting` ; relâcher avant ré-arme). Dès le premier instant de l'appui, une popup à compte à rebours dit ce qu'il reste
  (`fzgx_quit_hold_left_ms`, testé sur l'hôte : tout le délai à l'appui, 0 à la fin, -1 quand Moins est relâché) : dans le jeu, « QUIT IN N » avec une barre qui se remplit,
  dessinée sur l'image d'écran après le blit comme le compteur de FPS (`quit_overlay` dans `gx_dk.c`, alimentée par `fzgx_dk_set_quit_countdown` ; vue sur Ryujinx dans une
  série de captures, la barre grandit de l'image 318 à 372) ; dans les menus du lanceur un cadre de texte sous le menu, redessiné dix fois par seconde
  (`draw_quit_popup`, `main.c` ; pas encore vu à l'écran : la fenêtre de l'émulateur ne se capture pas). La sortie a besoin que le sondage de la manette du jeu tourne : un
  thread de jeu bloqué dans un long arrêt (un `GP WAIT` d'1 s) la retarde. Les joueurs 1-4 sont les ports 1-4, les Joy-Con en mode portable sont le joueur 1. La
  vibration est fixe ; une manette qui la refuse ne fait que journaliser.
- Deux à quatre joueurs (écrit le 2026-12-09, **non exécuté sur la console** : le propriétaire n'a pas encore de log). Le backend lisait déjà les joueurs 1-4 comme
  les ports 1-4 ; il manquait le moyen de donner une manette à chaque joueur. Le propriétaire ne veut pas d'un Joy-Con seul comme joueur (décision du 2026-12-09), donc
  le portage n'accepte que des manettes entières : `fzgx_pad_nx_configure` (`pad_nx.c`, appelée par le démarrage des manettes du jeu et par le launcher) configure quatre
  joueurs avec les styles Pro Controller, portable et paire de Joy-Con, sans `JoyLeft` ni `JoyRight`, ce qui fait que l'écran Manettes de la console ne propose que des paires
  de Joy-Con et des Pro Controller. La ligne **Controllers** du launcher (`main.c`) liste ce que chaque joueur tient (`P1 Pro  P2 Joy-Con pair  P3 -  P4 -`, redessinée
  quand une manette arrive ou part, journalisée en `controllers: ...`) et A ouvre cet écran (`hidLaShowControllerSupport`, 1 à 4 joueurs, connexions existantes gardées ;
  son résultat est journalisé en `controllers: the Controller applet closed, N player(s)`, un échec en `controllers: the Controller applet failed (0x...)` avec un message
  sous le menu). Le launcher configurait un seul joueur (`padConfigureInput(1, ...)`), ce que l'applet et les lectures des joueurs 2-4 n'acceptent pas. Une première version de
  cette section (`f6142cf`) tournait un Joy-Con seul vers le repère du joueur (`pad_joycon.c`) ; elle a été retirée le jour même.


## ARAM (`src/platform/ar/`)

- L'ARAM est un tampon hôte de 16 Mio ; une adresse ARAM est un décalage dans ce tampon et un DMA
  est un memcpy (`ARStartDMA`, dans les deux sens ; une plage hors ARAM est signalée et ignorée).
- `ARInit` / `ARAlloc` / `ARFree` : l'allocateur en pile du SDK, au-dessus des 16 Kio que le SDK
  réserve au système. Un manque de place est un `OSPanic`.
- ARQ : requêtes par priorité (haute d'abord, FIFO à priorité égale). Une requête est servie,
  callback compris, avant le retour de `ARQPostRequest`, sur le thread qui la poste : le jeu attend
  les callbacks ARQ en bouclant sur un drapeau sans appel système (`font.c`, `ghost.c`, `load.c`,
  `sasnd_core.c`), donc un callback différé à une pompe ne s'exécuterait jamais. Une requête postée
  depuis un callback est servie par la même vidange, dans l'ordre des priorités ; un seul thread
  vide la file à la fois.
- Les déclarations sont `dolphin/ar.h` et `dolphin/arq.h` de la décomp (demande M-025, corrigée) :
  les adresses en mémoire principale sont des `uptr`, une adresse ARAM fait 32 bits.
  `ARQSetChunkSize` renvoie la taille demandée.
- `tests/test_ar.c` (ASan et TSan) : allocateur, DMA, ordre et callbacks ARQ, deux threads qui
  postent.

## Audio (`src/platform/ax/`)

- Les voix AX sont les `AXVPB` du jeu, à la disposition d'origine (le jeu lit le contexte
  utilisateur à 0x14 et l'état à 0x146). Les setters écrivent le bloc de paramètres comme le SDK ;
  le rendu le lit à chaque trame de 5 ms (160 échantillons à 32 kHz) et réécrit ce que réécrivait
  le DSP : adresse, historique du décodeur, position de rééchantillonnage, volumes en rampe, arrêt
  à la fin d'un échantillon qui ne boucle pas.
- Par voix : DSP-ADPCM (table de coefficients, prédicteur et échelle de boucle, historique restauré
  à la boucle sauf pour un flux), PCM16 (ordre des octets de l'hôte, tel que l'écrit le décodeur
  ADX) et PCM8, lus en ARAM ; rapport de hauteur jusqu'à 4,0 avec interpolation linéaire ; volume
  d'enveloppe, puis bus principal, aux A et aux B (G, D, S) avec des deltas de volume par
  échantillon.
- Voix : 64, priorités 1 à 31 : une voix libre d'abord, sinon la plus ancienne voix de la plus
  basse priorité inférieure à celle de l'appelant, dont le propriétaire est prévenu par son
  callback d'éviction.
- À chaque trame : les voix, puis chaque bus aux passe par son callback (un effet AXFX) et revient
  dans le bus principal, puis le callback de trame du jeu, puis le canal surround replié sur G/D à
  -3 dB. Les callbacks du jeu s'exécutent entre les crochets de `fzgx_ax_set_irq_lock`, où se
  branchera le verrou d'interruptions de la couche OS.
- MIX : niveaux en dixièmes de dB, panoramique à puissance constante, span avant/arrière, envois
  pré/post-fader, muet, mono ; les changements passent en rampe sur une trame lors de
  `MIXUpdateSettings`. AXFX : l'API est en place et chaque effet rend du silence (effet coupé) tant
  que la réverbération et le chorus ne sont pas écrits. AI : `AIInit` seulement.
- Thread de sortie (`fzgx_ax_start`/`fzgx_ax_stop`) : blocs de 20 ms rééchantillonnés à 48 kHz.
  Switch : audout avec trois blocs en file, thread sur le cœur 2 au-dessus de la priorité du jeu ;
  hôte : un puits injecté. Le callback AX du jeu s'exécute donc toutes les 5 ms d'audio jouées,
  quelle que soit la cadence d'images du jeu. L'arrêt joint le thread avant de fermer audout.
- Les types et les points d'entrée que le jeu appelle par leur nom viennent de `dolphin/ax.h`,
  `mix.h` et `axfx.h` de la décomp (demande M-026, corrigée) ; `ax_sdk.h` déclare le reste. Depuis la
  correction de M-029 (`66b895148`), ils compilent en `-Werror` comme tout autre en-tête.
- `tests/test_ax.c` (ASan et TSan) : ADPCM contre des échantillons calculés à la main, boucles,
  PCM, hauteur, volumes et rampes, callbacks et cadence, allocation des voix, MIX,
  rééchantillonneur, thread de sortie.

## MTX (`src/platform/mtx/mtx.c`)

La bibliothèque MTX du SDK (`dol/mtx/mtx.c` dans la décomp) ne compile pas hors CodeWarrior : ses
routines matricielles sont en assembleur paired-single. Le port fournit le fichier entier, écrit
d'après les mathématiques documentées de la bibliothèque, pour les cinq fonctions que le code du
jeu appelle : `PSMTXIdentity`, `PSMTXScale`, `PSMTXQuat` (un quaternion qui n'a pas besoin d'être
normalisé : divisé par le carré de sa longueur), et les deux projections de lumière
`C_MTXLightFrustum` (`fn_80015C1C`) et `C_MTXLightPerspective`. Elles construisent les matrices de
texture des textures projetées : un point de l'espace de vue devient (s q, t q, q) avec q = -z, si
bien qu'après la division s et t couvrent [0, 1] sur le frustum ; la ligne 2 vaut (0, 0, -1, 0). Le
reste de la bibliothèque que le jeu utilise (concaténation, inverse, look-at, vecteurs) se trouve
dans d'autres sources de la décomp, qui compilent. `C_MTXLightPerspective` prend la cotangente de `fn_800885DC` de la décomp
(la tangente de retail, sur son propre libm en C), pas du `tanf` de newlib, qui arrondit autrement au dernier bit.
`tests/test_mtx.c` (avec la tangente de libm en remplacement) compare les matrices à des valeurs calculées à la main et projette
les coins du frustum sur les coins de la texture.

## Édition de liens et démarrage du jeu (`src/tools/game_archive.py`, `src/launcher/game_run.c`)

- `make game-nro` construit `fzerogx_game.nro` : le launcher, le port et le jeu depuis
  `libfzgx_game.a`. `game_archive.py` emballe tous les objets que produit `make compile-game`, sauf
  les sources que le port remplace et celles dont newlib fournit les symboles (les deux d'après
  `link_game.json`). Le `main` du jeu est renommé `fzgx_game_main` (le launcher garde `main`), les
  `_prolog`/`_epilog` de chaque module `fzgx_rel_<module>__prolog`/`__epilog`. Comme c'est une
  archive, l'édition de liens ne prend que ce qu'atteignent le `main` du jeu et les quinze prologues
  de modules. `make nro` construit toujours le launcher seul (avec `game_stub.c`). `make game-nro LTO=1` compile et lie
  les sources propres du port (le décodeur GX, l'enregistreur, le moteur de rendu) avec `-flto`, dans `nx/obj-lto/` pour
  que les objets d'un build normal restent valides ; les objets de l'archive du jeu ne sont pas LTO (leurs 934 déclarations
  incohérentes feraient échouer l'édition de liens sous `-Werror`). Le lien prend environ 3,5 minutes ; ce qu'il gagne se
  mesure sur la console avec les lignes `gx decode profile` et `render thread`, contre le NRO normal. LTO a trouvé un
  vrai défaut dans le code du port : `__peReg` était déclaré `uptr` dans `gx_platform.c` et `volatile u16 *` dans
  `gx_misc.c` (`-Wlto-type-mismatch`), désormais un seul type. L'avertissement de l'éditeur de liens « size of symbol
  `__nx_exception_stack` changed from 1024 to 32768 » vient de la taille provisoire du plugin : l'ELF contient 0x8000.
  L'analyse de lien (`link-game`) lit toujours les objets normaux de `nx/obj/`, qu'un build LTO compile aussi : le `nm`
  de devkitA64 ne lit pas les objets LTO (« plugin needed »). Jusqu'au 2026-12-18, elle lisait `nx/obj/` tel qu'il était :
  un `BUILD_DIR` neuf construit avec `LTO=1` ne trouvait donc aucun remplacement du port, et l'archive du jeu gardait
  `OSInterrupt.c`, `OSCache.c` et `OSMemory.c`, en conflit avec `os_sdk.c` au lien (vu au premier build du workflow de release).
- Les objets du jeu sont compilés avec `-fsigned-char`, `-fcommon` et `-fno-strict-aliasing`
  (`compile_game.py`). Le jeu lit des objets typés à travers des vues en octets et en structures,
  et MWCC ne s'est jamais appuyé sur l'aliasing basé sur les types. Avec le réglage par défaut de
  GCC, une écriture par une telle vue pouvait laisser une valeur périmée dans un registre :
  `replay.c` gardait un pointeur à NULL jusqu'à la correction de la décomp (M-041).
- `fzgx_game_run` fait le boot de la console : une arène de 32 Mio (les 24 Mio de MEM1 avec de la
  marge pour les structures 64 bits), l'horloge, le disque, l'image de main.dol ci-dessus, le mode
  vidéo, la carte mémoire A, le registre des modules, l'audio (avec les crochets d'interruption) et
  le renderer ; puis un crochet de retrace qui pompe les fins d'opérations DVD et CARD, lit les
  manettes et flushe GX. Ensuite il appelle le `main` du jeu.
- Le jeu ne rend jamais la main : il sort par un `longjmp` vers `fzgx_game_run` quand l'utilisateur
  ferme l'app (vu à un retrace), sur `OSPanic` et sur `OSResetSystem`. Ses threads restent garés,
  donc un process lance le jeu une fois et le launcher quitte ensuite. Chaque boucle appelle
  `fzgx_applet_running()`, qui n'appelle plus `appletMainLoop()` après son premier false.
- Avant `main`, la mémoire basse de l'OS que la décomp lit via `OS_LOWMEM`
  (`fzgx_platform_os_low_memory`, 0x3100 octets) est remplie comme l'IPL la laissait : l'ID du
  disque, le magic de boot, les tailles mémoire, le mode TV, les horloges du bus et du cœur.
  `fzgx_platform_gx_pointer` rend la mémoire host d'une adresse GX (`GXGetFifoPtrs`).
- Le code est compilé pour GFZE01. Le mode vidéo suit le code, pas le disque : le disque d'une autre
  version tourne dans les modes de cette version (le code USA refuse EURGB60), et son image de
  main.dol reste vide.
- `nx_abort.c` installe aussi le handler d'exception CPU de libnx : sur la console, un data abort
  logue la cause, l'adresse fautive, PC, LR, les registres et la chaîne de frames en offsets ELF.
  Ryujinx 1.1.1375 ne lui transmet pas les exceptions de l'invité (il signale
  `InvalidAccessHandler` et s'arrête) : là, la trace de démarrage (`trace_boot`) localise un crash.
- Localiser un plantage sur Ryujinx : la trace de démarrage, puis
  `make trace-nro TRACE_FUNCS="f g ..."`, qui lie le jeu en faisant passer chaque appel aux
  fonctions nommées depuis un autre objet par une enveloppe qui logue
  `trace: call <nom>(x0, x1, x2)` (les trois premiers arguments entiers, en hexadécimal) et saute
  à la vraie fonction avec ses registres d'arguments intacts (`src/tools/wrap_trace.py`,
  `-Wl,--wrap`). Lire la trace dans le log de Ryujinx lui-même (`svcOutputDebugString`) : la SD
  virtuelle perd les dernières lignes quand le process meurt.
- Le parcours des cellules vérifie aussi la taille de chaque cellule (au moins l'en-tête de 0x40
  octets, un multiple de 32, dans l'arène) et nomme la première fautive, puisque la condition
  `0 < ftotal && ftotal <= hd->size` d'OSCheckHeap échoue sur une taille écrasée dont les liens sont
  intacts.
- Handles non mappés : le build heapcheck enveloppe aussi `fzgx_platform_mmu_address` et logue
  les 16 premières traductions dont le résultat n'est pas mappé (`svcQueryMemory`), avec la
  valeur et l'appelant, sous la forme
  `heapcheck: FZGX_MMU_ADDR(<va>) = <p> is unmapped, called from elf+0x...`.
- Shaders TEV spécialisés (`src/tools/tev_spec.py`, `gx_tev_spec_mask.inc`). L'ubershader lit sa
  configuration dans les uniforms et demande 134 registres et 64 Ko de code : peu de warps par SM,
  la limite de la console ci-dessus. `fzgx_tev_spec_key` garde les mots qui décident du code d'un
  état (nombres d'étages, combineurs, ordres, swaps et sélections konst, fonctions alpha, modes de
  fog et de z texturing, commandes et ordres indirects), efface les étages inactifs et laisse les
  mots de données (paramètres de fog, matrices, échelles, tailles de textures, biais z, registres
  de couleur) dans l'uniform block. Un shader spécialisé est la source de l'ubershader avec ces
  mots en constantes (une fonction en chaîne de `if` : uam ne replie pas un tableau `const`) et
  ses étages déroulés (`TEV_RUN_STAGES`) : un étage modulate demande 13 registres, les 98 premières
  clés 10 à 23. Une boucle sur un nombre constant n'est pas déroulée et fait pire que l'ubershader
  (255 registres, 64 Ko de scratch par warp). Il n'y a pas de compilateur à l'exécution : le moteur
  de rendu logue chaque clé absente de son pack (`gx_dk: tev key <hash> n/4: ...`, une fois par
  clé) et dessine cet état avec l'ubershader ; la clé est normalisée : les sélecteurs de constantes d'un
  étage sans entrée KONST et les tables de swap qu'aucun étage actif ne nomme sont effacés
  (`fzgx_tev_spec_key`, même règle dans `tev_spec.py`, qui normalise chaque clé lue : un shader par état
  qui dessine pareil, vérifié sur 4000 états aléatoires par `tests/test_gx_tev.c`) ; `make spec-keys LOGS="..."` fusionne les clés loguées
  dans `TEV_KEYS` et `XF_KEYS` (`assets/shader_keys/tev_keys.txt`, `xf_keys.txt` ; dans le
  dépôt depuis le 2026-12-12 par décision du propriétaire : une clé est une liste de mots d'état de rendu, sans code ni donnée du jeu, et un clone construit ainsi tous les shaders connus ; 2 511 clés tev et 354 clés xf à cette date, les 13 dernières venues du `tev_keys_new.txt` de la console), et le build du NRO compile un module par clé (en cache selon la
  source) dans `romfs:/shaders/tev_spec.pack` et `xf_spec.pack`, chargés au démarrage ; un module
  entre dans le bloc de code à sa première utilisation, derrière une invalidation du cache de
  shaders. L'ubershader de sommets XF (62 registres, 67 Ko) est spécialisé de la même façon
  (`fzgx_xf_spec_key`, `gx_xf_spec_mask.inc` : contrôles des canaux de couleur et des texgens,
  double transformation, type de projection, couleurs présentes dans les sommets ; matrices,
  couleurs et lumières restent des données uniformes) avec ses canaux, texgens et lumières déroulés
  (`XF_RUN_CHANNELS`, `XF_RUN_TEXGENS`, `XF_LIGHTS_RGB`/`_A`), si bien que seules les lumières
  qu'un canal active restent : les 38 premières clés demandent 10 à 31 registres. Un `capture_frames` qui
  contient `20 ab` dessine chaque frame capturée d'abord avec l'ubershader (`frame_N_uber.ppm`) puis
  normalement ; `20 aa` dessine les deux fois avec l'ubershader, ce qui mesure ce qu'un second
  dessin de la même frame change à lui seul (des copies EFB que la frame lit et écrit). Sur Ryujinx,
  A/B et A/A ont donné les mêmes différences frame par frame (identiques jusqu'à la frame 360, puis
  les mêmes nombres) : les shaders spécialisés dessinent ce que dessine l'ubershader ; avec les
  shaders XF en plus, les 19 paires A/B d'un run étaient identiques.
- Captures d'images : un fichier `capture_frames` dans `sdmc:/switch/fzerogx/` fait écrire par tout
  build du jeu une image rendue sur N (le nombre dans le fichier, 30 s'il est vide) dans
  `captures/frame_NNNNN.ppm` en 320x180, jusqu'à 200 images (`fzgx_dk_capture_every`,
  `src/platform/gx/gx_dk.c`). Elles montrent à quel écran appartient une couleur ou un blocage. Les
  captures du disque de l'utilisateur restent sur la SD ; ne jamais les committer. Le moteur de
  rendu logue aussi chaque changement de la couleur d'effacement de l'EFB (les 64 premiers) sous la
  forme `gx_dk: frame N: EFB clear colour now RR GG BB AA`. Premier usage (`7804d27d0`) : l'écran
  rouge que le propriétaire voyait entre le logo AV et l'écran de la carte mémoire correspond aux
  frames 290-300, le fondu de sortie de l'écran AV. Son voile passe à 45, 124 puis 205 en rouge,
  avec le vert et le bleu proches de 0, alors que la couleur d'effacement reste noire : la rampe
  d'alpha du fondu atterrit dans le canal rouge de la couleur qui le dessine.
- Vérification du tas : `make heapcheck-nro` (`fzerogx_heapcheck.nro`, on peut y ajouter
  `TRACE_FUNCS`) enveloppe les opérations de tas qu'appellent les autres objets (allocations,
  libérations, redimensionnements et création de tas de `heap.c`, `src/debug/heap_check.c`) et
  exécute l'`OSCheckHeap` du jeu lui-même (`fn_800090A4`) sur le tas touché, avant et après
  chacune. Les 8 premiers échecs sont logués sous la forme `heapcheck: heap N corrupt
  before|after <op>(args)` avec la chaîne de frames, à côté de `OSCheckHeap: Failed <condition>`.
  Un rapport « before » veut dire qu'un autre code a corrompu le tas depuis l'opération
  précédente ; « after », que c'est l'opération elle-même. Une opération qui faute d'elle-même
  (le redimensionnement de M-051) faute avant sa vérification d'après ; l'absence de rapport
  « before » dit alors que le tas était sain quand elle a commencé. Les enveloppes gardent aussi les
  blocs vivants qu'elles ont distribués (adresse, taille, appelant), et le premier échec parcourt
  les listes de cellules du tas : il logue la cellule dont les liens ne concordent pas, le bloc que
  cette cellule contient et le bloc enregistré juste sous son en-tête, avec qui a alloué chacun et
  à quelle distance de l'en-tête ce bloc se termine. Un débordement du bloc du dessous en est la
  cause habituelle (M-054). Les appelants sont ceux de l'appel au tas ; quand le jeu alloue par une
  enveloppe à lui (`fn_1_45D0`), on retrouve le vrai appelant grâce au fichier et à la ligne que le
  rapport affiche : les enveloppes passent à l'allocateur l'étiquette source du jeu (`car.c:1996`,
  numéros de ligne retail), et le contrôle du tas la garde avec chaque bloc.
- `make abi-check` (`src/tools/abi_check.py`) compile l'archive du jeu en `-flto` et laisse la
  fusion de types de GCC comparer chaque déclaration à sa définition dans un autre fichier ; le
  rapport les trie selon ce qu'en fait l'ABI AArch64 (structure par valeur contre pointeur, pointeur
  contre entier 32 bits, f32 contre f64, paramètres manquants...).
  Le genre `pointer_storage` est un pointeur déclaré sur une définition de 4 octets par élément. Le
  genre `overflow` est mesuré : pour chaque déclaration de données, une sonde qui inclut le fichier
  déclarant est compilée pour AArch64 avec `char x[sizeof(sym)]`. Sa taille est comparée à celle du
  symbole de l'objet qui la définit (`nm -S` sur l'objet de compile-game). Une déclaration plus
  grande que sa définition écrit sur l'objet suivant, où que l'édition de liens le place. Un objet
  qui contient un pointeur de fonction est jugé sur son stockage, pas comme une fonction. Une table
  lue par le pointeur d'un objet (les stream joints de CRI, M-048) échappe au contrôle : GCC ne
  compare que ce que le nom d'un symbole relie. GCC ne dit rien non plus quand seul un retour `void`
  diffère : l'outil balaie donc les sources du jeu à la recherche de valeurs utilisées depuis des
  fonctions définies `void` (`void_return`).
- `log.c` : une ligne va dans un tampon circulaire de 256 Kio et un thread propre au journal l'écrit sur la SD ; aucun autre
  thread n'attend la carte. Issue #3 (2026-12-27, v0.1.0 USA sur la console d'une autre personne) : après la dernière course d'un
  Grand Prix, le jeu s'est réinitialisé (`GP WAIT Timeout`, `OSResetSystem`), deux fois. Son journal montre les threads de rendu
  et de décodage mettant 160 à 474 ms pour passer d'une ligne à la suivante à ce moment-là (3 ms sinon), et six lignes de suite
  espacées d'environ 285 ms : chaque écriture, `fflush` sous un seul mutex, retenait le suivant, le décodeur compris, au-delà de
  la seconde que le jeu laisse au GPU. On ne sait pas pourquoi la carte était si lente à ce moment (aucune sauvegarde dans la
  fenêtre ; la console fait tourner sa mémoire à 2 933 MHz). Une écriture de 100 ms ou plus est désormais journalisée ; une ligne
  qui trouve le tampon plein est abandonnée et comptée ; un crash ou un abort attend que le tampon soit écrit
  (`tests/test_log.c`, sur le vrai `log.c` avec un tube que personne ne lit). Ryujinx 1.4.0 (2026-12-27) : démarrage, écran
  titre, course VS chargée, puis une fermeture forcée par un build jetable : 3 485 lignes bien formées jusqu'à `Shutdown
  complete`, aucune abandonnée, aucun thread resté (contrôle du tas à la sortie). Non exécuté sur console.
- `nx_watchdog.c` (lancé par `game_run.c` autour du `main` du jeu) : quand le log reste muet 5 s,
  il met en pause le thread du jeu, puis le thread de rendu (`svcSetThreadActivity`), logue pour
  chacun son PC, son LR, ses registres et sa chaîne de frames en offsets ELF
  (`svcGetThreadContext3`) et le relance, trois fois par blocage.
  Un jeu qui tourne en rond ne logue rien et Ryujinx ne montre aucun PC : résoudre les offsets avec
  `addr2line` sur `fzerogx_game.elf`. Fonctionne sur Ryujinx 1.1.1375 pour un thread qui attend ou
  fait des appels système ; pour un thread invité qui tourne en boucle (le blocage de la
  préparation de la course à `5c6638905`), Ryujinx ne revient jamais de la mise en pause, donc le
  watchdog logue d'abord `pausing the game thread` puis plus rien : cette ligne seule signifie une
  boucle, à localiser sur la console ou avec une build de trace.
  Le parcours des frames valide chaque enregistrement (aligné sur 16, au-dessus du précédent, à moins de 1 Mio du pointeur de pile,
  lisible selon `svcQueryMemory`, comme le fait le profileur CPU) : avec le thread du jeu arrêté par un débogueur, le parcours a lu
  `0xf9412c00f00018a0` comme pointeur de frame, le thread du watchdog a fauté, et le `svcBreak` du gestionnaire d'exception a
  terminé le processus (console, 2026-12-08 : première tentative avec le stub GDB d'Atmosphère, un point d'arrêt sur chaque
  enregistrement de tâche rendant le journal muet pendant 5 s).
  L'image manquante du film de l'histoire (M-131) était côté port : les plans contenaient l'image (le dump du jeu, puis la vue du moteur de rendu sur les mêmes
  octets et le modèle TEV de référence sur les mêmes texels concordaient) mais toute capture de l'image présentée était noire, avec seul l'état du film dessiné
  et avec le fondu caché, et la ligne de trace du film disait `z-0.000`. Le quad (`FIFO_Z` 0,0001) est juste devant le plan proche de la caméra 2D et la découpe
  en profondeur de deko3d l'a supprimé entier, alors que le GameCube écrête la profondeur d'un draw orthographique. `xf_main.glsl` écrête maintenant la profondeur des
  draws orthographiques (`xf_reg(0x26) != 0`, w vaut 1) à la plage du viewport, les draws en perspective gardent leur découpe ; confirmé sur la console (2026-12-08,
  `abbee18`) : l'intro de la mission 4 montre l'image (couleur moyenne de la moitié centrale 85 72 75 après le fondu d'entrée, bandes noires), avec ou sans culling. La mesure a
  coûté un plantage : une capture de 1,7 Mo écrite sur le thread de rendu l'a retenu plus d'une seconde et le timeout `GP WAIT` du jeu l'a envoyé dans son chemin de reset
  (M-146) ; une capture dans le thread de rendu reste donc à 320x180, et la ligne de log de chaque capture donne la couleur moyenne de sa moitié centrale et la part de
  pixels presque noirs.
  Le même parcours est maintenant partagé (`fzgx_frame_at`, `nx_abort.c`) par le gestionnaire d'exception CPU et par `diagAbortWithResult` : le
  parcours du gestionnaire suivait la chaîne du thread principal au-delà de sa fin, dans du bruit (`0xf9413c00f00018a8`), et prenait une seconde
  exception qui cachait la fin du rapport (console, 2026-12-08, le plantage de la mission 4 de l'histoire, M-147 : 24 lignes `frame` identiques, plus de registres).
- Débogage sur la console avec le stub GDB d'Atmosphère (2026-12-08, console du propriétaire sur le réseau local) :
  `system_settings.ini` doit contenir `enable_standalone_gdbstub = u8!0x1` (et `enable_htc = u8!0x0`) sous `[atmosphere]`,
  Atmosphère >= 1.2.4, un redémarrage. Depuis WSL : `gdb-multiarch`, `target extended-remote <ip>:22225`, `monitor wait application`,
  lancer le jeu depuis hbmenu, `attach 0xNN` quand gdb l'affiche (s'attacher à un jeu déjà lancé échoue avec `failed: 01`),
  `continue`. La base du NRO est la première ligne `r-x AliasCode` de `monitor get mappings` ; `symbol-file <elf du même build> -o <base>`
  nomme ensuite chaque frame. Des points d'arrêt Python dont `stop()` journalise et rend False tiennent quelques dizaines d'appels ;
  des centaines par seconde (`fn_1_435C`, `fn_1_3F8C` en course) rendent gdb sourd à SIGINT : journaliser les 16 premiers appels puis
  désactiver. Les gestionnaires de tâches du jeu se parcourent depuis `lbl_1_bss_DAC` (gestionnaire courant ; créneaux à +0x28,
  nœuds de 0x40 octets avec `func` à 0 et `next` à +0x10, masque de pause à +0x1C). Lire le gestionnaire *courant* n'est pas lire
  celui de la course : `fn_1_37AA8` en sélectionne trois par image (M-145).
- Un `OSPanic` du jeu logue la chaîne de frames (`fzgx_log_frame_chain`, `nx_abort.c`) après son
  message, en offsets ELF. La frame 0 est `on_panic`, puis viennent `OSPanic` et la fonction du SDK
  qui a paniqué ; l'appelant du jeu suit.
- Garde de la GOT (`game_run.c`) : une copie de la GOT est prise au démarrage du `main` du jeu, et
  chaque ligne que le jeu logue la compare d'abord. La première ligne après un écrasement logue les
  entrées modifiées (offsets ELF, ancienne et nouvelle valeur). Une lecture NULL à travers une
  globale montre ainsi où son entrée a été touchée. Le dump de registres de Ryujinx est pris au
  début du bloc JIT fautif, pas à l'instruction fautive : vérifier une hypothèse sur la GOT avec la
  garde avant d'y croire.
- Sur Ryujinx avec le disque USA (`f6a18f4dd`) :
  - `main` passe sa mise en place, garde une arène 64 bits (M-033 corrigée), exécute tout
    `GXInit` et la mise en place de l'affichage de `fn_80071D30` (M-036 et M-037 corrigées), et
    change de FIFO GX.
  - Il lit `fze.str` et lie `fze.sample.rel` (M-038 corrigée), dont le `_prolog` déchiffre
    `enemy_line/line__.bin` (M-039 corrigée). Le jeu lie le module 1, exécute son `_prolog`, puis
    charge et décode `./font/fnt_asc_24x24.bin` (M-040 et M-041 corrigées).
  - Il ouvre `bmp_e/bmp_com.tpl.lz` par numéro d'entrée (`DVDFastOpen` est tracé) et charge ses
    19 textures (M-044 corrigée).
  - Il charge `game/cardata.lz` et le mappe à 0x23800000 (M-045 corrigée), puis démarre le son
    (`fn_1_9FFD8`, `sound.c`). Il crée les quatre threads du son (priorités 8, 12, 14 et 24) et
    alloue dans le tas 0, que `fn_1_44B4` crée sur 0xDF4E0 octets. Les allocations font 0x28000
    octets, puis 0x100 dans `fn_80068BFC` (qu'elle libère ensuite), puis 0x974A0.
  - À `0c06854e3`, il mourait alors sur un accès NULL : `fn_800631EC` initialisait les 16 pistes
    du moteur de son, déclarées `SndTrack[16]` (0x580 octets sur AArch64) sur une définition
    `u8[1344]`. Les 0x40 derniers octets tombaient sur l'état du tas, que l'édition de liens du port
    place juste après la table : `OSCheckHeap: Failed HeapArray in 848`, puis une écriture à NULL
    (M-047, corrigée pour cette table dans `1bf8c8bf2`).
  - À `e40aa622b`, le tas est intact et le démarrage du son atteint la création ADXT
    (`fn_8004CD70` → `fn_8004B4E0`). Il meurt là sur une écriture à l'adresse 0 dans
    `fn_80057DB8` : la table de fonctions du stream joint garde des mots réservés de 32 bits, donc
    l'appel de `get_count` (offset 72) tombe sur `get_chunk`, une case plus loin, qui écrit par un
    quatrième argument absent (M-048, corrigée dans `bb961e5a9`). La chaîne de frames donne les
    appels ; le PC (`mutexUnlock`, `x0` = 0) est le début du bloc JIT fautif, pas l'instruction
    fautive.
  - À `cce01cffc`, le démarrage du son va jusqu'au bout. Le `_prolog` de main_rel appelle ensuite
    `fn_8007785C` (`fn_1_ECC` → `fn_1_A96FC` → `fn_1_451C`), qui alloue les tables de matrices de
    l'affichage par `fn_80071794`, une enveloppe `void` dont les appelants attendent une valeur.
    Son crochet ne reçoit pas de taille et renvoie 0, et le remplissage de la table écrit à
    l'adresse 0 (M-049, corrigée dans `7e43d7b89`).
  - À `ee372625b`, le `_prolog` passe la mise en place de l'affichage et charge le module du premier
    mode de jeu : `fn_1_A96FC` demande `fze.advertise.rel`, le mode 0, que le disque USA n'a pas.
    `DVDOpen` logue le fichier absent, l'`OSPanic` du jeu suit, et `on_panic` arrête le jeu et
    revient au launcher (sortie -2) avec la chaîne de frames. Le mode vaut 0 parce que
    `fn_1_ECC` lit sa propre copie de la demande de changement de mode, jamais écrite (M-050,
    corrigée dans `bcd0c2a9d`).
  - À `9c81825b4`, le jeu ouvre `fze.title.rel` et réduit le tampon du module avec `fn_80009CD4` de
    `heap.c`, qui parcourt les cellules du tas par offsets PowerPC avec des mots `u32`. Ryujinx
    s'arrête sur un accès à 0x326000, l'adresse d'arène 0x200326000 tronquée à 32 bits (M-051). Une
    adresse non mappée égale à la moitié basse d'un pointeur d'arène ou de tas signale ce genre de
    troncature.
  - À `71b216520` (M-051 corrigée dans `89f1afd68`), le redimensionnement s'exécute, et
    `make heapcheck-nro` signale le tas 1 corrompu juste après : `fn_1_A5AA0` a lu la taille de bss
    de l'en-tête REL en ordre natif (0x556 sur le disque, lu 0x56050000) et a demandé cette taille
    au redimensionnement. L'allocation suivante dans le tas 1 renvoie 0 et une écriture à travers
    elle faute à l'adresse 0 (M-052).
  - À `2a6b85d69`, le tas reste sain et le module titre se lie, mais avec sa propre image comme bss : le
    pointeur de fonction de la structure d'en-tête déplace fixSize à 0x50 sur AArch64 (M-052,
    rouverte). `OSLink` logue maintenant un bss situé dans l'image du module et ne l'efface pas. Le
    titre demande ensuite le sous-mode 158, et `fn_8_B7C` lit la table des sous-modes avec une
    entrée PowerPC de 16 octets : elle appelle une chaîne de nom, et Ryujinx s'arrête sur une
    instruction indéfinie (M-053).
  - À `233ecb4dc` (M-052 et M-053 corrigées), le module titre se lie avec son bss après sa partie fixe,
    son `_prolog` s'exécute, et le code de son sous-mode ouvre `bmp_e/bmp_logo.tpl.lz`.
    `make heapcheck-nro` signale le tas 1 corrompu avant l'allocation de la banque de textures : les
    réserves de nœuds de tâches que le `_prolog` a allouées avec leur taille PowerPC (0x173C, 0x2420
    nécessaires) ont débordé sur la cellule suivante (M-054).
  - À `c0ed0790e` (M-054 corrigée), la vérification du tas reste muette, la banque de textures du logo se
    charge, et le titre ouvre la banque d'effets sonores `/snd/normal_se/PACK0.bin`. Sa copie dans
    une case de banque faute à 0x2FE000 : la base des cases est le tampon de travail du moteur de
    son tronqué à 32 bits, parce que `fn_80068BFC` le reçoit en `u32` par un appel sans prototype
    (M-055).
  - À `1108ee231` (M-055 corrigée), la banque d'effets sonores est copiée, et l'exécuteur de tâches du
    titre `fn_8_AA8` sélectionne une réserve de tâches qui vaut 0 : le `_prolog` l'a rangée par une
    vue de `lbl_8_bss_0` qui couvre plusieurs objets retail (M-056). `fn_1_407C` faute ensuite en
    lisant le gestionnaire de la réserve. Ryujinx donne l'adresse fautive arrondie à sa page
    (0x2FED00 est sortie en 0x2FE000, une lecture à `NULL + 0x1C` en 0) : la comparer avec les
    registres avant de s'y fier.
  - À `6cff9afe3` (M-056 corrigée), le titre exécute ses tâches et dessine des images, puis charge
    `bmp_e/bmp_adv.tpl.lz` par le chargeur de fichiers de main_rel dans un tampon de travail dont
    l'adresse a été tronquée à 32 bits au démarrage (M-057). La couche DVD refuse la lecture et le
    jeu s'arrête sur son propre `OSPanic("load.c", 0x150, "cannot read file")`, de retour au
    launcher.
  - À `1306f8689` (M-057 corrigée), le titre charge ses banques et dessine 300 images, puis
    `fn_1_F7A20` remplit ses tables de temps par `fn_1_F2740`, qui indexe une table avec
    `(a - 1) * 6 + b` en `u32` pour `a == 0` : la lecture tombe 16 Gio après la table
    (0x40897C000 ; M-058). Le dump des registres trahit l'index : la base de la table plus
    `4 * 0xFFFFFFFA`.
  - À `7b0ea8dd5` (M-058 corrigée), l'écran titre tourne à 60 images par seconde, 173 draws par image,
    pendant environ 40 s. Le jeu charge ensuite `bmp_e/bmp_selac.tpl.lz` et `init/sel.gma`, et le
    chargeur de modèles de la bibliothèque AV, `fn_80078DA8`, relocalise le `.gma` à partir de son
    en-tête lu en ordre natif : il faute à 0xE05E14E0 (M-059). Les lignes « log silent » du
    watchdog entre deux lignes `gx_dk: frame` (une toutes les 300 images) ne sont pas un blocage
    quand la ligne d'image suivante arrive.
  - À `b57f8d4d6` (M-059 corrigée), `init/sel.gma` se charge, et la saisie de nom du titre,
    `fn_8_EFA4`, lit ses entrées de menu aux offsets PowerPC : `strncpy` reçoit une source de
    0x0878D25800000000 (M-060). Dans le mode mémoire par défaut de Ryujinx (`HostMappedUnsafe`), un
    tel accès sauvage tue l'émulateur lui-même, sans rien dans le log de l'invité ; le journal
    Application de Windows montre alors une `AccessViolationException` dans
    `ARMeilleure.Translation.Translator.Execute`. Un essai avec `memory_manager_mode` à `HostMapped`
    dans `Config.json` (sauvegardé puis restauré, md5 vérifié) donne à la place la faute de
    l'invité avec sa pile et ses registres.
  - Avant le correctif du probe ci-dessous, certains essais dessinaient trois images puis plus
    rien : le jeu sonde la carte mémoire à chaque image tant qu'elle n'est pas montée, et chaque
    sondage chargeait toute l'image de 2 Mio depuis la SD (un échantillon du watchdog dans un tel
    essai était dans ce chargement ; 3 essais sur 5 bloqués avant le correctif, aucun des 2 essais
    complets après lui).
    Une build tracée a aussi sauté une fois
    à 0xFF par le hook de dessin `lbl_801A6CAC` de `lg_view.c`, que rien dans la source n'écrit avec
    cette valeur : une écriture égarée que seule la disposition de cette build plaçait là, pas
    poursuivie.
  - À `c5c21abf9` (M-060 corrigée), la saisie de nom dépasse ses entrées de menu et appelle
    `fn_1_133E04` de l'écran de sélection, qui déréférence comme un pointeur le handle MMU 32 bits
    d'un modèle (0x805D14E0, le premier modèle de `init/sel.gma`) (M-061). Le dump des registres
    de Ryujinx commence à `fn_1_56000`, une fonction de trois écritures que l'appelant venait
    d'appeler : le bloc JIT a continué après son retour, et la lecture fautive était celle de
    l'appelant, après l'adresse de retour.
  - À `60c6e5b85` (M-061 corrigée), la mise en place de l'écran de sélection dépasse le modèle, et
    `fn_8_DD64` de la saisie de nom copie un texte NULL avec `strcpy` : elle lit la table des
    options par une vue locale de la mauvaise taille (M-062).
  - À `1bb31d8da` (M-062 corrigée), le jeu continuait sans rien dessiner après le chargement des fichiers
    du menu : le décodeur du port n'avait pas de carte d'adresses (voir le chemin de rendu). Avec
    elle, et avec le FIFO décodé depuis une copie, le logo AV, le titre et le menu se dessinent
    (image 600 : 268 draws, 113 textures). Le filtre des mots interdits de la saisie de nom,
    `fn_1_14CEB8`, lit ensuite des pointeurs de mots NULL dans deux copies à zéro de ses tables
    (M-063).
  - À `3cf2aebad` (M-063 corrigée), la saisie de nom tourne et dessine jusqu'à l'image 900 (273 à 319
    draws par image) ; à sa fermeture, `fn_8_FF9C` lit ses handles de tâche aux offsets PowerPC et
    libère la tâche 0x70000 (M-064).
  - À `da0b4b0af` (M-064 corrigée), le jeu passe à la carte mémoire, dont l'exécuteur de tâches
    `fn_1_B4AC0` appelle un handler d'état lu au pas de 4 octets dans une table de pointeurs de
    8 octets (M-065).
  - À `a7f9ff445` (M-065 corrigée), l'exécuteur de tâches de la carte mémoire lit
    `./memcard/sys_e.bin` ; à 28,7 s, le contrôle du tas trouve le tas 1 corrompu : `game.c` a
    alloué sa réserve de tâches de 20 nœuds à sa taille PowerPC (0x80C octets, 0xE68 sur AArch64)
    et `fn_1_3CF0` a écrit au-delà, dans la cellule suivante (M-066). Le jeu fait une faute à
    l'adresse 0 une seconde plus tard.
  - À `bf3ac65fb` (M-066 corrigée), le tas reste sain. Après le titre (image 300 à 24 s), le jeu
    recharge `/snd/normal_se/PACK0.bin` et prépare les machines de course ; la remise à zéro
    `fn_1_22F90` lit les pointeurs du corps aux offsets PowerPC et fait un `memset` sur
    0x00b0778000000000 (M-067). En mode `HostMappedUnsafe`, cela tue Ryujinx lui-même
    (AccessViolationException dans le journal d'événements de Windows) ; `HostMapped` donne la
    faute guest.
  - À `4fa80e16e` (M-067 corrigée), la remise à zéro atteint les enregistrements de requête de piste
    des machines et efface 0xC8 octets de blocs de 0xC0 : à 18,3 s, le contrôle du tas trouve le
    tas 3 corrompu (le `prev` d'une cellule vaut 0, l'`alloc(0xC0)` en dessous finit à son
    en-tête), et le jeu fait une faute à l'adresse 0 dans `fn_1_C487C` une seconde plus tard
    (M-068).
  - À `f04f46a66` (M-068 corrigée), le tas reste sain pendant la préparation des machines ; la mise en
    place CPU `fn_1_C489C` lit le pointeur du bloc CPU à l'offset PowerPC 0x484, obtient 0 et
    fait une faute à l'adresse 0 à 14,3 s (M-069).
  - À `0c150c85a` (M-069 corrigée), la préparation des machines va au bout ; le chargeur de course
    ouvre le fichier 3907 du disque comme archive ARC, et `ARCInitHandle` (`dol/arc.c`) compare la
    magic big-endian en ordre natif et s'arrête sur `OSPanic ... bad archive format` à 15,6 s ;
    le launcher journalise la panique et quitte le jeu proprement (M-070).
  - À `ae4996421` (M-070 corrigée), la même panique reste : le fichier 3907 est
    `vehicle/rgaze_e.arc.lz`, et une build de trace (`make trace-nro TRACE_FUNCS=...`) montre que
    le chargeur le lit brut, parce que son test de suffixe lit `d + 0x58` depuis un objet de
    4 octets (M-071). Le LZSS de la décomp, appliqué au même fichier sur le PC, donne la magic
    ARC : les données et le décodeur sont sains.
  - À `77554535f` (M-071 corrigée), la préparation de la course charge ses archives (une quarantaine de
    `DVDFastOpen` de 18,2 à 21,7 s, les `.arc.lz` décompressées), puis l'initialisation de l'objet
    burner `fn_1_9885C` lit son pointeur propriétaire en `u32` à l'offset PowerPC 0x48 et fait une
    faute à 0x7C à 22,1 s (M-072).
  - À `fc5340282` (M-072 corrigée), les objets burner s'initialisent ; la préparation de la course
    charge ses modèles (les avertissements `ARCOpen` du jeu lui-même pour `gazelle_100.tpl` et
    `.gma` sous `/chara/` sont suivis de lectures sur le disque) et met en place 30 cartes d'ombre
    dans un bloc prévu pour des enregistrements de 0x4C octets alors que `ShadowMap` en fait
    0x60 : le contrôle du tas nomme le bloc `car.c:1996` (M-074), et le jeu fait une faute à
    0x3E3B6000 à 17,7 s.
  - À `232f2dc3d` (M-074 corrigée), le tas reste sain pendant toute la préparation de la course, et la
    faute à 0x3E3B6000 reste (14,9 s) : `fn_1_A8270` passe le champ `unk_104` de l'objet modèle du
    pilote à `fn_80071268`, et ce champ contient 0x3E3B60AF, un flottant que `fn_1_A7B5C` a rangé
    par une autre vue du même objet (M-075).
  - À `5c6638905` (M-075 corrigée), la préparation de la course se bloque au lieu de faire une faute,
    avec la build heapcheck comme avec la build de jeu normale : après l'image 300 et le
    chargement des modèles de pilote (`gazelle_100.tpl` et `.gma` depuis le disque), plus aucune
    image n'est présentée et plus rien n'est journalisé, tandis qu'un thread invité occupe un cœur
    de l'hôte. Une build de trace le situe après le sixième appel à `fn_80071268` depuis
    `fn_1_A8270`, qui ne revient jamais à un appel tracé ; `fn_80071268` elle-même est bornée par
    un nombre que `fn_80078DA8` lit en big-endian. La mise en pause du thread qui boucle par le
    watchdog ne revient jamais sur Ryujinx (voir le watchdog plus haut), et une build de trace plus
    fine a fait une faute plus tôt à 0xFF, le saut dépendant de la disposition déjà vu une fois.
    Cause pas encore trouvée.
  - À `77db8c473`, `fn_1_A8270` lit les drapeaux de l'enregistrement `.gma` en big-endian
    (`771e5a9d3`) ; le blocage reste au même endroit (14,5 s). Le parcours du modèle de
    `fn_80077F8C` lit ses compteurs en big-endian et est borné lui aussi.
  - À `d1e0b7ac4`, le blocage a disparu : `fn_1_3EF14` copiait l'objet de tâche du jeu avec sa taille
    LP64 dans des tampons de pile de 0x14B8 octets, dont celui de `fn_1_8DBB0` sur le chemin de la
    préparation de la course (`a6026944d`). Le jeu fait ensuite une faute à l'adresse 0 à 21,0 s :
    `fn_1_7ACDC` formate le nom du fichier de carte de la piste depuis une copie de pool coupée
    avant son terminateur, le chargement renvoie NULL et `fn_80077BD4` le lit (M-076).
  - À `b4f661d35` (M-076 corrigée), la carte de la piste se charge ; le chargeur de mouvements
    `fn_1_9D420` indexe ensuite deux tables de cinq pointeurs allouées sur 0x14 octets et fait une
    faute à 0xA00000000 (M-077). En mode `HostMappedUnsafe`, cela tue Ryujinx lui-même ;
    `HostMapped` donne la faute guest. Le bloc JIT de la faute commence dans le `LCQueueWait` du
    port, un `return 0` : le PC du dump est un appelé déjà revenu, comme l'indique la mise en
    garde plus haut.
  - À `b4b194c0b` (M-077 corrigée), les tables de mouvements sont allouées sur 0x28 octets, et le jeu
    fait une faute pendant que `fn_1_4630` efface la seconde : une fois le locked cache activé,
    `fn_800793D4` écrit dans le tampon dont `fn_800791A4` a tronqué l'adresse à 32 bits (M-078).
    L'adresse de la faute bouge avec la disposition (0 et 0x6C5192000). Le contrôle du tas
    journalise maintenant toute allocation du jeu qui renvoie NULL (`fn_1_4630` efface le bloc
    même dans ce cas) ; il n'en a journalisé aucune ici.
  - À `a259a586d` (M-078 corrigée), la faute reste à l'adresse 0 au même endroit, ce qui corrige la
    lecture précédente : les registres des dumps montraient déjà l'effacement de 0x28 octets fait,
    et le bloc JIT, commencé dans `LCQueueWait`, a continué à travers les retours jusque dans
    `fn_1_9D420`, dont la boucle de mouvements appelle `strlen` sur un nom lu dans une copie de
    disposition remplie de zéros (M-079). La troncature de M-078 était réelle, mais ce n'était pas
    cette faute.
  - À `c5ec3810f` (M-079 corrigée), les noms de mouvements sont bons et la faute à 0 reste :
    `fn_1_9D420` parcourt les enregistrements `ColiSub54` de la piste (0x58 octets) par des vues
    locales de 0x50 octets, donc la chaîne du nom de modèle lit NULL (M-080). Le décodeur ADX lit
    maintenant son flux en big-endian ; le run n'atteint pas encore la lecture audio, donc il
    n'est pas jugé.
  - À `9821e4f78` (M-080 corrigée), le chargeur de mouvements passe, et `fn_1_9AABC` fait une
    faute à 0 sur le NULL que renvoie `fn_1_D3A4C` : elle demande au disque `s0x8895780t.`. Ses
    copies de pool gardent les octets retail en mots `u32` lus par une vue `char`, si bien que
    chaque groupe de quatre octets sort inversé sur AArch64, et son second format n'a pas de
    terminateur (M-081). `DVDConvertPathToEntrynum` logge maintenant ses 16 premiers échecs avec le
    répertoire courant, puisque le chargeur du jeu n'en signale aucun.
  - À `a54c17c07` (M-081 corrigée), `fn_1_9AABC` charge le `.tpl.lz` et le `.gma.lz` du décor, puis
    fait une faute dans `strlen` à l'intérieur de `fn_1_9CF78` sur `0x8098637f80986720`, deux
    handles 32 bits lus comme un seul pointeur : le filtre parcourt les entrées de 8 octets du
    modèle comme des enregistrements de 16 octets (M-082). Le mode `HostMappedUnsafe` ne montre
    que la mort de Ryujinx ; `HostMapped` donne la faute côté jeu.
  - À `0c60fd91a` (M-082 corrigée), le filtre reconnaît les noms du modèle du décor et appelle le
    callback du décor `fn_1_DCB9C`, qui écrit à 0x1584 par un `lbl_1_data_2A7E0.unk_3C` NULL :
    `fn_1_9AABC` a rangé le bloc de travail du décor dans sa propre copie de cet objet (M-083).
    Les avertissements `ARCOpen()` sur `gazelle_100.tpl`/`.gma` sous `/chara/` ne sont pas encore
    creusés.
  - À `269e77d6b` (M-083 corrigée), le filtre reconnaît les 39 noms du modèle du décor de feu et le
    callback du décor écrit dans le bloc de travail ; le parcours lit ensuite sa liste de groupes
    au-delà d'un terminateur de 4 octets, `0x6D6F746900000000`, que Ryujinx rapporte comme
    0x900000000 (M-084).
  - À `f74079116` (M-084 corrigée), `fn_1_9AABC` revient et le jeu ouvre une quinzaine de fichiers de
    plus ; puis `fn_1_9A1E8` → `fn_1_DAD6C` → `fn_1_9A508` → `fn_1_9D0EC` fait une faute à 0 sur
    une table de règles NULL : l'indice de décor vient d'une copie statique de `lbl_1_data_2A7E0`
    que rien n'écrit (M-085).
  - À `85c52caa3` (M-085 corrigée), plus de faute : le jeu s'arrête de lui-même sur `ERROR in coli.c
    (0) m_search: 00000000` et un `OSPanic` de `fn_1_207DC`, appelée par le constructeur de lignes
    des CPU `fn_1_C3A0C`, qui lit les sondes de collision à leur offset PowerPC (M-086). Le
    launcher reçoit le code de sortie -2 et reprend la main.
  - À `fdcf4abf5` (M-086 corrigée, et balayage des formes M-081 à M-085 dans la décomp), ni faute ni
    panique : le thread du jeu boucle dans `fn_1_C3A0C`, qui appelle `fn_1_214C4` pour chaque
    enregistrement de la table de zones des CPU de la piste, toujours dans l'ordre des octets du
    disque : son terminateur -1.0 n'arrive jamais (M-087). L'écran reste sur sa dernière image et
    l'émulateur répond encore. Ici, la pause du watchdog a fonctionné sur Ryujinx : trois dumps à
    l'entrée de `fn_1_214C4`.
  - À `7804d27d0` (M-087 corrigée), le constructeur de lignes se termine, et la suite change d'un run à
    l'autre : une faute à 0xF00000000 dans `fn_1_C40A0`, ou le tas 2 trouvé corrompu à la
    prochaine allocation du chargeur de mouvements. Les deux viennent de `fn_1_C40A0`, qui parcourt
    les machines par une vue de 0x628 octets du `CarBody` de 0x640 et écrit à travers les
    pointeurs `ai` qu'il lit de travers (M-088).
  - À `32f4b7e82` (M-088 corrigée, deuxième passe des couleurs), le thread du jeu ne fait plus de faute
    et heapcheck ne signale rien ; environ 2 s après la frame 300, le thread serveur ADX fait une
    faute à 0 dans `fn_800546A0` sur un handle CVFS `0x0003D80000000000` (M-089), la première fois
    qu'un flux audio tourne. Le fondu de sortie AV est toujours rouge dans les captures (M-090).
  - À `f6a18f4dd` (M-089 et M-090 corrigées), le fondu de sortie AV s'assombrit vers le noir dans les
    captures, et le thread serveur ADX ouvre le fichier de son flux : `cvFsOpen` appelle
    l'emplacement 24 de la vtable du périphérique à +0xC0, au-delà de la vtable de 0xA8 octets
    terminée par des `u32`, et saute à une adresse aberrante (M-091).
  - À `837667198` (M-091 corrigée), le serveur ADX ouvre `adv_gc.adx` et le démarrage atteint la
    mise en place de la course de la démo d'attraction, vers 24 s. Deux issues y alternent :
    - `fn_1_2E268` fait une faute à 0xF00000000. Elle lit les pointeurs de pilote de
      `lbl_1_bss_3C30.unk_2C`, et seuls les deux premiers sont des pointeurs : une écriture en
      bloc de flottants de 4 octets remplit les emplacements 2 à 29 (M-092).
    - Le tas 2 s'épuise (`mdlload.c:122`, `som.c:579`), et l'appelant utilise le bloc NULL.

    Pour situer cette écriture sans débogueur, trois sondes ont été essayées sur la build heapcheck.
    Seule la troisième a donné une réponse.
    - Un `--wrap` de `fn_80008BA8` et `fn_800793D4` (la copie et le remplissage du jeu) pour
      journaliser les écritures dans la plage : le jeu a alors fauté tôt au démarrage, sur un
      appel par un pointeur de fonction 0xFF, même avec des wrappers qui rendent le `x0` de
      l'appel réel. Ces deux fonctions ne s'enveloppent pas telles quelles.
    - La page passée en lecture seule par `svcSetMemoryPermission` : l'appel renvoie 0 sur
      Ryujinx (HostMapped), mais les écritures du jeu passent quand même, donc une surveillance
      de page n'y fonctionne pas.
    - Un thread qui journalise tout changement des mots surveillés, avec des sondes `--wrap` sur
      les appels de la mise en place : il a donné la fenêtre, entre le second `fn_1_D2FB0` et le
      premier `fn_1_9A578`.
  - À `9605b0b26` (M-092 corrigée dans `bb9bc9725` : pas une écriture en bloc, mais `game.c`
    `fn_1_3181C` qui lisait le tableau de `CarBody` par un `Racer` de 0x628 octets), la course de la
    démo d'attraction tourne. Trois runs, deux issues :
    - Deux fois, l'étape de suspension des roues fait une faute à `0xB19000` dans `fn_1_17098` : la
      vue de `coli_b.c` lit `CarBody.unk_498` comme un `u32` à son décalage PowerPC et passe la
      moitié basse comme pointeur (M-093).
    - Une fois, la mise en place du décor fait une faute à `0x80AB8000` dans `GXInitTexObjLOD`,
      appelée avec un handle MMU que `fn_1_FB87C` n'a pas traduit (M-094).

    Le tas 2 ne s'est pas épuisé sur ces runs. La « même fenêtre de 50 µs » de la sonde était la
    boucle au mauvais pas, qui range tous les emplacements d'un coup.
  - À `1d35b8665` (M-093 et M-094 corrigées), un run avec captures toutes les 15 frames : la dernière
    frame présentée est la 360, le message de la carte mémoire. La boucle de course tourne ensuite,
    et avant sa première frame `fn_1_864E8` fait une faute à `0x7EF654000`, appelée depuis la caméra
    du décor `fn_1_9C724` avec l'indice de la cible de la caméra (M-095). Les registres du dump
    n'expliquent pas l'adresse : la cause reste ouverte.
  - À `662269b34` (la passe de vues et d'ordre des octets de la décomp), `fn_1_864E8` ne fait plus de
    faute ; la tâche de course fait une faute à 0 dans `fn_1_17098` sur un curseur `TrackQuery`
    atteint par `coli_b.c`. À `142df4454` (M-095 corrigée dans `d9b23c85f` : la vue au pas de 0x620 du
    tableau des machines dans les autres unités), cette faute disparaît aussi, et l'étape du décor
    fait une faute à `0x900000` dans `cloth.c` `fn_1_1030D4` : les pointeurs des projecteurs du décor
    étaient rangés en mots de 4 octets par `bg_san.c` `fn_1_D8FC4` (M-096). Les captures s'arrêtent
    toujours à la frame 360 : la course n'a pas encore présenté de frame.
  - À `e3fab6214` (M-096 corrigée), l'étape du décor dépasse les projecteurs, et la passe d'affichage
    de la frame fait une faute dans `ord_tbl.c` `fn_1_545B8` sur un `next` aberrant : le décor
    `bg_san` alloue ses nœuds de table d'ordre de 24 octets avec les 12 octets de PowerPC (M-097). Les
    captures s'arrêtent toujours à la frame 360.
  - À `ee114bb51` (M-097 corrigée), la passe d'affichage est saine. La faute vue d'abord à
    `662269b34` revient : la requête de collision des roues de la tâche de course fait une faute à 0
    dans `coli.c` `fn_1_17098` (M-098). Une sonde `--wrap` sur `fn_1_15578` a montré que ses
    arguments `TrackQuery` sont sains. Le dump de Ryujinx donne les registres à l'entrée de la
    fonction, donc l'instruction fautive, dans cette fonction de 1 832 octets, reste inconnue. Les
    captures s'arrêtent toujours à la frame 360.
  - À `ee114bb51`, le point de faute changeait d'un run à l'autre, même sur la build normale : trois
    runs ont donné `bg_san.c` `fn_1_D8F4C`, `som.c` `fn_1_1361C` et `memmove`. Les fautes étaient donc
    des symptômes, et le travail est passé à la recherche de la corruption elle-même. Deux outils
    n'ont pas aidé sur Ryujinx :
    - le gestionnaire d'exception du jeu (`nx_abort.c`) : Ryujinx ne lui transmet jamais l'exception ;
    - la recompilation d'une unité avec `-fsanitize=null` et un gestionnaire minimal : toute
      réédition de liens déplace les objets, et le démarrage échoue alors d'abord ailleurs.

    Ce qui a marché, c'est un thread de surveillance dans la build heapcheck. À `f53c4ff39`, il a vu
    `OrdTblWork.currPtr` et `initPtr` devenir `0x270DC0` à 8,8 s : `_prolog.c` lit par une vue
    `u32` le pointeur d'arène de 8 octets que `fn_1_668` a rangé (M-099). Le bloc de travail partagé
    est lui-même à `LC + 0x1C00`, à l'écart du tampon d'`avdisp` dans le cache verrouillé, à
    `LC + 0x2800`. L'autre faute de cette ronde, `0x900000` dans `cloth.c` `fn_1_1030D4`, est la
    forme de M-096 dans le hook de projecteurs d'un autre décor, `bg_for.c` `fn_1_DCBF4` (M-100) :
    chaque ligne de la table des hooks de `background.c` a le sien.
  - À `38c84bf68` (M-099 et M-100 corrigées), les tampons de la table d'ordre sont sains, et un
    thread de surveillance sur les premières têtes de la table montre un enregistrement de 16 octets
    écrit sur `entries[0].drawFunc` à chaque frame (2.0f, un compte à rebours, deux mots). Le parcours
    d'affichage l'appelle ensuite (M-101). La sonde a aussi noté la tâche courante du gestionnaire de
    `fn_1_407C` : aucune ne tourne au moment de l'écriture, donc l'écrivain est dans la boucle de
    frame ou la passe d'affichage. Les captures s'arrêtent toujours à la frame 360.
  - À `6ebe4d985` (coupe de la table d'ordre corrigée), M-101 disparaît, et trois runs font une faute
    à trois endroits (M-102). L'une est un retour vers une adresse aberrante sans chaîne de trames :
    le premier signe d'un écrasement de pile sur ce port. Pour nommer la trame, tous les objets du jeu
    ont été recompilés avec `-fstack-protector-all` dans une archive à part, liée avec un
    `__stack_chk_fail` qui journalise son adresse de retour et la chaîne de trames. Contrairement à
    UBSan, l'option ajoute du code et un seul global (`__stack_chk_guard`), mais aucune donnée par
    unité : le run a donc atteint le même point. Son rapport a désigné `live_camera.c` `fn_1_EE44`
    (M-103). Cette build sert seulement au diagnostic et ne fait pas partie du Makefile.
  - À `b2cb0efe9` (M-102 et M-103 corrigées), la faute est la même sur les trois runs, pour la
    première fois depuis `0d0e730a2` : un handle MMU gardé comme adresse dans
    `lbl_1_data_2A7E0.unk_7C` (M-104). Les captures s'arrêtent toujours à la frame 360.
  - À `ae1ef0fb0` (M-104 corrigée), M-101 fait une faute sur deux runs sur trois et M-105 (`memmove` à
    0 depuis `ARStartDMA`, pour `som.c`) sur le troisième. La faute à `0x00E57000` d'abord imputée à
    `burner.c` `fn_1_98F28` était dans le chargement suivant du parcours, au retour de ce callback
    (`fn_1_545B8` : `ldr x19, [x19]` puis `ldr x1, [x19, #8]`) : le `LR` et `FP`=`SP` du dump sont ceux
    de l'appelant, après l'épilogue. Une sonde du parcours (un `--wrap` de `fn_1_545B8` qui vérifie
    chaque lien avant de le suivre) a trouvé l'enregistrement de M-101 sur `entries[0].drawFunc` et
    `entries[1].next` avant la passe d'affichage. Envelopper aussi les appels de la boucle de frame a
    fait planter le boot à `0xFF` dans `fn_8006CDA8`, la faute dépendante de la disposition déjà vue
    avec d'autres éditions de liens. Cette faute est M-106 : un thread de surveillance lancé par un
    constructeur lit la variable du hook par son offset ELF (`_start` + offset), si bien que la sonde
    ne tire aucun membre d'archive et que la disposition des données reste celle qui plante (un
    `extern` de la variable dans la sonde l'a déplacée de 5,6 Mo et la faute a disparu). Quand les
    octets surveillés changent, il met le thread principal en pause (`svcSetThreadActivity`), lit ses
    registres et sa chaîne de frames (`svcGetThreadContext3`) puis le relance ; sur Ryujinx une pause
    coûte environ 20 ms, donc l'échantillon encadre l'écrivain entre deux appels plutôt que de
    nommer l'instruction.
  - À `2b2c2ac3f` (ronde r120) et `4feb4aad7` (M-106 corrigée), les six runs font une faute dans le
    parcours de la table d'ordre `fn_1_545B8` sur l'enregistrement de M-101 (`0x56440000000`, ou
    `0xE57000`/`0xE75000`/`0xEA6000` depuis `entries[1].next`) ; les captures s'arrêtent toujours à
    la frame 360.
  - Trouver un écrivain : le port fait tourner un thread de jeu à la fois (le tour d'`os_thread.c`,
    `g_running`), et le seul code de jeu hors de ce tour est le callback AX (`ax.c`, entre `enter`
    et `leave`). Une sonde qui lit le détenteur du tour et un drapeau AX à l'instant où les octets
    surveillés changent nomme le thread écrivain ; mettre les threads en pause pour lire leurs piles
    (`svcSetThreadActivity` + `svcGetThreadContext3`) arrive 20 à 45 ms trop tard sur Ryujinx. Sur le
    thread principal, un contrôle des octets surveillés dans les wrappers de tas et de
    `FZGX_MMU_ADDR` du heapcheck, que la plupart du code du jeu appelle, encadre l'écriture entre
    deux de ces appels et y logge la chaîne de frames. C'est ainsi qu'a été trouvé l'écrivain de
    M-101 (un handle de fichier de 100 octets qui reçoit un `LoadFile` de 0x80 octets).
  - À `809795972` (M-101 corrigée), la tâche de course tourne pour la première fois : deux runs sur
    trois font une faute dans `coli.c` `fn_1_17098` (M-098), le troisième à 0 dans `fn_80077BD4` sur
    le modèle du décor que le tas 2 n'a pas pu charger (M-105). Les captures s'arrêtent toujours à
    la frame 360.
  - L'instruction de M-098 a été trouvée en recompilant `coli.c` seul avec des hooks ASan « outline »
    (`-fsanitize=kernel-address -fasan-shadow-offset=… --param asan-instrumentation-with-call-threshold=0
    --param asan-globals=0 --param asan-stack=0`) et des hooks qui loggent l'adresse de chaque accès
    avec l'appelant : chaque lecture et écriture appelle un hook, et aucune redzone ne déplace de
    données. `-fsanitize=null` n'y voyait rien, car le pointeur n'était pas NULL mais avait ses
    moitiés échangées, une adresse que Ryujinx coupe à 36 bits et signale en page 0. À `8c17437c0`
    (M-098 et M-105 corrigées), les trois runs font une faute à trois nouveaux endroits (M-107).
  - À `1083daa2f` (M-107 #2 et #3 corrigées), les runs font une faute dans la file de chargement
    (M-107 #1), une vue d'effet et `car.c` (M-108) ; la corruption du tas 2 revient au même numéro
    de contrôle qu'à `4feb4aad7`.
  - À `3124ae2e0` (M-108 corrigée), un run sur quatre tourne 197 s sans faute, jusqu'à la frame
    10 200 (écran titre sur une scène 3D noire, 68 draws et 105 textures par frame ; captures avec
    un fichier `capture_frames` sur la SD, voir `game_run.c`). Un autre cesse de présenter à la
    frame 600 : le thread de jeu attend dans `fzgx_fq_acquire` (`gx_frame.c`), depuis `on_copy` ←
    `fzgx_gp_run` ← `fzgx_gx_game_flush`, une frame libre dans la file de frames du port, et le
    watchdog le signale après 5 s de silence. Ce blocage est celui du port, pas de la décomp. Une sonde de surveillance sur la première
    tête de la table d'ordre a vu l'enregistrement de M-101 arriver alors que
    `lbl_1_data_2A7E0.unk_68` et `unk_6C` valaient 0 : la table n'était donc pas coupée à ce moment.
    Les captures s'arrêtent toujours à la frame 360.
  - À `7f25e6747` (en-têtes GCMF lus en big-endian, M-109 corrigée), la scène 3D derrière l'écran titre
    s'affiche : les captures jusqu'à la frame 3 900 montrent le logo sur la piste, puis une machine
    (jusqu'à 128 draws et 235 textures par frame). Deux runs sur trois atteignent 150 s sans faute ;
    pendant les silences du log, les échantillons du watchdog montrent le thread de jeu dans
    `VIWaitForRetrace` et dans le décodage GX du port (`fzgx_gp_run`), et les frames continuent. Le
    troisième run fait une faute dans la tâche d'affichage du burner sur un pointeur de pool NULL
    (M-110). La garde de M-107 #1 se déclenche une fois dans chaque run.
  - Les deux pointeurs ont été trouvés en les surveillant, puis avec un build dont les objets du jeu
    appellent un hook à chaque store (`-fsanitize=kernel-address` outline, lectures coupées,
    `memset`/`memcpy`/`memmove` enveloppés) : un fil de scrutation et des contrôles dans les chemins
    DVD, ARQ, ARAM, tas, REL et AX du port ne font qu'encadrer le moment où un mot change ; le hook de
    store nomme l'instruction. Le hook ne doit pas atteindre une globale par la GOT : le crt0 de libnx
    appelle `memset` avant de la relocaliser (déclarer la variable hidden). L'écrivain était le store
    hors bornes des niveaux sonores d'`effect_car.c` (M-110).
  - À `d47b60687` (M-110 corrigée), la scène 3D de l'écran titre dessine des frames plus grandes que ce que tenait un
    emplacement de `gx_dk.c` : `VTX_SIZE` (8 Mio, environ 77 600 vertices de 108 octets) et `UBO_SIZE`
    (4 Mio, environ 1 090 états à 3 840 octets) contre jusqu'à 210 333 vertices, 2 995 états et 60
    copies ; 232 à 996 frames par run sont sautées (« frame N too large »). Cette limite est celle du
    port : il faut environ 23 Mio et 12 Mio par emplacement. Ils font maintenant 32 Mio (`VTX_SIZE`),
    16 Mio (`UBO_SIZE`) et 4 Mio de commandes (`CMD_SIZE`, pour qu'une frame de milliers de draws ne
    manque pas de place : deko3d release abandonne alors), environ 120 Mio de `data_mem` et `cmd_mem`
    pour les deux emplacements ; aucune frame n'est plus sautée depuis.
  - Le hook de store ne voit que les stores à travers un pointeur : GCC n'instrumente pas un store
    direct à une globale à un offset constant dans les bornes (`lbl_X = v`, `lbl_X.champ = v`), même
    avec `asan-instrumentation-with-call-threshold=0`. Un tel écrivain demande plutôt le fil de
    surveillance et les contrôles côté port. Pour une faute à une adresse basse, instrumenter aussi les
    lectures et logguer chaque accès sous 0x10000 avec son adresse de retour : le PC de Ryujinx est le
    début d'une unité traduite, qui peut être un appelé (`floor`, un hook) loin de la lecture fautive
    (M-112).
  - À `6c391e907` (M-113 corrigée), trois runs se terminent sans faute. Dans deux, à partir de la frame
    374, `gx_dk.c` sautait toutes les frames de la scène d'éclairs de l'écran titre (976 et 986 par
    run, jusqu'à 212 161 vertices, 3 018 états et 60 copies ; écrit d'abord ici comme la course, ce que
    les captures ont démenti). Le troisième run reste dans la boucle de démo jusqu'à la frame 2 700 ;
    ses silences de log sont l'attente de la file de frames du port (`condvarWaitTimeout`) et le
    décodage GX, pas un blocage. Avec les tampons agrandis, la scène est dessinée (859 draws, 128 395
    vertices à la frame 600) et la faute suivante est M-114.
  - À `f1c1cb694` (M-114 corrigée), aucun run ne fait de faute en 150 s, mais la scène d'éclairs du titre
    tourne à environ 1,4 frame par seconde sur Ryujinx : les frames 374 à 600 prennent quelque 156 s
    et la ligne de frame périodique suivante (900) n'arrive jamais. Les échantillons du watchdog
    placent le fil de jeu dans le décodage des vertices de `fzgx_gp_run` (`decode_vertex`, `component`,
    `attr_data`), dans `on_draw` et dans l'attente d'une frame libre de `fzgx_fq_acquire`. Décoder
    130 000 à 210 000 vertices par frame sur le CPU est le prochain coût du port à réduire (le mesurer
    sur la console avant d'optimiser : le JIT de Ryujinx est plus lent).
  - Premier run sur console (port `dff69d0`, décomp `f1c1cb694`) : une data abort 0,9 s après
    `entering main`, une écriture dans un littéral de chaîne en `.rodata` (M-115), invisible sur Ryujinx,
    qui mappe `.rodata` en écriture. La ligne de crash du port (`esr` 0x92000xxx avec DFSC 0x0F :
    permission fault) et l'ELF du build exact résolvent ces fautes : reconstruire ce build dans un
    `BUILD_DIR` séparé avec un worktree de la décomp à la bonne tête plutôt que deviner avec l'ELF actuel.
  - Second run sur console (port `253f9fc`, décomp `9e84d2ec2`) : frame 304, puis une écriture à travers
    un `LoadFile *` coupé à 32 bits (M-116). Ryujinx charge le NRO à `0x8500000`, sous 4 Gio, donc un
    pointeur vers la `.data`/`.bss` de l'exécutable gardé dans un `u32`/`s32` y survit ; sur la console,
    l'image est au-dessus de 4 Gio (ici `0x6fd1…`). Un `far` égal à la moitié basse d'un registre ou
    d'une adresse voisine de l'image relève de cette classe.
  - Troisième et quatrième runs sur console (port `0da7397` + les lignes perf, décomp `e1b321d0f`,
    en portable, GPU à 307 MHz) : aucune faute, c'est le GPU qui limite. Enregistrer une frame coûte
    1 à 15 ms de CPU ; le temps GPU, à l'échelle EFB 2 puis 1 : un draw 17 / 5 ms, les deux draws du
    logo 118 / ~31 ms, les 138 à 173 draws du menu titre 86 / 20 ms ; à l'échelle 1, une transition
    de 290 draws et 2 076 sommets prend 212 ms et la scène des éclairs (~900 draws, ~127 000
    sommets) 125 à 380 ms, 3 à 8 fps. Le « gel » d'avant après la frame 304 était cette scène à
    l'échelle 2. L'échelle 1 divise le temps GPU par le nombre de pixels, le coût est donc par
    pixel : l'ubershader TEV, la prochaine chose à remplacer.
  - Cinquième run sur console (shaders TEV spécialisés, 98 clés, échelle EFB 2) : un draw 3 ms de
    GPU (17 avec l'ubershader), la scène des éclairs (~830 draws, ~126 000 sommets) 67 à 94 ms, 10 à
    14 fps (elle prenait des secondes par frame à l'échelle 2 avant). Des scènes de 1 100 à 1 300
    draws prenaient encore 200 à 900 ms ; le run a logué 26 clés absentes du pack, dessinées avec
    l'ubershader. Ensuite : l'ubershader de sommets XF (62 registres, 67 Ko de code).
  - Ryujinx à `d8277858c` (build heapcheck) : des frames plus rapides mènent maintenant la séquence
    d'attraction au-delà du titre jusqu'à l'écran SELECT MODE ; vers 95 s (frame ~1280), pendant le
    chargement des packs de sons, le jeu panique « ctgr is wrong » dans `bitmap.c` (`fn_1_48004`) via
    `fn_1_479F0` de `load.c`, qui lit la partie en ordre d'octets du disque de `lbl_1_data_67F0` comme
    des mots natifs (M-117). Même panic dans les cinq runs depuis `e1b321d0f`.
  - Ryujinx à `429c8c5ca` (M-117 corrigée ; build heapcheck avec les shaders XF spécialisés) : plus de
    panic après SELECT MODE. De 33 à 93 s, chaque frame a attendu 2 à 8 s sa fence pendant que
    Ryujinx loguait « GPU processing thread is too slow » et des attentes de syncpoint de plus de
    1 s ; les frames sont ensuite repassées à 60 fps. Le run sans le pack XF n'avait pas ce blocage :
    la traduction des nouveaux vertex shaders par Ryujinx sur une machine chargée est le coût
    probable, à vérifier sur la console. Vers 283 s, sur l'écran de sélection, le thread du jeu fait
    une faute (`Invalid memory access` à `0x43251000`) sous `fn_1_13C1A0` de `sel_static_disp.c` ←
    `fn_1_140EE8` ← `fn_1_4E724` de `font_b_regional.c`. Résolue sur la console le même jour
    (M-118) : `fn_1_140EE8` lit les octets de `lbl_1_rodata_85AC`, dans l'ordre du disque, comme des
    identifiants d'image `u32`, si bien que `fn_1_4EB74` indexe la table des bitmaps très hors bornes.
  - À `fc6b07e59` (trois autres tables en forme de M-117 typées, conversions `.mta` bornées) :
    chiffres inchangés (3 896/3 898, abi-check 979). Le build heapcheck, piloté par `auto_input`,
    atteint SELECT MACHINE (étape 6 à la frame 990, 75 s) et y fait une faute à 175 s sur la pile de
    M-118, à la même adresse (`0xDE51BF000`) que la console.
  - À `6525142af` (M-118 corrigée) : chiffres inchangés. Le build heapcheck reste 4,5 minutes sur
    SELECT MACHINE sans faute ; là, les textures décodées ont atteint 1535 slots et leur reset a vidé
    l'écran, un bug du port corrigé le même jour (slots de textures ci-dessus). Le build jeu reste
    ensuite vers 617 textures et atteint l'écran de la coupe.
  - Sur la console, le même build fait une faute après l'écran de la coupe (`strcmp(NULL)` dans
    `fn_1_92554` de `rob.c`) : les tables de pièces étaient des tableaux de mots 32 bits lus comme des
    enregistrements LP64 (M-119).
  - À `55c8f78e8` (M-119 corrigée) : chiffres inchangés. Le build heapcheck dépasse l'écran de la
    coupe jusqu'au chargement de la course (frame ~1800, 1023 textures) et fait une faute à 215 s dans
    `fn_1_A75DC` de `driver.c`, dont la vue privée du modèle de pilote garde les offsets retail
    (M-120).
  - À `58be4b92e` (M-120 corrigée) : chiffres inchangés. Le chargement de la course dépasse
    `fn_1_A75DC` et affiche le nom du circuit ; à 261 s, le chargeur de visages `fn_1_D123C` envoie
    par DMA une texture de visage vers une adresse aberrante : `face.c` dimensionnait ses listes de
    pointeurs pour des pointeurs de 4 octets (M-121). Le run console de ce build a fait une faute à
    la même adresse ; il affichait l'écran du nom du circuit à 60 fps et l'intro de la coupe à
    12-15 fps (limité par le GPU, 50-75 ms par frame).
  - À `fe769c765` (M-121 corrigée) : chiffres inchangés. Le chargement de la course dépasse le
    chargeur de visages et fait une faute à 180 s dans `fn_1_86810`, appelée avec l'index de voiture
    160 : `fn_1_D2404` de `face.c` parcourt les entrées de visages avec un enregistrement privé de
    0x64 octets alors qu'elles en font 0x68 en LP64 (M-122).
  - À `61a6c7b99` (M-122 corrigée) : chiffres inchangés. **La course démarre** sur Ryujinx (frame
    ~2400, 290 s) : HUD, compte à rebours, la machine du joueur et les 29 autres. Les fichiers du
    circuit sont lus (`st01.gma.lz`, `COLI_COURSE01.lz`, `bg_mut.gma.lz`), mais ni la piste ni le décor
    ne sont dessinés et rien ne retient les machines : elles tombent et la course finit en RETIRED
    (frame ~2700). La course relancée par le menu fait une faute dans `fn_1_D123C`, avec un DMA vers
    l'adresse 0x20 (un bloc de visage que le tas n'a pas donné). Les deux sont ouverts.
  - À `4905c63f9` (tables et vues r170, M-124 corrigée dans le code) : chiffres inchangés sauf abi-check à
    978. Le run Ryujinx (coupé à la main avant la deuxième course) est le même qu'avant : la course
    démarre sans piste, sans ciel ni collision (M-123), et les six portraits du classement montrent le
    même casque parce que tous les pilotes chargent « gazelle » (M-125). La correction de M-124 n'est
    pas confirmée par deux courses de suite.
  - À `3415d496f` (correction de l'identifiant de course de M-123, `2a36d98e0`) : chiffres inchangés. Le
    HUD de course dessine maintenant le contour du circuit de la mini-carte, mais toujours ni piste, ni
    ciel, ni collision, et les portraits sont les mêmes. Le menu de reprise lance une deuxième course
    (M-124 tient) ; vers 385 s, le thread audio fait une faute dans `AXARTRemoveSound` sur un son qui
    n'est pas dans la liste (M-126). Sur la console, `auto_input` va tout seul du titre à la course et
    continue de jouer l'écran de course.
  - À `905dbc081` (M-126 corrigée, `9739a3b3d` : les emplacements d'articulateurs de `SndVoice` suivent
    les types AXART 64 bits) : chiffres inchangés. Le build heapcheck sur Ryujinx joue 11 minutes et
    plusieurs courses de suite (menu de reprise entre elles) sans faute : M-124 et M-126 tiennent ; il
    n'y a toujours ni piste, ni ciel, ni collision (M-123), et les portraits sont toujours le même casque
    (M-125).
  - À `3365aa20e` (ronde r175 et second défaut de M-123, les bornes des modèles GMA lues en
    big-endian) : abi-check 980. Sur Ryujinx la course montre la plateforme de départ, les autres
    machines, la mini-carte et six portraits différents (M-125 corrigée : plus d'ouverture de
    `gazelle_100`) ; la route elle-même n'est pas dessinée (confirmé par le propriétaire), le ciel est
    toujours noir, la machine traverse toujours le sol (RETIRED), et 19
    recherches `(null).skl` restent. Le build console embarque 233 shaders TEV et 75 XF.
  - À `5c60fe8ff` (rondes r180/r185 et troisième passe de M-123 ; `771051ea4` est passé en route) :
    abi-check 971. Sur Ryujinx SELECT MODE montre ses neuf boutons, la sélection de machine montre sa grille de
    cases, et l'écran de course dessine plus qu'à `3365aa20e` (le propriétaire voit plus
    de choses à l'écran), mais la machine traverse toujours le sol (RETIRED vers la frame 2280, la
    collision de M-123). Il ne reste aucune recherche `(null).skl` : la décomp a corrigé les quatre sites
    de `rob.c` et le `vsprintf` du port imprime maintenant un `%s` NULL comme rien, comme MSL. Le mode
    histoire (M-127) n'a pas été relancé depuis la correction. Le build console embarque 361 shaders TEV
    et 99 XF ; le run console précédent (266 TEV) faisait la
    course à 6 fps et a loggé 95 clés TEV et 14 XF de plus, depuis ajoutées.
  - À `53a593ddf` (rondes r190-r200, quatrième passe de M-123 : les dispositions du contexte de
    requête de collision, les pistes d'animation des sub54, les types de burner de la chaîne du ciel ;
    `be3dc8368` et les copies régionales sont passés en route) : abi-check 972. Sur Ryujinx la machine ne
    tombe plus : elle reste sur la piste pendant 20 s de course (frames 2880 à 3480, pas de RETIRED),
    la route à grille, les murs, le tunnel et les bâtiments sont dessinés, et le chrono tourne ; la
    vitesse reste à 0 km/h avec les impulsions de A d'`auto_input`. Le ciel et les panneaux ne sont pas
    encore comparés à la référence du propriétaire. Les banques sonores PCM16 sont converties une fois
    par la décomp (`sasnd: PCM16 bank wave ... converted to host order` dans le log). Le temps
    d'enregistrement sur Ryujinx est de 130 ms par frame (1037 draws), donc la course y tourne à 3,6 fps ;
    le build console embarque 459 shaders TEV et 121 XF.
    Ciel, mesuré sur Ryujinx (builds jetables, rien de gardé) : les très gros modèles de `bg_mut`
    (`MUT_GROUND_A`, rayon 28850, le sol de la ville de nuit ; `MUT_STARS_A`, rayon 8184, quatre panneaux
    d'étoiles) passent le culling du jeu, arrivent au dessin et sont décodés et projetés correctement :
    dessinés en rouge uni sans test de profondeur ils couvrent tout le viewport, en rouge avec le test z
    du jeu ils n'apparaissent que sur les pixels du ciel, et avec leur matière et sans test z ils montrent
    la texture des lumières de la ville. Désactiver le culling du backend ne change rien. Le ciel noir est
    donc les panneaux d'étoiles sur fond noir ; le dôme de nuages et la ligne jaune de la référence du
    propriétaire ne sont pas parmi les 74 modèles de `bg_mut`.
  - À `da5c2835a` (rondes r205-r215 : listes d'octets lues en mots, film du mode histoire, copies
    régionales des polices) : abi-check 972, probe 3 896 sur 3 898, analyse de liens inchangée. Sur Ryujinx
    le mode histoire passe de l'écran des chapitres à l'écran des machines et ouvre `movie/story00.sfd` (le
    plantage de M-127 a disparu), mais l'écran reste ensuite noir : le fichier du film n'est jamais lu
    (aucune lecture de 4 Ko ou plus après l'ouverture) et la frame ne contient qu'un quad de fondu (M-129).
    Côté port : la FIFO GX est maintenant décodée au début de chaque lecture DVD
    (`fzgx_dvd_set_read_hook`), parce qu'une liste d'affichage appelée par le jeu est lue au moment du
    décodage : une lecture de 6 Mo dans l'arène libérée l'avait écrasée (l'erreur `unknown command 0x3b`) ;
    et une erreur du décodeur ne jette plus que la fin de sa passe au lieu d'arrêter tout dessin (le jeu
    attendait alors des frames jusqu'au chien de garde). Le log liste les lectures DVD de 4 Ko et plus
    (`trace: DVD read N bytes at disc offset`, 600 au plus) et l'adresse et la taille du CALL_DL lors d'une
    erreur du décodeur. Le build console embarque 667 shaders TEV et 130 XF.
  - À `488a48720` (correctif du flux du mode histoire, copies régionales, tables de SELECT, voix AX) :
    abi-check 968, probe 3 896 sur 3 898, analyse de liens inchangée. Sur Ryujinx le flux du film du mode
    histoire lit maintenant cinq blocs consécutifs de 1 Mio de `movie/story00.sfd` puis s'arrête (l'anneau
    de 5 Mio est plein et rien ne le vide) : l'écran reste noir avec un quad de fondu par frame (M-129, côté
    consommateur). La clé TEV est maintenant normalisée (voir le paragraphe des shaders) : 667 clés loguées
    se réduisent à 240, et avec les 600 clés TEV et 108 XF que le pair a rejouées depuis les 897 fichiers
    GMA du vrai disque (`tev_spec.py` les prend dans `disc.norm.log`) le build console embarque 735
    shaders TEV (4,2 Mo) et 185 XF (8,1 Mo) ; les menus ne logguent plus aucune clé manquante.
  - À `69e8ccefa` (correctif du démultiplexeur du mode histoire : les mots de callback et d'erreur de MPS restent
    des cases de 32 bits, les transports lisent à leurs offsets retail) : abi-check 968 (inchangé), probe
    3 896 sur 3 898, analyse de liens inchangée. Sur Ryujinx le fichier du film du mode histoire est maintenant lu
    en six blocs de 1 Mio (le démultiplexeur vide l'anneau), puis le décodeur MPV appelle l'adresse
    `0x100000000` depuis `fn_12_11254`, qui lit son callback avec une disposition de struct privée à 32 bits
    (M-130) ; l'émulateur s'arrête là, donc aucune image du film n'est encore dessinée.
  - À `a3d98353b` (M-130 corrigée : les vues du contexte MPV suivent les offsets hôte, le flux vidéo est lu en
    big-endian ; les rondes r240 float vers entier, PAL et régional) : abi-check 966, probe 3 896 sur 3 898,
    analyse de liens inchangée. Sur Ryujinx le fichier du film du mode histoire est lu jusqu'à sa fin (30 lectures,
    70 s) et le décodeur tourne sans faute, mais l'écran reste noir : avec les patchs de trace du pair chaque image
    décodée sort de `fn_12_27478` avec un pointeur de frame, mais `fn_12_33C78` ne reçoit jamais de frame de la file
    d'affichage (`fn_12_2B25C`), donc `sFrame.valid` reste à 0 et `movie.c` ne dessine que son quad de fondu
    (M-131).
  - À `b68b64521` (image de sauvegarde big-endian, masque de type PhysElem, conversion du garage des replays, corrections
    de layout hôte dans les effets, la collision, la voiture, l'interface et les décors) et `08ba58524` (les
    définitions manquantes de `fzgx_skl_block_size` / `fzgx_noted_block_size`, la lecture de l'en-tête SFH de Sofdec,
    les retours nuls des recherches de mouvement) : abi-check 954 aux deux (506 lignes `data` contre 517), probe 3 896
    sur 3 898, analyse de liens inchangée hormis le nombre de symboles du port. `b68b64521` ne liait pas : son `rob.c`
    utilisait deux symboles définis seulement dans l'arbre de travail du pair. Un premier pont, des définitions
    faibles dans le port, a aggravé les choses à `08ba58524` : `game_archive.py` écarte tout objet de la décomp qui
    définit un symbole que le port définit, donc `game_b.o` (avec les fonctions du jeu) est sorti de l'archive et le
    link a échoué sur 216 références. Un symbole que la décomp définit ne doit jamais être défini dans le port. Sur
    Ryujinx la vraie sauvegarde du propriétaire se charge dès que la carte porte son numéro de série (M-132) : le menu
    du mode histoire montre le chapitre 9, le meilleur temps et les réglages de machine de la sauvegarde.
  - À `6c850dd13` (M-134 seulement : l'objet texture de l'aperçu d'emblème est un objet hôte, `fn_1_FD324` lit la
    machine par son nom) : abi-check 953 (une ligne `data` de moins), probe 3 896 sur 3 898, analyse de lien
    inchangée ; sur Ryujinx le film du mode histoire tourne 240 s sans faute ni nouvelle clé de shader. Le gel de
    CUSTOMIZE sur la console n'est pas encore réessayé. La carte de lien place `lbl_1_data_3EFB0` (8 octets, un
    compteur d'octets) juste avant `lbl_1_data_3EFA8` (`0x1654c10` / `0x1654c18`), hypothèse de la décomp pour le
    pointeur qui valait 4. Un build de trace sur la console (patch `trace_m134`) n'a pas reproduit le 4 :
    `lbl_1_data_3EFA8` tenait un pointeur sain, son compteur 0. La même exécution a trouvé M-135 : quitter
    « Apply Emblem » plante dans la libération du tas de `fn_3_12B14`, un tableau de pointeurs parcouru par pas de 4 octets.
  - À `b0a3ccf25` (mots de texte big-endian : invites de customize, chaînes ghost / operation / title, M-133 ;
    rectangles d'écran de `bg_cas` / `bg_san`, tables de couleurs de machine, `CardSlot` passé par valeur, bornes
    `.skl` / `.mal`, et le nouveau `linkcheck.py` de la décomp) : abi-check 943 (10 de moins, une ligne `data` de plus),
    probe 3 896 sur 3 898, analyse de lien : 32 objets de données retail à plusieurs stockages (34 avant), film du mode
    histoire sur Ryujinx 240 s sans faute ; 13 clés TEV et 11 clés XF fusionnées depuis ces logs et ceux de la console
    (797 / 219).
  - À `5aa8e4b5d` (M-135 : l'éditeur d'emblèmes libère son pool par indice, une rangée de banks allouée pour 128
    pointeurs ; l'emblème invisible : les champs d'échelle de `FD844_Slot` aux offsets retail, la passe projective
    128x128 ne dessine plus avec un frustum de 1e-30) : abi-check 943, probe 3 896 sur 3 898, analyse de lien
    inchangée, film du mode histoire sur Ryujinx 240 s sans faute ni nouvelle clé. L'écran des emblèmes n'est pas
    encore réessayé (console seulement). Sur la console l'emblème restait invisible à `5aa8e4b5d` : la passe 128x128
    est une carte d'ombre (une copie de profondeur Z8) et l'overlay l'échantillonne avec un TEV à 4 textures
    (comparaison d'alpha), une question de rendu côté port, pas un défaut de la décomp prouvé.
  - À `6c553de75` (M-136 : le départ de course ne meurt plus sur `darks_cv<n’importe quoi>.tpl`, le `%d` lisait le
    registre r6 en retail ; les `sprintf` destination = source passent par une copie ; les compteurs Sofdec ne
    chevauchent plus le contexte de rappel) : abi-check 942, probe 3 896 sur 3 898, analyse de lien inchangée ; sur
    Ryujinx le Grand Prix démarre, le compte à rebours se dessine et la machine accélère (517 km/h sur la capture du
    propriétaire), le film du mode histoire tourne 240 s sans faute ; clés TEV / XF 804 / 220. Sur la console la course
    démarre, le compte à rebours se dessine et la machine accélère (propriétaire, 2026-12-04) ; les vidéos ne
    s'affichent toujours pas, et la cadence reste à 30 fps avec le GPU à 22 ms par image (`efb_scale = 1` la divise
    par deux, environ 10 ms, et le travail du thread du jeu se mesure ensuite, ligne `vi:` du log).
  - À `910cb4e8a` (tampon de texte des replays aux offsets hôte de `unk_34` / `unk_35`, le test « vide » du ghost sur
    un u32, le chargeur de son PAL, et les nouveaux `gccsweep.py` / `namedoff_audit.py` de la décomp) : abi-check 942,
    probe 3 896 sur 3 898, analyse de lien inchangée, film du mode histoire sur Ryujinx 240 s sans faute ni nouvelle
    clé ; clés 810 / 223.
  - À `757efa3df` (r330/r340 : 5 484 lignes de déclarations hôte mortes retirées, copies régionales PAL/JP
    auditées, les modèles rodata PAL/JP `lbl_1_rodata_92C0` / `lbl_1_rodata_9318` maintenant définis par la décomp,
    nouveaux audits `idxunder` et `threadsites`) : abi-check 942, probe 3 896 sur 3 898, analyse de lien inchangée
    (l'édition de liens USA seule du port ne ferme aucune des données PAL/JP non définies que liste la décomp). Sur
    Ryujinx, le run du mode histoire arrive au chargement de la course à 171 s et plante là : `Invalid memory access`
    à `0x700875000` (le tableau d'objets placés du stage est à `0x200875xxx`, le pointeur est donc trop haut de
    5 x 2^32), PC dans `lbl_8006E13C` (`mathutil.c`, matrice d'échelle), appelée par `fn_1_9BBE4` (`background.c`, la
    boucle d'affichage des objets placés / réacteurs) via `fn_1_9CC6C` et `fn_1_9AD88` ; la même dernière lecture
    disque (`0x4f59d104`) termine les runs Ryujinx de `910cb4e8a`, `6c553de75`, `b0a3ccf25` et `5aa8e4b5d`, dont les
    logs de l'émulateur ont disparu : la même adresse ne peut pas être confirmée. La course sur la console démarre
    et tourne, donc c'est propre à Ryujinx / au stage de l'histoire pour l'instant. La cause n'est pas trouvée (les
    pas de `Obj` et `ColiSub54` sont assertés égaux) ; signalé à la session de la décomp. Une nouvelle clé TEV,
    820 / 224.
  - À `95b107f49` (M-138 : `RankingModel`, `DispObject` et `DrawRecord`, des vues d'un `ColiSub54`, sont maintenant
    aux offsets hôte ; r350 ajoute les audits `regread` et `heapbudget`) : abi-check 942, probe 3 896 sur 3 898,
    analyse de lien inchangée. Le plantage Ryujinx de la course du mode histoire était l'écran de classement qui
    écrivait la position de l'objet à l'offset retail 0xC, sur la moitié haute du pointeur `model` de 15 objets
    placés (le patch `m138_trace2` de la décomp a montré le mot haut devenir un flottant à la passe 318 de
    `fn_1_9BBE4`) ; avec la correction, le run histoire dessine la course pendant 420 s sans faute (frame 3 900, une
    course à Cosmo Terminal). Retirer le passage du CPU de l'OS dans l'attente de la file de frames GX a été essayé
    d'abord et n'a rien changé, donc pas gardé. Une nouvelle clé TEV, 821 / 224.
  - À `ccc9f1f22` (M-139 : les descripteurs de flammes de l'image `.fmi` sont aussi inversés d'octets, `fn_1_983CC` de
    `burner.c` les lisait comme des flottants big-endian retail) : abi-check 942, probe 3 896 sur 3 898, analyse de lien
    inchangée, aucune nouvelle clé (821 / 224). Sur Ryujinx la course du mode histoire (300 s, frame 3 300) montre des
    feux arrière lumineux sur la machine adverse devant, que les captures précédentes n'avaient pas ; la vérification des
    flammes sur la console reste à faire.
  - À `af37513ec` (r361 : `Display151054`, la vue d'un `ColiSub54` de l'écran de sélection, aux offsets hôte, trouvée par le
    nouveau `viewshift_audit.py` de la décomp) : abi-check 942, probe 3 896 sur 3 898, analyse de lien inchangée, aucune
    nouvelle clé (821 / 224). Sur Ryujinx le run histoire affiche la sélection du niveau de l'histoire (chapitre 9) comme
    avant et la course pendant 300 s sans faute.
  - Images de course sur la console (log du propriétaire, 2026-12-05) : le travail du thread de jeu était de 36 à 73 ms
    par image à 12-25 i/s, et 91 à 94 % de ce temps était le décodage GX (`gx_gp.c` + l'enregistreur), mesuré par la
    nouvelle partie `gx decode on the game thread` de la ligne `vi:` (environ 0,5 us par sommet, 1 400 dessins et
    140 000 sommets dans une image chargée ; le GPU et le thread de rendu étaient à 16-25 ms). `make bench-gx-decode`
    reconstruit une telle image sur le PC (56 ms avant, environ 20 ms après) : les index de matrice par défaut et les
    échelles du point fixe sont calculés une fois par dessin et non par sommet ou par composante, un dessin qui suit
    un dessin sans écriture de registre réutilise l'enregistrement d'état (`gp->state_serial`), et le tampon d'index
    du dessin est conservé. Pas encore mesuré sur la console.
  - Deuxième log console du travail sur le décodage (propriétaire, 2026-12-05) : le décodage est passé d'environ 70 à
    19 ms par image (environ 215 ns par sommet), mais le thread de jeu prenait encore 17 à 26 ms, au-dessus des 16,7 ms
    d'un retrace, donc le jeu ratait un retrace sur deux : 30 i/s alors que le CPU (un thread occupé sur trois cœurs) et
    le GPU (15 ms) ne sont pas saturés. Pour passer sous 16,7 ms les dessins sont maintenant mis en cache : un dessin
    dont tous les attributs sont directs est cherché par ses octets de sommets et les registres qui façonnent ses
    sommets (`gx_frame.c`, « decoded draw cache ») ; un succès copie les sommets empaquetés et saute l'inversion
    d'octets, la conversion, la triangulation et l'empaquetage ; les entrées inutilisées depuis deux images sont
    supprimées. `make bench-gx-decode` : de 20 ms à environ 9 ms pour une image de course (les modèles statiques d'une
    course sont les mêmes listes d'affichage à chaque image). Sur la st14 de la console le cache s'est révélé ne pas payer (`draw_cache_ab`, `9c55543`, 22 fenêtres avec et 20 sans, avec le profil de décodage) : 5 % des draws le touchent (294 sur 6 009 par frame), ses recherches, rassemblements, copies de succès, insertions et balayage coûtent 1,3 ms de la frame du thread de décodage et en épargnent 0,9 (décodage des sommets 4,7 ms sans lui, 4,1 avec ; pack 1,6 et 1,3), si bien qu'une frame prend 12,9 ms de décodage avec lui et 12,0 sans (le thread occupé 1 318 contre 1 248 ms sur 2 s, les frames non dessinées 12 % contre 10 %). Les recherches sont maintenant coupées (`dc_adapt`) quand, après une frame avec un cache rempli, moins d'un quart des sommets qui lui sont offerts le touchent, et réessayées après 30 frames pendant deux frames (un cache en demande une pour se remplir) : un menu qui dessine les mêmes gros modèles à chaque frame les garde actives. Run console de `570bb72` (st14, toutes les options debug coupées, 52 fenêtres de course) : le thread de décodage occupé 1 242 ms sur 2 s (1 318 avec le cache toujours actif, 1 248 avec lui coupé), 8,6 % des frames non dessinées (12 % et 10 %), 54,5 fps dessinés sur 50 fenêtres de perf ; la st17 donne 1 243 ms, 7,1 % et 54,6 fps, donc la politique rend le coût du cache sans réglage de menu. 467 nouvelles clés TEV et 5 XF viennent du même log
    (1 317 / 231).
  - À `84c9b081b` (r380-r410 : l'ordre des champs de bits de la vue de la caméra et du son du frein aérien, les tranches
    d'emblème, `LineEntry`, les tableaux courts, trois audits de plus) : abi-check 942, probe 3 896 sur 3 898, analyse de
    lien inchangée, aucune nouvelle clé (1 347 / 243 avec le log console du cache de dessins). Sur Ryujinx le run histoire
    dessine la course pendant 330 s (frame 4 500) sans faute. Les objets du jeu sont maintenant compilés avec
    `-fno-aggressive-loop-optimizations` (M-140). Le log console du premier cache de dessins montrait le décodage encore
    à environ 230 ns par sommet : les modèles du jeu utilisent des attributs indexés, que le premier cache ne prenait pas ;
    le cache les prend maintenant, en rassemblant les octets des tableaux qu'un dessin lit et en les comparant à ceux du
    cache (`make bench-gx-decode 1400 100 30 1` : environ 8 ms pour un succès). La lecture statique des deux logs console
    par la décomp ajoute que le code du jeu lui-même prend 1,5 à 5 ms par image, et que le GPU seul est à 15-29 ms par
    image avec 12 copies EFB dans les fenêtres chargées (2 dans les plus légères) : le thread de jeu et le GPU dépassent
    tous deux 16,7 ms, donc le plafond de 30 i/s demande de baisser les deux ; les copies EFB sont à compter par site
    d'appel.
  - Flags de compilation ajoutés d'après la mesure de la session décomp (1 042 fichiers, 5 567 fonctions) :
    `-fno-delete-null-pointer-checks` (39 pièges `brk #1000` dans 37 fonctions disparus : car.c, OSRtc, avload, alloc, phys),
    `-fwrapv` (MWCC fait déborder les entiers signés) et `-fno-math-errno` (plus d'appel de repli à `sqrt`/`sqrtf`). Run histoire
    sur Ryujinx, 150 s, frame 3 600, sans faute. `-ffp-contract` reste au défaut de GCC (fusion) : aucun flag global ne reproduit
    les multiply-add fusionnés de MWCC (2 268 au retail), donc des ghosts et replays importés d'une vraie GameCube demanderaient
    `-ffp-contract=off` plus des `__fmadds` explicites aux sites du retail (+1 % d'instructions, 1,4 % dans les fichiers de
    physique) ; ceux enregistrés sur Switch se rejouent exactement. Décision du propriétaire le 2026-12-07 : `-ffp-contract` reste au défaut de GCC (`fast`) ; les fantômes et replays d'une vraie GameCube ou de Dolphin ne sont pas un objectif, et un replay enregistré avec un réglage ne se rejoue pas avec l'autre.
  - À `3281670bc` (r420-r430 : l'audit complet de l'ordre des champs de bits, 7 sites de plus : état enregistrement /
    pause des replays, vues des boutons de la manette des menus du titre et de la carte mémoire, moitiés du garage, mode
    de fichier MSL) : abi-check 942, probe 3 896 sur 3 898, analyse de lien inchangée, aucune nouvelle clé (1 347 / 243).
    Sur Ryujinx le run histoire dessine la course pendant 330 s (frame 6 000) sans faute. `SIBios.c` n'est pas dans
    l'archive du jeu, donc `__SITransfer` ne s'exécute jamais sur l'hôte.
  - À `035186203` (r450-r550 : flottants exacts, réparations de TU, offset du record des hooks matériau) : abi-check 936
    (5 lignes `benign` et une ligne `unparsed` de moins), probe 3 896 sur 3 898, analyse de lien inchangée. La décomp a
    maintenant des opérations Gekko explicites (`include/fzgx_ppcfp.h` : `fzgx_fmadds` et les autres formes fusionnées en
    `fmaf`, `fzgx_frsqrte`, l'estimation à 32 entrées, et les aides f64 `FZGX_FRSQRTE` et `FZGX_DNMSUB`) ; sous MWCC elles
    redonnent les expressions d'origine. Le `__frsqrte` du port (`src/compat/mwcc_frsqrte.c`, dans l'édition de liens du jeu
    et dans `test_compat`) appelle maintenant `fzgx_frsqrte` au lieu de rendre le 1/sqrt exact : la table est le
    `frsqrte_expected` mesuré de Dolphin (GPL-2.0-or-later), le seul morceau de Dolphin que le propriétaire a admis ici
    (CLAUDE.md), gardé dans l'en-tête de la décomp et seulement appelé depuis le port. La mesure de la décomp avec les aides en
    place : `-ffp-contract=off` rend 1 012 des 1 188 fonctions flottantes exactes (fast 741, on 886) et les 170 environ de
    fonctions où retail fusionne passe par les aides explicites, donc c'est le réglage exact du port ; le port compile
    toujours avec le défaut de GCC (le propriétaire a gardé `fast` le 2026-12-07). Trois hooks de décor (`fn_1_103B00`, `fn_1_E87FC`,
    `fn_1_FBFE4`) nommaient `state` du record des hooks à 0xC et lisaient ou écrivaient la moitié haute de deux pointeurs
    (0x18 sur l'hôte) : corrigés avec `AV_HOOK_STATE_OFS`. Clés de shader : le `shaderkeys.py` de la décomp (listes d'affichage
    et appels GX à arguments constants de chaque fichier du disque, passés par les fonctions de clé du port, le harnais copié en
    lecture seule) liste 10 112 clés TEV et 240 XF candidates ; son palier `exact` (33 TEV, 42 XF pas encore loguées) est
    fusionné, ce qui donne 979 TEV et 287 XF (les 438 clés à seize étages d'un build transitoire ont été retirées avant).
    Run histoire sur Ryujinx, 240 s, frame 3 000, sans faute.
  - À `99894478d` (r560-r600 : libm et conversions flottantes exactes, audits d'objets périmés et de libm, étendues de
    grappes) : abi-check 936, probe 3 896 sur 3 898. Les points d'entrée libm de la décomp `__ieee754_log10`,
    `__ieee754_rem_pio2`, `__kernel_cos` (et `__kernel_rem_pio2`) sont maintenant exacts (opérations fusionnées explicites,
    mêmes résultats que retail), ceux de newlib sont compilés avec contraction : `link_game.py` ne les compte plus, ni `modf`,
    comme ceux de newlib (`LIBM_FROM_DECOMP` : 39 symboles dans 19 sources de la décomp laissés à newlib au lieu de 44 dans 24),
    donc l'archive du jeu garde leurs objets et l'édition de liens les prend avant libm.a (rien de ce que le jeu atteint
    n'appelle `modf`, il n'est donc pas lié). Les enveloppes `cos` et `log10` de newlib, qu'utilise `ax/mix.c` pour ses
    tables, tournent maintenant sur `__ieee754_log10`, `__ieee754_rem_pio2` et `__kernel_cos` de la décomp ; `pow` et
    `__kernel_sin` restent ceux de newlib, ces tables ne sont donc pas encore exactes. `C_MTXLightPerspective`
    appelle `fn_800885DC` (ci-dessus), et la remise à zéro des modules REL (ci-dessus) est nouvelle. La mesure de la décomp sur
    `-ffp-contract` : 979 fonctions où le défaut de GCC fusionne et pas retail (`off` 973, `fast` 649, `on` 755 contre retail),
    les macros explicites restent nécessaires quel que soit le réglage, et les 320 lignes `F-fuse` MED se ferment toutes avec
    `off` : le propriétaire a gardé `fast` le 2026-12-07. Run histoire sur Ryujinx, 240 s, frame 2 850 avec une capture toutes les 30
    frames, sans faute ; le journal montre les données de chaque module gardées à son premier lien (title, sel, story, movie,
    movie_module) et remises en place au deuxième lien de story et de sel.
  - À `01793b53c` (r610 : remises à zéro des pragmas à la fin de chaque unité collapsée, épinglages flottants, helpers larges
    fusionnés dans `fzgx_ppcfp.h`, vue du hook) : abi-check 936 (inchangé), probe 3 896 sur 3 898. Les 24 lignes
    `#pragma ... reset` de la décomp (`fp_contract`, `opt_common_subs`, `opt_lifetimes`, `opt_propagation`,
    `opt_unroll_loops`) terminent le pragma de chaque bloc avant le bloc suivant d'une unité collapsée : ses objets MWCC sont
    inchangés (4 554 identiques, 16 hachages de la barrière sur 16), seul le côté portable change. `fn_1_11C08_follow` de
    `live_camera` est maintenant exacte dans les trois modes de contraction. `mdlload.c` nomme le mot du
    hook à +8 (`void *unk_8`, vérifié contre `AV_HOOK_STATE_OFS`) et `replay_mode.c` utilise `GameTaskHooks`. Le contrôle
    d'édition de liens de la décomp ne liste plus comme non définies les bornes que le script de liaison du port définit autour
    des données et du bss de chaque module REL (`fzgx_reldata_*`, `fzgx_relbss_*`) : elles viennent de `game_archive.py`, que son
    rejeu du lien n'utilise pas. Rien à changer côté port. Run histoire sur Ryujinx, 240 s, frame 3 689 avec une capture toutes
    les 30 frames, sans faute ; les lignes de relien des modules sont les mêmes qu'à `99894478d` (remise à zéro de story à
    115 s et 138 s, de sel à 122 s) et la course de l'histoire montre toujours la route brouillée. Clés shader : le run en a
    ajouté 7 TEV et 12 XF (986 TEV, 299 XF fusionnées).
  - À `73231ba33` (outils r610 : audits de vue et de taille des callbacks, audit de ré-entrée des REL, seau `bound` de tumatch) :
    aucun octet de source ni de MWCC n'a changé, donc probe (3 896 sur 3 898) et abi-check (936) sont ceux de `01793b53c`, et
    aucun run du jeu n'a été fait. Le `reentry_audit.py` de la décomp liste l'état des modules REL que retail renouvelle à
    chaque entrée (90 HIGH, 152 MED, 143 LOW, 19 triés à cette tête ; environ 30 minutes à froid, hors `auditall`) : à lire
    comme ce que le cliché `.data` et la remise à zéro du bss du port doivent couvrir, pas comme des défauts. Les objets COMMON
    exigent que la plage bss du module les collecte : le script du port le fait (`.bss .bss.* COMMON` sur les membres d'archive
    de chaque module, `game_archive.py`).
  - À `40e18c3d2` (intégration r610 : triage tumatch à OPEN 0, découpe de TU de customize, correctifs hôte, clés d'audit
    stables) : probe 3 898 sur 3 900 (deux fichiers de plus, `emb_memcard_b.c` et `emblem_b.c` : `units.json` change, la
    liste de sources du probe suit), abi-check 935 (une ligne `data` de moins), 4 554 objets MWCC identiques, 16 hachages de
    porte sur 16 pour GFZE01 et GFZP01. Les correctifs hôte que le port reçoit : `toolkit_b.c` `fn_3_23A1C` lisait les deux
    demi-mots s16 de chaque mot de pool dans l'ordre natif (les lignes de texte de customize sortaient 0x18, 0x17, 0x1F, 0x19
    au lieu de 0x17, 0x18, 0x19, 0x1F), maintenant par `FZGX_BE32_STORE` / `FZGX_BE16S_LOAD` ; le pool de nœuds de `ord_tbl.c`
    faisait les 0x18000 octets de retail pour des nœuds plus gros sur l'hôte (`ObjPutNode` 0x78 vers 0xA0, `OrdTblCtxNode` 12
    vers 24), donc il tenait la moitié aux trois quarts des nœuds et tous les appelants sautent leur dessin en silence quand
    il est plein : il fait 0x30000 maintenant, et `OSReport` dit `ord_tbl: node pool full ...` au premier refus puis tous les
    1024. La décomp désignait ce pool comme suspect de la route brouillée de la course Histoire. Run Histoire sur Ryujinx (170
    s, frame 4 050 avec une capture toutes les 30 frames, aucune faute, Config.json restauré) : aucune ligne
    `ord_tbl: node pool full` dans le log (`OSReport` y arrive : les lignes `OSCheckHeap` y sont) et la route est toujours
    brouillée sur les captures, donc le pool n'est pas la cause sur ce run ; ensuite, comme le dit la décomp, le cache de
    draws coupé et `trace_draws` sur un draw de la route. Clés de shader : le run n'en a ajouté aucune (992 TEV, 306 XF). Audit
    côté décomp en attente de correctif : `sel_b.c` `fn_10_12E34` écrit la texture de bruit IA8 de l'écran de sélection en
    u16 natifs (intensité et alpha échangées).
  - À `a2b798a98` (r620 / r630 : movie_module `sfd_lib`, `mpv_dec`, `mwsfdsfx`, `mwsfdsvr`, `sfd_buf`, `sfx_cnv`, `sfd_ply`,
    `sfd_mps`, `mpv_vlc`, `mpv_hdec`, `mwsfdlib` et `sfd_tim` collapsés, `get_line.c` et `sfx_lib.c` hissés en unités qui
    possèdent leurs données, `sfd_hds`, `mpv_cmc` et `sfd_tim` coupés par version de compilateur ; `units.json` change, donc la
    liste de sources du probe aussi) : probe 3 897 sur 3 899 (une unité `data` et une douzaine de fichiers découpés de moins),
    abi-check 934 (une ligne `data` de moins), 16 hachages de porte sur 16 pour GFZE01 et GFZP01. Les correctifs hôte que le
    port reçoit : `sel_b.c` `fn_10_12E34` écrit la texture de bruit IA8 de l'écran de sélection par `FZGX_BE16_STORE`
    (intensité et alpha étaient inversés), `sfx_cnv.c` `fn_12_1578` perd un littéral de message que le retail n'a pas (il
    décalait le `.rodata` de l'unité), `SfxLibState` fait 0x4A8 octets (les deux mots à 0x4B8 sont des objets séparés), les
    étendues `.bss` sont déclarées une fois par run dans un en-tête, et les pools hôte de `ord_tbl.c` / `font_c_regional.c`
    font 0x30000. Run d'histoire sur Ryujinx (240 s, frame 5 750, sans faute, `Config.json` restauré) : menu, choix du
    chapitre et course atteints comme avant ; le calque de la route est inchangé. Clés de shader : 2 clés TEV ajoutées depuis
    le log console du jour (994 TEV, 306 XF).
  - À `00ee9ce56` (r640 : movie_module `mwsfdsl`, `mwsfdcre` et `mwsfdset` hissés, `option/_prolog` en trois unités,
    `customize/toolkit` avec un nouveau `toolkit_regional.c` pour ses 16 objets PAL/JP, `bg_aur` recoupé en `bg_aur.c` et
    `bg_aur_b.c` ; les objets de données de ces unités sont maintenant définis dans l'unité sous leurs noms retail, donc les
    fichiers `src/rel/*/data/lbl_*` qu'ils remplacent n'existent plus ; le nouvel en-tête `include/fzgx_emb_texel.h` définit
    le device EMB_TEXEL une fois, 839 devices contre 841 ; aucun octet MWCC changé et les deux régions passent 16 portes sur
    16, d'après la décomp) : probe 3 897 sur 3 899 (les deux mêmes fichiers ; `collapsed` 286 sur 287), abi-check 932 (deux
    lignes `data` et une `benign` de moins, une `arg_count` nouvelle), aucun doublon fort dans l'analyse d'édition de liens.
    L'audit de la décomp lit maintenant le tableau que `mwsfdcre.c` définit pour l'interface du lecteur (35 lignes
    ADX/SJ/AX, `unproven`, bruit connu de ce sous-système). Run d'histoire sur Ryujinx avec le build heapcheck (240 s, frame
    7 200, courses st13 et st45, sans faute, `Config.json` restauré) : menu, choix du chapitre et course atteints comme avant ;
    le calque de la route est inchangé. Clés de shader : aucune ajoutée (994 TEV, 306 XF).
  - À `506c4d874` (`mwsfdcre.c` déclare `fn_12_3AA58` en `u32 (MwsPlayer *)`, comme `mwsfdsvr.c` la définit, et la table MWCC
    la caste comme le fait l'hôte ; aucun octet MWCC changé) : probe 3 897 sur 3 899, abi-check 931 (la ligne `arg_count`
    disparue), aucun doublon fort. Run d'histoire sur Ryujinx avec le build heapcheck (200 s, frame 6 000, courses st16 et
    st45, sans faute, `Config.json` restauré) : comme avant, le calque de la route inchangé. Clés de shader : aucune ajoutée
    (994 TEV, 306 XF).
  - À `d67699c1c` (tour r650 : `load.c` et `enemy_ctrl.c` hoistés, `driver.c`/`print.c` et les unités spline recoupés, la clé
    `head` du générateur ; objets MWCC inchangés, 16 sur 16 en USA et PAL) : probe 3 884 sur 3 886 (13 fichiers de moins, les
    deux mêmes en échec ; les hoists fusionnent des sources en unités), abi-check 907 (23 lignes `data` et une `benign` de moins),
    analyse de liens sans doublon fort (31 objets retail stockés plusieurs fois, 32 avant). Run d'histoire sur Ryujinx avec
    le build heapcheck (200 s, frame 5 700, courses st02, st14 et st45, sans faute, `Config.json` restauré) : le calque de la
    route est inchangé. Clés de shader : une clé TEV ajoutée (995 TEV, 306 XF).
  - À `4de44cdf8` (tour r660 : `fn_1_4502C` et `fn_1_451D4` de `motasglist_b.c` vers `load.c`, `LoadRun` sous la clé `head` du
    générateur, `spline_b.c` hoisté ; 16 sur 16 en USA et PAL, 4 430 objets MWCC) : probe 3 883 sur 3 885 (un fichier de moins, les
    deux mêmes en échec), abi-check 907 (inchangé), analyse de liens sans doublon fort (31 objets retail stockés plusieurs fois). Run
    d'histoire sur Ryujinx avec le build heapcheck (200 s, frame 6 600, courses st02, st15 et st45, sans faute, `Config.json`
    restauré). Clés de shader : aucune ajoutée (1 002 TEV, 310 XF). Le nouvel audit de la décomp trouve `lbl_17_data_63190` déclaré
    `u8[0xA40]` dans `interview.h` alors que l'objet hôte fait 5 248 octets (41 jeux de 16 pointeurs) : comportement indéfini sans
    faute connue, un lot ultérieur de la décomp.
  - À `13070f56e` (tour r670 : `lbl_17_data_63190` déclaré `u8[41 * 16 * sizeof(void *)]` dans `interview.h` (5 248 octets sur l'hôte),
    11 fonctions de `archive.c` vers `custom_memcard.c`, `fn_1_789AC` vers `screen_effect_b.c`, nouveaux outils de la décomp
    (`rel_diag.py`, `cbslot_audit.py`, `rel_hoist_src.py --extern`) ; aucun octet MWCC changé, 835 devices, 16 sur 16 en USA et PAL
    selon la décomp) : probe 3 883 sur 3 885 (les deux mêmes fichiers ; `tu_split` 90, `tu_whole` 66), abi-check 906 (une ligne `data` de
    moins), analyse de liens sans doublon fort (31 objets retail stockés plusieurs fois). La décomp a relu M-131 de bout en bout et ne
    trouve aucun défaut de largeur dans la chaîne put/get du film du mode histoire : elle demande des traces à l'exécution (la liste est
    dans son `PORTABLE_TYPES.md`), faites à l'étape suivante. Build heapcheck sur Ryujinx, deux runs, sans faute : le premier, arrêté à
    88 s (frame 374), a affiché un `OSCheckHeap: Failed 0 <= hd->size in 852` 50 ms après un `CARDUnmount` ; le second (293 s, frame 605,
    390 tracés dans une scène 3D, course st29 chargée) n'en a affiché aucun, avec les mêmes appels à `CARDUnmount`. Les deux runs étaient lents
    (une frame en 0,5 s, « GPU processing thread is too slow » et un `recording` de 100 à 230 ms même sans tracé) parce que la machine
    était chargée par les travaux de la session de la décomp (charge moyenne 4,4) : les durées de ces runs ne veulent rien dire, et le
    contrôle de tas était à surveiller au prochain tour : c'était la course du diagnostic lui-même (voir `65a1dc000`), pas une demande. Clés de shader : 52 clés TEV loguées, toutes avec le
    mot 94 non nul : un artefact du drapeau de `50a9fe7`, faux, corrigé et retiré (voir le run console de `df0cec1` plus haut).
  - À `65a1dc000` (tour r680 : `camera_c.c` hoisté, 835 à 837 devices par décision du propriétaire, avec deux aides d'ordre de pool et
    `camera_c_regional.c` qui garde les unités JP et PAL ; puis 837 à 836, le marqueur `fn_1_12A290` d'`archive.c` retiré par une
    union anonyme dans `ArchiveTable` ; `screen_effect_b` n'est pas hoisté, seuls ses fenêtres de données et un typedef `char[4]`
    pour `lbl_1_data_1DCF0` sont arrivés ; aucun octet MWCC changé, 16 sur 16 en USA et PAL selon la décomp) : probe 3 875 sur
    3 877 (huit fichiers de moins, les deux mêmes en échec), abi-check 903 (trois lignes `data` de moins), analyse de liens sans
    doublon fort (31 objets retail stockés plusieurs fois). Run d'histoire sur Ryujinx avec le build heapcheck (200 s, frame 7 200,
    `Config.json` restauré, sans faute). Les cinq lignes `OSCheckHeap: Failed 0 <= hd->size in 852` de ce run, et celle du run r670,
    sont une course du diagnostic lui-même, pas un défaut de tas du jeu : chacune est imprimée juste avant une ligne `mem:` (3 des 20,
    toutes dans les 50 premières secondes, pendant le chargement), et `log_memory` (`game_run.c`) lance `OSCheckHeap` (`fn_800090A4`)
    sur les tas du jeu depuis le thread qui logue, pendant que le thread du jeu alloue (`OSDisableInterrupts` est ici un drapeau par
    thread contre le callback audio, pas un verrou entre threads du jeu) ; le contrôle du thread du jeu avant et après chaque
    opération de tas n'a rien dit en 200 s. Clés de shader : 61 ajoutées du dernier log console et d'un run Ryujinx, 4 de plus de ce run
    (1 491 TEV, 323 XF).
  - À `d4d8ded7b` (tour r690 : `screen_effect_b.c` hoisté, 27 sur 27, 836 à 835 devices et 4 410 à 4 391 unités, le fragment
    régional gardé, `6D600` et `6D78C` découpés aux objets retail, le `screen_fade` hôte déplacé dans l'unité ; avant lui `854d101f5`
    a fait de `lbl_1_bss_6D778` un pointeur et fait lire `texture_size` et `map_size` aux offsets retail dans `fn_1_7ACDC`, un
    recouvrement LP64, octets MWCC inchangés) : probe 3 866 sur 3 868 (neuf fichiers de moins, les deux mêmes en échec), abi-check
    900 (trois lignes `data` de moins : `lbl_1_rodata_3278`, `3330`, `3344`), analyse de liens sans doublon fort (31 objets
    retail stockés plusieurs fois, comme avant). `fn_1_7ACDC` est une des pistes de M-123, mais M-123 reste telle quelle tant qu'un
    run de course ne montre pas le circuit.
    Ryujinx avec le build heapcheck : trois runs plantent de la même façon, 22 s après le départ (image 374, après `GP WAIT Timeout`),
    dans `memset(0x80700000)` du chemin de reset logiciel du jeu (`fn_1_D3474`, `RESET_AREA`, demande M-146). Le run de contrôle,
    avec le build de remise de `a464e9c` (décomp `65a1dc000`) sur la même machine, plante de façon identique : ce n'est donc pas une
    régression de cette décomp ; pourquoi le run propre de 200 s du tour précédent n'a pas pris ce chemin n'est pas établi (le
    blocage de l'image 374 est un intervalle de 1,55 s ; les shaders de Ryujinx et la charge de l'hôte sont les premiers suspects,
    non mesurés). `Config.json` restauré (md5 vérifié).
  - À `c0e413359` (tour r700 : M-144 à M-147 pris, `spline_e.c` hoisté, `spline_d.c` recoupé, devices 835 à 835, unités 4 391 à 4 390, aucun octet MWCC changé) :
    probe 3 866 sur 3 868 (inchangé), abi-check 899 (une ligne `data` de moins), analyse de liens sans doublon fort (31 objets retail stockés plusieurs fois, comme avant).
    Run d'histoire sur Ryujinx avec le build heapcheck : le `GP WAIT Timeout` de l'image 374 (une image de 3 260 draws enregistrée en 355 ms là-bas) ne finit plus en data abort :
    le chemin de reset du jeu écrit dans un tampon privé (M-146 corrigée), atteint le `OSResetSystem` du port, et l'application sort proprement (`game: left main (0)`,
    `Shutdown complete`, 22 s). `Config.json` restauré (md5 vérifié). La correction de M-147 (`LoadArgs.d` en `uptr`) est celle que le port a essayée sur la console dans un arbre jetable
    (la mission 4 passe son second montage) ; l'échange d'octets des livecam de M-145 et le déplacement de `hit_vel` de M-144 ne sont pas encore essayés sur la console. Le journal périodique
    gagne une ligne `state:` (`game_mode_state`, `lbl_1_bss_26C28`, le mot 0x668 de la caméra live, lus sur les symboles du jeu) pour les vérifications de M-145 : le compteur lu à deux moments,
    et la phase où l'histoire se trouve.
    Run console de `3a9677d` (2026-12-08, mission 4 de l'histoire, propriétaire : « ça fonctionne ») : le film d'intro, `course_view`, puis la course (mode 9, sous-mode 140) à 56 à 60 images/s avec
    700 à 1 150 draws et 70 000 à 150 000 sommets par image ; `lbl_1_bss_26C28` a lu 174, puis 60, puis a décompté jusqu'à 1, et la mission a fini dans le menu histoire (sous-mode 135) :
    l'échange d'octets des livecam de M-145 et la correction de `LoadArgs` de M-147 sont confirmés sur la console, aucun plantage, sortie propre par l'appui sur Moins.
    Même build, mission 2 de l'histoire (st38, où M-144 plantait 42 s après le chargement) : une course de 139 s à 60 images/s, 30 événements manette, `retire.adx` chargé à 125 s (le propriétaire a
    abandonné), sans faute ; M-144 est probablement corrigé par le déplacement de `hit_vel`, mais le log ne dit pas si la machine a touché les objets qui la faisaient planter.
  - À `763f0b294` (tour r710 : M-148 pris, `spline_d.c` recoupé en deux unités et hoisté, `sfd_mpv.c`, `mwsfdlib.c` et `cloth.c` hoistés, les marqueurs `rlwnm` et du helper de drapeau gardés par décision du
    propriétaire, devices 835 à 821, aucun octet MWCC changé) : probe 3 860 sur 3 862 sur les deux cibles (les deux mêmes échecs ; six fichiers de moins, des sources fusionnées en unités), abi-check 892
    (six lignes `data` et une ligne `benign` de moins), analyse de liens sans doublon fort (31 objets retail stockés plusieurs fois, comme avant). Run d'histoire sur Ryujinx avec le build
    heapcheck : la même course qu'en r700, le `GP WAIT Timeout` de l'image 374 puis le chemin de reset du jeu, `OSResetSystem` et `Shutdown complete` (19 s), aucune faute ; `Config.json`
    restauré (md5 vérifié). M-148 (`HudSource.unk_8` lu comme `CarProgress *` et `unk_C` comme `Obj3C30 *`, par membre) n'est pas encore essayée sur la console : le compteur de distance d'une mission
    de l'histoire est la vérification. La décomp a répondu à la question ouverte sur les quatre lignes `S-likely` de flux passant par `lbl_1_bss_6D774` : elles sont construites par l'hôte
    (`fn_1_D35D4` alloue un en-tête distinct de 32 octets avant le `.gma` décompressé, et `fn_80078DA8` réécrit chaque entrée `{model, name}` en handles hôte) ; un risque n'est pas prouvé, une
    entrée au marqueur 0xFFFFFFFF donnerait `unk_0 == 0` et `fn_1_7B2E8_bounds` déréférencerait NULL, et rien ne dit que les `selst*.gma` en contiennent (un log de `count` et des entrées à
    `unk_0 == 0` trancherait). `nm` sur l'ELF du jeu (build `7942cf9`) ne trouve ni `__OSReboot` ni `__DBExceptionDestinationAux`, comme le triage des lignes `rawaddr` de la décomp le supposait.
  - À `76e9d1059` (suite de la r710 : `bg_for.c` fusionné dans `phys.c`, la TU retail étant le groupe `bg_san_d` ; M-148 confirmée sur la console dans les docs de la décomp ; devices 821 inchangé,
    aucun octet MWCC déplacé) : probe 3 859 sur 3 861 sur les deux cibles (les deux mêmes échecs, un fichier de moins), abi-check 891 (une ligne `unparsed` de moins), analyse de liens sans
    doublon fort (31 objets retail stockés plusieurs fois, comme avant). Le run Ryujinx avec le build heapcheck atteint le même `GP WAIT Timeout` de l'image 374, le chemin de reset du jeu et
    `Shutdown complete`, sans faute ; `Config.json` restauré (md5 vérifié). Le port ne nomme aucune source `bg_for`, donc rien n'a changé de son côté.
  - Run console de `92763ac` (2026-12-09, course du propriétaire avec `frame_skip` auto à l'échelle EFB 2 : un freeze, puis un crash) : la ligne `light frame` a tiré 40 fois, toutes dans les
    écrans de chargement et de fondu avant la course (1 ou 2 draws contre une moyenne de 100 à 800, 140 ms après l'image précédente au début de chacun), aucune dans les 36 s de la course
    elle-même (modes 2/36) : le détecteur n'a donc vu aucune frame noire en course. Le run se termine par `ABORT result 0x367` (2359-0001), frames `dkQueueAcquireImage` (l'acquisition de la
    copie d'affichage, en plein enregistrement) appelée par `render`, 80 ms après une deuxième `gx: decoder error` (`unknown command 0x7`, 0xdc la première fois, 31 s plus tôt) : la liste
    d'affichage appelée au décalage FIFO 2725 (adresse GX 0x1294d00, 1472 octets) contient des octets qui ne sont pas des commandes GX. Le log console précédent (`dec08_ae`) a neuf erreurs
    de ce genre dans une course et aucun crash : les erreurs seules ne tuent donc pas le run. La vérification « file déjà en erreur » faite avant chaque frame (`GPU queue already in error state`)
    n'a pas tiré, ni celle d'après la soumission : la faute, si c'en est une, est venue après la dernière soumission. `render` teste maintenant aussi `dkQueueIsInErrorState` juste avant
    l'acquisition de la copie d'affichage et logue `GPU queue in error state at the display copy of frame N` : le prochain abandon de ce genre dira si la file avait fauté. Le décodeur lit
    une liste d'affichage dans la mémoire du jeu au moment où il décode, sur son propre thread, pendant que le jeu construit la frame suivante : une liste que le jeu réécrit ou libère entre
    les deux donnerait exactement ces octets. L'option de debug `sync_decode` (décodage sur le thread du jeu) tranche : activée, une course ne doit loguer aucun `decoder error`. Ouvert.
  - À `08f383034` (ronde r720 et hoist de `mpv_umc.c` : `fn_12_12564` devient une fonction asm de la TU sous `#ifdef __MWERKS__` et la branche hôte garde les appels
    `fzgx_platform_set_gqr(4/3/5)` du port ; les 27 marqueurs `__rlwnm` restants deviennent des commentaires ; déclarations ABI alignées ; devices 794, sortie MWCC inchangée) :
    probe 3 859 sur 3 861 sur les deux cibles (les deux mêmes échecs ; une unité `tu_split` devient `collapsed`), abi-check 886 (cinq lignes de moins : une `struct_by_value`, trois
    `void_return`, une `data`), analyse de liens sans doublon fort (31 objets retail stockés plusieurs fois, comme avant). Le run Ryujinx avec le build heapcheck ne s'est pas arrêté
    au `GP WAIT Timeout` (écrit d'abord ici comme si la r720 l'avait supprimé, comme le message du commit `5961f97` : les runs r730 ont montré qu'il est intermittent, 2 runs sur 4 depuis la r710) : il passe les écrans de chargement, affiche une course (Captain Falcon, tour 1/3) à partir de 54 s et tourne 303 s jusqu'à l'image 11 400 à 27 à 32 fps,
    sans faute ni `decoder error` ; les 40 lignes `light frame` tombent toutes avant la course (20 à 50 s). Les cinq lignes `OSCheckHeap: Failed 0 <= hd->size` tombent aux secondes de la ligne périodique `mem:`, dont le contrôle des heaps part de `retrace()`
    (`src/launcher/game_run.c`), peut-être pendant que le thread du jeu est dans une opération de heap ; aucun rapport `heapcheck: heap N corrupt` n'a été loggé, et les logs
    console depuis le 6 décembre montrent les mêmes lignes. Aucune source du port n'a changé.
  - Runs console de `5961f97` (2026-12-09, le build r720 avec le diagnostic 855f06a, échelle EFB 1, `sync_decode` désactivé dans les trois) : deux courses avec la même machine se sont
    arrêtées au chargement par `CRASH exception 0x101` dans `strcpy` (`far 0x73746160`, `esr 0x92000006`, mêmes `pc`, `lr` et `x1` = les octets `fats`) : M-149, `fn_1_34E08`
    précharge le slot du joueur avec le type de voiture 50 et `fn_1_7F518` indexe hors bornes la table de 41 noms `lbl_1_data_1F4FC` (le voisin sur l'hôte est une chaîne ; en retail,
    une adresse de code). Le côté décomp a préparé un correctif réservé à l'hôte (`fzgx_car_name`, nom vide hors de 0..40, octets MWCC inchangés ; poussé ensuite dans `5d8b6a715`). Un NRO de test avec ce
    patch appliqué dans un arbre jetable (`5961f97-dirty`, link 12:48Z) a fait une course sur la console sans crash : le log porte `DVDConvertPathToEntrynum: no '_p.arc.lz'` (le nom
    vide, le jeu continue), la course a duré environ 80 s à 47 à 52 fps (1 300 draws, 140 000 sommets) et s'est terminée par l'appui long sur Moins du propriétaire ; ni `decoder error`,
    ni `GPU queue in error state`, ni `light frame` dans la course, et un intervalle de 1,97 s juste avant la sortie (non expliqué). Le crash précédent (`92763ac`) n'est pas testé par
    ces runs, `sync_decode` étant désactivé.
    Le propriétaire signale que l'écran qui devient noir quelques images n'a été vu qu'à l'échelle EFB 2. Des quatre logs console du 9 décembre, le run `92763ac` est le seul à l'échelle 2, et
    le seul avec des `decoder error` (deux) et `ABORT result 0x367` ; les trois runs suivants sont à l'échelle 1 et n'ont ni l'un ni l'autre. Une corrélation : la cause n'est pas prouvée. Les
    lignes `light frame` (33 à 41 par run, 1 draw et 6 sommets, toutes avant la course) existent aux deux échelles : elles ne marquent donc pas les écrans noirs.
  - À `5d8b6a715` (ronde r730 : le commit corrige M-149 avec `fzgx_car_name`, réservé à l'hôte, dans `car.c`, recoupe `title.c` et `operation.c`, déplace des déclarations de `cloth.h`
    vers `bg_common.h` et remonte trois unités de `movie_module`, `mpv_lib.c`, `uty_ppc.c` et `dct_fsri.c`) : probe 3 861 sur 3 863 sur les deux cibles (les deux mêmes échecs),
    abi-check 885 (une ligne `data` de moins : l'unité de rodata de `movie_module` est recoupée de `lbl_12_rodata_4E8` à `lbl_12_rodata_668`), analyse de liens sans doublon fort (31
    objets retail stockés plusieurs fois, comme avant). Deux runs Ryujinx avec le build heapcheck : le run 1 a touché le `GP WAIT Timeout` à 16,7 s, puis le chemin de reset du jeu et
    `Shutdown complete` à 18,5 s ; le run 2 a passé les écrans de chargement, est entré en course vers 56 s et a tourné 303 s jusqu'à l'image 10 500 (292 s, environ 1 093 textures), sans
    faute, sans `GP WAIT`, sans `decoder error` et sans `light frame` une fois la course commencée. Le timeout est donc intermittent sur Ryujinx (touché à la r710 et au run 1 de la r730,
    pas à la r720 ni au run 2 de la r730). Les quatre lignes `heap N failed its check` sont celles du contrôle périodique `mem:`, et aucun rapport `heapcheck: heap N corrupt` n'a été loggé.
    M-149 n'est pas exercé par Ryujinx (pas de machine personnalisée là-bas) : seul le log de la console tranche. Aucune source du port n'a changé.
  - Run console de `04b2d1e` (2026-12-09, le build officiel r730 ; 4:3 stretch, échelle EFB 2, `sync_decode` activé, 150 s) : le jeu a chargé la machine personnalisée de M-149 sans le crash
    (le correctif de la table de noms marche sur le build officiel), a fait une course d'environ 12 s à 26 à 34 fps (1 400 draws) puis a planté dans `fn_1_A2E5C` à `far 0x6c0` (M-150 : un
    `Car::unk_3A0` nul lu par `data->unk_6C0`, la même machine personnalisée, 0,7 s après un changement de manette). Pas de `decoder error` (le décodage était sur le thread du jeu), pas
    de `GPU queue in error state`, pas d'`ABORT 0x367` et aucun écran noir signalé ; les 27 lignes `light frame` tombent toutes avant la course. Les 12 s de course ne testent pas l'abort de
    `92763ac`, venu après 191 s. Un deuxième run du même build (17:12, 4:3 étiré, échelle EFB 2, thread de décodage actif, 68 s) a planté au même `pc` et `far 0x6c0` en course : M-150 est
    reproductible ; le NRO suivant (`aa99710`) porte le correctif de la décomp (`3dd44ca44`).
  - À `3dd44ca44` (ronde r740, un seul commit : M-150, `sound.c` et `sound_regional.c` lisaient `Car::unk_3A0` par une vue privée dont le pointeur était à 0x3A0 alors que le `Car` de l'hôte
    l'a à 0x410 ; la branche hôte met désormais `SoundObject` en alias de `Car` et saute le son quand le pointeur de pièce est NULL, la branche `__MWERKS__` inchangée) : probe 3 861 sur
    3 863 sur les deux cibles (les deux mêmes échecs, tous les comptes inchangés), abi-check 885 (inchangé, seuls les numéros de ligne bougent), analyse de liens sans doublon fort (31
    objets retail stockés plusieurs fois, comme avant). Un run Ryujinx avec le build heapcheck (`8cc4d51-dirty`, 16:9, la carte de Ryujinx a l'option activée dans son propre fichier,
    donc `wide mode` vaut 1 une fois la carte lue, sans le forçage du 4:3 étiré) : le `GP WAIT Timeout` de l'image 374 (18,7 s), le chemin de reset du jeu et `Shutdown complete` à
    19,2 s, aucune faute, aucun `decoder error`, aucun rapport de heap. Le timeout a donc touché 3 des 5 runs Ryujinx depuis la r710 (r710, r730 run 1, r740 ; pas r720 ni r730 run 2).
    Ryujinx n'a pas de machine personnalisée : M-150 n'y est pas exercé, c'est la console qui tranche. Aucune source du port n'a changé du fait de la ronde elle-même.
  - Run console de `aa99710` (2026-12-09, le build officiel r740 ; 4:3 étiré, échelle EFB 2, `sync_decode` activé, 227 s) : aucun crash et une sortie propre (`left main (0)`, `Shutdown
    complete`). Le log porte la ligne de forçage et l'option a été lue comme wide (`wide mode` 1). La machine personnalisée de M-149 et M-150 s'est chargée et deux courses ont tourné, 74 s et
    56 s, à 22 à 60 fps (42,6 en moyenne, jusqu'à 1 500 draws par image, pire intervalle 604 ms), là où `04b2d1e` avait planté dans M-150 12 s et 68 s après le début d'une course. Pas de
    `decoder error`, pas de `GPU queue in error state`, pas d'`ABORT 0x367`, et le propriétaire ne signale aucun écran noir. Les 19 lignes `light frame` tombent toutes dans des transitions de
    chargement et de menu, aucune pendant une course. Sur le thread de décodage : à l'échelle 2 avec lui actif, `92763ac` a montré les erreurs de décodeur et l'abort (191 s) et `04b2d1e` rien en
    68 s (coupé par M-150) ; avec lui coupé, `04b2d1e` (150 s, coupé par M-150) et `aa99710` (227 s) n'ont rien montré. Cela désigne le thread sans rien prouver : un run à l'échelle 2 avec le thread
    actif, dans une course de plus de 3 minutes, départagera.
  - Run console de `fa48ab3` (2026-12-09, 4:3 étiré, échelle EFB 2, thread de décodage actif, 210 s, une course de 72 s) : les écrans noirs sont revenus avec les erreurs de décodeur. La course compte
    7 lignes `decoder error` (88519 à 88574 s), chacune suivie à moins de 0,1 s d'une `light frame` (79 à 102 draws pour une moyenne de 500 à 1 000), et le propriétaire a vu un écran noir environ 4 s avant de
    quitter, c'est la dernière (88574,25 s, sortie à 88578,2 s), après plusieurs autres. Les 7 sont identiques : la première commande d'une display list appelée par le FIFO (`CALL_DL`, adresses GX comme
    0x1297500, 0x128f1a0 et 0x1299e80, 1 056 à 1 184 octets) est du bruit (`32 f9 2a b9 ...`), donc le décodeur abandonne la fin de ce flush : le thread de décodage lit la liste après que le thread du jeu a
    réutilisé sa mémoire. Le décompte par run : échelle 2 avec le thread actif, deux courses sur trois ont des erreurs (`92763ac`, `fa48ab3` ; pas `04b2d1e`, 68 s, coupé par M-150) ; échelle 2 avec le thread
    coupé, aucune dans les deux runs (130 s de courses de `aa99710`) ; échelle 1 avec le thread actif, aucune dans trois courses (254 s). La course à l'échelle 2 fait 46,5 fps de moyenne avec le thread
    (attente d'un slot 11,8 ms) contre 42,6 sans (5,9 ms) : décoder sur le thread du jeu coûte environ 8 %. La cause n'est plus une corrélation : l'entrée du décodeur est du bruit exactement quand le thread
    prend du retard, et les octets faux sont ceux de la display list, jamais ceux du FIFO.
  - Run console de `2a49ae4` (2026-12-09, 4:3 étiré, échelle EFB 2, thread de décodage actif, 150 s) : le correctif de la ligne précédente n'a rien fait, et le log dit pourquoi : `gx display lists in 2 s` affiche
    0 et 0 à chaque ligne, parce que le jeu n'appelle jamais `GXCallDisplayList` : ses listes passent par `fn_80078344` (`avdisp_mat.c`, appelée depuis `avdisp_mat.c` et `avdisp_tail.c`), qui écrit lui-même la
    commande CALL_DL. La dernière course (Green Plant: Intersection, `st10`) compte 5 lignes `decoder error` (91660 à 91668 s), toutes du même type (la première commande d'une liste de 512 à 3 104 octets est du
    bruit), et le propriétaire a vu des écrans noirs juste avant de quitter et pendant l'appui de 3 secondes sur Moins. Par circuit, avec le thread de décodage actif : Mute City (`st01`) n'a aucune erreur en quatre
    courses de trois runs (`04b2d1e`, `fa48ab3`, `2a49ae4`), Green Plant: Intersection (`st10`) en a dans deux courses sur trois (`92763ac`, `2a49ae4`), Dragon Slope (`st21`, `fa48ab3`) 7 dans sa course ; avec
    le thread coupé, aucune sur Mute City ni sur Green Plant (`aa99710`). Le propriétaire confirme : pas d'écran noir sur Mute City. Les listes qui cassent viennent du code d'affichage propre au circuit, pas des
    machines ni du HUD.
  - Le prochain correctif (pas encore exécuté sur la console) se place là où passe tout appel de liste, l'écrivain FIFO du port (`gx_fifo.c`) : un octet 0x40, puis la correspondance d'un pointeur avec une adresse GX
    (`fzgx_gx_fifo_note_address`, appelée par `fzgx_gx_addr`), puis cette même adresse, puis une taille de 16 Ko au plus, c'est le CALL_DL écrit par le code du jeu ou par `GXCallDisplayList`, et l'écrivain le remplace
    par les octets de la liste, copiés à l'appel, si bien que le thread de décodage ne lit plus une mémoire que le jeu a réutilisée. Tout le reste, les listes plus grandes et les appels faits pendant l'enregistrement
    d'une liste restent tels qu'écrits. Les tests (`tests/test_gx_api.c`, sous ASan, UBSan et TSan) vérifient les deux écrivains avec la mémoire de la liste écrasée de bruit après l'appel, et un octet de donnée 0x40
    suivi d'une correspondance d'adresse qui n'est pas un appel ; celui de la séquence brute échouait avant le changement. La ligne de log `gx display lists in 2 s` compte les listes copiées et celles laissées en
    appels, ce qui montre le coût et ce que la limite de 16 Ko laisse de côté.
  - Le bouton Z : le backend manette journalise maintenant le mot de boutons propre à la Switch à chaque changement (`pad: port 1 Switch buttons 0x.. -> 0x..`, 400 lignes au plus). Dans le run de `2a49ae4`, la
    console a rapporté A, B, X, Y, L (une fois), ZL, ZR, plus, moins et la croix, et jamais R (bit 7), alors que le propriétaire a appuyé sur R au menu et en course : le R de la Switch, que la table envoie au Z de la
    GameCube, n'arrive pas à l'application, donc ce n'est pas la table qui le perd (elle a été relue dans l'ELF construit : R vers Z). Le propriétaire a ensuite confirmé que le bouton R de cette manette est
    celui qui est défectueux : pas de bug du port. L, que la table laisse inutilisé, pourrait porter Z aussi pour une telle manette.
  - Run console de `a0ca2a3` (2026-12-09, 4:3 étiré, échelle EFB 2, thread de décodage actif, 718 s) : aucun `decoder error`, aucun `GPU queue in error state`, aucun `ABORT`, et le propriétaire n'a vu aucun
    écran noir, dans deux courses sur les circuits qui cassaient avant : Green Plant: Intersection (76 s ; cinq erreurs à `2a49ae4`, deux à `92763ac`) et Dragon Slope (86 s ; sept à `fa48ab3`). La ligne des
    display lists montre la copie à l'œuvre dans ces courses : par 2 s environ 62 500 listes copiées dans le flux (151 Mo, 2,4 Ko la liste) et environ 1 190 laissées en appels (29,6 Mo, les listes de plus de
    16 Ko), à 47,0 fps en moyenne (22,6 au pire), contre 46,5 fps mesurés sans la copie : elle ne coûte rien de visible. Les 38 lignes `light frame` tombent toutes hors des courses. Le correctif est confirmé
    sur la console pour ces deux circuits, dont chacun échouait avec le code d'avant. Le run s'est terminé par un crash dans la vue du shop du garage, M-152 (plus bas dans `DECOMP_REQUESTS`) : `fn_1_15BB34`
    range un pointeur dans un emplacement de 4 octets du retail dont les deux voisins `u16`, à +4 et +6, écrasent la moitié haute du pointeur hôte ; le premier usage faute à `far 0xfffff93bcf70`.
  - À `6412a170a` (ronde r740 de la décomp, deux commits, `83efa46a5` et `6412a170a`) : M-152, les deux `u16` du curseur de la boutique du garage (`fn_1_15BB34`, `fn_1_15BBC4`) deviennent deux
    objets réservés à l'hôte, `bg_win_cursor_pos` et `bg_win_cursor_hold`, au lieu de vivre à +4 et +6 de l'objet de 8 octets `lbl_1_bss_8FD60` qui contient maintenant tout le pointeur, avec
    un contrôle à la compilation que l'objet contient un pointeur ; M-150b, une seconde vue fantôme de la famille de M-150 trouvée par les nouveaux audits, `fn_1_A2E5C_SoundData` contient
    `CarPart unk_0[2]` à la place de `u8 unk_0[0x6C0]` (un contrôle en disposition retail que `sizeof(CarPart)` vaut 0x360) ; contrôles de disposition sur `phys.c` pour M-144 (aucun
    changement de comportement, M-144 reste ouvert) ; `cloth.c` et `bg_common.c` recoupés à `fn_1_102FD0` ; hoists de configuration seule de `effect`, `accessory` et `font` ; quatre audits
    ajoutés à la décomp (shadowpad, slotwalk, idxext, ownerwide : classes 45, 48, 49, 50). Le second commit n'ajoute que M-152 et la classe 50 aux docs de la décomp. Probe 3 861 sur 3 863 sur les
    deux cibles (les deux mêmes échecs ; `collapsed` 308 sur 309 et `tu_split` 79 sur 79 après le recoupage, 305 sur 306 et 82 sur 82 avant), abi-check 885 (inchangé : 463 `data`, 398 `benign`,
    20 `unparsed`, 3 `void_return`, 1 `struct_by_value`), analyse de liens sans doublon fort (31 objets retail stockés plusieurs fois, comme avant). Un run Ryujinx avec le build heapcheck
    (`5f0c6b8-dirty`, 16:9, la carte de Ryujinx a l'option activée dans son propre fichier, donc `wide mode` vaut 1 une fois la carte lue) : le `GP WAIT Timeout` à l'image 374 (16,5 s), le chemin
    de reset du jeu et `Shutdown complete` à 17,1 s, sans faute, sans `decoder error`, sans `light frame`, sans `heap N failed its check`. Le timeout a maintenant touché 4 des 6 runs Ryujinx depuis
    la r710 (r710, r730 run 1, r740, r750 ; pas r720 ni r730 run 2). Ryujinx ne dessine ni la boutique du garage ni une machine personnalisée, donc M-152 et M-150b ne sont pas exercés : la
    console tranche. Aucune source du port n'a changé par la ronde elle-même.
  - À `e1540c47c` (ronde r760 de la décomp, deux commits, `cab93496e` et `e1540c47c`) : M-153 est analysé sans cause hôte prouvée (la décomp documente un test et une trace), et un défaut trouvé en
    chemin est corrigé, `fn_10_4D78` de `sel.c` lisait `unk_B0`, `unk_C0` et `unk_D0` au-delà du pointeur de circuit élargi, maintenant aux décalages de l'hôte (`SEL_PAST_A4`) ; M-154 est analysé lui
    aussi sans cause hôte prouvée, et la décomp remet au port un patch de trace réservé à l'hôte pour chacun (trace M-154 v3 sur `memcard.c` et `ghost.c`, traces M-153 sur `sel.c`, non commités,
    compilés dans un worktree de travail). Le second commit applique 66 hoists de configuration seule (4 372 unités, 0 objet différent, `16 files OK` sur GFZE01 et GFZP01) et tranche l'arriéré
    d'audit de 164 clés, avec deux défauts hôte : `fn_1_13354C` de `sel_static_disp.c` lisait la table de mots `u32` `lbl_1_rodata_8700` comme des `s16`, ce qui échangeait la largeur et la hauteur des
    bandes des panneaux (maintenant `u16[32]` dans `lbl_1_rodata_83C0.c`), et `adx_sje.c` écrivait l'en-tête ADX en ordre natif là où `adx_dcd.c` le lit en gros-boutiste, ce qui casse le son des
    films d'`ADXT_InsertHdrSfa` (maintenant stocké en gros-boutiste). Gardes côté hôte : `fn_1_1304C` de `som.c` refuse un `dst` NULL (tas 2 plein, M-105) et `fn_8006A3DC` d'`arc.c` renvoie 0 pour
    un `src` NULL ; `fn_10_21C20` lit `lbl_10_data_1E80` comme des lignes de six pointeurs (l'ancienne vue dépassait de 816 octets un objet hôte de 1 632 octets, comportement indéfini seulement).
    Rien de cela n'a tourné sur la console. Probe 3 861 sur 3 863 sur les deux cibles (les deux mêmes échecs ; `collapsed` 374 sur 375, `tu_split` 49 sur 49 et `tu_whole` 27 sur 27 après les hoists,
    308 sur 309, 79 sur 79 et 63 sur 63 avant), abi-check 885 (inchangé, seuls les numéros de ligne bougent), analyse de liens sans doublon fort (31 objets retail stockés plusieurs fois, comme
    avant). Un run Ryujinx avec le build heapcheck (`46249c6-dirty`, 16:9) : 74 fichiers ouverts, image 374 à 23,3 s, le `GP WAIT Timeout` à 24,5 s, le chemin de reset du jeu et `Shutdown complete`
    à 26,5 s, sans faute, sans `decoder error`, sans `light frame`, sans rapport `heapcheck: heap N corrupt` (la ligne `mem:` montre les tas 2 et 3 en `failed its check`, comme à chaque run depuis
    les runs console du 2026-12-06 ; expliqué à `b0bbc69ae` : ces tas sont détruits à la fin d'un mode avec `size = -1` (`fn_80009064`), et `OSCheckHeap` signale un tas mort avec ce texte, sans gravité ; la ligne `mem:` du port dit maintenant `heap N not created`). Le timeout a maintenant touché 5 des 7 runs Ryujinx depuis la r710 (r710, r730 run 1, r740, r750, r760). La question
    ouverte du pair, une lecture NULL dans `fn_1_8B9B8` de `car.c` quand `lbl_1_bss_6D838` est NULL alors que `lbl_1_bss_3BE0` ne l'est pas, demande d'abord une ligne de log : pas encore ajoutée.
    Aucune source du port n'a changé par la ronde elle-même.
  - À `5e648b9c5` (un commit après `e1540c47c`) : M-154, `fn_1_E9BA8` (le lanceur à chaque image du ghost) appelait la seconde table de gestionnaires de l'hôte, `lbl_1_data_3E434`, là où le retail indexe la première (`lbl_1_data_3E358 + 0x98`, `lbl_1_data_3E3E4` plus 12 octets) ; les 17 fonctions de la première table, dont `fn_1_ECE04` et `fn_1_EEB44` (l'enregistreur, qui met le mot « image enregistrée » qu'attend `fn_1_EF5E0`), n'étaient pas du tout dans le jeu lié, donc aucun fichier de ghost ne pouvait être créé. Trouvé côté port à partir de la table des symboles du build de trace, confirmé côté décomp sur l'assembleur du retail, corrigé pour l'hôte seulement (branche MWCC inchangée) ; un balayage des autres alias hôte `pool_native` n'en a trouvé aucun autre de faux (classe de bug 52). Pas exécuté sur la console. Probe 3 861 sur 3 863 sur les deux cibles (inchangé, avec les mêmes nombres d'unités), abi-check 885 (inchangé, le numéro de ligne d'une ligne de `ghost.c` bouge), analyse de liens sans doublon fort. Un run Ryujinx avec le build heapcheck (`46249c6-dirty`) : image 374 à 17,1 s, le `GP WAIT Timeout` à 18,2 s, le chemin de reset du jeu et `Shutdown complete` à 19,0 s, 74 fichiers ouverts, sans faute ; le timeout a touché 6 des 8 runs Ryujinx depuis la r710 (la r760 deux fois). Ryujinx ne sauve pas de ghost : la console tranche.
  - Run console du build de diagnostic r760 (2026-12-10, `46249c6-dirty` lié à 12:40Z, deux logs, Time Attack) : le « scan qui s'arrête après 71 fichiers » du premier log de sauvegarde de ghost était le plafond de log du port lui-même (`CARD_LOG_MAX`, 300 lignes, maintenant 3000 ; le `BUTTON_LOG_MAX` du log du pad, 400 événements, s'arrêtait avant les sauvegardes, maintenant 3000). La sauvegarde du replay marche ; le menu des ghosts tourne et revient, aucun fichier de ghost n'est créé et le jeu reste en mode 2 sous-mode 36 (M-154). Clefs de shader : les deux logs contiennent 26 clefs TEV et une clef XF que le pack n'avait pas (`make spec-keys` les a fusionnées dans les fichiers de clefs du build, hors de l'arbre) ; l'une, `tev fab578431ed46942`, n'avait jamais été journalisée, sur l'écran des résultats du Time Attack. En Time Attack l'écran Machine Settings n'affiche pas non plus le grand modèle (M-153) : le log ne contient que des visites Time Attack, donc la comparaison Practice et Grand Prix reste à faire.
  - À `b0bbc69ae` (un commit après `5e648b9c5`) : M-155, `car.c` indexait la table des voitures `lbl_1_bss_6D838` avec des paramètres `u32` que les appelants alimentent avec -1 (mode caméra 5, aucune voiture
    suivie, met `unk_6 = -1` ; le retail lit l'emplacement avant la table, sans effet) ; en LP64 l'argument s'étend par zéro et l'adresse tombe à 4 Gio fois 0x640. Le côté décomp a ajouté `CAR_SLOT(i)` (identité
    sous MWCC, `((s32)(i))` sur l'hôte) aux 7 fonctions concernées (classe de bug 53). Probe 3 861 sur 3 863 et abi-check 885 inchangés (un numéro de ligne de `car.c` bouge), rien de changé à l'édition de liens ;
    le run heapcheck sur Ryujinx atteint l'image 374 et rencontre le `GP WAIT Timeout` connu (7 runs sur 9 depuis r710), 74 fichiers ouverts, aucun fault. Non exécuté sur la console.
  - Run console du build diag v4 (2026-12-10, `46249c6-dirty` lié à 16:20Z, log `console_dec10_e.log`, avec la décomp `5e648b9c5`) : la sauvegarde du ghost marche (`EEB44-first-frame`, `EF5E0 -> CREATE`,
    `CARDCreateAsync` de `gho_e.bin`, retour au menu), M-154 confirmé. Lire le replay de la course Time Attack plante au bout d'environ 35 s : `fn_1_862A8` (`car.c:5366`) prend l'indice de voiture en `u32`
    et `fn_1_11ABC` (caméra live) lui passe -1, donc l'accès est `base + 0xffffffff * 0x640` (M-155, prouvé par les registres, demandé à la décomp). Le propriétaire signale que le grand modèle de machine manque
    toujours en Practice et en Time Attack (M-153, ouvert, les traces sont chez le côté décomp ; le run n'a pas visité le Grand Prix). 18 clefs tev et 1 clef xf étaient nouvelles et sont fusionnées dans les fichiers de clefs (hors de l'arbre).
  - Run console du build diag v5 (2026-12-10, `46249c6-dirty` lié à 18:31Z, log `console_dec10_f.log`, décomp `b0bbc69ae` avec les traces M-153 et le détecteur `fn_1_8B9B8`) : le replay Time Attack ne plante plus (M-155 confirmé).
    Le grand vaisseau manque toujours en Practice alors que `fn_1_131C08` atteint son appel de dessin avec la machine d'origine (trois fois, aucune sortie anticipée). Machine Settings depuis le Grand Prix s'est terminé sur
    `GPU queue in error state` à l'image 11123 et `ABORT 0x367`, 0,4 s après la première image de l'écran (ouvert). Cinq nouvelles clefs `tev` fusionnées (1 635 lignes dans le fichier de clefs, hors de l'arbre).
  - Run console du build diag v6 (2026-12-10, `46249c6-dirty` lié à 19:03Z, log `console_dec10_g.log`) : Practice puis Grand Prix dans un même run. Le grand vaisseau manque en Practice et s'affiche en Grand Prix, avec des
    traces des appels du jeu identiques dans les deux (M-153, ouvert : la différence est en aval, dans la copie EFB, le sprite ou l'état GX). Pas de faute GPU cette fois (Machine Settings du Grand Prix a mené à une course), donc la
    faute du run précédent est intermittente (ouvert). Aucun message `OSCheckHeap` et aucune ligne du détecteur `8B9B8` ; la ligne `mem:` dit `heap 3 not created`. Quatre nouvelles clefs `tev` fusionnées (1 639 lignes dans le fichier de clefs, hors de l'arbre).
    Le build diag v7 ajoute des lignes `[cf]` à `gx_dk.c` (240 au plus par run) : chaque copie EFB de 160x160 texels ou plus avec sa destination, son effacement et son nombre de copies, et les trois premiers draws qui la lisent après chaque copie, avec l'âge de
    l'image, le blend, le viewport, le scissor et le hachage TEV.
  - Run console du build diag v7 (2026-12-10, `46249c6-dirty` lié à 21:02Z, log `console_dec10_h.log`) : le budget `[cf]` (240 lignes) a été dépensé sur la visite de Practice, il n'y a donc aucune ligne du Grand Prix à comparer
    (voir M-153). Le build diag v8 (lié à 21:09Z) n'écrit une ligne `[cf]` que si une copie ou une lecture change (empreinte de ses valeurs) et ajoute une ligne `[cf] summary` toutes les 120 images par grosse image de copie
    (copies et lectures depuis le dernier résumé, dernières commandes de copie et de lecture), si bien que la seconde visite apparaît même quand elle égale la première.
  - Run console du build officiel (2026-12-10, `f7eb053` lié à 21:53Z, log `console_dec10_k.log`, 350 s, une course à la fin) : aucune faute GPU et aucune ligne `OSCheckHeap`. Le propriétaire signale les écrans de
    sélection des pilotes et des machines sous 60 fps et soupçonne des shaders manquants. Mesuré sur les écrans du mode 1, sous-modes 16, 20 et 18 (fréquences d'origine, échelle EFB 1) : 45 à 52 fps avec 1 450 à 1 520 draws et
    environ 100 000 sommets par image ; le fil de décodage est occupé 1 666 à 1 925 ms sur chaque tranche de 2 000 (140 à 176 Mo de commandes en 2 s, environ 18 ms par image), le cache de draws tient 217 à 398 entrées pour
    ces 1 500 draws, le fil de rendu passe 12 ms par image (350 textures hachées, 4,8 Mo, 2,6 à 2,9 ms ; recherches de shaders 2,3 ms) et le GPU 12 à 14 ms : le fil de décodage est donc la limite ; pourquoi il est lent sur cet
    écran n'est pas prouvé (le profil de l'option de débogage « GPU profile » le dirait). Shaders : 31 nouvelles clefs `tev` (4 lignes de log chacune), 8 lignes avant les écrans de sélection et les autres dans la course,
    fusionnées dans le fichier de clefs (1 669 lignes, hors de l'arbre) ; 34 213 états de la run ont été dessinés avec la variante all-divides ; aucune des 31 clefs n'est apparue pendant les écrans de sélection eux-mêmes, donc
    des shaders manquants n'expliquent pas leur cadence.
  - Plantage console du build officiel (2026-12-11, `f7eb053` lié à 21:53Z, log `console_dec11_a.log`, masque de débogage 0x1004 = profil GPU actif) : une data abort dans le **fil de rendu**, 4 ms après que le propriétaire a
    appuyé sur A dans le menu principal et que le jeu a commencé à lire `fze.sel.rel` (`CRASH exception 0x101: far 0x529ff4bc0, esr 0x92000007`, une faute de traduction au premier octet de la source : `x1` = `x4` = `x19` = far,
    `x2` = 0xf300 = 62 208 octets). Le build que le stamp nomme a été reconstruit depuis son commit (son ELF avait été écrasé par l'édition de liens de la ronde suivante ; l'ELF est maintenant gardé dans
    `$BUILD_DIR/elf/f7eb053.elf`) : `hash_part` <- `fzgx_tex_hash` (`gx_texture.c:332`) <- `texture_handle` (`gx_dk.c:1309`, le hachage qui suit le décodage et le téléversement d'une texture vue pour la première fois) <-
    `render` <- `thread_main`. `readable()` avait accepté les octets (une source qu'il refuse est dessinée en blanc), donc la mémoire a été libérée après ce contrôle et avant le hachage, quelques millisecondes plus tard.
    Des logs plus anciens (2026-12-04 à 2026-12-09) contiennent des lignes `not mapped memory, drawn white` pour des sources de ces mêmes 62 208 octets à des adresses invitées voisines de 0x00410c60 : la mémoire d'un objet
    éphémère est donc déjà connue pour disparaître sous le rendu. Quelle libération a lieu n'est **pas prouvé** (le log n'a aucune ligne pour elle) ; le propriétaire l'a vu une fois. Ouvert. Atténuation appliquée, non exécutée
    sur la console : `texture_handle` copie la source (et sa palette) juste après le contrôle `readable()` et décode et hache la copie, ce qui réduit la fenêtre du décodage et du téléversement à la copie ; la fenêtre n'est pas
    fermée, et le hachage d'une texture revue (après `GXInvalidateTexAll`) lit toujours la mémoire du jeu directement. Une course : pas de test hôte.
  - Tests console des écrans de sélection (2026-12-11, `2d6b1b0` lié à 23:16Z, logs `console_dec11_b.log` fréquences d'origine et `console_dec11_c.log` Clocks = boost, tous deux avec le profil GPU actif, Practice puis la sélection du
    mode 1 sous-modes 14 à 16 et 20) : aux fréquences d'origine 48 à 52 fps avec le fil de décodage occupé 1 636 à 1 923 ms sur chaque tranche de 2 000 ; **en boost (CPU 1785 MHz) 56 à 60 fps (59,9 à 60,3 sur la plupart des fenêtres)
    avec le fil de décodage à 1 308 à 1 498 ms**, donc l'écran est limité par le CPU et le boost le règle presque. Le profil de décodage aux fréquences d'origine (sous-mode 16, par image, 97 à 104 images) : 18,3 à 19,1 ms = décodage
    des sommets 6,7 à 7,0, construction d'état 2,4, pack 2,1 à 2,2, format 0,9, BP 0,8, recherche de cache 0,4 et copie d'un succès 0,7, autres 2,6, pour environ 10 800 draws par image de 49 200 sommets décodés (55 800 packés) dont
    405 seulement touchent le cache de draws (les draws de moins de 12 sommets ne sont pas mis en cache), 1 590 constructions d'état par image dont 1 500 nouvelles. Shaders : le fichier de clefs tient maintenant 1 671 clefs tev
    (2 nouvelles dans ces trois logs) ; avec les 31 clefs de la ronde précédente, la run a utilisé 2 677 shaders spécialisés et dessiné 1 état avec la variante all-divides (34 213 avant), donc des shaders manquants ne sont pas
    derrière la cadence. Le plantage du log précédent ne s'est pas répété dans ces deux runs (aucune ligne `CRASH`) ; deux runs ne prouvent rien sur une course.
  - Décodage des sommets sur les écrans de sélection (2026-12-11, lecture de `gx_gp.c` et `gx_frame.c`, banc hôte, rien lancé sur la console pour l'instant). Ce que fait le code par sommet : `decode_draw_packed` copie les 132 octets
    de `pproto` puis fait un appel de convertisseur par attribut du format ; `pack` n'est que le `memcpy` de ces sommets dans le tableau de sommets de la frame plus l'écriture des indices. Les chiffres de la console
    (décodage des sommets 6,7 à 7,0 ms pour 49 200 sommets et 10 800 draws, environ 142 ns par sommet et 650 ns par draw) sont dans le rapport du banc hôte (environ 18 ns par sommet sur x86) de 8, le même que celui de la
    construction d'état (7,7), donc aucun défaut caché dans ce poste **si** le format de l'écran ressemble à celui du banc (position et normale f32 x3, couleur, texture f32 x2, direct), ce qu'on ne sait pas. Pour tenir 60 fps
    aux fréquences d'origine, le fil de décodage doit perdre environ 3 ms par image de 18,5, si bien que le seul décodage des sommets (7 ms) devrait perdre 45 % : il n'y arrivera peut-être pas seul. Le détecteur du prochain
    run console : tant que le profil GPU est actif, des lignes `gx vertex format N` (6 au plus toutes les 2 s, les plus dessinés d'abord) donnent chaque format de sommet de la fenêtre avec ses draws, ses sommets et le temps de
    décodage par draw et par sommet (`fzgx_dp_formats_take`, testé sur l'hôte ; la première version oubliait le chemin non empaqueté et le test l'a vu) et signalent le chemin `complex` (NBT à trois indices), qui exécute
    `decode_vertex` et un pack par sommet. Ce n'est pas une optimisation : rien n'est spécialisé tant que les formats ne sont pas connus. `bench-gx-decode` prend une période de matrice et un opcode de draw
    (`10800 4 50 0 1 7 0x80` est la forme de l'écran) ; ses temps hôte étaient bruités sur une machine occupée.
  - Run console du build diag v10 (2026-12-11, `2d6b1b0-dirty` lié à 00:09Z, log `console_dec11_d.log`, fréquences d'origine, profil GPU actif) : l'écran de sélection (mode 1 sous-mode 16) tournait à 46 à 47 fps avec le
    décodage à 19,9 à 20,8 ms par image, et les lignes `gx vertex format` disent ce qu'il dessine : **tous les formats sont des s16 directs, aucun ne prend le chemin complexe** : position s16x3 et normale s16x3 avec un, deux
    ou trois jeux de coordonnées s16x2, sans couleur (six formats couvrent environ 85 % des draws : sur 2 s environ 360 000 draws de position + normale + 3 jeux à 790 ns le draw et 162 ns le sommet, 315 000 de position + normale
    + 1 à 542 ns et 122 ns, 160 000 de position + normale + 2 à 695 ns et 140 ns, puis trois formats de 26 000 à 29 000 draws ; 4,4 à 5,9 sommets par draw). Chaque jeu de coordonnées ajouté coûte environ 20 ns par sommet,
    donc un sommet vaut environ 62 ns de travail fixe (la copie de 132 octets du sommet prototype, la boucle d'opérations) plus 20 ns par attribut. Un décodeur en ligne droite pour exactement ce format a été écrit
    (`decode_draw_s16`, `vfmt_entry.s16_ntex` ; la même arithmétique que `convert()`, entier en flottant puis l'échelle) : `test_s16_path` (les trois nombres de jeux de coordonnées, les fractions de chaque attribut, le chemin
    générique pour une couleur) le compare au bit près au décodage de référence par `run_fifo` et compte les draws qui l'empruntent (`fzgx_dp_stats.s16_draws`) ; un test d'équivalence, donc il passe aussi sur l'ancien code et
    le dit par le compteur. Chiffres de l'hôte, pris pendant que la machine était chargée par un autre travail (charge 17) et donc de piètre valeur : environ 15 % d'une image de 10 800 draws de quatre sommets, rien sur des draws de
    399 sommets ; si le Cortex-A57 gagne davantage (il paie chaque appel indirect) est à la console de le dire. Le build diag v11 (lié à 00:24Z) le porte : les mêmes lignes `gx vertex format` donnent le temps par sommet à comparer
    aux 122, 140 et 162 ns ci-dessus, et la ligne de profil compte les draws sur la voie.
  - Run console du build diag v11 (2026-12-11, `2d6b1b0-dirty` lié à 00:24Z, log `console_dec11_e.log`, mêmes conditions que le run du v10 : fréquences d'origine, profil GPU actif, écran de sélection du mode 1 sous-mode 16,
    aucun `CRASH`) : **la voie s16 marche et divise le temps des sommets par deux environ**. Par sommet, v10 puis v11 : 162 -> 89 à 91 ns (position + normale + 3 jeux de coordonnées), 122 -> 63 à 65 ns (+ 1), 140 -> 77 à
    81 ns (+ 2) ; par draw 790 -> 422 à 445 ns, 542 -> 281 à 298, 695 -> 385 à 426. Le poste de décodage des sommets passe de 6,7 à 7,6 ms à 4,5 à 5,3 ms par image, le décodage total de 19,9 à 20,8 ms à 16,5 à 17,1 ms sur la
    même scène (10 750 à 10 840 draws, dont 9 650 à 9 707, 89 à 90 %, sur la voie ; la scène montre ensuite 11 800 à 12 100 draws et tourne à 18,2 à 19,0 ms), et la cadence de 46 à 47 à 52,6 à 58,9 fps (50 à 52 sur la scène
    plus lourde). Les minuteries du profil coûtent 1,7 à 1,8 ms de ces chiffres, donc un run sans profil devrait être encore plus rapide ; sa cadence n'a pas été mesurée avec ce build. Reste dans les 17,1 ms (première scène) :
    décodage des sommets 4,7, autres 2,7, construction d'état 2,5 (1 510 de ses 1 594 constructions font un état neuf), pack 2,4 (le `memcpy` des sommets et l'écriture des indices), format 1,1, copie d'un succès du cache 0,7, BP 0,7,
    XF 0,4, recherche de cache 0,4, attente 0,4, triangulation 0,3. Une fenêtre du v10 affiche 21 669 draws par image contre 10 800 dans ses voisines : un compteur lu au mauvais moment, pas un décodage doublé (ses nombres de
    sommets sont normaux).
  - Le reste du décodage (2026-12-11, lecture de `gx_frame.c` et `gx_gp.c`, `gprof` du banc hôte sur la forme de l'écran ; les chiffres console sont ceux du run du diag v11). Deux travaux refaits pour rien, maintenant évités :
    (1) `vfmt_get` (le poste `format`, 1,1 à 1,3 ms pour 10 800 draws) reconstruisait la clef de 28 octets et la comparait à chaque draw ; `gp->cp_serial` (une écriture CP qui change une valeur) lui permet maintenant de rendre
    l'entrée telle quelle quand rien n'a changé (`fzgx_dp_stats.fmt_reused`) ; (2) `begin_draw` exécutait tout `state_from` (`fzgx_tev_pack` seul pesait 17,7 % du profil hôte) à chaque changement du numéro de série d'état, y compris pour un seul mot de matrice de position, que le record ne contient pas : l'éviter par `bp_serial` et `xfreg_serial` (test hôte, contrôle VERIFY, 10 à 15 % d'une image où seules les matrices changent) a été essayé puis RETIRÉ après le run du diag v12 : la console n'a gardé le record que 0 fois sur 1 431 constructions (3 sur 694 dans une autre fenêtre), parce que 18 362 écritures BP par image (7 926 sans effet) changent les registres qu'il lit avant presque chaque draw. Seule la réutilisation du format de sommet reste (`fzgx_dp_stats.fmt_reused` ; la ligne de profil l'imprime). Non fait, avec les chiffres qui les désignent : le `memcpy` des sommets dans la frame (pack 2,4 ms), la copie
    du record d'état de 768 octets et du bloc XF de 3,3 Ko pour chaque état neuf, et les 2,7 ms que les postes ne couvrent pas.
  - Run console du build diag v12 (2026-12-11, `9017a5f-dirty` lié à 01:24Z, log `console_dec11_f.log`, 29 s, fréquences d'origine, profil GPU activé, masque de debug 0x1004) : le run se termine sur la sélection du pilote et de la machine (mode 1 sous-mode 16) par `GPU queue in error state at the display copy of frame 957, 1505 draws recorded (last submitted: frame 956, 1505 draws)` et `ABORT result 0x367`, 0,26 s après la dernière fenêtre de perf (52,3 fps, GPU 13,3 ms par frame). C'est la faute du 2026-12-10 (`46249c6-dirty`, Machine Settings, image 11123, 1 507 draws, masque 0x1000) de nouveau : le même message, le même abandon, le même ordre de draws, aucune ligne d'erreur GPU avant elle. Correction (run v13 ci-dessous) : le run du 2026-12-10 n'avait PAS l'option de profil GPU (son log dit `keep_logs` seulement) ; seul celui-ci l'avait. Ouverte, cause non prouvée ; les changements de la v12 ne sont pas suspects sur les preuves (la réutilisation du format de sommet est exactement l'ancienne comparaison de clef, puisque `cp_serial` compte chaque écriture de `gp->cp`, et la réutilisation de l'état a servi 0 fois sur 1 431 constructions de cette fenêtre), et la première faute avait eu lieu sur un build sans eux. Les fautes ont en commun une frame d'environ 1 500 draws, juste après la première image de l'écran. La mémoire de commandes est exclue par lecture : la bibliothèque de release abandonne avec `DkResult_OutOfMemory` (2359-0003) quand un tampon de commandes est plein et n'appelle jamais `cbDebug`, alors que cet abandon est un `DkResult_Fail` (description 1) de `dkQueueAcquireImage` (symbolisé avec l'ELF du build, `render` à `gx_dk.c:2336`), manière dont la bibliothèque de release signale une faute du canal GPU. Détecteur ajouté dans le diag v13 : les événements des quatre dernières frames soumises (draws, copies EFB, modules de shader chargés, textures nouvelles dans le pool et réécrites, taille du pool) sont journalisés juste après toute ligne `GPU queue in error state`, pour voir si la faute suit un chargement de shader, une création de texture ou une copie. Reste à faire : un run du même écran sans l'option de profil.
    Le décodage sur l'écran de sélection (la première fenêtre lourde, 1 433 draws par frame) : run 15,5 ms contre 16,5 à 17,1 ms (scène légère) et 18,2 à 19,0 ms (scène lourde) du log v11 ; format 0,8 ms (v11 1,1 à 1,3). La réutilisation du format de sommet marche (9 757 réutilisations pour 9 558 draws par frame, comptées par appel) ; celle de l'état non : 0 gardé sur 1 431 constructions, 3 sur 694 dans une autre fenêtre, parce que 18 362 écritures BP par frame (7 926 sans effet) changent les registres que lit l'enregistrement avant presque chaque draw. C'était du poids mort (deux compteurs, un enregistrement de travail et une branche VERIFY) et c'est retiré (diag v13). 52,3 fps avec le profil actif aux fréquences d'origine (v11 : 53 à 59).
  - Run console du build diag v13 (2026-12-11, `9017a5f-dirty` lié à 06:44Z, sur la décomp `393435981`, logs `console_dec11_g.log` avec le profil GPU et `console_dec11_h.log` sans) : le premier run se termine sur la sélection du pilote et de la machine par `GPU queue in error state at the display copy of frame 1487, 1507 draws recorded (last submitted: frame 1486, 1507 draws)` et `ABORT result 0x367`, 1,4 s après que l'état du jeu lit mode 1 sous-mode 16 et environ 1 s après la première fenêtre à 1 300 draws. Le journal d'événements des quatre frames d'avant est quatre fois le même : 1 505 à 1 507 draws, 2 copies EFB, 0 module de shader chargé, 0 texture nouvelle dans le pool et 1 réécrite, pool 23 313 Ko : ni chargement de shader, ni texture nouvelle, ni remise à zéro du pool (aucune ligne `decoded textures reset` dans le run) dans ces frames ; le journal ne compte pas les nouvelles images de copie EFB, et le dernier compte du log est 32 images. Le second run (profil désactivé, masque de debug 0x1000) est passé deux fois par le même écran, 12 s à 1 475 à 1 517 draws par frame à 54 à 60 fps, et s'est terminé sur la demande de sortie (`game: exit requested`, `Shutdown complete`), sans erreur GPU. Les trois fautes connues (2026-12-10 image 11123 sans le profil, 2026-12-11 images 957 et 1487 avec lui) sont donc toutes venues 0,3 à 1,5 s après la première image de l'écran (la quatrième, plus bas, non), et un seul run propre est la seule preuve sur l'option de profil : il n'est pas montré qu'elle cause la faute (la première n'en avait pas), ni qu'elle est inoffensive. Ouverte, cause non prouvée. Le journal écarte un chargement de shader, une texture nouvelle et une remise à zéro du pool dans les quatre frames avant l'abandon ; il ne dit rien de ce que font les premières frames de l'écran. Prochain détecteur (diag v14, construit, non exécuté) : le journal retient maintenant les 96 dernières frames (environ 1,6 s, la durée des trois fautes), une ligne par suite de frames identiques, chacune avec son âge avant le rapport : draws, modules de shader chargés, textures nouvelles et réécrites (avec l'identifiant et la taille des deux premières réécrites), taille du pool, les images de copie EFB et leur pool (une image nouvelle se voit donc comme un changement), et la destination, la taille et les drapeaux (effacement, format de pixel) des trois premières copies EFB. À faire après son run : plusieurs visites sans le profil pour compter les fautes.
  - Run console du build diag v14 (2026-12-11, `9017a5f-dirty` lié à 06:57Z, log `console_dec11_i.log`, un run, profil GPU désactivé, masque de debug 0x1000) : le run se termine sur la sélection du pilote et de la machine par `GPU queue in error state at the display copy of frame 2499, 1500 draws recorded (last submitted: frame 2498, 1501 draws)` et `ABORT result 0x367`, à sa troisième visite de l'écran lourd, environ 5 s après y être entré. Le journal des 96 dernières frames (le nouveau journal) montre une frame particulière, 1,43 s avant le rapport : la frame 2418, 1 594 draws, 6 modules de shader chargés, 24 textures nouvelles, 5 nouvelles images de copie EFB (32 à 37, 2 080 à 2 400 Ko) et 12 copies EFB, dont des copies de profondeur de 128x128 (drapeaux 0x31) ; toutes les autres frames des 96 se ressemblent : 1 499 à 1 522 draws, 0 module de shader, 1 texture réécrite (id 1133, 4x128), 2 copies EFB (vers 0xcc4ea0 320x224 et vers 0xb98e60 640x480), le pool inchangé ; une texture de plus est réécrite à la frame 2493 (id 1149, 172x32), 5 frames avant la fin. Rien dans les 139 ms avant le rapport ne diffère des 1,4 s d'avant, donc le journal ne désigne aucun événement : la faute est dans ce que contiennent les frames, pas dans ce qu'elles allouent ou chargent. Deux résultats : (1) la faute n'a pas besoin du profil GPU (ce run n'en avait pas, ni le premier du 2026-12-10) ; (2) elle ne vient pas toujours dans la première seconde d'une visite (celle-ci est venue après environ 5 s), donc la remarque « juste après la première image de l'écran » est retirée.
    Les fautes selon les builds, d'après les fenêtres de perf de tous les logs console du 2026-12-09 au 2026-12-11 (l'écran lourd est une fenêtre de 1 400 draws ou plus par frame ; runs et secondes dans ces fenêtres) : builds `f6142cf`, `f7eb053` et `2d6b1b0` : 6 runs, 104 s, 0 faute ; `46249c6-dirty` : 7 runs, 48 s, 1 faute (2026-12-10 image 11123) ; `9017a5f-dirty` (les diags v12, v13 et v14) : 4 runs, 24 s, 3 fautes. Les nombres sont petits (3 sur 4 contre 0 sur 6 donne un p d'environ 0,03 sur les seuls comptes, et les secondes d'exposition diffèrent), mais les trois builds qui fautent partagent ce que les précédents n'ont pas : la réutilisation du format de sommet (`cp_serial`, qui d'après la lecture du code est l'ancienne comparaison de clef), les six clefs de shader ajoutées à la v12 (quatre `tev`, deux `xf`, rien d'inhabituel dans leur taille, leurs registres ou leur scratch : chaque module des deux packs a un scratch par warp de 0, donc le scratch non vérifié de la bibliothèque de release est écarté) et, depuis la v13, la décomp r780 et le journal. Rien ne prouve que cela compte. Vérifié et écarté : la mémoire de commandes (voir plus haut) et le scratch de la file. Ensuite, non fait : une v15 avec deux options de debug, `uber_only` (tous les états avec l'ubershader, aucun module spécialisé) et `no_fmt_reuse` (l'ancienne comparaison de clef à chaque draw), pour qu'un seul NRO puisse tourner sur le même écran avec chacune activée, puis avec les deux éteintes.
  - Run console du diag v17 avec `desc_rewrite` (2026-12-11, `7106e1b-dirty` lié à 08:31Z, log `console_dec11_v.log`, masque 0x9000 : `desc_rewrite` et `keep_logs`, saut d'images auto, profil GPU éteint) : aucune erreur GPU, sortie sur la demande de sortie. 6 visites, 108 s, 6 351 images dessinées dans des fenêtres de 1 400 draws ou plus, 47 à 60 fps. La prédiction était une faute ; il n'y en a pas eu (0,2 % de chances avec le 0,64 par visite de la référence). L'erreur est dans le test : `desc_rewrite` ne ramène pas l'ancien comportement. L'ancien `write_descriptor` appelait `dkImageDescriptorInitialize` et `dkSamplerDescriptorInitialize` sur la mémoire même du jeu de descripteurs ; le code de la v17, avec ou sans l'option, construit les deux descripteurs à part et copie les octets finis (l'option ne fait que supprimer la comparaison, donc les mêmes octets sont écrits de nouveau). Écrire les octets qui sont déjà là ne peut pas montrer un descripteur à moitié écrit quel que soit l'ordre des écritures, donc ce mode ne peut pas fauter par ce mécanisme, et il n'a pas fauté. Ce que disent les deux runs de la v17, c'est qu'aucun run du build au nouveau chemin d'écriture n'a fauté (11 visites, 12 097 images dessinées, 0,001 % avec le taux de la référence), contre 8 fautes dans 10 runs rapides des builds à l'ancien (`7106e1b`, v12 à v16). Entre les deux, seuls changent ce chemin d'écriture et les deux compteurs de descripteurs du journal, donc l'initialisation sur place des descripteurs, qui peut passer par des valeurs invalides en route vers les octets finaux, est la cause probable : non prouvée, faute du run du même build avec l'ancien chemin remis. Ensuite : le diag v18 (puce suivante) avec une option de debug `desc_inplace` qui rétablit les anciens appels (les initialiseurs sur le jeu de descripteurs), le chemin par défaut restant le nouveau ; six visites avec elle doivent fauter si c'est la cause.
  - Diag v18 (2026-12-11, `7106e1b-dirty` lié à 10:28Z, md5 `c1d1ab7e6d714256783897839cf3df90`, déposé sur la console et relu ; son run est la puce suivante) : le build de la v17 plus une option de debug `desc_inplace` qui remet l'ANCIEN `write_descriptor` : `dkImageDescriptorInitialize` et `dkSamplerDescriptorInitialize` appelés sur la mémoire même du jeu de descripteurs, celui que lit chaque image en vol (le log dit `gx_dk: descriptors initialised in place in the set the GPU reads (debug option desc_inplace)` ; le journal compte chaque appel comme un descripteur écrit). Sans l'option le nouveau chemin (construit à part, écrit seulement s'il diffère) reste le défaut, donc la même NRO porte les deux : c'est l'A/B que le `desc_rewrite` de la v17 n'était pas. Elle a été liée avec les clés shader du build v17 (`tev_keys.txt` 1 675 et `xf_keys.txt` 328 clés, les copies d'avant la fusion du 2026-12-11 ; les packs sont octet pour octet ceux de la v17, md5 `d98568ea…` et `4eb780c2…`), pas avec les clés fusionnées, pour que seul le chemin des descripteurs diffère. À lancer : `desc_inplace` activée (« next run only » ou « always »), keep_logs activée, les écrans de sélection du pilote et de la machine du Grand Prix à plein régime ; la prédiction est une faute entre 1 et 12 s d'une visite, environ 0,64 par visite, donc six visites sans faute joueraient contre la théorie des descripteurs (0,2 % de chances avec ce taux) et la cause serait ailleurs que dans ce que le build v17 a changé (rien que le chemin d'écriture et deux compteurs du journal).
  - Run console du diag v18 avec `desc_inplace` (2026-12-11, `7106e1b-dirty` lié à 10:28Z, log `console_dec11_w.log`, 47 146 octets, masque 0x21000 : `keep_logs` et `desc_inplace`, le log dit `descriptors initialised in place`, `frame skip off`) : une faute du GPU, `GPU queue in error state at the display copy of frame 441, 453 draws recorded (last submitted: frame 440, 413 draws)` puis `ABORT result 0x367`, 9 s après le lancement, à la première visite de l'écran de sélection du pilote et de la machine (état mode 10 submode 156 ; environ 1,1 s après les premières images dessinées de l'écran). Les images 375 à 440 tournaient à 60 fps avec 207 à 1 046 draws et 0 copie d'EFB, et presque chacune réécrivait sur place une texture de 16x16 (id 648 ou 652). Le journal : l'image 440 a chargé 7 modules de shader, 23 textures neuves et 2 réécritures, 25 descripteurs écrits, pendant que l'image 439 (361 draws, 6 descripteurs écrits) était en vol ; pendant les 60 images d'avant, un descripteur par image avait été écrit sans faute. Le détecteur des listes d'affichage : 62 listes lues par le décodeur, 0 changée. Lecture : avec l'ancienne initialisation sur place la faute revient dès la première visite, là où le nouveau chemin d'écriture avait 0 faute en 11 visites (v17, runs u et v) et les anciens builds 7 en 11. Cela désigne le chemin d'écriture des descripteurs, mais c'est une visite, avec une NRO autre que celles de la v17, et un réglage diffère : ce run avait `frame_skip` coupé (tous les autres `auto`, `half` dans deux), donc le test n'est pas clos. Pour le clore, la même NRO v18 avec le saut d'images `auto` : `desc_inplace` coupée pendant six visites (le nouveau chemin doit rester propre), puis `desc_inplace` activée pendant six visites (elle doit fauter à environ 0,64 par visite).
  - Runs console du diag v18, la même NRO, saut d'images `auto` (2026-12-11, `7106e1b-dirty` lié à 10:28Z, logs `console_dec11_x`, `_y` et `_z` ; une visite est une entrée dans le mode 1 sous-mode 16) : (x) sans option, 72 s, 2 visites, 2 533 images dessinées dans des fenêtres de 1 400 draws ou plus, 46 à 60 fps, sortie propre ; (z) sans option, 196 s, 6 visites, 8 443 images, 44,5 à 60 fps, sortie propre ; (y) `desc_inplace` activée (masque 0x21000), 98 s, 5 visites, 3 411 images, 46 à 60 fps, puis une faute du GPU à la copie d'affichage de l'image 4971, 1 519 draws, 13,6 s après l'entrée de la cinquième visite, et `ABORT 0x367`. Le journal de cette faute est la signature de l'écran lourd : 1 519 à 1 525 draws, 2 copies d'EFB et la texture 1113 de 4x128 réécrite sur place à chaque image, 59,4 fps dans la dernière fenêtre. Compté en visites, le nouveau chemin d'écriture (défaut) a 0 faute en 19 visites (11 de la v17 et 8 ici), l'initialisation sur place 2 en 6 dans cette NRO (avec le premier run de la v18) et 7 en 11 dans les builds d'avant le saut : 9 en 17 contre 0 en 19 (Fisher unilatéral, 0,0003 ; avec les 0,64 par visite de la référence, 8 visites propres arrivent une fois sur 3 500). Dans cette seule NRO les échantillons sont petits (activée 2 sur 6 contre coupée 0 sur 8, 0,16 ; avec les seuls runs en saut d'images auto, 1 sur 5 contre 0 sur 8, 0,38), donc le contraste à binaire identique est suggestif, pas significatif à lui seul. État de la faute GPU : la cause est l'initialisation sur place des descripteurs d'image et d'échantillonneur dans le seul jeu que lisent toutes les images en vol (une lecture du GPU peut tomber sur un descripteur à mi-initialisation), et le correctif est le chemin construit à part puis copié, maintenant le défaut ; `desc_rewrite`, qui copie les mêmes octets à chaque fois, était propre en 6 visites, donc ce qui compte est l'initialiseur qui écrit sur place, pas une écriture en soi. Appuyé par les logs de la console, pas prouvé par une trace de la lecture elle-même.
  - Runs console du diag v17 (2026-12-11, `7106e1b-dirty` lié à 08:31Z, logs `console_dec11_t.log` et `_u`) : (t) saut d'images `half`, 32 Ko, terminé sur la demande de sortie sans atteindre l'écran (un démarrage, pas de résultat). (u) aucune option, saut d'images auto, masque 0x1000, 222 Ko, le nouveau comportement (descripteurs identiques sautés), à pleine cadence : aucune erreur GPU, sortie sur la demande de sortie (`Shutdown complete`) ; 5 visites, 102 s, 5 746 images dessinées dans des fenêtres de 1 400 draws ou plus, 45 à 60 fps dessinés (médiane 59,3, sur 51 fenêtres ; 381 des 6 096 images du jeu non dessinées sur ces fenêtres, donc le saut auto ne divisait pas la cadence par deux). Avec le 0,64 par visite de la référence asynchrone, cinq visites propres ont 0,6 % de chances, et c'est le 3e run rapide à rester propre (h, q, u) contre 8 fautes ; la cadence du run est au-dessus de celle de la référence (environ 55 à 58), ce qui va avec le travail CPU économisé. C'est la première moitié de l'A/B : le run avec `desc_rewrite`, qui doit fauter si les écritures de descripteurs sont la cause, reste à faire, et seule une faute dans celui-ci (6 visites) avec le nouveau comportement propre en 6 tours fait passer le mécanisme de candidat à résultat. Les comptes de descripteurs du journal ne s'impriment qu'avec une erreur, donc un run propre n'en porte aucun.
  - Clefs de shader (2026-12-11, `make spec-keys` sur les 392 logs de `BUILD_DIR/logs`, les logs console récupérés et les logs de Ryujinx et de build ensemble) : `tev_keys.txt` de 1 675 à 2 443 clefs (768 nouvelles), `xf_keys.txt` de 328 à 340 (12 nouvelles) ; les deux fichiers sont hors de l'arbre. Le NRO construit à partir de `f01ff88` compile un shader spécialisé par clef (puce suivante). Beaucoup de ces clefs viennent des logs plus anciens (2026-12-04 à 2026-12-09, d'autres builds et les runs Ryujinx), donc certaines ne seront peut-être plus demandées.
  - NRO officiel avec les clefs de shader fusionnées (2026-12-11, construit depuis l'arbre propre à `f01ff88`, lié à 13:49Z, stamp `f01ff88` ; les logs `console_dec11_w` à `_z` n'ont ajouté aucune clef : 0 nouvelle sur 2 443 tev et 340 xf) : la construction des packs (uam) a pris 1 232 s. `tev_spec.pack` 25 467 792 octets contre 10 886 208, 3 768 modules contre 2 683, 22 457 Ko de code contre 8 912 ; `xf_spec.pack` 1 646 448 octets, 340 modules, 1 483 Ko ; le NRO 32 828 462 octets contre 18 195 262. L'estimation « environ 46 % en plus » plus haut était fausse : les modules grossissent de 40 % mais le code de 152 %, les modules ajoutés étant plus gros (6,0 Ko de code par module contre 3,4). Le pack passe les contrôles du chargeur lui-même, rejoués à part sur ses octets (magic, version 2, entrées dans l'ordre des hash, offsets dans le fichier, magic DKSH de chaque module : 0 entrée invalide ; code très en dessous de la limite de 256 Mio). Coût, estimé et non mesuré : le process de la console est à 451 sur 3 189 Mio, donc le fichier du pack en mémoire (+14 Mo) et la mémoire de code (+13 Mo) font une petite marche ; la lecture au démarrage a pris 0,14 s pour l'ancien pack à ce débit, donc environ 0,3 à 0,4 s maintenant. Ce que ça apporte : le run x a loggé 62 clefs tev inconnues et 66 332 états dessinés avec la variante tous-diviseurs, le run z aucune ; ces 62 sont dans le jeu fusionné, et beaucoup des autres clefs viennent de logs plus anciens et d'autres builds, donc le gain est borné. Le diag v18 et les runs w à z utilisaient l'ancien pack. Non exécuté sur la console.
  - Runs console du NRO officiel avec les clefs de shader fusionnées (2026-12-11, stamp `cffa91e` lié à 14:12Z, masque 0x1000, saut d'images auto, logs `console_dec11_aa` et `_ab`) : (aa) 25 s jusqu'au premier menu (mode 1 sous-mode 14), le log s'arrête là sans ligne `Shutdown complete` ni ligne de faute, cause de l'arrêt inconnue (le run filmé pour le README). (ab) 701 s, sortie propre, aucune erreur GPU. Démarrage : le pack tev lu et vérifié en 310 ms (136 ms pour l'ancien ; les 0,3 à 0,4 s estimés plus haut se vérifient), 353 ms de la ligne de la mémoire des sommets à `device up` ; le process à 396 Mio au début et 555 Mio au plus, sur 3 189 Mio (451 au plus avec l'ancien pack). L'écran lourd a été visité 5 fois (1 571 images dans des fenêtres de 1 400 draws ou plus, 35 à 60 fps) avec le nouveau chemin des descripteurs et sans faute, ce qui fait 24 visites sans faute en tout (19 plus haut et ces 5). La course (mode 2 sous-mode 36) : 254 fenêtres, médiane 59,9 fps ; les creux à 33 à 35 fps (1 200 à 1 500 draws, à 126 à 134 s et 243 s) ont un GPU à 8 à 12 ms et un enregistrement à 12 ms ou moins, donc ce n'est pas le coût des shaders ; la cause n'a pas été examinée (le profil GPU était éteint). Clefs de shader : 351 des 3 768 modules tev utilisés et 95 des 340 xf ; 8 clefs tev et 1 clef xf n'étaient pas dans le pack, toutes à l'entrée de la course ou quelques secondes après (120 s, 237 à 238 s, 257 s, 414 s), et 43 256 états ont été dessinés avec la variante tous-diviseurs de leur clef. Une clef manquante ne dessine jamais faux : sa variante tous-diviseurs (les mêmes pixels) est essayée, puis l'ubershader ; elle ne coûte que du temps. Les 9 clefs sont fusionnées (`tev_keys.txt` 2 451, `xf_keys.txt` 341), le NRO construit depuis `3d3403f` (arbre propre, lié à 15:37Z, 57 s, 32 872 526 octets, md5 `8f08d5963f261cade838bdbe88e5b050` ; pack tev de 3 778 modules et 22 491 Ko de code, xf de 341 modules, 0 entrée invalide) a été déposé sur la console à 16:38 et relu avec le même md5 ; non exécuté sur la console.
  - Logs de la console (2026-12-11) : les 41 fichiers de log de `/switch/fzerogx/` (`fzerogx.log` et `.1` à `.40`, 7,6 Mo) ont chacun été comparés par md5 aux copies de `BUILD_DIR/logs` (les 41 y sont) et effacés à la demande du propriétaire ; la carte mémoire, `config.ini`, `auto_input`, `disc/` et le NRO sont intacts.
  - Diag v17 (2026-12-11, `7106e1b-dirty` lié à 08:31Z, non exécuté sur la console) : le test du mécanisme des descripteurs ci-dessus. `write_descriptor` construit maintenant les descripteurs d'image et d'échantillonneur à part, les compare aux 64 octets déjà dans le jeu de descripteurs partagé et n'écrit rien quand ils sont identiques (la texture de l'écran lourd réécrite sur place à chaque frame laisse ses descripteurs tranquilles) ; un descripteur qui change est écrit comme avant. Le journal gagne `N descriptors written and N identical rewrites skipped` pour chaque suite de frames. L'option de debug `desc_rewrite` ramène l'ancien comportement (chaque descripteur écrit de nouveau, identique ou non ; le log dit `gx_dk: identical descriptors written again (debug option desc_rewrite)`). L'A/B à pleine cadence, sans saut d'images ni `sync_decode` : six visites sans option (le nouveau comportement) et six avec `desc_rewrite`. Si le mécanisme est le bon, la première série est propre (0,2 % de chances si cela ne changeait rien, avec le 0,64 par visite de la référence asynchrone) et la seconde faute ; si les deux fautent, les écritures de descripteurs ne sont pas la cause. Un descripteur modifié d'une texture qu'une frame précédente lit encore resterait un risque (cela n'arrive pas en régime établi : `desc_written` dans le journal le montrerait). Tests hôte : le nom de l'option se lit (`test_launcher`) ; le reste est du code NX sans test hôte.
  - Run console du décodage asynchrone avec le saut d'images `half` (2026-12-11, `7106e1b-dirty` lié à 08:10Z, log `console_dec11_s.log`, masque 0x1000, saut d'images half, 318 Ko) : aucune erreur GPU, sortie sur la demande de sortie (`Shutdown complete`). 5 visites (suites du sous-mode de l'écran dans les échantillons de 2 s), 164 s, 4 924 images dessinées dans des fenêtres de 1 400 draws ou plus, 28 à 30 fps dessinés (le jeu tourne toujours à 60 : `frames not drawn: 60 of 120`), et le thread de décodage aussi occupé que dans un run de référence (480 flushes et 1 127 ms en 2 s). La concurrence du thread de décodage est donc intacte et le run est propre : avec le taux par visite de la référence asynchrone (0,64), cinq visites propres ont 0,6 % de chances. Tableau des runs depuis la v12, avec leurs fps dessinés dans des fenêtres de 1 400 draws ou plus : fautes à 52 à 59 fps dans f, g, i, j, l, n, p et r (8 runs) ; propres à 54 à 60 fps dans h (700 frames) et q (3 232 frames, 2 visites) ; propres à 3 fps (`uber_only`, k), 27 à 38 fps (`sync_decode`, m et o) et 28 à 30 fps (`half`, s) : 4 runs, 13 visites. Les 8 fautes sont venues à 50 fps ou plus et aucun des 4 runs lents n'a fauté : 1,5 % par hasard (8 fautes parmi les 10 runs rapides, aucune parmi les 4 lents). Lecture : la faute a besoin que le rendu dessine l'écran à pleine cadence, pas du thread de décodage ; la part du thread de décodage dans le résultat de `sync_decode` était de ralentir le jeu.
    Un mécanisme qui colle, d'après la lecture de `gx_dk.c`, non encore montré : à 55 fps l'enregistrement du rendu (environ 12 ms) et le travail du GPU (environ 13 ms) de frames consécutives se chevauchent (période de 18 ms), à 30 fps non (période de 33 ms). `write_descriptor` écrit les descripteurs d'image et d'échantillonneur de chaque texture qu'il envoie dans UN seul jeu de descripteurs de `data_mem` que lit chaque frame en vol. L'écran lourd réécrit une texture sur place à chaque frame (id 1133, 4x128 : `1 rewritten` dans chaque journal), donc à chaque frame le CPU réécrit 64 octets de descripteurs que le GPU de la frame précédente peut être en train de lire ; les octets sont les mêmes, mais si l'écriture n'est pas atomique pour la lecture du GPU (un descripteur vu à moitié écrit, avec une adresse nulle), la lecture est une faute. Non prouvé. Le test est dans le diag v17 (ci-dessous).
  - Run console du diag v16 avec `dl_copy_all` de nouveau (2026-12-11, `7106e1b-dirty` lié à 08:10Z, log `console_dec11_r.log`, masque 0x9000 : `dl_copy_all` et `keep_logs`, profil GPU éteint) : `GPU queue in error state at the display copy of frame 1172, 1519 draws recorded` et `ABORT result 0x367`, 223 frames (4 s) après l'entrée de sa première visite de l'écran lourd, sans aucune liste appelée par adresse dans le run (0 sur 0). L'option copie toute liste à son appel, donc aucune n'est lue en retard, et la faute est venue quand même : les display lists ne sont pas la cause (ni la réutilisation du format de sommet, le profil GPU, la mémoire de commandes et le scratch des shaders, chacun écarté plus haut). Avec le run q, les runs `dl_copy_all` font 3 visites et 1 faute. Ce qui tient encore, d'après le décompte par visite : `sync_decode` a fait 6 visites sans faute là où les runs asynchrones fautent dans 0,64 de leurs visites (0,2 % par hasard). Les deux réglages restés propres, `sync_decode` (28 à 34 fps) et `uber_only` (3 fps), sont aussi les deux qui ralentissent l'écran lourd, donc la concurrence du thread de décodage et la cadence d'images ne sont départagées par aucun run jusqu'ici. Ensuite, sans nouveau build : le même décodage asynchrone avec le saut d'images du launcher sur `half` (le jeu décode et tourne comme avant, le rendu dessine une image sur deux, la charge du GPU est divisée par deux) : des visites propres pointeraient vers la cadence du GPU, une faute vers la concurrence du thread de décodage ; six visites dans chaque sens, et la référence (saut d'images éteint) comme témoin.
  - Runs console du diag v16 (2026-12-11, `7106e1b-dirty` lié à 08:10Z, logs `console_dec11_p.log` et `_q`, profil GPU éteint) : (p) aucune option, masque 0x1000 : `GPU queue in error state at the display copy of frame 1532, 1519 draws recorded` et `ABORT result 0x367`, 582 frames (10 s) après l'entrée sur l'écran lourd, une visite. Le détecteur : 1 126 listes appelées par adresse, toutes lues par le décodeur et comparées à leur appel, 0 changée, 0 sans enregistrement, 0 non enregistrée ; elles ne viennent que dans les cinq fenêtres de 2 s pendant le chargement de l'écran (105, 463, 516, 0, 42 listes), aucune dans les 12 s entre le premier échantillon de l'écran et la faute. Un détecteur qui ne voit rien dans la fenêtre de la faute est un résultat : les listes réécrites entre leur appel et leur décodage ne sont pas ce qui a fauté ici (une réécriture pendant la lecture même d'une liste par le décodeur, une fraction de milliseconde, ne se verrait pas). (q) `dl_copy_all` activée, masque 0x9000 : aucune liste appelée par adresse dans tout le run (l'option les copie, 0 sur 0), 3 232 frames dans des fenêtres de 1 400 draws ou plus (60 s, 46 à 60 fps), deux longues visites (environ 36 s et 26 s), aucune erreur GPU, sortie sur la demande de sortie. Face à la faute par 470 frames des runs asynchrones ce serait une chance de 0,1 %, mais les fautes viennent dans les 0,3 à 12 premières secondes d'une visite (j après 15 frames, f et g après 100, l après 330, i 5 s dans sa troisième visite, p après 582, n après 673), jamais plus tard, et aucun run asynchrone n'est jamais resté plus de 12 s dans une visite, donc l'unité qui convient est la visite : les runs asynchrones des v12 à v15 et de `7106e1b` ont fait 11 visites et fauté dans 7 (0,64 par visite), les runs `sync_decode` (m et o) ont fait 6 visites sans faute (0,2 % de chances), et q en a fait 2 (13 %). Donc `sync_decode` tient toujours, et il n'est pas montré que `dl_copy_all` compte. Ensuite, sans nouveau build : `dl_copy_all` seule pour six visites séparées (entrer sur l'écran, y rester 12 s, revenir en arrière, ré-entrer), ce qui ferait 0,7 % par hasard si elle ne changeait rien, puis la même chose sans option comme témoin.
  - Diag v16 (2026-12-11, `7106e1b-dirty` lié à 08:10Z, non exécuté sur la console) : le détecteur des display lists réécrites sous le décodeur et l'option A/B qui va avec. (1) `gx_fifo.c` : chaque liste laissée en appel (plus de 16 Ko) dont la mémoire est donnée par la carte d'adresses (`fzgx_gx_fifo_set_resolver`, posé par `gx_game.c` sur `fzgx_gx_addr_resolve`, donc une mauvaise taille est bornée comme celle du décodeur) reçoit une empreinte sur le thread du jeu à l'appel : un hash de chaque bloc de la liste, au plus 64 blocs de 1 Ko ou plus, avec l'heure, dans un anneau de 64 enregistrements lu par le décodeur. `fzgx_gp.dl_check` (nouveau, facultatif) est appelé par le décodeur sur un appel venant du flux (pas d'une autre liste) avec la mémoire qu'il a résolue ; `fzgx_gx_dl_check` retrouve le plus ancien enregistrement de même adresse et de même taille (ceux d'avant sont des appels jamais décodés), hache la mémoire de nouveau et compte une liste changée avec une ligne de rapport : adresse, taille, les millisecondes après l'appel, combien de blocs diffèrent, le premier et le dernier. La ligne `gx display lists in 2 s` du log gagne `N read by the decoder and compared with the call, N changed, N without a record, N not recorded`, et chaque rapport est une ligne à part (jusqu'à quatre toutes les 2 s). (2) L'option de debug `dl_copy_all` : toute liste jusqu'à 1 Mio est copiée dans le flux à son appel (l'ancienne limite est 16 Ko), donc aucune liste n'est lue en retard ; le log dit `gx: every display list up to 1 MiB copied at its call (debug option dl_copy_all)` et le compte comparé vaut alors 0. Tests hôte (`test_dl_check`) : une liste de 20 Ko inchangée compte comme vérifiée, non changée ; un octet réécrit après l'appel est une liste changée avec un rapport qui nomme le bloc (`1 of 20 blocks of 1024 bytes`, premier 8, dernier 8) ; un appel sans résolveur n'a pas d'enregistrement ; `dl_copy_all` met les 20 Ko dans le flux ; désactiver la comparaison fait échouer le test. À faire tourner : quelques visites de l'écran lourd sans option (le détecteur compte, la faute peut venir), puis avec `dl_copy_all` seule : si la faute disparaît avec elle et que le détecteur a trouvé des listes changées dans les premiers runs, la cause est prouvée ; si les listes ne changent jamais et que la faute vient encore, le candidat est écarté.
  - Runs console du build officiel `7106e1b` sans option et avec `sync_decode` seule (2026-12-11, logs `console_dec11_n.log` et `console_dec11_o.log`, profil GPU éteint dans les deux) : (n) masque de debug 0x1000 (`keep_logs` seulement) : `GPU queue in error state at the display copy of frame 1421, 1519 draws recorded` et `ABORT result 0x367`, après 673 frames de l'écran lourd (12 s, une visite, 50 à 59 fps) ; les frames du journal se ressemblent toutes (1 509 à 1 523 draws, 1 texture réécrite, 37 images de copie EFB, 0 module de shader chargé). (o) masque 0x1008 (`sync_decode` et `keep_logs`) : 1 175 frames dans des fenêtres de 1 400 draws ou plus (1 242 de 1 000 ou plus), 38 s, 28 à 34 fps, trois visites, aucune erreur GPU, sortie sur la demande de sortie. Avec le run m (`sync_decode` et trois autres options, 1 382 frames) cela fait 2 557 frames et 82 s de l'écran lourd en `sync_decode` sans faute. Les runs asynchrones des v12 à v15 et de `7106e1b` qui ne sont pas `uber_only` ont dessiné 2 817 frames en tout (environ 15, 100, 105, 330, 673 et 894 avant six fautes, 700 propres) : une faute par 470 frames, donc 2 557 frames propres ont environ 0,5 % de chances si `sync_decode` ne changeait rien (en secondes l'écart est plus large : les fautes sont venues entre 1 et 12 s sur l'écran, `sync_decode` a tenu 82 s, `uber_only` 42 s). La faute a besoin du thread de décodage ; si c'est sa concurrence avec le jeu ou son retard d'une frame, on ne sait pas. `sync_decode` coûte à l'écran la moitié de ses fps (28 à 34 contre 55 à 58).
    Un candidat dans le code, non prouvé : `gx_fifo.c` ne copie une display list dans le flux à son appel que jusqu'à `DL_INLINE_MAX` (16 Ko) ; une plus grande reste un appel et le thread de décodage lit la mémoire du jeu quand il atteint la commande, jusqu'à une frame plus tard, quand le jeu a pu la réécrire ou la libérer (l'en-tête le dit). Le log compte 13 appels de ce genre d'environ 33 Ko toutes les 2 s sur cet écran (433 Kio), contre 147 485 copiés ; ce sont très probablement les listes des modèles de machine, qui changent quand on choisit une machine ou un pilote. Une liste réécrite sous le décodeur donnerait de fausses commandes GX (une écriture BP d'un mauvais rectangle de copie, viewport ou scissor), que rien dans le décodeur ne rejette. En `sync_decode` le décodage tourne sur le thread du jeu avant que le jeu continue, donc la mémoire ne peut pas changer sous lui. Ensuite, non fait : un détecteur sur les listes laissées en appel (une somme de contrôle à l'appel, comparée quand le décodeur les lit, qui compte et journalise les listes qui ont changé), et une option de debug qui copie toute liste à son appel quelle que soit sa taille, pour un run A/B.
  - Run console du build officiel `7106e1b` (2026-12-11, lié à 07:49Z, log `console_dec11_m.log`, 117 s, masque de debug 0x130c : `gpu_profile`, `sync_decode`, `draw_cache_ab`, `state_stats` et `keep_logs` activées, les réglages du launcher de ce run ; ni `uber_only` ni `no_fmt_reuse`) : aucune erreur GPU, sortie sur la demande de sortie (`Shutdown complete`). L'écran lourd a été visité trois fois (environ 15, 6 et 5 échantillons de 2 s dans son sous-mode) : 1 382 frames dans des fenêtres de 1 400 draws ou plus, 1 511 de 1 000 ou plus, 44 s, à 27 à 38 fps (le décodage tourne sur le thread du jeu avec `sync_decode`, donc le jeu et le décodage se partagent une frame). C'est plus que ce que la référence a jamais tenu sans faute, sauf le run h (700 frames) : les six runs de référence des v12 à v15 ont fauté après environ 15, 100, 105, 330 et 900 frames et h est resté propre 700. Avec un taux de faute comme celui de la référence (une médiane d'environ 300 frames) la chance de 1 382 frames propres est d'environ 4 %, et en secondes aussi (44 s contre 1 à 5 s avant les fautes). Le run diffère de la référence par quatre options à la fois, donc il n'en désigne aucune : `sync_decode` (pas de thread de décodage : le décodage ne chevauche pas le jeu), le profil GPU (activé dans f et g, qui ont fauté), le cache de draws coupé une fenêtre de 2 s sur deux et le comptage d'états ; et les fps plus bas. Le suspect qu'il fait naître est le thread de décodage, ce qui va avec le lot 5 du pair (le drapeau de fin de dessin veut dire « décodé », pas « dessiné »). Ce n'est pas un résultat sur une option en particulier. Ensuite, avec le build officiel et sans nouveau build : un run sans aucune option (pour voir la référence sur `7106e1b`) et un run avec `sync_decode` seule, quelques visites chacun.
  - Runs console du diag v15 (2026-12-11, `9017a5f-dirty` lié à 07:20Z, logs `console_dec11_j.log`, `_k` et `_l`, profil GPU éteint dans les trois) : (j) aucune option : `GPU queue in error state at the display copy of frame 808, 1514 draws recorded` et `ABORT result 0x367`, dès la première visite de l'écran lourd ; le journal montre l'entrée exactement : la frame 792 à 1 draw, puis la frame 793, 334 ms avant le rapport, avec 1 511 draws, 13 modules de shader chargés, 326 textures nouvelles (pool de 12 637 à 19 810 Ko) et 2 nouvelles images de copie EFB (30 à 32), la frame 794 avec 1 module de shader et 1 texture (pool 22 330 Ko), puis onze frames semblables de 1 511 à 1 516 draws, 2 copies EFB et 1 texture réécrite. (l) `no_fmt_reuse` activée : la même faute à la frame 1147, 1 519 draws, environ 4 s de l'écran lourd (226 frames dans des fenêtres de 1 400 draws ou plus, 330 de 1 000 ou plus) ; les 96 frames du journal se ressemblent toutes (1 508 à 1 527 draws, 37 images de copie EFB, 1 texture réécrite) et l'entrée est hors de la fenêtre. La réutilisation du format de sommet n'est donc pas la cause : la faute vient quand elle est éteinte. (k) `uber_only` activée : 148 s, 21 échantillons de 2 s dans le sous-mode de l'écran, environ trois épisodes de la scène à 1 500 draws, aucune faute, fin sur la demande de sortie (`Shutdown complete`) ; mais l'ubershader dessine cette scène à 2,6 à 3,1 fps (environ 330 ms par frame ; les shaders spécialisés prennent 14 ms), si bien que le run n'a dessiné que 115 frames à 1 400 draws ou plus (127 à 1 000 ou plus) contre environ 15 frames de la scène lourde avant la faute de j, 100 avant celle de g, 105 avant celle de f, 330 avant celle de l et 900 avant celle de i (le run h est resté propre 700) : à 127 frames, trois des six runs sans `uber_only` avaient fauté, donc aucune faute en autant de frames, c'est ce que la référence donne environ une fois sur deux. Ce n'est ni une preuve pour ni contre les shaders spécialisés. On ne sait pas si le risque croît avec les frames ou avec les secondes passées sur l'écran ; les visites de 15 s du run `uber_only` sans faute plaident un peu pour les frames.
    Bilan des builds à partir de `9017a5f-dirty` (v12 à v15), sans le run `uber_only` : 6 runs, 5 fautes (profil activé dans f et g seulement). Pour départager les shaders spécialisés du reste, le run à l'ubershader demande environ mille frames de l'écran lourd, six minutes à 3 fps en un seul séjour. Ouverte, cause non prouvée.
  - Diag v15 (2026-12-11, `9017a5f-dirty` lié à 07:20Z, construit sur la décomp `393435981`, non exécuté sur la console) : deux options de debug pour un A/B sur la faute GPU, dans la vue Debug options du launcher et comme fichiers SD du même nom. `uber_only` : chaque état est dessiné avec l'ubershader, `spec_shader` le rend avant toute recherche (aucun module spécialisé n'est chargé, donc le log ne liste pas non plus de clef manquante ; le GPU est plus lent, donc les fps baissent) ; le début du run journalise `gx_dk: every state drawn with the ubershader (debug option uber_only)`. `no_fmt_reuse` : `vfmt_get` compare la clef du format avec les registres CP à chaque draw comme avant `cp_serial` (`fzgx_gp_no_fmt_reuse`, posé par `gx_game.c` ; le `vertex formats kept` de la ligne de profil vaut alors 0) ; le log dit `gx: vertex format key compared at every draw (debug option no_fmt_reuse)`. Tests hôte : les noms d'options se lisent (`test_launcher`), le texte de config ne tient plus dans le tampon de 512 octets du test (maintenant 1 024 ; le tampon de production est `FZGX_PATH_MAX + 512`), et `test_s16_path` vérifie qu'un draw avec `no_fmt_reuse` ne compte aucune réutilisation ; retirer le contrôle de `vfmt_get` fait échouer ce test. `test_vi` a flanché deux fois à une charge de 31 (l'audit du pair) et est passé aux relances. Comment s'en servir : une visite de l'écran lourd avec chacun des trois réglages (`uber_only` activée, `no_fmt_reuse` activée, les deux éteintes), profil GPU éteint, plusieurs visites chacun ; un réglage qui ne faute jamais en autant de visites que la référence est celui à regarder (la référence a fauté dans 3 runs sur 4, et dans 1 sur 13 avant).
  - Ronde décomp r780 (`393435981`, tirée sur le « go ronde » du propriétaire) : aucun changement de source côté hôte (docs, audits et `witness.py` ; accesseurs de `car.c` durcis avec le `CAR_SLOT` réservé à l'hôte ; `memcard.c` `fn_1_C1394` clos avec la preuve de lecture, sans garde ; recoupe de `enemy_ctrl_c`, `mwsfdsst` et `relocation`). Probe, probe_compat et link : 3 861 fichiers sur 3 863, les deux mêmes échecs ; seuls les nombres d'unités bougent (`collapsed` 377 sur 378, `tu_split` 47 sur 47, `tu_whole` 26 sur 26) ; `abi-check` 882, inchangé ; le rapport de link est identique. La chaîne a trouvé une erreur du port lui-même, dans le commit `9017a5f` : le `snprintf` des lignes de format de sommet de `gx_game.c` échouait sur `-Werror=format-truncation` hors LTO (GCC borne chaque `%f` à sa valeur la plus large ; les builds diag en LTO ne l'avaient pas montrée). La ligne est maintenant construite dans un tampon local de 3 000 octets puis coupée à 300 ; `make test` reste vert. `game-nro` et `heapcheck-nro` compilent ; un run Ryujinx a refait le `GP WAIT Timeout` connu à 21,4 s (10 runs sur 12 depuis r710).
  - Ronde décomp r790 (`5c8f06724`, tirée sur le « go ronde » du propriétaire) : aucun changement de source côté hôte (outillage d'audit : `witness.py` couvre 62 des 68 audits, les audits par fichier s'accordent maintenant avec l'audit de l'arbre entier ; deux remontées de TU, `background_b` et `ranking_b`, unités de config et de données USA seulement ; un texte de triage ; pas de nouvelle protection hôte, pas de nouvelle entrée M-). Probe, probe_compat et link : 3 863 fichiers sur 3 865, les deux mêmes échecs (deux fichiers de plus ; `collapsed` 379 sur 380, `tu_split` 46 sur 46, `tu_whole` 25 sur 25) ; `abi-check` 881 (un de moins : `data` 461, la remontée de `ranking_b.c` retire une ligne) ; le rapport de link compte 3 863 objets. `game-nro` et `heapcheck-nro` se construisent ; un run Ryujinx (le NRO heapcheck, stamp `3d3403f-dirty` lié à 16:03Z) a ouvert 74 fichiers et atteint l'image 374 et le mode 10 sous-mode 156 à 25,7 s, puis le `GP WAIT Timeout` connu et `left main (0)` à 26,3 s (11 runs sur 13 depuis r710), aucune faute côté invité. Les constats en lecture seule du pair : `car.c` `fn_1_8B9B8` ne peut pas voir un `lbl_1_bss_6D838` NULL (les deux chemins de démontage libèrent la table et vident la liste de tâches d'un seul appel, aucune tâche ne tourne entre), donc le détecteur de NULL du portage devrait rester silencieux ; trois soupçons pour un identifiant de machine personnalisée hors du domaine de 41 entrées, non corrigés (`fn_1_12C710` renvoie -1 pour un identifiant non mappé vers `fn_1_7F49C`, écrans de debug seulement ; `fn_1_8472C` et `car.c` 4807 calculent `unk_6 - 50` pour les types 41 à 49 ; `game.c` 4937 décale `1ULL` de `fn_1_12C7B8(id)` de 50 ou plus) ; classe 51 (allocateur NULL, `fn_1_45D0` et `fn_1_4630`) : la décomp a écrit une recommandation pour le propriétaire, un échec bruyant côté hôte aux deux allocateurs, rien n'y est appliqué (le propriétaire l'a choisie dans la suite ci-dessous) ; le budget du tas 2 (M-105) reste un travail côté portage.
  - Suite de la ronde r790 (`a3ffdbce3`, tirée sur le second « go ronde » du jour ; les décisions du propriétaire sur les constats du pair en r790) : `font.c` perd deux marqueurs (devices 794 à 792, commentaire seulement), l'unité customize `emb_memcard` est renommée (config seulement, objets identiques octet pour octet), et la classe 51, option 2 : un `fzgx_alloc_failed` côté hôte dans `_prolog_b.c`, appelé par `fn_1_45D0` et `fn_1_4630` quand le tas renvoie NULL, écrit `fzgx: heap N cannot give B bytes (caller file ADDR line L)` par `OSReport` (l'argument fichier est affiché en adresse hexadécimale, pas déréférencé) ; `fn_1_4630` appelle aussi `OSPanic`, car son instruction suivante est `memset(NULL, 0, size)`, alors que `fn_1_45D0`, dont une vingtaine d'appelants testent le résultat, ne fait que logger. La fonction est `static` et n'utilise que `OSReport` et `OSPanic`, que le portage fournit : rien à ajouter côté portage, et `OSPanic` est fatal ici (le hook de `os_port.h` ne doit pas revenir). Un tas 2 plein (M-105) se verra donc comme cette ligne, et pour `fn_1_4630` comme une panique qui nomme `_prolog_b.c`, au lieu d'une faute à 0, 0x20 ou 0xFC loin de la cause. Probe, probe_compat et link : 3 863 fichiers sur 3 865, les deux mêmes échecs ; les nombres d'unités bougent (`collapsed` 380 sur 381, `tu_split` 45 sur 45, `tu_whole` 25 sur 25) ; `abi-check` 881 et le rapport de link inchangés. `game-nro`, `heapcheck-nro` et `abi-check` se construisent ; le run Ryujinx (NRO heapcheck) a ouvert 74 fichiers, atteint l'image 374 et le mode 10 sous-mode 156, puis le `GP WAIT Timeout` connu à 16,7 s et `left main (0)` à 17,2 s (12 runs sur 14 depuis r710), aucune faute côté invité et aucune ligne d'allocateur (le tas ne se remplit pas là). Non exécuté sur la console.
  - NRO de `902c157` (la décomp `a3ffdbce3`, arbre propre, lié à 17:25Z, 24 s, 32 872 526 octets, md5 `ac9acbda64ab1ab3002b15ee777d8f70`, les mêmes packs de shaders) : déposé sur la console à 18:27 et relu avec le même md5 ; il porte la ligne d'échec d'allocateur de la suite de la décomp (`fzgx: heap N cannot give B bytes`). Exécuté sur la console par le propriétaire (`console_dec11_ad`, 586 s, stamp `902c157`, termine par `Shutdown complete`) : une visite de l'écran lourd (mode 1 sous-mode 16, 2 fenêtres de 1 400 draws ou plus) sans faute GPU, soit 25 visites avec le nouveau chemin de descripteurs et aucune en faute ; la course à une médiane de 59,9 fps sur 238 fenêtres (10e centile 59,2, minimum 44,7) ; aucune ligne `cannot give`, le tas 2 à 0,05 MiB libre au plus bas (une fois, avant l'écran lourd) et 2,06 MiB libres en course ; 8 clés tev et 10 xf absentes du pack (855 états tev dessinés avec la variante all-divides), maintenant fusionnées dans les fichiers de clés hors de l'arbre (2 459 clés tev et 351 xf ; le pack n'est pas encore reconstruit). Avant le dépôt, le log du NRO `3d3403f` montrait un run de 19 s (`console_dec11_ac`, 18:25) : les 3 778 modules tev et 341 xf chargés, le jeu arrivé au chargement du menu (mode 10 sous-mode 156), sortie demandée et `Shutdown complete`, 108 modules tev et 62 xf utilisés, 0 clé inconnue, aucune faute.
  - NRO de `912d294` (le commit de docs après `902c157`, la décomp `a3ffdbce3`, arbre propre, lié à 21:17Z, 1 min 35 s, 32 971 934 octets, md5 `f831d2788c134f6f6a49203c397d6bb0`) : les packs construits maintenant sur 2 459 clés tev et 351 xf (tev 25 563 344 octets avec 3 788 modules, xf 1 694 360 avec 351), en-têtes des packs vérifiés (magic, version 2). Déposé sur la console à 22:19 (le log lu deux fois, inchangé, terminé par `Shutdown complete` ; `.new` relu, puis remplacé et relu, même md5) ; l'ELF est gardé sous `912d294.elf`. Exécuté sur la console par le propriétaire, deux fois (le premier log est `fzerogx.log.10`). Premier run (`console_dec11_af`, 22:28, 383 s, stamp `912d294`, échelle EFB 1, saut d'images auto, termine par `Shutdown complete`) : une visite de l'écran lourd (1 514 draws dans une fenêtre) sans faute GPU ; la course à une médiane de 59,9 fps sur 153 fenêtres (10e centile 54,2, minimum 27,6) ; aucune ligne `cannot give`, le tas 2 à 0,05 MiB libre au plus bas ; 15 clés tev absentes du pack (77 925 états dessinés avec la variante all-divides, la médiane inchangée) et aucune clé xf. Second run (`console_dec11_ae`, 22:32, 199 s, stamp `912d294`, échelle EFB 2, saut d'images half, donc la course tourne à 30 fps par construction, médiane 30,1 sur 60 fenêtres, GPU 17 à 19 ms par image, termine par `Shutdown complete`) : une visite de plus de l'écran lourd (1 520 draws) sans faute GPU ; aucune ligne `cannot give`, le tas 2 à 3,15 MiB libres à la fin ; 3 clés tev et 3 xf absentes (287 états tev avec la variante all-divides). En tout 27 visites avec le nouveau chemin de descripteurs, aucune en faute. Les 18 clés fusionnées après le run `ad` n'ont pas été signalées de nouveau. Les 21 clés tev et 3 xf de ces deux runs sont fusionnées dans les fichiers de clés hors de l'arbre (2 477 clés tev et 354 xf ; le pack n'est pas encore reconstruit).
  - Ronde de la décomp r800 (`f0e1b64db`, tirée sur le « go ronde » du propriétaire) : aucun changement de source côté hôte et aucune nouvelle entrée M- (`DECOMP_REQUESTS` : 0 fichier, 0 site). Côté décomp : un nouvel audit, la classe 54 (`sentinel_audit.py`, 204 clés de base dont 97 hautes ou moyennes non prouvées), `witness.py` qui couvre 64 audits sur 69 (78 entrées), trois remontées de TU (`pilotpoint`, `story_mode`, `replay_mode`, config GFZE01 seulement), cinq marqueurs retirés (devices 792 à 787) et un audit à froid 3 à 4 fois plus rapide. Probe, probe_compat et link : 3 863 fichiers sur 3 865, les deux mêmes échecs (seuls les comptes d'unités bougent : `collapsed` 383 sur 384, `tu_split` 42 sur 42, `tu_whole` 25 sur 25) ; `abi-check` 881 (inchangé) ; le rapport de link compte 3 863 objets. `game-nro` et `heapcheck-nro` se construisent ; un run Ryujinx (le NRO heapcheck, stamp `912d294-dirty` lié à 16:27Z) a ouvert 74 fichiers et atteint l'image 374 et le mode 10 sous-mode 156, puis le `GP WAIT Timeout` connu et `left main (0)` à 25,0 s (13 runs sur 15 depuis r710), aucune faute invité. Les deux pistes ouvertes du pair, accessibilité non prouvée et sans log côté port pour l'instant : `accessory_b.c` 332-352 (`fn_1_6B48` renvoie -1, puis `lbl_1_bss_6D838[-1]` est indexé) et `car.c` 4535-4542 et 4806-4809 (l'index de garage pour les types 41 à 49, le même domaine que les soupçons de r790).
  - NRO de `ba9f1c3` (le commit de la ronde r800, la décomp `f0e1b64db`, arbre propre, lié à 16:31Z, 33 048 606 octets, md5 `d871cdfeead8eda5cee513af3682aefd`) : les packs construits sur 2 477 clés tev et 354 xf (tev 25 629 936 octets avec 3 806 modules, xf 1 704 448 avec 354), en-têtes vérifiés (magic, version 2), la ligne d'échec d'allocateur présente ; l'ELF est gardé sous `ba9f1c3.elf`. Déposé sur la console à 17:34 sur le « depose » du propriétaire, après une première tentative sans route vers la console (elle a répondu quelques minutes plus tard) : le log lu deux fois, inchangé (803 octets, un lancement du menu refermé, terminé par `Shutdown complete`) ; le `.new` relu avec le même md5, puis remplacé et relu, même md5. Exécuté sur la console par le propriétaire, deux fois (stamp `ba9f1c3` sur les deux, les deux terminent par `Shutdown complete`). Premier run (`console_dec12_ag`, 300 s, échelle EFB 2, saut d'images half, donc 30 fps par construction) : les modes de jeu 12 et 5 (menus, 147 fenêtres à une médiane de 30,1 fps), aucune faute GPU, aucune ligne `cannot give`, une fenêtre de 1 494 draws en mode 5 sous-mode 109 sans faute, deux arrêts de 1,7 s à des chargements d'écran (fenêtres à 6,9 et 7,3 fps : 280 et 311 draws, des fichiers de textures décodés) ; 18 clés tev absentes du pack (89 714 états dessinés avec la variante all-divides), aucune clé xf. Second run (`console_dec12_ah`, 100 s, échelle EFB 2, saut d'images auto) : tout le chemin jusqu'à la course avec 0 clé tev ou xf inconnue et 0 état dessiné avec la variante all-divides (253 modules tev sur 3 806 et 88 xf sur 354 utilisés), une visite de l'écran lourd (mode 1 sous-mode 16) et la course sans faute GPU, soit 28 visites avec le nouveau chemin de descripteurs, aucune en faute ; la course à une médiane de 56,5 fps sur 27 fenêtres (10e centile 35,9, minimum 24,3 dans la première fenêtre, GPU à 34,6 ms), les passages chargés de 1 000 à 1 500 draws à 35 à 47 fps avec le GPU à 15 à 17 ms par image à l'échelle 2 (limité par le GPU face au budget de 16,7 ms, pas par les shaders) ; le tas 2 à 0,17 MiB libre au plus bas et aucune ligne `cannot give`. Les 18 clés tev du premier run sont fusionnées dans les fichiers de clés hors de l'arbre (2 495 clés tev et 354 xf ; le pack n'est pas encore reconstruit).
  - NRO de `efae605` (la nouvelle interface du launcher, la décomp `f0e1b64db`, arbre propre, lié à 17:48Z, 33 237 566 octets, md5 `c8bdf1393b34eddce60f30ccb6e9898f`) : les packs construits sur 2 495 clés tev et 354 xf (les 18 clés tev du run `ag` comprises : 3 824 modules tev, 354 xf), les lignes de log `gui:` présentes ; l'ELF est gardé sous `efae605.elf`. Déposé sur la console à 18:49 (le log lu deux fois, inchangé, terminé par `Shutdown complete` ; `.new` relu avec le même md5, puis remplacé et relu, même md5). Exécuté sur la console par le propriétaire (`console_dec12_ai`, 118 s, stamp `efae605`, termine par `Shutdown complete`) : la vitesse de dessin du launcher d'après ses lignes `gui:` : fond peint en 46 ms, panneaux en 24 ms (20 ms pour l'écran de debug), les premières images dessinées en 6 à 8 ms et présentées après 9 à 16 ms, aucune image au-delà de 50 ms (le log garde les 12 premières) ; le propriétaire a parcouru les menus et lancé le jeu (4:3 étiré, échelle EFB 1, saut d'images auto ; 3 824 modules tev et 354 xf chargés) jusque dans les écrans du replay (mode 12 sous-modes 167 et 168, `replay.adx` ouvert, 3 300 images), aucune faute GPU, sortie par Moins maintenu ; 3 clés tev absentes du pack (9 états avec la variante all-divides), fusionnées dans les fichiers de clés hors de l'arbre. Le signalement du propriétaire pour ce run : le nom de la caméra du replay est dessiné en bas de l'écran au lieu du haut, M-156 (ouvert : une vue `f32` sur les moitiés échangées des doubles du pool hôte `lbl_1_rodata_4E0` le met à y 484 au lieu de 32).
  - Clés et packs de shaders sur la carte SD (2026-12-12, demandé par le propriétaire pour que quelqu'un qui trouve de nouveaux états de shader n'ait ni log à lire ni nouveau NRO à attendre ; pas encore passé sur une console) : une clé qu'aucun pack ne contient est maintenant aussi ajoutée par le renderer à `sdmc:/switch/fzerogx/shaders/tev_keys_new.txt` ou `xf_keys_new.txt` (`gx_spec_keys.c` : une ligne par clé au format des fichiers de clés, chaque clé une seule fois d'un run à l'autre, les hashes déjà présents lus au démarrage, une écriture par ligne pour qu'un run qui meurt laisse des lignes entières ; `test_spec_keys` sur l'hôte avec les sanitizers), et `make spec-keys LOGS=...` prend ces fichiers comme des logs. Les packs passent en version 3 : l'en-tête de 24 octets porte une empreinte 64 bits des sources GLSL et du masque dont les modules sont compilés (`tev_spec.py` `Kind.abi`). Le renderer charge le pack de romfs, puis un second pack du même nom depuis `sdmc:/switch/fzerogx/shaders/`, utilisé seulement si son empreinte est celle de romfs (sinon `was built for other shader sources ... not used`) ; une clé est cherchée dans romfs d'abord, puis sur la SD. `make spec-sd` construit ces packs SD avec les clés que les packs du NRO n'ont pas (`--exclude-pack`). Vérifié sur Ryujinx avec un NRO construit sur la moitié des clés (1 965 modules tev et 177 xf) : le run 1 sans pack SD a écrit 1 clé tev et 2 xf dans les fichiers de la SD, que `collect` a ensuite fusionnées ; le run 2 avec les packs SD de l'autre moitié (1 862 tev, 177 xf) a journalisé `more specialised ... from sdmc:`, utilisé 79 modules tev et 43 xf, 0 clé inconnue, et atteint l'image 374 habituelle ; le run 3, avec un octet de l'empreinte du pack SD xf changé, a refusé ce pack et n'a rien ajouté en double. Non exécuté sur la console. Un piège rencontré en route : un pack construit sur un fichier de clés réduit est plus récent que le fichier complet, donc `make` le garde ; toucher les fichiers de clés après un tel test. La compilation sur la console (la seconde demande du propriétaire) n'est pas faite : un essai de lecture et de build de `libuamrt` (un compilateur deko3d à l'exécution vieux d'un jour, texte de licence de style zlib pour son propre code, Mesa 26.3 téléchargé et patché à la configuration) s'est arrêté au build faute de `bindgen` et du composant `rust-src`, qui n'ont pas été installés ; il prend du SPIR-V, pas du GLSL, donc la console aurait aussi besoin d'un frontal GLSL ou de modules SPIR-V spécialisés par constantes, alors que `tev_spec.py` spécialise aujourd'hui par le texte source. Nos 9 shaders se convertissent en SPIR-V sans modification avec glslang. Rien n'en a été exécuté, donc sa sortie, sa vitesse et sa taille sont inconnues.
  - NRO de `7415558` (les fichiers de clés et les packs sur la SD, la décomp `f0e1b64db`, arbre propre, lié à 19:16Z, 33 250 574 octets, md5 `061f1037c029115d53d27adfed3693ae` ; packs en version 3 de 3 827 modules tev et 354 xf) : déposé sur la console à 20:17 (le log lu deux fois, inchangé, terminé par `Shutdown complete` ; `.new` relu avec le même md5, puis remplacé et relu, même md5) ; l'ELF est gardé sous `7415558.elf`. Non exécuté sur la console.
  - NRO de `c670672` (la ligne Shaders du launcher, les nouveaux réglages par défaut ; link 20:22Z, 35 561 606 octets, md5 `be19cddeb6631829856b2241d6ae7d94`) : déposé sur la console à 21:24 (le log lu deux fois, inchangé, terminé par `Shutdown complete` ; `.new` relu avec le même md5, puis remplacé et relu, même md5), puis deux runs du propriétaire, tous deux avec `shaders: 0 tev and 0 xf keys waiting to be compiled` et une ligne de lancement `4:3 stretch, 60 Hz, EFB scale 1, frame skip auto`. (1) L'image européenne `GFZP01.iso` (convertie depuis le RVZ du propriétaire, 1 459 978 240 octets) : listée comme disque 1, montée, une nouvelle `MemoryCardA.EUR.raw` créée, puis un écran noir : `DVDOpen: no file 'fze.str' on the disc`, de même pour `fze.sample.rel`, et le watchdog trouve le thread du jeu dans `fn_8000659C` (`game_main_disc.c`, le contrôle du disque : `PADRead`, `DVDGetDriveStatus`) trois fois en 25 s jusqu'à ce que le propriétaire quitte. Cause prouvée sur l'image : sa racine contient `fzp.str`, et le code du jeu est celui de la version USA, qui nomme `fze.*`. Un second essai (NRO `c4b65cc`) s'est arrêté aussitôt : après les deux mêmes fichiers absents, `OSLink: module 0 has REL version 0` et un saut à l'adresse 0 depuis `fn_8000591C` (`pc` 0, `esr 0x82000006`), l'entrée du module qui n'a pas été chargé. Un disque européen ne peut pas tourner sur ce code ; les README disaient GFZP01 et GFZJ01 pris en charge et disent maintenant ce qui a été exécuté. (2) GFZE01, mode Story : au début du film du chapitre 6 (`/movie/story06Ae.txt` ouvert, 45 s après le lancement) un data abort à `far 0`, `fn_5_20FC` (`movie.c:1205`, `sPlayer->vtbl->start`) avec `sPlayer` nul : la fonction de création Sofdec `fn_12_364CC` (`mwsfdcre.c:560`) a renvoyé 0 à `movie.c:1039`. Lequel de ses refus, on ne le sait pas : la bibliothèque remet son texte d'erreur à `fn_800595A4`, qui n'écrit rien dans le log. Le dernier film joué sur la console datait du 2026-12-09 (`story04A.sfd`, NRO `92763ac`). Ouvert ; `src/debug/cri_error.c` enveloppe maintenant `fn_800595A4` dans `game-nro` et écrit chaque texte sous la forme `cri error N: …`, pour le prochain run de ce chapitre par le propriétaire. Ce run (NRO `c4b65cc`, link 20:38Z, md5 `6ec280bbf01513358c6b0538f9279d4e`, déposé à 21:39 avec les mêmes contrôles ; un run antérieur de `c670672` avait échoué de la même façon au film du chapitre 1) a écrit `cri error 1: E20010703C mwPlyCreateSofdec: create error` et `cri error 2: E2012 mwPlyCreate:can't create SFD` avant la même faute : la création Sofdec `fn_12_2BCF4` renvoie 0 (M-157 dans `DECOMP_REQUESTS`, ouvert). Le même run a écrit le premier fichier de clés d'une console, `shaders/tev_keys_new.txt` (deux clés tev). (3) Le propriétaire signale qu'en mode Story les temps de Very Hard et de Normal sont inversés ; de quels temps il s'agit (le temps limite d'une mission ou le BEST TIME de l'écran des chapitres) n'est pas encore connu, rien trouvé dans `story_mode.c` (le record est lu et écrit par `times[difficulty][chapter]`). Ouvert. Avant ce dépôt, un run du seul launcher de `7415558` a écrit deux fois `controllers: the Controller applet failed (0x5d59)` (et une fois encore à `c670672`) : le propriétaire a appuyé sur A sur la ligne Controllers et rien d'autre, et aucun écran d'applet n'est apparu. `0x5d59` est le `LibAppletBadExit` de libnx (module 345, description 46) : l'applet a été lancée et ne s'est pas terminée normalement. La cause n'est pas connue (les styles acceptés et les quatre identifiants de joueur sont configurés avant, `fzgx_pad_nx_configure`). Ouvert ; la ligne essaie maintenant trois formes des arguments de l'applet à la suite (quatre joueurs avec reprise de connexion et alignement à gauche comme avant, quatre joueurs seulement, les valeurs par défaut de libnx) et écrit dans le log celle que l'applet accepte (`(form: …)`). Run console de ce NRO (`ba3eca1`, link 20:51Z, md5 `38628580625145a9a382b815bc061d37`, déposé à 21:54 avec les contrôles habituels) : les trois formes échouent pareil, `0x5d59` après 0,9 s chacune, deux fois de suite : les arguments ne sont pas la cause. Toujours ouvert ; la ligne pose maintenant deux autres questions dans le log : l'applet avec tous les styles standard acceptés pendant qu'elle tourne (`(with every standard style)` ; le jeu de styles du jeu, manettes entières seulement, est remis après), puis, si elle échoue encore, l'applet d'erreur de libnx comme témoin (`controllers: control, the error applet: 0x…`), qui dit si une applet de bibliothèque s'ouvre depuis le launcher. Run console (NRO `582ec99`, la ronde r810, link 21:16Z, md5 `67dfac08ffe144b10242c98ab07cae7f`, déposé à 22:18 avec les contrôles habituels) : `0x5d59` avec les styles du jeu et avec tous les styles standard, puis `control, the error applet: 0x0` (le propriétaire a vu la boîte) : les applets de bibliothèque s'ouvrent, les styles ne sont pas la cause. Dans le même run le propriétaire a vérifié le replay : le nom de caméra est en haut (M-156 confirmée). Toujours ouvert ; libnx fond deux choses dans `LibAppletBadExit` (la raison de fin de l'applet et un mot `res` non nul dans sa réponse) et son en-tête dit que le mode portable n'est pas permis sans `enableSingleMode`, alors que le propriétaire joue en portable. La ligne lance maintenant l'applet elle-même (`controller_applet`, les étapes de l'appel de libnx) et écrit la raison de fin, `res`, le nombre de joueurs et la version du système pour deux formes : jusqu'à quatre joueurs, puis mode solo. Run console (NRO `8155bd1`, link 21:39Z, md5 `a20686bb68d323ffeb1a738568c28a23`, déposé à 22:40 avec les contrôles habituels ; système 21.2.0, portable) : les deux formes donnent `exit reason 0, res 2, 0 player(s)`, deux fois. L'applet se termine donc normalement et répond 2 d'elle-même, ce que le SDK traduit par le résultat 0x183CCA (page Controller Applet de switchbrew) ; le mode solo ne change rien. Cette page note aussi que l'appel simple n'affiche l'écran que lorsqu'il est nécessaire, contrairement à l'appel ForSystem. Toujours ouvert ; la seconde forme est maintenant l'appel ForSystem (`flag1` de l'argument privé), et la ligne écrit le jeu de styles transmis. Runs console (NRO `38b9bb7`, link 21:47Z, md5 `82bdf468b63bd0ce0e04b713c37fbe5e`, déposé à 22:48 avec les contrôles habituels) : la forme application répond toujours `res 2` (styles `0x7`) ; la forme pour le système affiche l'écran. En portable elle est revenue après 26 s avec `res 1` et aucun joueur (quittée sans attribution) ; Joy-Con détachés elle a répondu `res 0`, `1 player(s)`, puis `2 player(s)` une fois une Pro Controller ajoutée (`P1 Joy-Con pair   P2 Pro`), et le jeu a démarré avec `port 1 style 0x4`, `port 2 style 0x1` et a tourné 98 s à deux joueurs sans faute. **Cause établie** : la forme application de l'appel n'affiche aucun écran sur ce système ; la ligne ne fait plus que l'appel pour le système (`controller_applet`), et un `res` différent de 0 est noté comme fermé sans attribution, pas comme une erreur. Dans les mêmes runs le launcher a compilé trois clés tev de plus sur la console (7,8 s). Le propriétaire a aussi donné les meilleurs temps qu'affiche son écran du chapitre 6 (Normal 2'37"515, Hard 2'41"991, Very Hard 2'42"092) pour son signalement de temps inversés : le script du chapitre 6 règle une vitesse minimale par difficulté (700, 750, 800 km/h, `story_mode.c` `lbl_7_data_C958`) et aucun temps limite, et rien dans le code ne croise les difficultés ; le signalement reste donc ouvert tant qu'un run n'a pas dit quel seuil chaque difficulté applique. Run console du NRO à l'appel pour le système seul (`877ee01`, link 22:04Z, md5 `4ba9582ffa849da2c50d17602d1f3996`, déposé à 23:05 avec les contrôles habituels) : `the Controller applet closed, 2 player(s)` au premier appel, `P1 Joy-Con pair   P2 Pro`, et une session à deux joueurs de 70 s sans faute : la ligne Controllers est confirmée sur la console. Pour le chapitre 9 l'écran du propriétaire affiche Very Hard 2'18"453 et Normal 2'25"112, l'ordre inverse du chapitre 6 : les deux chapitres ensemble ne montrent aucun échange des difficultés, seulement les temps du propriétaire.
  - Ronde décomp r810 (`9466f1375`, tirée sur le « go ronde » du propriétaire, deux commits) : la correction de M-156 (`src/rel/main_rel/data/lbl_1_rodata_4E0.c`, le pool hôte garde l'ordre des mots qu'attendent les lectures `f32` de `live_camera.c`) et les lectures du lot 5 de r800 approuvées par le propriétaire (`car.c`, `coli.c`, `enemy_ctrl.c`, `game.c`, `GXInit.c`, une ligne ou quelques-unes chacun). Probe, probe_compat et compilation 3 863 fichiers sur 3 865 (les deux mêmes échecs, les mêmes comptes d'unités), analyse de link inchangée, abi-check 881 (la même répartition). La chaîne se construit ; un run Ryujinx du NRO heapcheck atteint la frame 374 et le `GP WAIT Timeout` connu, sans faute. M-156 est corrigée, et confirmée par le replay du propriétaire sur la console (ci-dessous). Absents de cette tête : le commit de l'en-tête Cell de `heap.c` et la correction de M-157 (films du mode Story).
  - Audit de la gestion des shaders (2026-12-12, demande du propriétaire ; packs de 3 840 entrées tev et 354 xf, logs console du jour). Mesuré : 1 318 des entrées tev et 40 des xf sont des copies octet pour octet d'un autre module (2 522 et 314 distincts, 8,7 Mo sur 23,7) ; zlib fait passer le pack tev de 25,2 Mo à 2,9 ; un run utilise 66 à 351 shaders tev ; les recherches de shader coûtent au thread de rendu 0,7 ms par frame à 60 fps et 1,6 à 2,3 ms dans les fenêtres les plus lourdes (la moitié de sa boucle de commandes) ; deux des trois fenêtres d'un run où une clé inconnue est apparue ont eu un pire intervalle de 321 et 530 ms (non prouvé comme dû à la clé : des chargements de circuit tombent dans les mêmes fenêtres). Fait à partir de là : une clé qu'aucun pack ne contient n'est plus écrite dans la boucle de dessin. `spec_shader` la met en file (`fzgx_spec_keys_queue`, un anneau de 256 clés dans `gx_spec_keys.c`, testé sur l'hôte : ordre conservé, un anneau plein refuse et compte) et un thread des clés (`keys_writer_main`, cœur 0) l'ajoute au fichier de la SD et écrit ses lignes de log ; le thread est arrêté, après avoir écrit ce qui attend, avant la libération des packs. Ryujinx, un NRO à demi-pack : 1 clé tev et 3 clés xf écrites dans les fichiers de la SD et loguées par le thread, le run comme avant. Pas exécuté sur la console. Laissé pour plus tard, par gain : partager les modules identiques (NRO et mémoire de code plus petits de 8,7 Mo), mémoriser le shader de fragments par bloc TEV comme le shader de sommets l'est par bloc XF, compresser les packs (un décompresseur serait une nouvelle dépendance : au propriétaire de décider).
  - Lecture CPU des mêmes logs (194 fenêtres de 2 s sur trois runs avec une course à deux joueurs, CPU aux 1 020 MHz du système) : à 60 fps (143 fenêtres, 518 draws) le thread du jeu travaille 5,1 ms par tick, le thread de décodage est occupé 33 % d'un cœur, le thread de rendu 3,7 ms par frame, le GPU 6,7 ms ; sous 45 fps (15 fenêtres, 1 034 draws, 113 000 sommets) 11,0 ms, 68 %, 9,1 ms (envoi 1,8, vidage de cache 1,2, textures 2,5 dont hachage 1,3, boucle de commandes 3,3 dont recherches de shader 1,6) et 8,0 ms, avec 30 frames sur 120 non dessinées par le saut de frames auto. Aucun thread n'est saturé en moyenne dans les fenêtres lentes : elles contiennent des rafales (des ticks du jeu jusqu'à 25 ms, et des chargements : huit `vehicle/*.arc.lz` ouverts à 70 ms d'intervalle au départ d'une course). À quoi chaque thread passe son temps là n'est pas connu par ces logs : il faut un run avec `cpu_profile` et `gpu_profile` activés avant de choisir une optimisation CPU.
  - Run console du NRO `d7dee25` (le thread des clés ; link 22:50Z, md5 `7d5df33ef133c90d44539375adb7d700`, déposé à 23:51 avec les contrôles habituels) avec `cpu_profile` et `gpu_profile` activés, deux joueurs, horloges du système (1 020 MHz), 177 s, sans faute ; une clé xf écrite par le thread des clés (sa fenêtre contient aussi des chargements, elle ne dit donc rien de l'à-coup). L'audit CPU demandé par le propriétaire, lu dans la course à deux joueurs (10 s à partir de 7653 s : 600 à 700 draws présentés, 160 000 sommets, 36 à 42 fps, 30 à 48 frames sur 120 non dessinées). **Le thread de décodage est la limite** : occupé 1 874 à 1 903 ms sur 2 s, 6 % de ses échantillons en attente. Son propre profil, par frame (les minuteurs ajoutent 2,2 ms) : 15 735 draws GX de 4,5 sommets en moyenne (301 succès de cache), décodage des sommets 8,3 ms (439 ns par draw plus 100 ns par sommet sur les quatre formats principaux, tous en positions, normales et coordonnées de texture `f32` directes), pack 3,5, la boucle de commandes autour des feuilles 6,4, copie des succès de cache 1,8, construction d'état 1,2, recherche de cache 1,1, format 1,1 : c'est le coût fixe de chaque petit draw qui coûte, pas les sommets. Échantillonné : `memcpy` 9,5 % (les draws en cache 5,1, les autres 4,3), `fzgx_gp_run` 8,0, `fingerprint` 7,0 (`fzgx_gx_dl_check`), `cvt_f32_3` 5,9, `fs_note` 5,5 (la comptabilité du profil lui-même). **Le thread du jeu** (13,0 ms par tick) : 24,5 % dans `fn_8006FDEC` et 5,7 % dans l'`OSGetTime` qu'elle appelle, la boucle active du jeu sur son drapeau de fin de dessin (`avsystem.c:218` : elle tourne jusqu'à ce que le décodeur ait fini), 19,2 % endormi jusqu'au retrace, 10,0 % bloqué, 7,5 % dans `fingerprint` (depuis `fzgx_platform_gx_write_u32`), 7,9 % dans `memcpy` ; environ un tiers de son « travail » est donc de l'attente du décodeur. **Le thread de rendu** attend 65,5 % (vidage de cache 6,3, hachage des textures 6,0, `memcpy` 5,1, `fzgx_tev_spec_key` 1,3). `fingerprint` est le détecteur de display lists du diag v16 : sur les 345 fenêtres du jour il a comparé des milliers de listes et en a trouvé 0 changée, et il coûte 7 % du thread saturé et 7,5 % du thread du jeu. Candidats, par gain attendu, aucun fait : (1) le détecteur derrière une option de debug, éteinte par défaut ; (2) un chemin pour les suites de petits draws de même format et de même état dans le décodeur (mise en place par draw, pack et boucle : 18 des 25,7 ms) ; (3) la boucle active du jeu ne donne aucun fps, seulement la chauffe d'un cœur ; (4) rien à gagner sur le thread de rendu tant qu'il attend.
  - Les deux changements CPU retenus de cet audit (2026-12-13, pas exécutés sur la console). (1) Le détecteur de display lists est une option de debug, `dl_check`, éteinte par défaut (ajoutée en dernier, les bits d'un masque de debug enregistré restent donc en place) : `gx_game.c` ne branche `fzgx_gp.dl_check` et le résolveur de la FIFO que lorsqu'elle est activée, et la ligne `gx display lists` indique alors 0 comparée. (2) Le décodeur, pour les suites de petits draws : `decode_draw_f32` (`gx_gp.c`, `vfmt_entry.f32_ntex`) décode les formats des modèles de course (position et normale f32 directes, une couleur 0 RGBA8 directe facultative, une à trois coordonnées de texture f32x2 directes) directement dans le sommet empaqueté, sans appel de convertisseur par attribut, comme `decode_draw_s16` le fait pour les écrans de sélection ; et le décodeur écrit les sommets d'un draw là où l'enregistreur les copierait (`fzgx_gp.draw_dst`, `on_draw_dst` dans `gx_frame.c` : la fin du tableau de sommets de la frame), `on_draw` ne copie donc plus 132 octets par sommet. `test_gx_gp` (construit avec le décodage de référence comparé bit pour bit, `FZGX_GP_VERIFY`) : les six formats de la famille prennent le nouveau chemin avec les valeurs attendues, trois formats hors famille ne le prennent pas ; les tests de l'enregistreur passent avec les sanitizers. Banc hôte (`bench_gx_decode 15700 4 80 0 0 22 0x98 0 22 1`, une frame de la forme de la course à deux joueurs, sans succès de cache comme sur la console ; meilleur de six runs, deux fois) : 1,85 ms avant, 1,16 à 1,22 après (35 % de moins) ; les autres formes sont inchangées ou meilleures (1 400 draws de 100 sommets sans cache 4,02 à 2,91, l'écran s16 1,61 à 1,55, la frame entièrement en cache 3,2 à 3,3 dans les deux cas). L'hôte donne le sens, pas les millisecondes de la console. La ligne de profil de décodage (`gpu_profile`) dit maintenant combien de draws par frame ont pris chaque chemin rapide : `N cache hits, N on the s16 path, N on the f32 path`, de sorte qu'un profil console montre si les modèles de course ont pris le nouveau chemin (le profil du propriétaire du 2026-12-12 ne le pouvait pas : le compteur n'existait pas). Ryujinx : la frame 300 a les mêmes commandes, draws et sommets qu'avant, et le run atteint la frame 374 et le délai connu (les comptes de cette frame-là varient d'un run à l'autre sur Ryujinx, 3 172 à 4 096 draws sur douze logs antérieurs, ils ne comparent donc rien).
  - Ronde décomp r810, second tirage (`0d2b25352`, sur le « go ronde » du propriétaire, un commit de 46 fichiers) : la correction de M-157 (la table de handles SFH dimensionnée pour LP64, `include/sofdec/sfh_handle.h`), l'en-tête Cell du tas revenu à 0x20 octets (`heap.c` ; le `src/debug/heap_check.c` du port suit : `CELL_HEADER` 0x20), des gardes réservées à l'hôte et une ligne de log à l'échec de l'allocateur. Probe, probe_compat et compilation 3 863 fichiers sur 3 865 (les deux mêmes échecs ; `collapsed` 384 sur 385, `tu_split` 41 sur 41), abi-check 881 (la même répartition), et l'analyse de link compte 8 objets de données retail définis en plusieurs stockages là où elle en comptait 31. La chaîne se construit ; `lbl_12_bss_7A50` fait 0x308 octets dans l'ELF (0x208 avant) ; un run Ryujinx du NRO heapcheck avec le nouvel en-tête atteint la frame 374 et le `GP WAIT Timeout` connu sans échec du contrôle de tas. M-157 est corrigée et confirmée sur la console : le propriétaire dit que le film du mode Story passe (son log, NRO `00673c3`, ouvre `story05A.sfd` sans ligne `cri error` ni faute). Le pair demande l'espace libre du tas 2 après les listes `.mal` d'un circuit : la ligne `mem:` de chaque log console donne l'espace libre de chaque tas toutes les 10 s.
  - Run console du NRO `c682cc6` (le compteur de décodage ; link 23:38Z, md5 `0fd33d3486c2716807ee60adcfefc48a`, déposé à 00:39 avec les contrôles habituels) avec `cpu_profile` et `gpu_profile` activés, deux joueurs, horloges du système, 121 s, sans faute, les mêmes fenêtres mesurées que dans le run `d7dee25`. Le compteur montre le nouveau chemin en service : dans les fenêtres lourdes de la course 82 à 92 % des draws sont sur le chemin f32 (16 366 sur 17 707 ; 14 586 sur 16 936), et quelques dizaines dans les menus, 10 575 draws sur 11 599 sur le chemin s16 à l'écran de sélection. Profil de décodage des fenêtres de plus de 12 000 draws par frame, pour 1 000 draws : le run 1,68 ms avant (8 fenêtres, 13 700 draws) et 1,32 après (19 fenêtres, 16 100 draws), pack 0,21 à 0,06, la boucle de commandes autour des feuilles 0,38 à 0,23, décodage des sommets 0,49 à 0,43 (les minuteurs du profil sont dans tous ces chiffres). Le gain est donc de 21 % du run de décodage par draw, contre les 35 % du banc hôte sur une frame nue, et il vient du pack et de la boucle, pas de la conversion des sommets. Le thread de décodage reste saturé dans les fenêtres les plus lourdes, 1 843 à 1 895 ms sur 2 s, et la cadence y est de 32 à 40 fps avec 17 000 à 20 000 draws par frame (cette course dessine plus que celle du premier run : 20 078 draws au plus contre 15 735, les deux runs n'ont donc pas la même charge et leurs fps ne se comparent pas). Dans le profil CPU, `fingerprint` et `cvt_f32_3` n'apparaissent plus parmi les fonctions échantillonnées des threads de décodage et du jeu. Le propriétaire n'a rien dit de la forme ou des couleurs des modèles dans ce run. Tas 2 avec le nouvel en-tête : 6,09 sur 12,00 Mio libres en course (la question de la décomp : l'espace libre après les listes `.mal` d'un circuit est dans la ligne `mem:`). Décision du propriétaire (2026-12-13) : le travail de décodage du port s'arrête ici ; réduire le nombre de draws par frame (15 000 à 20 000 de 4,5 sommets environ dans une course à deux joueurs) est un futur projet de la décomp, à formuler en demande quand il commencera, pas un changement du port.
  - Signalement du propriétaire (2026-12-13, après les runs ci-dessus, ni log ni capture pour l'instant) : dans un replay d'une course avec une machine personnalisée, le pilote est dessiné sous la machine. Pas connu : le NRO avec lequel c'est vu (le chemin f32 du décodeur de `c682cc6` réécrit les sommets de tous les modèles, bit pour bit contre la référence dans les tests hôte, mais rien dans un log ne l'innocente), si une machine d'origine fait pareil, si la course elle-même le montre, et si c'était déjà le cas avant aujourd'hui. Réponses du propriétaire : c'était déjà le cas avant aujourd'hui, et une machine d'origine ne le fait pas. Les deux captures de replay du 2026-12-10 19:43 dans `crash/` (une machine personnalisée violette, « SELECT CAMERA » en bas, le pilote une petite silhouette près du dessous de la machine) appartiennent au run console `console_dec10_f` (NRO `46249c6-dirty`, link 18:31Z, le module de replay chargé à 182139 s) : ce n'est donc pas une régression du chemin f32 du décodeur, arrivé trois jours plus tard. **Disparu sur le nouveau NRO, d'après le propriétaire** (2026-12-13, le NRO déposé cette nuit, `c682cc6` ; aucun log ni capture de ce replay lu) : le pilote est à sa place. Cause non établie. Les seuls changements entre le NRO des captures et celui-ci qui touchent ce dont une machine personnalisée est faite sont les rondes r810 de la décomp (l'en-tête Cell du tas revenu à 0x20 octets, ce qui change toutes les allocations, la table SFH, des gardes réservées à l'hôte), donc une correction de la décomp est probable, mais rien ici ne dit laquelle ; le chemin f32 du décodeur du port ne peut pas avoir corrigé un placement. Clos sur la parole du propriétaire ; si le pilote repasse sous la machine, les captures du 2026-12-10 et `console_dec10_f` servent de référence. Cela rejoint les fautes de la machine personnalisée (M-150, M-152, M-153 dans `DECOMP_REQUESTS`).
  - Crash console du NRO `c682cc6` dans un replay (2026-12-13, log `console_c682cc6_cr.log`, 115 273 octets, stamp `c682cc6`, masque debug 0x1000, aucune ligne `cri error`) : environ 68 s après le lancement, mode de jeu 12 sous-mode 168, `CRASH exception 0x101: far 0x100000cd7895e40, pc elf+0x1570b0, esr 0x92000004`, dans `fn_1_F2820` (`replay.c`, décomp `0d2b25352`). La lecture fautive est `ReplayBuffer::index` à travers `g_ctrl.buffer` (`ldr x15,[x8,#64]` puis `ldrh w14,[x15,#160]`), et le pointeur lu vaut `0x0100000cd7895da0` : l'octet 7 du pointeur de 8 octets contient 1 là où un pointeur de tas contient 0 (`x21` montre la même valeur plus 0xA4). Dans l'ELF du port l'objet `lbl_1_bss_7EFD8` fait 0x48 octets (le retail 0x44, avec un pointeur de 4 octets à +0x40), donc une écriture à +0x44..+0x47 sans conséquence sur GameCube tombe ici dans le pointeur. Ouvert, cause non prouvée : on ne sait pas quelle écriture pose l'octet, et le replay était une course avec une machine personnalisée (la parole du propriétaire ; un replay du même circuit, st01 Twist Road, avec une machine d'origine sur le même NRO a duré 94 s et 48 fenêtres du sous-mode 168 sans faute, log `console_c682cc6_orig.log`, contre 68 s et 21 fenêtres pour le crash : un run de chaque côté, et ce replay n'était pas un Grand Prix (le propriétaire), donc la machine et le mode de jeu diffèrent tous deux des crashs : l'importance de la machine custom n'est pas montrée ; il s'est répété le 2026-12-13 à 01:24 (log `console_c682cc6_cr2.log`, même NRO, mêmes `pc` et frames, un replay de Grand Prix avec une voiture custom, l'octet étranger vaut 3 cette fois : `0x0300000266137ca0` ; les deux crashs étaient une course de Grand Prix avec une voiture custom, le premier sur le même circuit d'après le propriétaire, et le replay propre n'était ni l'un ni l'autre, donc la machine et le mode ne sont pas séparés) ; le signalement du pilote sous la machine est aussi un replay à machine personnalisée, et aucun lien entre les deux n'est montré) ; le code du port n'écrit pas cet objet (`replay.c` n'a pas changé entre `9466f1375` et `0d2b25352`, et les replays précédents de la session passaient). Une piste de lecture seulement : les boucles de `fn_13_0` (`replay_mode.c:313`, `:317`) écrivent `unk_3C[k]` et `unk_38[k]` pour `k < n`, avec `n` jusqu'à 31 face à des tableaux de 4. Une seconde piste de lecture, qui colle à un octet qui change d'un run à l'autre : l'écriture `(&lbl_1_bss_7EFD8.unk_38)[r->unk_4] = r->unk_590` de `fn_1_331EC` (`game.c:4587`), où `r->unk_4` est l'indice du pilote (jusqu'à 29 dans un plateau de Grand Prix) face à un tableau de 4 octets ; le slot 15 donne +0x47 (le propriétaire est parti dernier sur la grille dans la course du second crash : avec un plateau de 30 pilotes et `r->unk_4` comme slot de grille, cela donne 29, +0x55, pas +0x47, donc la piste ne tient que si l'indice n'est pas la position de grille ; la lecture de la décomp l'a ensuite écartée pour un humain, dont l'indice est 0..3, et son durcissement `e6adb411a`, tiré dans la ronde ci-dessous, n'est pas une correction). Entré comme M-158 dans `DECOMP_REQUESTS` ; rien n'est changé dans le port. Prochain détecteur, seulement si le propriétaire le retrouve avec un log qui ne tranche pas : journaliser le `n` de `fn_13_0` et les octets +0x40..+0x47 de l'objet au début d'un replay.
  - Clés de shaders fusionnées de nouveau (2026-12-13, à la demande du propriétaire, `make spec-keys` sur les `tev_keys_new.txt` et `xf_keys_new.txt` de la console et les 33 `fzerogx.log*` récupérés cette nuit, plus les logs gardés sur le PC) : 8 clés tev qui manquaient aux listes (les 8 dans le fichier de clés de la console et dans deux logs chacune, des runs de `c682cc6`), aucune pour xf ; `assets/shader_keys/tev_keys.txt` contient maintenant 2 529 clés et `xf_keys.txt` 359. Une seconde fusion en ajoute 0. Pas de build : le prochain NRO compilera les 8 shaders spécialisés ; les packs SD de la console ne sont pas touchés.
  - Ronde décomp du lot 17 (`e6adb411a`, tirée sur le « go ronde » du propriétaire le 2026-12-13, deux commits côté décomp : 7 fichiers, 296 insertions) : `e6adb411a` borne les écritures par slot de pilote de l'état du replay dans `fn_1_331EC` (`game.c`, nouveau `include/rel/main_rel/replay_racer.h`) côté hôte seulement, texte MWCC inchangé, comme un durcissement que la décomp dit **ne pas** être la cause de M-158, et `053c3a27b` ajoute `tools/portable/version_manifest.py` et `docs/NRO_REGIONS.md` (trois régions dans un NRO : plan, coût, blocages ; aucun changement du port). Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat (inchangé), abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value, inchangé), analyse d'édition de liens et `docs/reports/{probe,probe_compat,link,abi}_e6adb411a.md` (les quatre égaux à ceux de la ronde précédente, aux numéros de ligne de `game.c` près dans la liste abi) ; le NRO, le NRO heapcheck et `abi-check` se construisent. Un run Ryujinx du NRO heapcheck (21 s) : frame 374, le `GP WAIT Timeout` et le chemin de reset du jeu (`OSResetSystem`, `left main (0)`), aucune faute, la même fin que les rondes précédentes. M-158 reste ouvert (voir `DECOMP_REQUESTS`) ; le patch de trace que la décomp garde pour lui (`held_trace.patch`, journalise tout changement des octets 0x44..0x47 de `lbl_1_bss_7EFD8`) est construit depuis un worktree jetable de la décomp pour un run console.
  - Run de trace M-158 (console, 2026-12-13 16:25 ; NRO `ad08e43` construit depuis un worktree de travail de la décomp avec `held_trace.patch` sur `e6adb411a`, stamp `ad08e43, linked 2026-12-13T15:06Z`, md5 `904344ab61d5d848f8500fce85d542dc`, déposé sur le « depot » du propriétaire après deux lectures identiques du log, un fichier `.new` et le md5 relu) : le replay de Grand Prix avec une voiture personnalisée a replanté dans `fn_1_F2820`, l'octet 7 de `g_ctrl.buffer` à 1. La trace est aveugle pour le replay : son budget de 24 lignes est parti en mode 10 submode 156 sur `fn_1_331EC` pour les pilotes 29 à 18 (le test `slot >= 4`), aucune en mode 12. M-158 reste ouvert ; les écritures de slot de `fn_1_331EC` sont bornées dans ce build et le crash reste, elles ne sont donc pas l'écrivain. Prochaine trace : ne journaliser qu'un changement des octets 0x44..0x47 (voir `DECOMP_REQUESTS`).
  - Second run de trace M-158 (console, 2026-12-13 16:39 ; NRO avec `held_trace2.patch` sur `e6adb411a`, stamp `9fb58ba, linked 2026-12-13T15:32Z`, md5 `42dbfaec1cdd486cc8e479ffa0af0d70`, déposé sur le « depose le » du propriétaire après trois lectures identiques du log de crash de la première trace, un fichier `.new` et le md5 relu) : replanté dans `fn_1_F2820` (octet 7 à 3). La trace était vivante en mode 12 et a vu l'octet 7 passer de 0 à 3 à `331EC_begin` du pilote 29, 45 ms avant le crash, sans changement aux trois sites de `fn_1_3308` : l'écrivain est hors des sites tracés. Les quatre logs de crash plantent 11 à 27 s après le chargement de l'écran de fin de replay, pas pendant le replay ; le run propre avec une machine d'origine y est resté 75 s sans faute. M-158 reste ouvert (voir `DECOMP_REQUESTS`).
  - Troisième run de trace M-158 (console, 2026-12-13 16:54 ; NRO avec `held_trace3.patch` sur `e6adb411a`, stamp `1dc8694, linked 2026-12-13T15:48Z`, md5 `4132e77634d3d74f2b9d6f7e433ef32e`, déposé sur le « depose le » du propriétaire après trois lectures identiques du log de crash précédent, un fichier `.new` et le md5 relu) : replanté dans `fn_1_F2820` (octet 7 à 1). L'anneau d'appels ne montre aucun changement à `3308_end` et le changement à l'appel suivant, `fn_1_331EC` pour le pilote 29, 0,56 ms plus tard : l'écrivain est dans la fenêtre entre la fin de `fn_1_3308` et le premier callback pilote de l'image, dans le thread du jeu ou dans un autre thread du port. La boucle 331EC tourne à chaque image dans l'écran de fin de replay. L'octet 7 alterne 1, 3, 1, 3, 1 sur les cinq crashs. M-158 reste ouvert (voir `DECOMP_REQUESTS`).
  - Quatrième run de trace M-158 (console, 2026-12-13 17:13 ; NRO avec `held_trace4.patch` sur `e6adb411a`, stamp `1dc8694-dirty, linked 2026-12-13T16:03Z`, md5 `f343f6aeb9a0b40226e4b41cc1fab6d3`, construit et déposé sur le « reconstruis avec le quatrième patch » et le « depose le » du propriétaire, le log de la console lu trois fois sans changement avant l'échange, un fichier `.new` et le md5 relu) : replanté dans `fn_1_F2820` (octet 7 à 3 ; l'octet alterne 1, 3, 1, 3, 1, 3 sur six crashs). L'anneau de 64 appels place le changement entre le `task_begin` et le `task_end` de la tâche du planificateur `fn_1_35124` (priorité 5, un appel de la mise à jour du son `fn_1_A0978`), une fenêtre de 103 ticks (5,4 us). Soit l'écrivain est dans cet appel du son, soit c'est une écriture hors du thread du jeu ; le log ne tranche pas. M-158 reste ouvert (voir `DECOMP_REQUESTS`).
  - Test du correctif M-158 (console, 2026-12-13 17:31 ; NRO = `e6adb411a` + le `fix_m158_sound.patch` de la décomp + `held_trace4.patch`, stamp `1dc8694-dirty, linked 2026-12-13T16:17Z`, md5 `624b4feaf6c1c1e85a87202f722d733b`, construit sur le « reconstruis avec le correctif et la trace » du propriétaire et déposé sur son « depose le », le log de la console lu trois fois sans changement avant l'échange, un fichier `.new` et le md5 relu) : cause trouvée. La mise à jour du son `fn_1_A0978` (tâche du planificateur `fn_1_35124`, priorité 5) incrémente un octet de compteur à `idle[id]` avec `id = 0xFF` pour une voix sans voiture, 255 paires après un tableau de 30 entrées, ce qui est `lbl_1_bss_7EFD8 + 0x47` dans le link du port, l'octet de poids fort du pointeur du tampon de replay (1 ou 3 voix sans voiture = l'alternance 1, 3, 1, 3, 1, 3). Avec une garde côté hôte `if ((u32)id >= 30) continue;`, l'écran de fin d'un replay du même genre est resté 79 s (les crashs arrivaient après 11 à 27 s), aucun `CRASH`, `Shutdown complete`, octet 7 à 0 tout le long du log. Un seul run : la cause est appuyée, le correctif n'est pas montré complet. La décomp a poussé la garde sous `d9a66023c` (avec les commits PAL en dessous) ; elle n'est pas tirée ici, donc M-158 reste ouvert dans `DECOMP_REQUESTS` jusqu'au « go ronde » du propriétaire et à un run console d'un NRO propre.
  - Ronde de décomp du correctif de M-158 (`d9a66023c`, tirée sur le « go ronde » du propriétaire du 2026-12-13, quatre commits côté décomp : `fe6f680f`, `10416c4a` et `02010c76` sont du travail PAL (un outil de balayage des versions, `units.json` et `regional_fragments.json`, des fragments PAL de fichiers entiers sous `src/**/regional/` et `*_pal_regional.c`, 12 fichiers) que le port ne compile pas, et `d9a66023c` est la garde côté hôte `if ((u32)id >= 30) continue;` dans `fn_1_A0978` de `sound.c`, le correctif de M-158 tel que testé sur la console). Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat (inchangé : les nouveaux fichiers PAL ne sont pas parmi les 3 865), abi-check 881 (461 `data`, 397 `benign`, 19 `unparsed`, 3 `void_return`, 1 `struct_by_value`, inchangé), analyse de l'édition de liens et `docs/reports/{probe,probe_compat,link,abi}_d9a66023c.md` (les quatre égaux à ceux de la ronde précédente, sauf le numéro de ligne de `sound.c` dans la liste abi, 4043 devenu 4051 : la garde ajoute 8 lignes) ; `make check` propre à `d9a66023c` ; le NRO, le NRO heapcheck et `abi-check` se construisent. Un run Ryujinx du NRO heapcheck (environ 30 s) : image 374, le `GP WAIT Timeout` et le chemin de reset du jeu (`OSResetSystem`, `left main (0)`), `Shutdown complete`, aucune faute, la même fin que les rondes précédentes. M-158 reste ouvert jusqu'à un run console d'un NRO propre construit depuis le commit tiré. La décomp a poussé un commit de plus après le pull, `cfb377b0`, avec la même garde dans `fn_1_A3A1C` (le même défaut, compteurs à `lbl_1_bss_6F31C`, dont le `[255]` tombe dans un trou sans nom de 0x18 octets entre `lbl_1_bss_7ACF8` et `lbl_1_bss_7AD00` dans le link du port) : non tiré, il attend le mot du propriétaire.
  - Run du NRO propre M-158 (console, 2026-12-13 18:24 ; le NRO standard relinké depuis le `99140a4` poussé, stamp `99140a4, linked 2026-12-13T16:58Z`, md5 `8e8cd45a21515bcd2fc38efe6ca75bee`, déposé sur le « depose le » du propriétaire après trois lectures identiques d'un log qui finissait sur `Shutdown complete`, un fichier `.new` et le md5 relu) : aucun crash, `Shutdown complete`, deux replays de `st01` restés dans l'écran de fin 94 s et 236 s (les crashs arrivaient après 11 à 27 s). Avec le run du build de test, trois replays ont passé l'écran où cinq avaient planté. M-158 est marqué corrigé à `d9a66023c` dans `DECOMP_REQUESTS` ; la machine et le mode du propriétaire ne se voient pas dans le log, seul le propriétaire peut dire si c'était le Grand Prix avec une voiture personnalisée ; les écritures retail hors tableau (`idle[255]`, `recent[255]`, `counters[255]`) existent toujours dans les autres builds, et `cfb377b0` (une garde défensive dans `fn_1_A3A1C`) est poussé dans la décomp, non tiré et absent de ces runs.
  - Ronde de décomp du `8556d5ac3` (tirée sur le « go ronde » du propriétaire du 2026-12-13, trois commits côté décomp après `d9a66023c` : `cfb377b0` est la garde réservée à l'hôte `if ((u32)id >= 30) continue;` dans `sound.c` `fn_1_A3A1C` (le même défaut que M-158, `counters[255]` de `lbl_1_bss_6F31C`, défensive dans le link du port), `adf935eac` et `8556d5ac3` ne touchent que `docs/PORTABLE_TYPES.md` : M-158 corrigé et confirmé sur la console, réserves consignées). Probe 3 863 sur 3 865 fichiers en ppc32 et en a64 avec src/compat (inchangé), abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value, inchangé), analyse de link et `docs/reports/{probe,probe_compat,link,abi}_8556d5ac3.md` (les quatre égaux à ceux de la ronde précédente, sauf la ligne de titre) ; `make test` 14 tests OK ; `make check` propre au `8556d5ac3` ; le NRO, le NRO heapcheck et `abi-check` se construisent. La garde est dans le link : `fn_1_A3A1C` passe de 0x1c8 à 0x1dc octets, `fn_1_A0978` reste à 0x11c. Un run Ryujinx du NRO heapcheck (environ 19 s de temps émulé) : frame 374, le `GP WAIT Timeout` et le chemin de reset du jeu (`OSResetSystem`, `left main (0)`), `Shutdown complete`, aucun fault, la même fin que les rondes précédentes. Le NRO de cette ronde n'a pas tourné sur la console : la console garde le NRO `99140a4`, qui ne contient pas la garde de `cfb377b0`.
  - Run M-158 du NRO de la ronde (console, 2026-12-13 ; NRO construit depuis le `fc445f4` poussé sur `8556d5ac3`, stamp `fc445f4, linked 2026-12-13T20:39Z`, md5 `e76370a217e809e586eafed8a76935d1`, déposé sur le « depose le » du propriétaire) : aucun crash, `Shutdown complete`, environ 644 s terminées par le propriétaire, trois chargements de l'écran de fin de replay restés affichés environ 79 s, 116 s et 242 s ; c'est le premier run console avec la garde de `cfb377b0` dans `fn_1_A3A1C`. La machine et le mode ne se voient toujours pas dans le log.
  - Ronde de décomp du `e72c1fb03` (tirée sur le « go ronde » du propriétaire du 2026-12-13, un commit côté décomp après `8556d5ac3` : « PAL round 2 », GFZP01 à 9 896 fonctions sur 17 401 vérifiées à l'octet près (56,9 %, contre 28,0 %), 115 fichiers : `config/GFZP01/**/symbols.txt`, `config/GFZE01/{units,regional_fragments}.json`, `docs/NRO_REGIONS.md`, `state/portable/audit_baseline.json` et des fragments PAL de fichiers entiers sous `src/**/regional/` et `*_pal_regional.c`/`*_pal28_regional.c` ; trois fichiers PAL existants changent, `interview_pal_regional.c`, `sel_static_disp_c_pal_regional.c` et `operation_c_pal_regional.c`, aucun n'est compilé par le port ; la décomp indique les octets USA inchangés, 4 750 objets égaux, 777 devices). Probe 3 863 sur 3 865 fichiers en ppc32 et en a64 avec src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_e72c1fb03.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; `make test` 14 tests OK ; `make check` propre au `e72c1fb03` ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. Un run Ryujinx du NRO heapcheck (environ 32 s de temps émulé) : frame 374, le `GP WAIT Timeout` et le chemin de reset du jeu (`OSResetSystem`, `left main (0)`), `Shutdown complete`, aucun fault, la même fin que les rondes précédentes. La première exécution de la chaîne de cette ronde a été mal lue une fois : l'attente a lu le `round2.done` de la ronde précédente avant que le script ne le supprime, et les rapports ont été copiés trop tôt (même titre que la ronde précédente) ; ils ont été supprimés, la chaîne a été attendue de nouveau et les rapports copiés depuis les fichiers datés après le build. Le NRO de cette ronde n'a pas tourné sur la console, qui garde le `fc445f4` (le code est le même, seul le pointeur de la décomp bouge).
  - Ronde de décomp du `db0e9e879` (tirée sur le « go ronde » du propriétaire du 2026-12-14, trois commits côté décomp après `e72c1fb03` : `9e4dae823` « PAL round 2, lot 24 » (GFZP01 à 10 579 fonctions sur 17 401 vérifiées à l'octet près, 60,8 %), `0088513a4` (les 13 unités marquées device, 10 interview et 3 customize, découpées en fragments PAL sur le go du propriétaire dans la session décomp : 10 603 sur 17 401 d'après son message, devices 777 à 784, octets USA inchangés) et `db0e9e879` (`docs/NRO_REGIONS.md` seulement : le total après les 13 unités est 10 612 sur 17 401, 61,0 %, le message de `0088513a4` était une erreur de calcul) ; 65 fichiers, config, `symbols.txt`, `docs/NRO_REGIONS.md`, la base d'audit et des fragments PAL sous `src/**/regional/` et `*_pal_regional.c` ; trois fichiers de fragments PAL existants changent, `_prolog_pal_regional.c` et `toolkit_b_pal_regional.c` de `customize` et `interview_pal_regional.c`, aucun n'est compilé par le port ; la décomp indique 4 750 objets USA égaux). Probe 3 863 sur 3 865 fichiers en ppc32 et en a64 avec src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_db0e9e879.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; `make test` 14 tests OK ; `make check` propre au `db0e9e879` ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. Un run Ryujinx du NRO heapcheck (environ 33 s de temps émulé) : frame 374, le `GP WAIT Timeout` et le chemin de reset du jeu (`OSResetSystem`, `left main (0)`), `Shutdown complete`, aucun fault, la même fin que les rondes précédentes. L'attente de la chaîne de build n'a rien lu de périmé cette fois (`round2.done` supprimé avant le lancement, le Monitor attendait sa ligne `finished`, et les fichiers de sortie étaient datés après le build). Le NRO de cette ronde n'a pas tourné sur la console, qui garde le `fc445f4` (le même code, seul le pointeur de la décomp bouge).
  - Ronde de décomp du `9d0c8d954` (tirée sur le « go ronde » du propriétaire du 2026-12-14, trois commits côté décomp après `db0e9e879` : `a9781b0b0` « PAL round 3 » (lots 32-37, GFZP01 à 11 004 fonctions sur 17 401 vérifiées à l'octet près, 63,2 %), `9e2559a46` (compléments de la ronde 3, 11 062, 63,6 %, devices 802) et `9d0c8d954` « PAL round 4 » (lots 38-47 et les patchs retenus appliqués sur le go du propriétaire dans la session décomp : 12 517 sur 17 401, 71,9 %, devices 841, octets USA inchangés) ; 130 fichiers, 289 377 lignes ajoutées : config, `symbols.txt`, `docs/{ASM_POLICY,NRO_REGIONS}.md`, la base d'audit, `tools/portable/auditall.py` et des fragments PAL). Trois fichiers source que le port compile changent, chacun seulement dans `VERSION_GFZP01`, donc les branches USA que le port construit sont les mêmes : `include/dolphin/ax.h` (l'`AXPB` PAL de 0xF4 octets, `AXVPB` 0x22C ; l'`AXPB` USA reste à 0xEC et `AXVPB` à 0x224), `include/dolphin/gx/GXPriv.h` (le `GXData` PAL à trois jeux de régions de textures, 0x5B0 ; l'USA reste à 0x4F8) et `src/rel/main_rel/accessory.c` (la macro `ACCESSORY_NO_DRAW_ID`, 184 en USA et 185 en PAL, dans `fn_1_115BE8` et `fn_1_11677C` ; la décomp dit que ses objets USA sont identiques). Probe 3 863 sur 3 865 fichiers en ppc32 et en a64 avec src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_9d0c8d954.md` égaux à ceux de la ronde précédente sauf la ligne de titre et deux numéros de ligne dans la liste abi (`GXPriv.h` 1269 à 1282, `accessory.c` 2794 à 2800, les lignes que les trois diffs ajoutent) ; `make test` 14 tests OK ; `make check` propre au `9d0c8d954` ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. Un run Ryujinx du NRO heapcheck (environ 19 s de temps émulé) : frame 374, le `GP WAIT Timeout` et le chemin de reset du jeu (`OSResetSystem`, `left main (0)`), `Shutdown complete`, aucun fault, la même fin que les rondes précédentes. Le NRO de cette ronde n'a pas tourné sur la console, qui garde le `fc445f4` ; contrairement aux deux dernières rondes le code n'est pas le même, les en-têtes ci-dessus ont changé (seulement dans `VERSION_GFZP01`).
  - NRO de `acaae35` (la ronde de `9d0c8d954` ; link 2026-12-15T12:26Z, 35 696 454 octets, md5 `83078fc97149a07cc6da9c8e028bf09a`) déposé sur la console à 15:23, après un arrêt : la troisième lecture de `fzerogx.log` avant l'échange a rendu une entrée de taille 0, de date 1970 et sans droits (deux fois), donc le NRO n'a pas été remplacé ; le propriétaire a fermé le jeu (il tournait, un run du seul launcher de `fc445f4` qui a écrit un nouveau log de 1 674 octets), après quoi le log s'est lu trois fois pareil et l'échange a eu lieu : `.new` relu avec le même md5, puis remplacé et relu, même md5. Pas exécuté depuis : on ne sait rien de ce NRO sur la console. Clés de shaders fusionnées de nouveau (le même jour, à la demande du propriétaire, `make spec-keys` sur les `tev_keys_new.txt` et `xf_keys_new.txt` de la console, récupérés après le dépôt) : 26 clés tev et 3 clés xf qui manquaient aux listes ; `assets/shader_keys/tev_keys.txt` contient maintenant 2 555 clés et `xf_keys.txt` 362 (les fichiers sont ceux du 2026-12-13 à 22:45 et 22:53, ces clés viennent donc de runs postérieurs à la fusion précédente) ; une seconde fusion en ajoute 0, aucune ligne retirée. Pas de build : le prochain NRO compilera les 29 shaders spécialisés ; les packs SD de la console ne sont pas touchés.
  - Run console du NRO `acaae35` (log `fzerogx.log`, stamp `acaae35, linked 2026-12-15T12:26Z` à la ligne 1, 230 441 octets, 15:32 ; le fichier n'a pas bougé sur deux lectures) : GFZE01, portable, 4:3 stretch, EFB scale 1, frame skip auto, environ 146 s de jeu, 8 466 images, circuits `st05` (la démo, quelques secondes après le lancement) et `st34` ; 0 `CRASH`, 0 faute, `pad: Minus held 3 s, quitting` par le propriétaire, `game: left main (0)`, `launch: game returned 0`, `Shutdown complete`. Premier run console d'une ronde dont des sources compilées ont changé (`ax.h`, `GXPriv.h`, `accessory.c`, dans `VERSION_GFZP01` seulement) : il montre le démarrage, deux circuits et une sortie propre sur le disque USA, ce que prédisent les branches USA inchangées ; il n'exerce ni un disque PAL, ni un replay, ni le mode Story. Performance sur 71 échantillons `gx_dk: perf` : de 39,7 à 60,7 fps (59,7 fps au dernier, 585 draws par image). Shaders : le launcher a listé `26 tev and 3 xf keys waiting to be compiled` (les clés fusionnées le même jour ne sont dans aucun pack de ce NRO, construit avant la fusion) et le propriétaire n'a pas lancé la ligne de compilation ; le jeu a chargé 3 858 modules tev et 359 xf depuis romfs plus 21 tev et 1 xf depuis les packs SD, en a utilisé 289 tev et 94 xf, et a journalisé 1 clé tev inconnue (2 états dessinés avec la variante all-divides), ajoutée à `shaders/tev_keys_new.txt` sur la console (58 lignes maintenant, pas encore fusionnée dans `assets/shader_keys/`).
  - Clé de shader fusionnée (2026-12-15, à la demande du propriétaire, `make spec-keys` sur les `tev_keys_new.txt`, 58 lignes, et `xf_keys_new.txt`, 8 lignes, de la console, récupérés après le run de `acaae35`) : la 1 clé tev que ce run a journalisée comme inconnue, aucune pour xf ; `assets/shader_keys/tev_keys.txt` contient maintenant 2 556 clés et `xf_keys.txt` 362 ; une seconde fusion en ajoute 0, aucune ligne retirée. Pas de build : le prochain NRO la compilera ; les packs SD de la console ne sont pas touchés.
  - Ronde de décomp du `cd3251674` (tirée sur le « go ronde » du propriétaire du 2026-12-16, trois commits côté décomp après `9d0c8d954` : `e3bb739d8` « PAL round 5 » (lots 48-57 et les patchs retenus appliqués sur le go du propriétaire : GFZP01 à 16 248 fonctions sur 17 401 vérifiées à l'octet près, 93,4 %, devices 850, octets USA inchangés), `cdbbe63fa` « PAL round 6 » (lots 58-67 : 16 502, 94,8 %) et `cd3251674` (le tri d'audit des 172 lignes non triées de la ronde 6 : 159 verdicts, 13 vrais défauts de build hôte PAL laissés ouverts, aucun atteignable tant que le port ne compile que GFZE01) ; 326 fichiers, 200 118 lignes ajoutées et 1 670 retirées : config (fragments, unités et splits `GFZP01` et `GFZE01`), `symbols.txt`, `docs/{ASM_POLICY,NRO_REGIONS}.md`, la baseline d'audit, `tools/portable/auditall.py` et 311 fichiers sous `src/`, tous des fragments régionaux PAL (309 ajoutés, `cloth_pal47_regional.c` supprimé, `sel_b_pal43k_regional.c` modifié). Contrairement à la dernière ronde, aucune source ni aucun en-tête hors de ces fragments n'a changé : les sources compilées sont celles d'`acaae35`. Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_cd3251674.md` égaux à ceux de la ronde précédente sauf la ligne de titre (aucun numéro de ligne n'a bougé) ; `make test` 14 tests OK ; `make check` propre à `cd3251674` ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leurs tailles. Un run Ryujinx du NRO heapcheck (`Shutdown complete` à 38,3 s de l'horloge invitée, contre environ 19 s la dernière ronde ; le temps de Ryujinx ne prouve rien ici) : image 374, deux `GP WAIT Timeout`, le chemin de reset du jeu (`OSResetSystem` deux fois, `left main (0)`), `Shutdown complete`, aucune faute, la même fin que les rondes précédentes. Le NRO de cette ronde n'a pas tourné sur la console, qui garde `acaae35`.
  - Le `GP WAIT Timeout` du jeu sur Ryujinx, trouvé et supprimé (2026-12-16, à la demande du propriétaire ; il avait terminé 4 des 6 runs Ryujinx précédents à la frame 374 par le chemin de reset du jeu, M-146). Cause prouvée par un détecteur (deux lignes de log : `the decoder waited N ms for the renderer to free a frame` et `the draw-done event ran N ms after the game queued it`, plus `waited N ms for the GPU to finish frame F before reusing its slot`) : à la frame 374, la première frame de course (3 600 à 3 800 draws), le thread GPU de Ryujinx a retenu le thread de rendu 4 627 ms à la barrière du slot (son propre log : `WaitOnSyncpoint ... took more than 1000ms`) ; le décodeur, bloqué sur une frame libre dans la copie d'affichage, a attendu 4 636 ms ; l'événement draw-done placé derrière s'est exécuté 4 678 ms après sa mise en file par le jeu, dont 4 678 dans la file, 0 de décodage, 4 636 d'attente du rendu, si bien que l'attente d'une seconde du jeu (`avsystem.c`, puis son reset dans `_prolog.c`) a expiré. Thread du jeu sur le cœur 0, décodeur sur le cœur 2 : ce n'est pas un problème d'ordonnancement, et l'événement n'a pas été mis en file en retard. Les statistiques du décodeur l'avaient caché : leurs compteurs ne grossissent qu'à la fin d'une attente, donc une attente encore en cours quand la ligne de 2 secondes est écrite n'y figure pas (856 ms sur 2 s paraissaient du repos). Un run avec le fichier SD `uber_only` (tous les draws à l'ubershader) a déclenché le timeout plus tôt, sur une frame d'un draw (`sending object 0/0`, une attente de syncpoint de plus d'1 s dès son premier draw) : ce qui bloque est le thread GPU de Ryujinx à la première utilisation de gros shaders, pas le volume donné au décodeur (la traduction des shaders elle-même est déduite de cela, non mesurée). Correctif, dans le code plateforme : le décodeur n'attend une frame libre que `RENDERER_STALL_MS` (250 ms, `gx_game.c`) ; ensuite `fzgx_fq_acquire_timed` (`gx_frame.c`, une attente à délai contrôlée sur l'horloge monotone) signale un blocage, le décodeur reprend la frame qu'il vient de soumettre (`fzgx_fq_take_back`) et enregistre la suivante dedans, sans attendre, jusqu'à ce que le rendu libère un tampon. Les frames faites entre-temps ne sont pas dessinées (l'écran garde la dernière), une invalidation de textures dans l'une est reportée sur la suivante (`carry_tex_invalidated`), et le log dit quand un blocage commence, combien de temps il a duré et combien de frames n'ont pas été remises. Une première version, où le thread de rendu signalait le blocage après 250 ms d'attente de barrière, n'a pas marché : Ryujinx rend la main à `dkFenceWait` après environ une seconde quel que soit le délai, au-delà de la seconde du jeu. Tests : `test_queue_stall` et `test_carry_invalidate` dans `test_gx_frame` (ASan et TSan), `make test` OK. Run Ryujinx (NRO heapcheck, la config SD des rondes précédentes : 16:9, EFB scale 2, frame skip off) : aucun `GP WAIT`, aucun `OSResetSystem`, aucune faute, aucun `decoder error`, aucun échec de contrôle de heap ; cinq blocages (411, 594, 635, 3 155 et 7 350 ms, avec 6, 7, 10, 2 et 109 frames non remises) ; le jeu a continué jusqu'à la frame 7 800 dans une course Story (`mode 9 submode 140`) à environ 32 fps et 310 draws par frame, et a été arrêté après 326 s d'horloge invitée en tuant le processus Ryujinx. Un run Ryujinx du build heapcheck ne se termine donc plus tout seul à la frame 374 : l'arrêter (10 minutes au plus). Limites : l'image après un blocage n'a pas été regardée ; non exécuté sur la console, dont les logs récents montrent une attente de slot maximale de 11 ms, donc le nouveau chemin ne devrait pas s'y exécuter (un rendu bloqué 250 ms abandonnerait désormais des frames là où le jeu se réinitialisait) ; cette session a fait cinq runs Ryujinx, deux de plus que les trois permis pour un bug inconnu (le propriétaire a demandé le correctif ; un run était invalide, l'option de debug étant un fichier SD et non une ligne de `config.ini`, et un a lancé une seconde instance par-dessus une première encore vivante).
  - Ronde de décomp du `4dc02337c` (tirée sur le « go ronde » du propriétaire du 2026-12-16, deux commits côté décomp après `cd3251674` : `a0dccfb9e` (trois fragments PAL qu'aucune entrée de `regional_fragments.json` ne référence, `rodata_0_pal52_0`, `rodata_0_pal52_1` et `rodata_6A0_pal52_1`, supprimés ; baseline d'audit de 13 194 à 13 185 clés) et `4dc02337c` (les 13 défauts de build hôte PAL que le tri d'audit de `cd3251674` avait laissés ouverts corrigés : dispositions USA pour les données burner et motion de `pal61b`, texte char dans `data_pal67_B18`, bourrages de vues réservés à l'hôte de `pal59s` sous `__MWERKS__` ; baseline de 13 185 à 13 168 clés ; la décomp indique les octets MWCC inchangés, 850 devices)) ; 9 fichiers, 71 lignes ajoutées et 712 retirées : `config/GFZP01/main_rel/symbols.txt`, `docs/NRO_REGIONS.md`, la baseline d'audit, les trois fragments supprimés et trois modifiés (`lbl_1_data_2BD54_pal61b.c`, `sel_static_disp_c_pal59s_regional.c`, `data_pal67_B18.c`), tous des fragments régionaux PAL que le port ne compile pas (il ne construit que GFZE01), donc les sources compilées sont toujours celles d'`acaae35`. Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_4dc02337c.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; `make test` 14 tests OK ; `make check` propre à `4dc02337c` ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leurs tailles. Un run Ryujinx du NRO heapcheck, le premier d'une ronde depuis le correctif du GP WAIT : 483 s d'horloge murale, image 13 200 d'une course en mode histoire (`mode 9 submode 140`), aucun `GP WAIT Timeout`, aucun `OSResetSystem`, aucune faute, aucun `decoder error`, aucun `failed its check` ; cinq blocages du rendu absorbés (le rendu a redessiné après 2 804, 493, 299, 3 474 et 300 ms, avec 2, 1, 2, 96 et 1 images non transmises), le décodeur a attendu 491 ms une fois une image, deux attentes de slot de 300 ms ou plus journalisées. J'ai arrêté Ryujinx à 483 s, donc le run finit sans `Shutdown complete`, contrairement aux runs des rondes précédentes que le reset du jeu terminait à l'image 374 ; l'image après un blocage n'a toujours pas été regardée. Le NRO de cette ronde n'a pas tourné sur la console, qui garde `acaae35`.
  - Session console du 2026-12-17 au 2026-12-18 (NRO `fbae94a` et trois builds de détecteur, chacun déposé sur la parole du propriétaire avec le protocole complet : trois lectures identiques de `fzerogx.log`, `.new`, md5 de la relecture, échange, md5 du fichier final ; seuls le NRO et les logs ont été écrits, jamais la carte mémoire, `disc/` ni `config.ini`). (1) `fbae94a` lui-même (md5 `5b121029`) : log console de 21:54, 1 300 s, frame 75 000, 630 échantillons de perf de 23,2 à 61,2 fps, plus longue attente de slot 13 ms, aucune ligne `renderer is stalled` (le chemin de file du correctif GP WAIT n'a pas servi sur la console), `Shutdown complete`. (2) Le propriétaire a demandé le disque USA en ISO : `GFZE01.iso` (1 459 978 240 octets, packé par `fzgx_disc.py pack`) a été envoyé en `.part` puis renommé, sans téléchargement ni somme de contrôle ensuite comme demandé ; le run console depuis cette ISO (22:18) liste `disc 2: GFZE01 ...GFZE01.iso`, la lance, tourne 152 s jusqu'à la frame 8 400 sans faute ni blocage, 74 échantillons de perf de 41,2 à 60,6 fps, et atteint le menu en 14,4 s contre 18,5 s depuis le dossier (un run chacun) ; un second run (22:21, 58 s) a rouvert `staff_ghost/ghost1.dat`. Le chargement ISO marche sur la console ; le contenu n'a pas été comparé bit à bit. (3) Le propriétaire ne voit pas l'écart de temps rouge au-dessus de la mini-map en Time Attack contre un fantôme, puis que seules les flammes des réacteurs du fantôme sont dessinées, pas son corps : M-159. Trois builds de détecteur (stamps `fbae94a-dirty` de 21:25Z, 22:56Z et 23:17Z) : les deux premiers lisaient le bloc du fantôme `lbl_1_bss_7B180` aux décalages en octets du RETAIL, ce qui est faux sur l'hôte (`unk_16C8` est à `0x1998`, pas `0x16C8` ; les pointeurs s'élargissent), donc tout ce qu'ils affichaient du bloc sauf `unk_8` a été retiré dans M-159 et la décomp prévenue ; `src/launcher/ghost_probe.c` lit maintenant le bloc par le `GhostBssState` de la décomp (test `tests/test_ghost_probe.c`, dans `make test`), et le log a `ghost:` (toutes les 2 s tant qu'un champ est non nul), `ghost2:` et `ghost watch:` (une ligne par retrace où un champ ou un hash des deux plages bouge, dès le premier retrace, plafonnée). Résultat console du build de 23:17Z (log de 00:31, 117 s, sans faute) : le bloc tient `active` 1, id GhostCalc 44, compte 1 et temps d'affichage 1 dès 0,19 s dans chaque course (la course contre le fantôme du staff et celle contre le propre fantôme, type de course 2), alors que toutes les globales simples que lit `fn_1_ED540` (`ghostCount`, `ghostShowTime`, `ghostTimer`, `ghostDiff`, `ghostTime`, `ghostActive`, `ghostMode`, `ghostBonus`) restent à 0 : le défaut d'objets éclatés de M-159 est prouvé à l'exécution. Le correctif est celui de la décomp (les 20 noms simples du bloc du lecteur rendus membres de `GHOST_BSS`, en file derrière son audit) ; on ne sait pas s'il ramène l'écart et le corps du fantôme. Aussi : M-129 marquée corrigée sur la parole de la décomp (son statut ouvert était périmé), et une vérification côté port de M-105 et M-123 consignée dans `DECOMP_REQUESTS` (aucune ligne d'échec d'allocation du tas dans le run console de `acaae35` ni dans le run Ryujinx de `4dc02337c` ; le circuit est dessiné).
  - Ronde décomp de `b34ee6931` (tirée au « go ronde » du propriétaire du 2026-12-18, sept commits côté décomp après `4dc02337c` : `896057e03` (pads de vues PAL), `ae19bd754` (`fn_1_9BBE4` en bloc PAL, gardes NULL hôte pour 8 lignes `nullres` et `fn_1_155120`), les rondes d'audit `097eb8081`, `a13320acd`, `f20f1c6a2` (gardes NULL hôte, corrections de fragments PAL, audit de la classe 57, outils de fusion des verdicts et d'edit-check), la base `7c7e88151` et la ronde r850 `b34ee6931` (les lignes non prouvées restantes fermées, 14 fragments PAL qui compilent sur l'hôte, les noms du lecteur du ghost de M-159, outils de clôture de ronde ; base d'audit à 9 703 clés, 0 non triée, 0 non prouvée, selon la décomp)) ; 180 fichiers, 12 918 lignes ajoutées et 8 130 retirées, dont 134 sous `src/` ou `include/` (60 sans nom PAL, parmi eux `src/rel/main_rel/*.c`, `src/dol/*` et `include/fzgx_nonnull.h`) : contrairement à la ronde précédente, celle-ci change des sources que le port compile. La décomp indique les octets MWCC inchangés (pour le changement de M-159 : comparaison mwcc de 4 374 unités, 0 différente, `shasum` 16 sur 16 en GFZE01 et GFZP01, 850 devices) ; le port n'a pas relancé cette barrière. Côté port : probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat, analyse de lien et abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_b34ee6931.md` égaux à ceux de la ronde précédente sauf la ligne de titre et les numéros de ligne des lignes abi ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. **M-159** : les noms simples `ghostCount`, `ghostShowTime`, `ghostTimer`, `ghostDiff`, `ghostActive`, `ghostMode` et `ghostTime` n'existent plus comme symboles (macros sur des membres de `GhostBssState`, hôte seulement), donc le port a retiré ses déclarations `extern` de `game_run.c` : la ligne `ghost:` (compte, temps d'affichage, temps `unk_17BC`, chrono de tour, écart, bonus) et les lignes `ghost2:` et `ghost watch:` lisent les membres par la sonde typée, qui a gagné `time` (`unk_17BC`) d'abord comme assertion en échec de `test_ghost_probe` ; `ghost:` n'affiche plus de seconde colonne. Une course Ryujinx du NRO heapcheck (l'`auto_input` du dossier du jeu, une course Story ; le ghost n'y est pas exercé) : 422 s d'horloge, dernière image journalisée 16 500 (`mode 9 submode 140`), 50 fps en course, pas de `GP WAIT Timeout`, pas de `OSResetSystem`, pas de faute, pas de `decoder error`, pas de `failed its check`, six blocages du moteur de rendu absorbés (attentes de slot de 4 543, 523, 426 et 1 960 ms journalisées), arrêtée par moi à la limite de 7 minutes, donc la course finit sans `Shutdown complete`. Le bloc du ghost avant la course lit `unk_16C8` -1 et `unk_16CC` 0xFF dès l'image 8, comme sur la console. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le build détecteur `fbae94a-dirty` du 2026-12-17T23:17Z ; la correction de M-159 n'est donc pas confirmée : il faut le log du propriétaire d'une course Time Attack contre le ghost du staff et contre son propre ghost.
  - Run console de la ronde de `b34ee6931` (2026-12-18, le NRO du commit `b170608` déposé sur la parole du propriétaire avec le protocole complet : huit lectures identiques de `fzerogx.log` (210 561 octets, 00:31) avant et une dernière juste avant l'échange, `.new` relu avec le même md5 `e01e4d99…`, fichier final relu et comparé, aucun `.new` laissé) : le log du propriétaire de 12:13 (stamp `b170608, linked 2026-12-18T02:00Z`, 204 s, `Shutdown complete`, 41,3 à 60,8 fps, aucune faute) contient deux courses Time Attack, le ghost du staff puis le propre ghost du propriétaire. **M-159 confirmé sur la console** : les noms du lecteur voient le bloc (compte 1, temps d'affichage 1 et id `GhostCalc` 44 dès le départ de chaque course), `time` bouge, le chrono de tour est posé à chaque changement de tour et l'écart de tour rangé (546, -1 123, -3 679, -6 586), tout cela restant à 0 à `fbae94a` ; le propriétaire dit « ça fonctionne », sans détail sur l'image. Deux notes côté port : `ghost watch:` a atteint son plafond de 400 lignes à l'image 3 557 parce que `time` change toutes les quelques images (la seconde course n'est couverte que par les lignes `ghost:`), et le `diff` de la première course (546) est encore là quand la seconde commence. Les détails sont dans M-159 de `DECOMP_REQUESTS`.
  - Ronde décomp de `9ca80445e` (tirée au « go ronde » du propriétaire du 2026-12-18, un commit côté décomp après `b34ee6931` : `9ca80445e`, sa réponse à la demande M-160 point 2 : les neuf fichiers régionaux PAL qui ne compilaient pas avec GCC pour AArch64 (`emb_paste_editor`, `toolkit`, `font`, `font_b`, `font_d`, `load`, `memcard`, `sel_static_disp_b`, `sel_static_disp_c`, tous `_regional.c`) compilent maintenant d'un seul bloc avec les options GFZP01, et `tools/portable/linkcheck.py` construit les fragments de fichier entier pour la PAL et le JP) ; 11 fichiers, 450 lignes ajoutées et 4 retirées, dont neuf fragments PAL que le port ne compile pas (il ne construit que GFZE01) et deux autres qui sont un outil et son README, donc les sources compilées sont toujours celles de `b34ee6931`. La décomp indique 0 erreur dans son propre compile de fichier entier des neuf et 0 objet différent selon son `regcheck`, texte MWCC inchangé selon ce seul contrôle ; le port ne l'a pas relancé. Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat, analyse de lien, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_9ca80445e.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. Une course Ryujinx du NRO heapcheck (l'`auto_input` du dossier du jeu, une course Story) : 156 s d'horloge, image 4 800 journalisée (`mode 9 submode 140`), 33 fps en course, pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas de faute invité, pas de `decoder error`, pas de `failed its check`, quatre blocages du moteur de rendu absorbés (attentes de slot jusqu'à 2 980 ms) ; la course s'est arrêtée à 156 s : le log de Ryujinx montre la fermeture de la fenêtre (`TerminationRequested`), le jeu n'a journalisé ni arrêt ni faute, et qui a fermé la fenêtre n'est pas connu, la course est donc plus courte que la limite de 7 minutes. L'expérience GFZP01 des jours précédents (`--version` de `compile_game.py`, `link_game.py` et `game_archive.py`, `FZGX_VERSION` dans le Makefile, `src/compat/pal_stubs.c`, demande M-160) a été mise de côté par `git stash` pour cette ronde et ne fait pas partie de ce commit. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `b170608`.
  - Ronde décomp de `23b315e8b` (tirée au « go ronde » du propriétaire du 2026-12-18, deux commits côté décomp après `9ca80445e`, réponses à la demande M-160 : `c3ec515cc` (`memcard_pal56w_regional.c` : un `#undef lbl_1_bss_960` réservé à l'hôte retirait la macro de `game_mode.h` pour le reste du fichier et des définitions auto-référentes sans garde laissaient le nom brut atteindre l'objet ; il ne reste maintenant que `U game_mode_state`, `regcheck` 14 objets 0 différent) et `23b315e8b` (hôte seulement, sous `#ifndef __MWERKS__` : `fn_1_7B2E8_bounds` en copie statique du corps USA dans `screen_effect_b_pal56w_regional.c`, dont les octets retail PAL56w ne sont vérifiés par aucun fragment ; `interview_rodata` défini dans `lbl_17_rodata_0_pal54_0.c` avec les valeurs PAL54, 0x328 octets contre les 0x324 de la structure d'en-tête ; alias `lbl_3_data_6CE4` vers `lbl_3_data_3D7C` et `lbl_3_data_789C` vers `lbl_3_data_4308` dans `data_3780_pal52_1.c` et `data_3780_pal52_25.c`)) ; les quatre fichiers du second commit et celui du premier sont des fragments PAL que le port ne compile pas (il ne construit que GFZE01), donc les sources compilées sont toujours celles de `b34ee6931` : les 3 928 objets de `make compile-game` ont le même md5 avant et après le tirage (`md5sum` de chaque `.o`, 0 différent). Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat, analyse de lien, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_23b315e8b.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. Une course Ryujinx du NRO heapcheck, faite sur le build de `c3ec515cc` (le premier commit de cette ronde, avant que le second soit tiré ; les objets compilés étant identiques, elle vaut pour cette ronde) : l'`auto_input` du dossier du jeu, une course Story, 426 s d'horloge, image 9 600 journalisée (`mode 9 submode 140`), pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas de faute invité, pas de `decoder error`, pas de `failed its check`, quatre blocages du moteur de rendu absorbés (attentes de slot jusqu'à 3 335 ms), arrêtée par moi à la limite de 7 minutes, donc la course finit sans `Shutdown complete` ; les 190 périodes de statistiques vont de 0,7 à 60,1 fps, médiane 23,4 (la dernière 18,3 fps), la cause de la médiane basse n'a pas été cherchée, et la machine était chargée par des copies de rapports et des éditions de FINDINGS pendant une partie de la course. Les détecteurs du ghost, lus dans cette course Story : le bloc du ghost était actif (`ghost2:` `active 1`, id GhostCalc 43, sélecteur Story 0x2, type de course 5, compte 1, temps d'affichage 1, temps et chrono de tour à 0) pendant toute la course ; le bloc n'a pas été comparé à la course Story d'un build antérieur, c'est donc une observation, pas un changement. `make test` a d'abord échoué sur `test_vi` (un test de cadence : des fenêtres de quelques millisecondes autour de ticks de 16,7 ms) pendant que les compilations Rust de la session décomp chargeaient cette machine (load average près de 60) : il a échoué dans 1 exécution isolée sur 6 et dans les deux `make test` tentés sous cette charge (chacun arrêté à 18 tests) ; le test et `vi.c` n'ont pas changé dans cette ronde, et `make test` a ensuite passé en entier (35 OK) avec le load average près de 11. L'expérience GFZP01 des jours précédents a été mise de côté par `git stash` et ne fait pas partie de ce commit. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `b170608`.
  - Ronde décomp de `c6584438c` (tirée au « go ronde » du propriétaire du 2026-12-18, deux commits côté décomp après `23b315e8b`, réponses à la demande M-160 : `08927eea8` (`lbl_1_rodata_3278` : la table `ScreenFxEntry` de cinq entrées, 0x50 octets, dans `screen_effect_b_pal34_regional.c`, et un objet statique de 0xB4 octets dans `screen_effect_b_regional.c` sous `!__MWERKS__ && VERSION_GFZP01`, avec les cinq flottants que le code lit) et `c6584438c` (définitions réservées à l'hôte : les textes statiques `lbl_1_data_406C`, `40C8`, `4128`, `4144` et `4198` dans `camera_c_regional.c`, égaux octet pour octet à l'assembleur PAL selon la décomp, et les symboles communs `lbl_1_bss_716C0`, `718B4`, `718B8` et `7730A` dans `memcard_pal28_regional.c`)) ; quatre fragments PAL que le port ne compile pas (il ne construit que GFZE01), donc les sources compilées sont toujours celles de `b34ee6931` : les 3 928 objets de `make compile-game` ont le même md5 avant et après le tirage (0 différent). Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat, analyse de lien, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_c6584438c.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. Pas de course Ryujinx dans cette ronde : les objets étant identiques, la course heapcheck de la ronde précédente (426 s, image 9 600, pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas de faute invité) vaut pour elle. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `b170608`. L'expérience GFZP01 (demande M-160) a été mise de côté par `git stash` et ne fait pas partie de ce commit.
  - Ronde décomp de `dfc444cd2` (tirée au « go ronde » du propriétaire du 2026-12-19, deux commits côté décomp après `c6584438c`, réponse à la question du port sur les noms de fichiers du disque PAL pour la demande M-160) : `0d0d4e81e` (les cinq fragments PAL qui demandaient encore des fichiers `fze.*` au disque disent maintenant `fzp` : `face_pal40_regional.c` `"fzp."`, `print_pal56n/56w/58w_regional.c` `"fzp.%s.rel"`, `movie_pal64w_regional.c` `"fzp.movie_module.rel"` ; les images retail PAL contiennent ces chaînes et aucune forme `fze`) et `dfc444cd2` (`tools/portable/palstrings.py`, un contrôle en lecture seule des cellules de texte des fragments PAL contre les octets retail PAL, avec sa référence de 2 953 constats dans 54 fichiers ; aucune source de jeu modifiée ; la décomp dit qu'environ 480 littéraux distincts de 25 fragments PAL sont encore du texte USA ou des remplaçants anglais, un contenu que le contrôle PAL ne voit pas). Huit fichiers de la décomp ont changé (les cinq fragments PAL, l'outil, sa référence et son README), aucun compilé par le port (il ne construit que GFZE01), donc les sources de la décomp compilées sont toujours celles de `b34ee6931`. Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat, analyse de lien, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_dfc444cd2.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. Cette ronde, les objets n'ont pas été comparés avant et après le tirage (le stash qui a mis l'expérience de côté a fait refaire 7 849 d'entre eux à `make`) ; l'ELF du NRO a été comparé à l'ELF du build déposé `3a3a6d3` : `.text` et `.rodata` ont les mêmes tailles, `.data` est égal octet pour octet, et 372 octets d'une page de 4 Kio de `.text` et 3 octets de `.rodata` diffèrent, ce qui est le changement d'une ligne de `src/launcher/main.c` du lanceur fait depuis (`Cannot create %s` devenu `Cannot create %.*s`, commit `20079c3`). `make test` 35 OK, `make check` propre. Pas de course Ryujinx dans cette ronde : aucune source de la décomp que le port compile n'a changé, et la machine était chargée (charge moyenne 64 pendant les builds de la session décomp), donc la course heapcheck de `c3ec515cc` (426 s, image 9 600, pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas de faute invité) vaut pour elle. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `3a3a6d3`. L'expérience GFZP01 (demande M-160) a été mise de côté par `git stash` et ne fait pas partie de ce commit ; son fichier de bouchons et son repli `fze` vers `fzp` dans `dvd.c` restent des décisions ouvertes.
  - Ronde décomp de `8f532c4e3` (tirée au « go ronde » du propriétaire du 2026-12-19, deux commits côté décomp après `dfc444cd2`, le second répondant à la demande M-160) : `bbc431487` (`palstrings.py` prend `-fsigned-char` et `-D__SWITCH__` dans `portflags.json`, donc l'étape `portflags` du contrôle passe) et `8f532c4e3` (le premier fragment PAL placé à des adresses PAL explicites : `configure.py` et `version_sweep.py` acceptent `pal_split` dans `regional_fragments.json`, et `src/rel/main_rel/data/regional/lbl_1_data_46EB8_palonly.c` porte les 118 noms du `.data` PAL de `main_rel` de 0x46EB8 à 0x47B80 ; sur l'hôte il définit les 97 noms `lbl_1_data_46F58` à `47990` que `rod6FF0_pal61.c` référence, ce qui fait passer l'analyse de lien PAL de la décomp de 690 à 593 noms non définis sans nouvelle ligne ; 116 des 118 objets sont égaux octet pour octet au retail en AArch64, les deux autres, `lbl_1_data_47A5C` et `47B40`, sont des tables de pointeurs de 104 et 112 octets en LP64 là où la PAL en a 60 et 64 ; la décomp a mesuré PAL et USA à 16/16 et son contrôle passe, JP non vérifié, rien exécuté sur console). Sept fichiers de la décomp ont changé (ce fragment, `configure.py`, `version_sweep.py`, `palstrings.py`, `config/GFZE01/regional_fragments.json` et deux documents sur les régions), aucun compilé par le port (il ne construit que GFZE01), donc les sources de la décomp compilées sont toujours celles de `b34ee6931`. Probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat, analyse de lien, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) : inchangés, et `docs/reports/{probe,probe_compat,link,abi}_8f532c4e3.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; le NRO, le NRO heapcheck et `abi-check` se construisent, et `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. L'ELF du NRO contre celui de la ronde précédente (`7b6c1fe`) : `.text` (4 562 256 octets), `.rodata` (453 256) et `.data` (477 360) sont égaux octet pour octet. `make test` 35 OK, `make check` propre. Pas de course Ryujinx dans cette ronde : le code que le port lie est égal octet pour octet à celui qui a tourné, donc la course heapcheck de `c3ec515cc` (426 s, image 9 600, pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas de faute invité) vaut pour elle. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `3a3a6d3`. L'expérience GFZP01 (demande M-160) a été mise de côté par `git stash` et ne fait pas partie de ce commit.
  - Expérience GFZP01 (demande M-160, 2026-12-19 ; Ryujinx seulement, rien exécuté sur console) : `make game-nro FZGX_VERSION=GFZP01 BUILD_DIR=<dossier propre> USA_GAME=<arbre compile-game d'une construction GFZE01>` compile l'ensemble de fichiers PAL de la décomp (`probe_build.py`, `compile_game.py`, `link_game.py` prennent `--version`), `game_archive.py` lie les objets PAL en entier et garde les objets USA en repli faible dans une seconde archive, et `src/compat/pal_stubs.c` / `pal_gx.c` remplacent ce que l'ensemble PAL de la décomp ne définit pas (environ 430 objets de données remplis de zéros, le pas de temps du séquenceur et six gestionnaires de messages, `fn_8003A7C4`, les modes de rendu PAL). La construction par défaut ne change pas (`FZGX_VERSION ?= GFZE01` ; `make -n` n'y montre aucun nouvel indicateur). Sur Ryujinx, avec le disque PAL, le titre atteint l'écran de la carte mémoire et le dessine en entier (cadre, texte, OUI / NON, 0 erreur de décodeur GX) quand trois choses que la décomp n'a pas encore sont fournies dans une copie de travail ou un fichier local : les objets `static` de portée fichier de `memcard.c` et `memcard_pal56w_regional.c` rendus partagés (33 noms), les unités GX USA compilées avec `-DVERSION_GFZP01` et `GXInit.c` gardé, et les octets du `.rodata` PAL (lus dans la construction du disque PAL du propriétaire vers `src/compat/pal_rodata_local.c`, ignoré par git ; sans lui `pal_stubs.c` donne des objets faibles à zéro, toute constante flottante vaut 0.0, et l'écran montre un coin de fenêtre au centre et aucun texte). Le détail et la liste de ce dont la décomp a besoin sont dans M-160 de `DECOMP_REQUESTS`. Rien des données ni du code du jeu n'est dans le commit. Suite du 2026-12-19 sur un clone de travail de la décomp à `c66bf3e4d` (bibliothèque GX pour la PAL en C ; le sous-module reste à `a731bc4e0`) : `compile_game.py` compile maintenant aussi, pour une version autre que GFZE01, les 16 unités USA `dol/gx/*.c` pour lesquelles la version n'a pas de C, avec les defines de la version (elles remplacent les unités recompilées à la main de l'expérience ; `GXInit.c` compile pour la PAL tel quel), les fragments `pal_split` de la décomp définissent 258 des 400 noms de données et 21 des 22 noms `.rodata` que le port bouchait (`lbl_1_rodata_27B0` est le `lbl_1_rodata_2A98` de la décomp : un `--defsym` de l'éditeur de liens), et `fn_8003A7C4` est dans la décomp, donc `src/compat/pal_gx.c` et le fichier local des `.rodata` ont disparu et `pal_stubs.c` garde 172 objets de données remplis de zéros (dont 30 sont les cibles de relocation des tables de pointeurs de `lbl_1_rodata_97A0_palonly.c`). Avec cette tête, le NRO PAL se lie sans symbole non défini et, sur Ryujinx, dessine l'écran de la carte mémoire en entier et centré (0 erreur de décodeur) avec les `.rodata` propres de la décomp, mais son texte est bleu foncé : les fragments `.rodata` typés de la décomp tiennent certains mots de couleur en `f32` (octets inversés sur l'hôte) et certains doubles en deux mots dans le mauvais ordre (signalé dans M-160). Pas exécuté sur une console.
  - Ronde décomp de `e86c72736` (tirée à la ronde du 2026-12-19, trois commits côté décomp après `8f532c4e3`, tous répondant à la demande M-160) : `3d4894ada` (31 autres plages `.data` propres à la PAL en fragments `pal_split` et `tools/portable/pal2c.py`, qui reconstruit les 32 fragments octet pour octet), `c1c818e4a` (39 plages qui commencent à 4 mod 8, ajoutées entre des marqueurs `pal2c:begin`/`pal2c:end` au fragment qui finit où elles commencent) et `e86c72736` (les 33 objets `static` de portée fichier de `memcard.c` et `memcard_pal56w_regional.c`, de `lbl_1_bss_716C0` à `7ABB8`, sont `MEMCARD_SHARED` : `static` sous MWCC, une définition commune sur l'hôte, le `MEMCARD_FWD` du fichier PAL est `extern` sur l'hôte ; la décomp a mesuré 0 objet MWCC différent sur 4 374, PAL et USA 16/16, et son analyse de lien PAL de 593 à 337 noms non définis sans nouvelle ligne). Les deux premiers touchent des fichiers PAL que le port ne compile pas dans sa construction par défaut ; le troisième change `memcard.c`, qu'il compile : l'ELF du NRO contre celui de la ronde précédente (`13506a0`) fait `.text` 4 565 840 octets (+3 584), `.rodata` 454 184 (+928), `.data` 477 360 (égal), `.bss` +288, ce qui est la conséquence des objets de l'hôte qui ne sont plus `static`. Probe et compilation 3 863 fichiers sur 3 865, analyse de lien et abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) inchangés, `docs/reports/{probe,probe_compat,link,abi}_e86c72736.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. Ryujinx, NRO heapcheck (estampille `v0.1.0-rc1-8-g2afd71d-dirty, linked 2026-12-19T12:49Z`) : le parcours scripté a atteint une course et l'image 9 000 et au-delà en 334 s, sans faute invité, sans `GP WAIT Timeout`, sans `OSResetSystem` et sans erreur de décodeur, puis l'émulateur a été fermé de l'extérieur (le journal s'arrête sur `TerminationRequested`, pas sur un abandon invité). `make test` 36 OK (un de plus qu'à la ronde précédente : le test de déterminisme du commit arrivé pendant cette ronde), `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `3a3a6d3`. Les remplaçants de l'expérience PAL listent encore des noms que la décomp définit maintenant (254 des 400 noms de données, les quatre objets de la carte mémoire), à élaguer dans un suivi.
  - Ronde décomp de `a731bc4e0` (tirée à la ronde du 2026-12-19, un commit côté décomp après `e86c72736`, répondant à la demande M-160) : `a731bc4e0` écrit en C typé les 15 unités `.rodata` de `main_rel` propres à la PAL qui commencent à 0 mod 8 (`lbl_1_rodata_<adresse>_palonly.c`, 107 objets, placés avec `pal_split` ; `tools/portable/pal2c.py --new-ro`) : `f32`, `f64` et `u32` en valeurs natives de l'hôte, mots de couleur et de texte en octets dans l'ordre retail, tables de pointeurs avec les cibles de relocation retail, objets mixtes en structures `PalRo_<nom>`. Elles définissent les 22 noms `.rodata` que les remplaçants PAL du port tenaient encore en octets à zéro, et l'analyse de lien PAL perd les 15 lignes non définies `lbl_1_rodata_*` (0 doublon nouveau ; 383 nouvelles lignes MEDIUM latentes, cibles de relocation de tables de pointeurs dont les objets de données PAL n'ont pas de C) ; la décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374. Quatre fichiers de la décomp ont changé hors des fragments (`config/GFZE01/regional_fragments.json`, `docs/NRO_REGIONS.md`, `tools/portable/README.md`, `pal2c.py`), et aucune des sources que le port compile (il ne construit que GFZE01), donc les sources de la décomp compilées sont celles de la ronde précédente. Probe et compilation 3 863 fichiers sur 3 865, analyse de lien et abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) inchangés, `docs/reports/{probe,probe_compat,link,abi}_a731bc4e0.md` égaux à ceux de la ronde précédente sauf la ligne de titre ; `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. L'ELF du NRO diffère de celui de la ronde précédente (`.text` +2 880 octets, `.rodata` +384, `.bss` +41 664), et la cause est le commit du port `c744407` (jeu en ligne, étape 1 : le mode déterministe) arrivé entre-temps, pas la décomp. Pas de course Ryujinx dans cette ronde : rien de ce que le port compile depuis la décomp n'a changé, donc la course heapcheck de la ronde précédente (`e86c72736` : image 9 000 et au-delà, pas de faute invité) vaut pour le côté décomp. `make test` 36 OK, `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `3a3a6d3`. Les remplaçants de l'expérience PAL peuvent maintenant lâcher les 22 noms `.rodata`, les 254 noms de données des deux lots précédents et les quatre objets de la carte mémoire (258 noms avec eux), à faire dans un suivi avec un lien PAL.
  - Ronde décomp de `c3485e8a0` (tirée à la ronde du 2026-12-19, trois commits côté décomp après `a731bc4e0`, répondant à la demande M-160) : `c66bf3e4d` (la bibliothèque GX pour la PAL en C : `GXInit.c` compile sous `VERSION_GFZP01` avec les branches PAL du rappel de région de texture, de l'initialisation et de `__GXInitGX`, `GXBump.c` reçoit `__GXSetIndirectMask`, `GXPriv.h` les macros PAL d'échelle et de décalage z, et `GXTransform_pal57_r1.c` la fin de viewport PAL `fn_8003A7C4`), `573edfcd3` (175 autres objets `.rodata` propres à la PAL des autres modules en fragments `pal_split` typés, et les branches PAL du titre dans `title.c` et `operation_c.c` : la fenêtre du titre fait 600 x 350 en PAL là où l'USA a 500 x 300) et `c3485e8a0` (le typage des fragments `.rodata` : les mots de couleur qui se lisent comme de minuscules flottants sont des octets dans l'ordre retail, 71 mots, une paire de mots que le texte PAL charge avec `lfd` est un `f64`, les structures qui contiennent un double sont en `pack(4)` avec une vérification `sizeof` MWCC seule ; cela répond aux constats du port de la ronde précédente). La décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374. Six fichiers hors fragments ont changé dans les sources que le port compile (`GXInit.c`, `GXBump.c`, `GXPriv.h`, `title.c`, `operation_c.c`, `GXTransform_pal57_r1.c`), les deux premiers sont des fichiers USA dont la décomp dit que les branches USA sont inchangées. Probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) et rapports de probe inchangés ; l'analyse de lien ne diffère que par deux numéros de ligne dans `GXInit.c` (`__GXVersion` 51 -> 77, `__cpReg` 45 -> 71) ; `docs/reports/{probe,probe_compat,link,abi}_c3485e8a0.md` ; `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille. L'ELF du NRO contre celui de la ronde précédente (`cb0c8b3`) ne se compare pas pour la seule décomp : les commits du port sur le jeu en ligne (`4a8f167`, `401edac`, et le changement de `game_archive.py` qui met les données du jeu dans une section `.fzgx_gamedata`, 451 488 octets, `.data` 25 904) sont arrivés entre-temps ; son `.text` fait 4 570 192 octets (+1 472) et `.rodata` 455 112 (+544). Ryujinx, NRO heapcheck (estampille `v0.1.0-rc1-17-g45d60f2-dirty, linked 2026-12-19T17:05Z`) : 483 s, le parcours scripté a atteint une course et l'image 19 800, pas de faute invité, pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas d'erreur de décodeur ; l'émulateur a été arrêté à la limite de temps. `make test` 37 OK (un de plus qu'à la ronde d'avant : `test_net_sum`, venu des commits du port sur le jeu en ligne), `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `3a3a6d3`.
  - Ronde décomp de `4e6283bd7` (tirée à la ronde du 2026-12-19, trois commits côté décomp après `c3485e8a0`) : `b1e114414` (le reste du titre PAL en branches PAL et en C réservé à l'hôte dans `title.c`, `operation_c.c` et `_prolog.c` : `fn_8_1400` est le jumeau PAL du fondu du logo d'intro `fn_8_1394`, le 13e enregistrement `sel50_60` de la table de scènes PAL, l'invite de nom par langue et les tables ; `fn_80008E30`, le convertisseur d'images de 60 Hz à 50 Hz, est défini pour l'hôte dans `render_util_pal42_r1.c`), `6d0753e83` (les cinq plages `.rodata` qui commencent à 4 mod 8 et les données PAL du titre en fragments) et `4e6283bd7` (M-161 : `fn_1_7BB80` efface sur l'hôte les trois mots réservés de sa copie d'un objet lumière, une correction pour ses quatre appelants ; la demande du port pour le déterminisme du jeu en ligne). La décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374 pour chacun. Quatre sources que le port compile ont changé (`light.c`, `title.c`, `operation_c.c`, `_prolog.c`) ; probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) et rapports de probe inchangés ; l'analyse de lien ne diffère que par deux numéros de ligne dans `title.c` (`lbl_1_bss_718C0` et `718E0`) ; `docs/reports/{probe,probe_compat,link,abi}_4e6283bd7.md` ; `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille, `fn_1_7BB80` fait 0x10c octets. L'ELF du NRO contre celui de la ronde précédente (`72b7735`, `.text` 4 570 192, `.rodata` 455 112, `.bss` 20 461 704) fait `.text` 4 570 768 (+576), `.rodata` 455 272 (+160), `.bss` 20 461 992 (+288), mélangé aux commits du port sur le jeu en ligne arrivés entre-temps (`c069aef`, `e6f9809` : l'enregistrement des modules met à zéro la bss des modules pas encore liés, la somme de contrôle lit les pointeurs à chaque pas de 4 octets). Ryujinx, NRO heapcheck (estampille `v0.1.0-rc1-22-g67514f7-dirty, linked 2026-12-19T18:47Z`) : 481 s, le parcours scripté a atteint une course et l'image 24 600, pas de faute invité, pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas d'erreur de décodeur ; l'émulateur a été arrêté à la limite de temps. `make test` 37 OK, `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `3a3a6d3`. Pour l'expérience PAL, la décomp liste comme encore non définis sur l'hôte `fn_1_A721C`, `rgn_fn_1_A728C` et `lbl_1_bss_7031C` (PAL `main_rel`, pas encore de C), et demande au port de fournir `OSGetEuRgb60Mode`.
  - Ronde décomp de `48de627c9` (tirée à la ronde du 2026-12-20, trois commits côté décomp après `4e6283bd7`) : `e8f310f2c` (outils pour le travail PAL : `hostbytes`, `lcdiff`, `palsym`, `paltwin`, `asmcheck`, `pal_ownership`, `pal_differs`, un verrou sur l'exécuteur de fond et sur la barrière, la règle de lint B1, et `arm_files` dans le manifeste des versions : les unités USA dont les branches `#ifdef VERSION_GFZP01` doivent être compilées pour la PAL au lieu de prendre l'objet USA, 19 pour GFZP01 et aucune pour GFZJ01), `f2d93f0ff` (les données PAL de `customize` et `main_rel` en fragments `pal_split` typés, 14 nouvelles unités propres à la PAL) et `48de627c9` (branches PAL et C réservé à l'hôte dans les sources AX, sasnd, avsystem, reverb, memcard, prog, title, option et winning, et M-162 : la table des handles d'archive est un objet d'hôte à part, `fzgx_archive_handles[12]`, que les trois vues de `archive.c` utilisent). La décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374 pour chacun. Sources que le port compile et qui changent dans le diff de la décomp : `avsystem.c`, `AXVPB_r3.c`, `archive.c`, `memcard.c`, `prog.c`, `operation_c.c`, `title.c` ; probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), rapports probe, probe_compat et link inchangés, le rapport abi ne diffère que par huit numéros de ligne (`archive.c`, `title.c`, `operation_c.c`) ; `docs/reports/{probe,probe_compat,link,abi}_48de627c9.md` ; `fn_1_A0978` (0x11c octets) et `fn_1_A3A1C` (0x1dc octets) gardent leur taille, `fn_1_7BB80` fait 0x10c octets. L'ELF du NRO contre celui de la ronde précédente (`d597c45`, `.text` 4 570 768, `.rodata` 455 272, `.bss` 20 461 992) fait `.text` 4 571 280 (+512), `.rodata` 455 368 (+96), `.bss` 20 462 184 (+192), `.data` et `.fzgx_gamedata` inchangés, mélangé au commit du port `746e001` (`game_run.c` : l'image du programme est mappée en entier après l'arène, donc les données statiques ont la même adresse GX à chaque adresse de chargement). Ryujinx, NRO heapcheck (estampille `v0.1.0-rc1-29-g2b8ed2f-dirty, linked 2026-12-20T02:04Z`) : 482 s, le parcours scripté a ouvert `st05` à 11 s et la course `st45` à 63 s et atteint l'image 18 600, pas de faute invité, pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas d'erreur de décodeur ; l'émulateur a été arrêté à la limite de temps. La session du jeu en ligne a fait tourner la même tête de décomp sur son propre build (estampille `g2b8ed2f-dirty`) pendant 480 s : `st45` chargée à 75 s, image 13 500, pas de faute invité, pas de `GP WAIT Timeout`, et `fzgx_archive_handles` fait 0xc0 octets dans les deux ELF. `make test` 37 OK, `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `3a3a6d3`. Pour l'expérience PAL, le port doit encore compiler les unités `arm_files` pour la PAL (pas fait : la construction PAL prend encore leurs objets USA) et fournir `OSSetEuRgb60Mode` ; la décomp prévient que définir `fn_8006A3A4` amène les fragments sasnd dans le lien PAL (46 lignes de MEDIUM à HIGH, 6 non définis : `fn_8006331C`, `fn_8005C7C0`, `fn_800643F4`), non mesuré ici.
  - Ronde décomp de `4a92599a1` (tirée à la deuxième ronde du 2026-12-20, trois commits côté décomp après `48de627c9`) : `52529ae38` (ronde 8, données : `lbl_15_rodata_A4` en octets de couleur, un pointeur vers `lbl_1_data_4203C` au lieu du `lbl_1_data_42078` propre à l'USA), `18ee3c911` (ronde 8 : des branches PAL réservées à l'hôte, `#if defined(VERSION_GFZP01) && !defined(__MWERKS__)` avec le texte USA inchangé dans le `#else`, pour environ 60 des 97 fonctions USA dont le code PAL diffère, dans `main_rel`, `option`, `sel`, `winning`, `customize`, `profile`, `story`, `replay` et dans la DOL : attentes WPAR des listes d'affichage GX, retours à la ligne de `ftell`/`_fseek` de MSL, messages d'erreur disque en cinq langues ; `gccone.sh --whole` compile un `*_regional.c` comme une seule unité, comme le port) et `4a92599a1` (ronde 9, outils et docs seulement : `pal_differs.json` en version 2 avec les classes `equivalent` et `equivalent_initial`, `paltwin.py` lit la DOL). La décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374 pour chacun. 27 sources que le port compile ont changé dans le diff de la décomp, toutes par des branches réservées à la PAL : probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), rapports probe, probe_compat et link inchangés, le rapport abi ne diffère que par des numéros de ligne (39 lignes) ; `docs/reports/{probe,probe_compat,link,abi}_4a92599a1.md` ; `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille. L'ELF du NRO contre celui du NRO précédent (`c18ce7a`) a `.text`, `.rodata`, `.data` et `.fzgx_gamedata` identiques octet pour octet (`.text` 4 571 280, `.rodata` 455 368, `.bss` 20 462 184) : le jeu USA n'a pas changé. Ryujinx, NRO heapcheck (estampille `v0.1.0-rc1-30-gc18ce7a-dirty, linked 2026-12-20T19:36Z`) : 481 s, le parcours scripté a ouvert `st05` à 16 s et la course `st45` à 79 s et atteint l'image 12 300, pas de faute invité, pas de `GP WAIT Timeout`, pas d'`OSResetSystem`, pas d'erreur de décodeur ; l'émulateur a été arrêté à la limite de temps. `make test` 37 OK, `make check` propre. Le NRO de `c18ce7a` a été déposé sur la console le 2026-12-20 (md5 relu identique) ; pas encore de log de sa part. Pour l'expérience PAL, la décomp demande au port les symboles qu'elle laisse non définis sur l'hôte : `OSGetEuRgb60Mode`, `OSSetEuRgb60Mode`, `OSGetLanguage` et les fonctions `main_rel` propres à la PAL `fn_1_4FF78` et `fn_1_50008`, et de compiler lui-même les unités `arm_files` ; elle retient volontairement la lecture de la langue de la console PAL dans `_prolog` et `OSResetSystem` (écriture en mémoire basse, décision du propriétaire). Table après la ronde 9 : `differs` 240, `equivalent` 43, `equivalent_initial` 31 ; 30 fonctions USA sans branche, 28 une fois mises de côté les deux `equivalent_initial`.
  - Ronde décomp de `1e7d3acd8` (tirée à la troisième ronde du 2026-12-20, un commit côté décomp après `4a92599a1`) : la ronde 10 de M-160, qui a traité les pendings propres à la décomp (aucune entrée après M-162 dans `DECOMP_REQUESTS`) : `pal_differs.json` en version 3 (verdicts relus, jumeaux orphelins appariés par ressemblance d'opcodes, détection des branches), des branches PAL réservées à l'hôte pour les fonctions d'option `fn_4_1444` et `fn_4_2394` (`_prolog_b.c`), `toolkit_b.c` et des corps d'hôte pour `fn_1_4FF78` et `fn_1_50008` (`sprite_pal56w_regional.c`), `rgn_lbl_16_bss_21C` dans `profile.c` devient `FontDrawPacket[2000]` (le tableau d'octets qu'il remplace débordait), et deux audits. La décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374 pour chacun. Trois sources que le port compile ont changé dans le diff de la décomp (`toolkit_b.c`, `_prolog_b.c`, `profile.c`), par des branches réservées à la PAL : probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), les quatre rapports inchangés ligne pour ligne ; `docs/reports/{probe,probe_compat,link,abi}_1e7d3acd8.md` ; `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille. L'ELF du NRO a `.text`, `.rodata`, `.data` et `.fzgx_gamedata` identiques octet pour octet à ceux du NRO de `9dd5c0a` (`.text` 4 571 280, `.rodata` 455 368, `.bss` 20 462 184), lui-même identique à celui du NRO de `c18ce7a` : le jeu USA est le programme qui a tourné sur Ryujinx aux deux rondes précédentes, donc aucun run Ryujinx cette ronde. `make test` 37 OK, `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `c18ce7a` (déposé le 2026-12-20, pas encore de log). Pour l'expérience PAL, le manifeste de la décomp liste maintenant 43 `arm_files`, et non 19 (`_prolog_b.c` et `profile.c` n'atteignent la PAL que si le port les compile avec les défines GFZP01, comme les unités sasnd qui définissent `fn_8006331C`, `fn_8005C7C0` et `fn_800643F4`), et le port doit encore fournir `OSSetEuRgb60Mode`. Une note de la décomp pour plus tard : `__CARDAccess` et `CARDReadAsync` ne sont équivalentes par valeur que tant que `__CARDPermMask` (`lbl_801A99CA`, 0x1C) reste en lecture seule. La décomp avait aussi signalé `fn_1_2D524` dans `game.c` (une table indexée par `unk_EB`, où 0xFF est écrit) comme une lecture hors limites possible, et l'a retirée à la ronde 11 : cette branche ne tourne que quand `unk_EB` n'est pas 0xFF.
  - Ronde décomp de `e774068e2` (tirée à la quatrième ronde du 2026-12-20, un commit côté décomp après `1e7d3acd8`) : la ronde 11 de M-160 : les 32 lignes de jumeaux orphelins de la ronde 10 ont été lues, 18 ont maintenant des branches PAL réservées à l'hôte (option `name_entry`, customize `editor_b`, `emblem` et `emb_memcard_b`, movie `fn_5_2E00`, cinq dans `profile`, DOL `CARDStatEx` `fn_800322D0`, `main_rel` `font` `fn_1_4DE14` et `memcard` `fn_1_AF1BC`, `fn_1_B630C` et les mots `MC_LINE`), 9 n'en ont pas besoin et 5 sont retenues ; `docs/pal_differs.json` dit `differs_without_arm` 19, toutes retenues avec une raison, aucune non triée. Quatre trouvailles `idxdomain` ont été jugées inoffensives (celle de `fn_1_2D524` retirée), et un nouvel audit `stridemix` (classe 61, M-162 : un objet parcouru avec deux tailles d'élément) a une ligne ouverte, `_ctors` dans `__ppc_eabi_init.c` (une table de u32 parcourue comme `u32 (*)(void)`, 4 octets sur la retail, 8 sur l'hôte). La décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374 pour chacun. Neuf sources que le port compile ont changé dans le diff de la décomp (`CARDStatEx.c`, `editor_b.c`, `emb_memcard_b.c`, `emblem.c`, `font.c`, `memcard.c`, `movie.c`, `name_entry.c`, `profile.c`), par des branches réservées à la PAL : probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), rapports probe, probe_compat et link inchangés, le rapport abi par des numéros de ligne seulement (19 lignes) ; `docs/reports/{probe,probe_compat,link,abi}_e774068e2.md` ; `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille. L'ELF du NRO a `.text`, `.rodata`, `.data` et `.fzgx_gamedata` identiques octet pour octet à ceux du NRO de `958e290` (`.text` 4 571 280, `.rodata` 455 368, `.bss` 20 462 184), donc aucun run Ryujinx cette ronde non plus : le jeu USA est le programme qui a tourné sur Ryujinx à la ronde de `4a92599a1`. `make test` 37 OK, `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `c18ce7a` (pas encore de log). Réponse à la question de la décomp sur `_ctors` : le port ne définit pas `_ctors` et son lien USA ne contient pas `__ppc_eabi_init.c` (aucun symbole `_ctors`, `__init_cpp` ni `__ppc_eabi_init` dans l'ELF ; le rapport de lien classe `_ctors` parmi les données retail sans unité C), donc la ligne se ferme parce que le fichier n'est pas lié. Pour l'expérience PAL, les 18 nouvelles branches sont dans des unités `arm_files` ou des unités PAL choisies, donc elles n'atteignent la PAL que si le port compile `arm_files` avec les défines GFZP01. Un défaut de l'hôte PAL signalé par la décomp : `movie_pal64w_regional.c` garde ses propres statiques (`sBackground`, `sLogo`, `sCmdIndex`, ...) et laisse vides ses blocs `fn_5_1404` et `fn_5_2E00`, donc sur l'hôte PAL ces deux fonctions viennent de `movie.c` et lisent ses statiques à zéro au lieu de celles que le fragment écrit ; l'affichage du film PAL est faux tant que l'état n'est pas partagé.
  - Ronde décomp de `55c51fd49` (tirée à la ronde du 2026-12-21, un commit côté décomp après `e774068e2`) : la ronde 12 de M-160 : du C réservé à l'hôte pour les six aides de texte PAL de `font.c` (`fn_1_4A140`, `fn_1_4B14C`, `fn_1_4E3D0`, `fn_1_4E408`, `fn_1_4E440`, `fn_1_4E478`) et des branches PAL pour `fn_1_4A0D8` et `fn_1_4B1D4` ; carte mémoire `fn_1_AD264`, le callback `fn_1_AB4F4` (PAL `fn_1_ABFD0`) et `fn_1_AAEB0` ; l'état du film PAL est maintenant défini une seule fois, dans `movie.c` (56 objets par la macro `MOVIE_SHARED`, plus `sRefresh50` pour la ligne 50,00 / 59,94 de `fn_5_1404`) et déclaré `extern` par les fragments `movie_pal47` et `movie_pal64w` ; branches de l'option (`fn_4_A78C`, `fn_4_A82C`, `fn_4_D1A8`, `fn_4_4DF8`) et 54 tables de langues PAL qui portent le vrai texte allemand, français, espagnol et italien (984 emplacements égaux à l'objet dtk) ; branches de customize (`fn_3_18960`, `fn_3_1C278`, `fn_3_1C8D0`) et les `fn_3_1C364` et `fn_1_136E04` propres à la PAL ; branches AXOut (`fn_80021930`, `fn_80021AB8`, `fn_80021C7C`) avec les objets tampon PAL. `docs/pal_differs.json` est en version d'outil 4 : `differs_without_arm` 9, toutes retenues avec une raison, aucune non triée (19 après la ronde 11). Un nouvel audit, `splitcopy` (classe 62), laisse quatre paires de jumeaux C non triées qui dépendent de la façon dont un port lie : `VI_pal42_r1` à `r4` (chaque fragment garde ses propres statiques) et `memcard_pal56w_regional.c` avec `memcard.c`. La décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374 pour chacun. Huit sources que le port compile ont changé dans le diff de la décomp (`dol/ax/AXOut.c`, `rel/customize/toolkit.c`, `toolkit_b.c`, `rel/main_rel/font.c`, `memcard.c`, `rel/movie/movie.c`, `rel/option/_prolog_b.c`, `name_entry.c`), par des branches réservées à la PAL : probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value) ; rapport de lien inchangé ; les rapports probe et probe_compat diffèrent d'une ligne, `asm_block` 1 917 occurrences dans 41 fichiers devenant 1 918 dans 42 (non rattaché à un fichier cette ronde) ; le rapport abi par des numéros de ligne seulement ; `docs/reports/{probe,probe_compat,link,abi}_55c51fd49.md` ; `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille. L'ELF du NRO a `.text`, `.rodata`, `.data` et `.fzgx_gamedata` identiques octet pour octet à ceux du NRO de `08a22ca` (`.text` 4 571 280, `.rodata` 455 368, `.bss` 20 462 184), donc aucun run Ryujinx cette ronde non plus : le jeu USA est le programme qui a tourné sur Ryujinx à la ronde de `4a92599a1`. `make test` 37 OK, `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `c18ce7a` (pas encore de log). Pour l'expérience PAL rien n'est fait côté port : le port ne compile pas `arm_files` avec les défines GFZP01, ne définit aucun des nouveaux symboles hôte (les 56 objets du film, `lbl_80162F00`, `lbl_801A9FD4`, `lbl_801AA000`) et ne définissait pas `OSSetEuRgb60Mode` (`OSGetEuRgb60Mode` était déjà un bouche-trou de `pal_stubs.c` : cette puce disait d'abord que le port ne fournissait ni l'un ni l'autre) ; quels fragments `VI_pal42_r*` un lien PAL prend n'est pas mesuré. La décomp note aussi que `fn_1_ABFD0` PAL boucle sur `CARDGetSerialNo` tant qu'il renvoie -1, donc une couche CARD qui renverrait -1 sans fin y tournerait.
  - Ronde décomp de `fdc843ae4` (tirée à la deuxième ronde du 2026-12-21, un commit côté décomp après `55c51fd49`) : la ronde 13 de M-160, des outils et du C réservé à l'hôte : `asmcheck.py` exécute maintenant les aides de cadre (`_savegpr`, `_restgpr`, `_savefpr`, `_restfpr`), les sauvegardes de cadre en paired-single et le DOL ; `paltwin.py` compare un chargement par une base de pool selon les octets qu'il lit, et `pal_differs.py` est en version d'outil 5 (les lignes identiques jugées aussi par la valeur) ; quatre fonctions de customize (`fn_3_12D4`, `fn_3_5500`, `fn_3_8A90`, `fn_3_A12C`) lisent des constantes PAL ou des décalages de structure que le texte USA n'a pas, et n'ont pas encore de branche ; `fn_1_4F734` est retenue (capacité de paquet de sprites 0x600 en PAL, 0x400 en USA). Les quatre paires de copies scindées de la ronde 12 sont fermées sur l'hôte PAL : `PreCB`, `PostCB`, `CurrTiming` et `CurrTvMode` des fragments `VI_pal42_r1` à `r4` sont des objets `common`, donc ils fusionnent en un seul quel que soit le sous-ensemble des quatre que prend un lien PAL, et `lbl_1_data_3C1E4` est un objet faible (= 100) dans `memcard.c` et `memcard_pal56w_regional.c` ; le port ne définit aucun de ces cinq noms, et ne doit pas définir une autre globale portant un des quatre noms `common` avec une autre taille, car un symbole `common` fusionne avec elle sans message. La décomp a mesuré PAL et USA à 16/16 et 0 objet MWCC différent sur 4 374 pour chacun. Une source que le port compile a changé dans le diff de la décomp (`rel/main_rel/memcard.c`, la définition faible) : probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value), les rapports probe, probe_compat, link et abi inchangés hors leur ligne d'en-tête ; `docs/reports/{probe,probe_compat,link,abi}_fdc843ae4.md` ; `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille. L'ELF du NRO a `.text`, `.rodata`, `.data` et `.fzgx_gamedata` identiques octet pour octet à ceux du NRO de `15a041a` (`.text` 4 571 280, `.rodata` 455 368, `.bss` 20 462 184), donc aucun run Ryujinx cette ronde non plus : le jeu USA est le programme qui a tourné sur Ryujinx à la ronde de `4a92599a1`. `make test` 37 OK, `make check` propre. Le NRO de cette ronde n'a pas tourné sur la console, qui tient le NRO de `c18ce7a` (pas encore de log). Pour l'expérience PAL rien n'est fait côté port : les `arm_files` ne sont pas compilés avec les défines GFZP01, `OSSetEuRgb60Mode` n'est pas fourni (`OSGetEuRgb60Mode` était déjà un bouche-trou ; corrigé le 2026-12-21), et quels fragments `VI_pal42_r*` un lien PAL prend n'est pas mesuré (cela ne change plus le résultat pour ces quatre objets).
  - Côté port de l'expérience PAL (2026-12-21, après la ronde de `fdc843ae4` ; Ryujinx seulement, rien lancé sur une console, et le NRO PAL lié ici n'a pas non plus tourné sur Ryujinx) : (1) `version_sources` de `probe_build.py` renvoie maintenant aussi les `arm_files` du manifeste (48 à `fdc843ae4`, et non les 43 qu'une puce précédente comptait : des unités USA avec des branches `VERSION_GFZP01` qui ne sont pas construites pour la PAL), marquées `arm` dans `compile_game.json` ; les 48 compilent avec les défines PAL, la compilation PAL est de 3 709 fichiers sur 3 711 (3 698 du manifeste plus 13 unités USA `dol/gx` compilées avec les défines PAL) et ses deux échecs, `dol/av/mmu.c` (asm en ligne) et `dol/data/lbl_80095EC0.c` (un `.inc` absent), échouent de la même façon en USA ; `tests/test_pal_arm_files.py` (8 tests, 4 échouaient d'abord). (2) `game_archive.py` : un arm file passe après tout autre fichier de la version quand aucune unité ne liste un symbole ; un arm file en échec n'a pas de repli USA (un repli silencieux en disposition USA avait cassé GX sur Ryujinx) ; les motifs du script de lien ne visaient que `libfzgx_game.a:`, donc les données modifiables et le bss de l'archive de repli USA `libfzgx_game_usa.a` tombaient hors de `fzgx_gamedata_*`, `fzgx_gamebss_*` et des plages REL par module (hors du hash de déterminisme et de la restauration des REL) : ils visent maintenant les deux archives, et sur la map du lien PAL 562 350 octets de données USA sont dans les plages et 8 dehors (`.data.rel.ro` de `gx.o`, relro par construction) ; `tests/test_game_archive.py` (15 tests, deux échouaient d'abord). (3) `pal_stubs.c` : sur ses 186 bouche-trous, 114 étaient des noms que des objets PAL définissent déjà en fort ou en symbole commun, et chacun faisait signaler un `port_clash` par `link_game.py`, ce qui faisait écarter la source PAL entière par `game_archive.py`, 36 sources en tout (`rel/movie/movie.c` avec ses 7 stubs d'état, le vrai `sasnd_core_pal42_r4.c` et `sasnd_voice_pal42_r4.c`, 24 fragments de données de customize, 4 fragments de `main_rel`) : les stubs annulaient le travail de la décomp. 122 stubs sont retirés (les 114 et 8 que rien ne référence), 64 stubs de données à zéro restent, et quatre fonctions AX (`fn_8002424C`, `fn_800278AC`, `fn_80027918`, `fn_80027964`) sont ajoutées pour des noms que `AXVPB_r3.c`, `reverb_hi.c` et `delay_pal36_r2.c` définissent et que le port possède ; `--defsym lbl_1_bss_960` est retiré, `--defsym lbl_1_rodata_27B0=lbl_1_rodata_2A98` reste (`font_b_regional.c:1511` nomme l'étiquette USA). (4) `OSGetEuRgb60Mode` et `OSSetEuRgb60Mode` sont un drapeau stocké dans `os_core.c` (le launcher règle sa valeur de départ), `PPCMfwpar` renvoie 0 dans `os_sdk.c` (le code GX PAL tourne dessus), et `OSGetLanguage` n'est référencé par aucun objet PAL ; `test_eurgb60` et `test_write_gather` échouaient d'abord à l'édition de liens. (5) La garde `BUSY` de la couche CARD (voir la section API CARD). Résultat : le lien PAL réussit sans symbole indéfini (NRO de 35 967 254 octets, stamp de `466dfbc-dirty`, `GFZP01` dans ses chaînes) ; la question de la décomp sur les fragments `VI_pal42_r*` a sa réponse : le recensement a modélisé les quatre comme écartés par le conflit avec `platform/vi/vi.c`, et l'ELF lié n'a aucun de leurs symboles (`PreCB`, `CurrTiming`), donc aucun n'atteint le lien et la fusion des symboles communs de la décomp n'est pas exercée ici. Le repli USA fournit encore 134 objets et 299 symboles (36 fonctions de `OSAlarm.c`, `trk/targimpl.c`, huit unités de `main_rel` et `title/data/lbl_8_data_8420.c`). Les sources du port ont changé, donc le jeu USA n'est plus identique octet pour octet à celui de `466dfbc` (`.text` 4 571 280 à 4 570 000 octets, `.bss` 20 462 184 à 20 462 216, les quatre sections diffèrent) : `make test` 37 OK, `make check` propre, un run Ryujinx du NRO heapcheck (480 s, dernière trame journalisée 15 900 dans une course, aucune faute invité, aucun `GP WAIT Timeout`, aucun `OSResetSystem`, aucun `decoder error`, aucun `failed its check`, config restaurée). Ouvert : le titre PAL force le drapeau EuRgb60 à 0 pour son écran 50 Hz alors que le VI du port reste à 60 Hz quand le launcher a choisi 60 Hz (la table de 528 lignes sous une cadence 60 Hz, non mesuré) ; le NRO PAL n'a pas tourné sur Ryujinx.
  - Ronde décomp de `a945a2e00` (tirée à la troisième ronde du 2026-12-21, deux commits côté décomp après `fdc843ae4` : `03af40b0b`, la ronde 14 de M-160, et `a945a2e00`, la ronde 15) : du C réservé à l'hôte et des outils ; la décomp a mesuré les 4 374 objets MWCC et les 16 + 16 hachages inchangés aux deux têtes. Ronde 14 : des branches PAL pour le film, le tampon de paquets de sprites (0x600 en PAL, groupe de `fn_1_4F734`), les titres de chapitre, le texte de la carte mémoire (la table 113 x 6) et les restes de customize, une aide de police PAL `fn_1_4E4C8`, les chaînes de build PAL dans `OSInit` ; une correction pour toutes les versions : `fn_1_C24A4_string` indexait une table de pointeurs de 8 octets avec un décalage en octets de pointeurs de 4 octets, donc le programme USA change aussi. Ronde 15 : le texte PAL de title, sel, name entry (les tables OUI / NON du dialogue d'effacement de `fn_10_261E4`, qui montraient de l'anglais USA pour les quatre autres langues), winning, interview et customize sur l'hôte, les 19 branches de `fn_1_BC310`, les 21 bits d'adresse de `GXTexture_pal57` `fn_80036058`, `font_b_regional.c` qui nomme `lbl_1_rodata_2A98` au lieu des étiquettes USA, `winning_pal34s_regional.c` seul définisseur de sept noms `lbl_15_data` (le port n'en définit aucun), et deux outils neufs : `pal_differs.py` en version d'outil 7, qui écrit `docs/pal_fallback_units.json` (226 unités, 889 symboles, chacun avec sa classe, sa raison et son rôle d'hôte), et `usalabel_audit.py` (261 emplois de noms d'adresse USA dans 74 fichiers hôtes PAL, pas encore triés). USA, mesuré : probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (461 data, 397 benign, 19 unparsed, 3 void_return, 1 struct_by_value, les mêmes lignes avec d'autres numéros), probe et probe_compat diffèrent de `fdc843ae4` d'une ligne (`declspec_section` 13 771 devient 13 791 déclarations, 3 441 fichiers), le rapport de lien compte 264 symboles définis par les objets du port dans 58 sources de la décomp (263 avant ; le nom ajouté n'est pas identifié) ; `docs/reports/{probe,probe_compat,link,abi}_a945a2e00.md` ; `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille. L'ELF du NRO a les mêmes tailles de sections que le NRO de `14de51b` (`.text` 4 570 000, `.rodata` 455 368, `.bss` 20 462 216) ; `.rodata` et `.data` sont identiques octet pour octet, `.text` et `.fzgx_gamedata` diffèrent de contenu (préfixe md5 `.text` `0aa96c3da215`, `.fzgx_gamedata` `09b67f5d39ae`), donc des sources compilées ont changé et un run Ryujinx a été fait avec le NRO heapcheck (stamp `v0.1.0-rc1-36-g14de51b-dirty`, linked 2026-12-21T15:02Z) : 484 s, le jeu a atteint l'image 24 900 dans une course (mode 9, sous-mode 140) sans marqueur de faute dans le journal de l'émulateur ni dans celui du jeu (les seules lignes que la recherche de marqueurs trouve nomment les fichiers `crashmdl`, comme aux runs précédents), et le md5 du fichier de config a été restauré. PAL, mesuré sur cette tête avec les changements de `14de51b` et sans le `--defsym lbl_1_rodata_27B0`, retiré du Makefile : le lien PAL réussit sans symbole indéfini (ELF 15 237 640 octets, NRO 35 914 006 octets, `GFZP01` dans ses chaînes, stamp `v0.1.0-rc1-36-g14de51b-dirty` ; `.text` 4 589 584, `.rodata` 540 744, `.fzgx_gamedata` 429 632, `.data` 25 904, `.bss` 20 688 520) ; l'ELF a `lbl_1_rodata_2A98` et pas de `lbl_1_rodata_27B0`, ni `PreCB` ni `CurrTiming`. 3 709 sources PAL sur 3 711 compilent (48 `arm_files` ; les deux échecs, `dol/av/mmu.c` et `dol/data/lbl_80095EC0.c`, échouent de la même façon en USA) ; l'archive PAL a 3 601 membres et le lien tire 122 membres de l'archive de repli USA (134 à `fdc843ae4`). Sur les 58 noms de code que ces membres définissent et que `pal_fallback_units.json` liste, 36 ont le rôle d'hôte `weak_usa_fallback` (35) ou `foreign_only` (1) : 31 identiques, `OSInitAlarm` et `fn_8008C124` retenues, `fn_1_FA1D8` relue, `fn_1_53830` équivalente, et `fn_1_51564` (`differs_without_arm` : `sth r3,-32676(r9)` contre `sth r3,12380(r9)`) ; les 122 membres définissent 2 742 noms globaux et le fichier en liste 336. Le NRO PAL n'a pas tourné sur Ryujinx ni sur une console.
  - Ronde décomp de `3443539d8` (tirée à la quatrième ronde du 2026-12-21, trois commits côté décomp après `a945a2e00`) : du C réservé à l'hôte et des outils ; la décomp a mesuré les 4 374 objets MWCC et les 16 + 16 hachages inchangés. `47d0dcea` : le texte PAL du remplissage MWCC mort de `sel_static_disp_b_pal56w_regional.c` sur l'hôte (20 cellules de remplacement). `f86b7f99f` et `3443539d8` ferment M-163, le plantage de la console dans `fn_1_7AA50` (`screen_effect_b.c`, et son jumeau PAL `screen_effect_b_pal56w_regional.c`, le seul fichier PAL qui la définit) : sous `#ifndef __MWERKS__` la fonction retourne en tête quand une de ses cinq courbes a `count == 0`, au lieu d'indexer `keys[count - 1]` avec un 0xFFFFFFFF non signé ; le texte MWCC ne change pas, et la décomp l'a vérifié avec un banc natif x86-64 (l'ancien texte plante, le nouveau retourne sans toucher à l'état) ; la décomp a aussi corrigé la raison de deux entrées de triage `idxunder` (« `keys[0]` est lu juste avant » ne prouvait pas qu'une clé existe) et dit que les 12 entrées qui plaident « au moins N clés » sont des invariants de données, non prouvés pour un fichier abîmé ou absent. USA, mesuré : probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (mêmes lignes, autres numéros), les rapports probe, probe_compat et link identiques à `a945a2e00` hors leur ligne d'en-tête ; `docs/reports/{probe,probe_compat,link,abi}_3443539d8.md` ; `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille, `fn_1_7AA50` fait 0x234 octets. Une seule source USA compilée a changé (`screen_effect_b.c`) : le lien de cet arbre avait `.text` 4 570 064 (64 octets de plus que le NRO de `96c52d0`), `.rodata` et `.bss` inchangés. L'arbre porte aussi la fusion `f636edb` de la branche online-determinism (le journal nomme les threads du port et date l'écriture du vidage d'état), donc le lien final de cette ronde a `.text` 4 571 024, `.rodata` 455 560, `.data` 25 904 et `.bss` 20 462 216. Un run Ryujinx avec le NRO heapcheck lié avant cette fusion (stamp `v0.1.0-rc1-37-g96c52d0-dirty`, linked 2026-12-21T16:38Z) : le jeu a atteint l'image 6 900 dans une course (mode 9, sous-mode 140) sans marqueur de faute dans aucun des deux journaux et avec le md5 du fichier de config restauré ; Ryujinx s'est arrêté à 232 s sur une limite de 480 s parce que le propriétaire a fermé sa fenêtre (confirmé par le propriétaire via la session en ligne), donc le run prouve seulement le démarrage et une course, et on ne sait pas s'il est passé par `fn_1_7AA50` avec une courbe vide. M-163 est corrigé dans la décomp et vérifié sur la console avec le NRO de cette ronde (`v0.1.0-rc1-40-gccadb0d`) : les étapes du mode histoire qui plantaient avec `96c52d0` (`no 'livecam_44.bin'` deux fois, puis `fn_1_7AA50`) passent à la course, le journal atteint l'image 10 800 et finit par `Shutdown complete` ; il ne dit pas si le garde a été pris. `make test` 37 OK, `make check` propre. PAL, mesuré sur cette tête : le lien réussit sans symbole indéfini (tailles d'ELF et de NRO comme à `a945a2e00`, NRO 35 914 006 octets ; `.text` 4 589 648, 64 octets de plus qu'à `a945a2e00`, le garde du jumeau PAL), 3 709 sources sur 3 711 compilent (48 `arm_files`), le lien tire 122 membres du repli USA. Le NRO PAL de `a945a2e00` a tourné une fois sur Ryujinx (disque GFZP01, 28 s de temps émulé) : démarrage, fichiers du titre, mode 10 avec les sous-modes 158 et 165, 60 images par seconde, un draw de 6 sommets par image ; Ryujinx s'est arrêté sur une demande de terminaison sans marqueur de faute, et la cause n'est pas établie. Pas lancé sur une console.
  - Ronde décomp de `919588c0a` (tirée à la cinquième ronde du 2026-12-21, la ronde 16 de M-160 avec M-164 et M-165, un commit côté décomp après `3443539d8`) : du C réservé à l'hôte et des outils ; la décomp a mesuré les 4 374 objets MWCC et les 16 + 16 hachages inchangés. M-164 : la table de sous-modes `lbl_1_data_7C0` de la PAL a 201 entrées (USA 200 : `SMD_OPTION_LANGUAGE` insérée à 80, `SMD_OPTION_DMY1` retirée, `SMD_TITLE_SEL50_60` insérée à 165), définie par le nouveau fragment `lbl_1_data_820_palonly.c` ; les numéros de sous-modes des sources PAL sont corrigés et la scène Language de la PAL est du C hôte (`option/_prolog_b.c`). M-165 : `GXSetCPUFifo` et `GXSetGPFifo` rangent et relisent les pointeurs de la file par `FZGX_GX_ADDRESS` hors MWCC. M-163 : `fn_1_7AA50` journalise une fois `curve with no key (counts ..., first empty i), effect state not updated` quand son garde est pris (la décomp lit les cinq courbes comme `ColiAnim.tracks[0..4]` du fichier de collision de l'étape, probablement sans rapport avec les fichiers `livecam_43` / `44` absents). Le reste de 1 277 noms que le port a mesuré venait de la requête « pas de ligne dans defs » : la décomp a compilé les 3 174 fichiers main, main_rel et profile du manifeste et trouve 419 des 522 noms de 15 objets définis par un fichier PAL (la définition PAL doit l'emporter sur le membre USA faible), 25 noms de code que seul le membre définit (tous avec des lignes), 66 noms de données et 12 propres à l'hôte ; `pal_fallback_units.json` est régénéré (223 unités, 884 symboles) ; les vrais cas d'octets USA sous un nom PAL sont `lbl_1_data_41BC0`, `41E78`, `1BCAC` et cinq noms de `spline_e` (pas reconstruits côté décomp). Le commit `fdd1b514c` de la décomp (M-166, `fn_1_548AC` de `ord_tbl.c` met à zéro ce qu'elle remet sur l'hôte) est venu après cette ronde et n'est pas tiré. USA, mesuré : probe et compilation 3 863 fichiers sur 3 865, abi-check 881 (mêmes lignes, autres numéros), le rapport de lien identique à `3443539d8`, probe et probe_compat diffèrent d'une ligne (`mwcc_intrinsic` 779 devient 781, 117 fichiers) ; `docs/reports/{probe,probe_compat,link,abi}_919588c0a.md` ; `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille, `fn_1_7AA50` fait 0x304 octets (0x234 avant la ligne de journal). Le lien de cet arbre (qui porte aussi les commits du port de la branche online-determinism fusionnés depuis `ccadb0d`, donc les chiffres ne sont pas ceux de la décomp seule) a `.text` 4 574 032, `.rodata` 456 296, `.data` 27 376, `.bss` 20 464 616 et `.fzgx_gamedata` 451 488 (4 571 024, 455 560, 25 904, 20 462 216 et 451 488 à `ccadb0d`). Un run Ryujinx avec le NRO heapcheck (stamp `v0.1.0-rc1-64-g7b96551-dirty`, linked 2026-12-21T19:27Z) : le jeu a atteint l'image 3 900 dans une course (mode 9, sous-mode 140) sans marqueur de faute dans aucun des deux journaux et avec le md5 du fichier de config restauré ; Ryujinx s'est arrêté à 166 s sur une limite de 480 s sans faute, et la cause n'est pas établie ; la ligne du garde de `fn_1_7AA50` n'est pas apparue dans ce journal. `make test` 37 OK, `make check` propre. PAL, mesuré sur cette tête : le lien réussit sans symbole indéfini (NRO 35 926 294 octets ; `.text` 4 595 280, `.rodata` 542 440, `.fzgx_gamedata` 429 712, `.data` 27 376, `.bss` 20 688 840), 3 712 sources sur 3 714 compilent (49 `arm_files` ; les deux mêmes échecs qu'en USA), le lien tire 118 membres du repli USA (122 avant) et `lbl_1_data_7C0` est l'objet PAL de 201 entrées (0x2bf8 octets, 56 octets par entrée). Un run Ryujinx du NRO PAL (stamp `v0.1.0-rc1-64-g7b96551-dirty`, linked 2026-12-21T19:35Z) : mode 10, sous-mode 158 vers 16 s, un draw de 6 sommets par image jusqu'à ce que le programme invité saute à 0x4F444E45544E494E (le texte `NINTENDO`) vers 23 s, `Invalid memory access` dans Ryujinx, config et cartes restaurées par md5. Cause (M-167, d'après la carte de lien et le code, pas isolée par un test) : le lien PAL prend `lbl_8_data_318` dans `title_pal46_regional.c`, qui a les 12 enregistrements de l'USA, alors que la scène `sel50_60` en lit un treizième. Pas lancé sur une console.
  - Ronde décomp de `22d7b12f8` (tirée à la sixième ronde du 2026-12-21, un commit côté décomp après `fdd1b514c`, la ronde de la session online-determinism) : M-167, la table de scènes du titre PAL `lbl_8_data_318` de `title_pal46_regional.c` reçoit la branche hôte de `title.c` (13 enregistrements, le treizième étant `sel50_60`, 0x200 octets au lieu de 0x1e0) ; texte MWCC identique, les 4 374 objets MWCC et les 16 + 16 hachages inchangés ; elle contient aussi M-166. USA, mesuré : probe et compilation 3 863 sur 3 865, les quatre rapports (`docs/reports/{probe,probe_compat,link,abi}_22d7b12f8.md`) identiques à ceux de `919588c0a` hors leur ligne d'en-tête, aucune source USA compilée n'a changé dans ce commit, donc pas de run Ryujinx USA ; le lien de l'arbre a `.text` 4 574 032, `.rodata` 456 296, `.data` 27 376, `.bss` 20 464 616, `.fzgx_gamedata` 451 488 (comme à `b6ad0d5`), `make test` 37 OK, `make check` propre. PAL, mesuré : le lien réussit sans symbole indéfini (NRO 35 930 390 octets ; `.text` 4 597 200, `.rodata` 544 328, `.fzgx_gamedata` 429 712, `.data` 27 376, `.bss` 20 690 888), 3 712 sources sur 3 714 compilent (49 `arm_files`), 118 membres de repli USA, `lbl_8_data_318` fait 0x200 octets. Un run Ryujinx du NRO PAL (stamp `v0.1.0-rc1-70-g0eb425e-dirty`, linked 2026-12-21T20:09Z) : le saut vers le texte `NINTENDO` du run précédent a disparu ; le jeu passe au mode 10, sous-mode 158 vers 12 s, dessine (2 draws de 12 sommets à l'image 300), et vers 16,4 s le programme invité fait une faute `Invalid memory access at virtual address 0x3F800000` à l'entrée de `fn_1_545B8`, une fonction de `ord_tbl.c` qui vient du membre de repli USA (M-168 ; config et cartes restaurées par md5 ; l'écran 50 / 60 Hz n'a pas été montré). Pas lancé sur une console.
  - Ronde décomp de `9e803249d` (tirée à la septième ronde du 2026-12-21, deux commits côté décomp après `22d7b12f8` : `835903a67`, M-168, et `9e803249d`, M-169) : du C réservé à l'hôte et des outils, les 4 374 objets MWCC et les 16 + 16 hachages inchangés. M-168 : `font_c_regional.c` définit `fzgx_ord_tbl_order` et `lbl_1_bss_64710` et porte la remise à zéro de M-166 dans sa `fn_1_548AC`, donc le lien PAL ne tire plus l'`ord_tbl.o` de l'USA (il avait donné une seconde copie des fonctions de la table d'ordre) ; `fn_800057CC` journalise `work block %p, pool base %p, arena lo %p hi %p`. M-169 : `axrna_transfer` et `axrna_flash` rangent les morceaux SJCK membre par membre sur l'hôte, donc les 4 octets de remplissage après `len` restent à 0 (la décomp a lu les autres utilisateurs de SJCK et n'a trouvé aucun autre rangement d'un morceau entier dans un objet statique). USA, mesuré : probe et compilation 3 863 sur 3 865, les quatre rapports (`docs/reports/{probe,probe_compat,link,abi}_9e803249d.md`) identiques à ceux de `22d7b12f8` hors leur ligne d'en-tête (abi aux numéros de ligne près), `fn_1_A0978` (0x11c octets), `fn_1_A3A1C` (0x1dc octets) et `fn_1_7BB80` (0x10c octets) gardent leur taille ; le lien de l'arbre a `.text` 4 574 288, `.rodata` 456 584, `.data` 27 376, `.bss` 20 464 968, `.fzgx_gamedata` 451 488 (4 574 032, 456 296, 27 376, 20 464 616 et 451 488 à `22d7b12f8`) ; `make test` 37 OK, `make check` propre. Un run Ryujinx du NRO heapcheck (stamp `v0.1.0-rc1-79-g2f36d13-dirty`, linked 2026-12-21T21:16Z) avec les réglages de test du propriétaire pour les runs de cette session, EFB 1 et 4:3 stretch : image 6 000 dans une course (mode 9, sous-mode 140), aucun marqueur de faute dans aucun des deux journaux, config restaurée par md5, Ryujinx s'est arrêté à 143 s sur 480 sans faute (cause non établie) ; la nouvelle ligne de journal donne `work block 0x93f9c40, pool base 0x93f8040, arena lo 0x20001be40 hi 0x201df6e40`. PAL, mesuré : le lien réussit sans symbole indéfini (NRO 36 130 342 octets, 200 Ko de plus qu'à `22d7b12f8`, sans cause tracée, les 50 nouvelles clés de shaders de `a3ea8ab` sont la piste probable ; `.text` 4 597 456, `.rodata` 544 584, `.fzgx_gamedata` 429 712, `.data` 27 376, `.bss` 20 691 240), 3 712 sources sur 3 714 compilent (49 `arm_files`), 117 membres du repli USA (118 avant) et aucun `rel__main_rel__ord_tbl.o` parmi eux. Le run Ryujinx PAL de ce NRO fait une faute vers 17,8 s exactement comme à `22d7b12f8` (`Invalid memory access at virtual address 0x3F800000`, registres au début du bloc : PC `fn_1_545B8`, maintenant la définition de `font_c_regional.o`, LR `_prolog` de main_rel) ; sa ligne de journal donne `work block 0xa5c2ca0, pool base 0xa5c10a0, arena lo 0x20001be40 hi 0x201df6e40`. M-168 reste ouvert pour la faute. Pas lancé sur une console.
  - Ronde décomp de `2a82aac14` (tirée à la huitième ronde du 2026-12-21 ; quatre commits de la décomp après `9e803249d` : `e766a806f`, un détecteur réservé à l'hôte pour M-168, puis `2a82aac14`, le correctif de M-168 ; `d320513f3`, M-170, est venu après et n'est pas dans cette ronde) : du C réservé à l'hôte et des outils, les 4 374 objets MWCC inchangés. La cause de M-168 n'était pas un pointeur égaré mais la taille d'un objet : le `GXData` PAL fait 0x5B8 octets, `dol/data/gxData.c` est un fichier USA, donc le lien PAL prenait le membre de repli USA `dol__data__gxData.o` avec `gxData` à 0x500 octets et les mots de viewport PAL (`vpLeft` à +0x4FC jusqu'à `vpFarz` à +0x510) débordaient sur `lbl_801A66B0`, `lbl_801A66C8` (le compteur de frames) et `lbl_801A66CC` (le pointeur que lit `fn_1_545B8`). `GXInit.c` définit maintenant `gxData` à `sizeof(GXData)` pour le PAL, côté hôte seulement. Comment on l'a trouvé : le premier run PAL du nouveau détecteur ne pouvait pas se lire (ce n'est qu'une ligne de journal), donc les symboles de la carte du lien sous `lbl_801A66CC` ont été envoyés à la session décomp (`gxData`, 0x500 octets, finit exactement à `lbl_801A66B0`), et un run Ryujinx 1.4.0 avec son stub GDB (`enable_gdb_stub`, `gdb_stub_port` dans `Config.json` ; `aarch64-none-elf-gdb` depuis WSL sur l'adresse de l'hôte Windows ; le NRO y est à 0x8500000, donc adresse ELF + 0x8500000) a arrêté un point d'arrêt conditionnel au premier appel de `fzgx_work_block_check` qui voyait le pointeur changer : `lbl_801A66CC` valait 0x3f800000 et les mots avant 640.0 et 448.0 (le viewport). Le stub a des points d'arrêt logiciels avec conditions, la lecture de mémoire et `continue` ; je n'y ai pas trouvé de watchpoint matériel. USA, mesuré : probe et compilation 3 863 sur 3 865, les quatre rapports (`docs/reports/{probe,probe_compat,link,abi}_2a82aac14.md`) identiques à ceux de `9e803249d` hors leur ligne d'en-tête, `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c) et `fn_1_7AA50` (0x304) gardent leur taille ; le lien de l'arbre (stamp `v0.1.0-rc1-88-g8bf8644-dirty`) a `.text` 4 574 928, `.rodata` 456 840, `.data` 27 376, `.bss` 20 464 968, `.fzgx_gamedata` 451 488 (+640 octets de `.text` contre `9e803249d` : le détecteur `fzgx_work_block_check` de la décomp avec ses 15 sites d'appel et les sources du lanceur du port, fusionnées en route depuis la session en ligne, les deux parts non séparées) ; `make test` 37 OK. Pas de run Ryujinx du NRO USA cette ronde (ses objets de la décomp sont inchangés). PAL, mesuré : le lien réussit (3 712 sources sur 3 714 compilent, 49 `arm_files`, 116 membres du repli USA contre 117 : `dol__data__gxData.o` a disparu ; `gxData` fait 0x5B8 octets à l'adresse ELF 0xd790e0 ; `.text` 4 598 160, `.rodata` 544 840, `.data` 27 376, `.bss` 20 691 432, `.fzgx_gamedata` 429 712). Ryujinx 1.4.0 avec le stub GDB (un premier essai a échoué à la connexion : le stub refuse un client tant que l'application ne tourne pas, donc le script réessaie) : le NRO PAL ne fait plus de faute à 0x3F800000, n'affiche aucune ligne `fzgx_work_block_check`, tourne 126 s (mode 10 sous-mode 158 à 13 s, puis 156), ouvre `/fzp.sel.rel`, `PACK2.bin` et `PACK2.tbl`, et fait une faute à 126,4 s à 0x2F0000 dans `memcpy` appelé par `fn_800686C4` (M-171 : la destination 0x2f0260 ressemble à la moitié basse d'une adresse de l'arène). Le jeu a aussi monté et vérifié la carte mémoire PAL de la SD (`CARDMountAsync`, `CARDCheck`, `CARDFreeBlocks`) et l'a écrite : `MemoryCardA.EUR.raw` de la SD de Ryujinx est passée du md5 `741bdd55…` à `712d223f…` ; je n'en avais pas de copie à remettre (le script ne garde que le md5 des autres fichiers), c'est la carte PAL de l'émulateur, pas celle de la console. Les autres fichiers restaurés (Config.json `e4f4bee2`, config.ini `5f98933d`, `MemoryCardA.USA.raw` `5c0059d2`) sont comme avant. Pas lancé sur une console.
  - Ronde décomp de `a980f8503` (tirée à la neuvième ronde du 2026-12-21 ; deux commits de la décomp après `2a82aac14` : `d320513f3`, M-170, et `a980f8503`, M-171) : du C réservé à l'hôte et des outils, les 4 374 objets MWCC inchangés. M-170 : `fn_80009830` met à zéro le bloc de tas qu'elle rend sur l'hôte (la fonction passe de 0xf8 à 0x100 octets). M-171 : `fn_800678E4`, la disposition des réserves des banques de sons PAL, calculait l'adresse de chaque banque dans un `u32 end` et la rangeait dans la table de pointeurs `unk_104[]`, donc les entrées à partir de l'indice 2 perdaient leur moitié haute (`0x2002f0260` devenait `0x2f0260`) et `fn_800686C4` y copiait l'en-tête de `PACK2.tbl` ; `end` est maintenant un `uptr` dans `sasnd_core.c` et les six fragments PAL. USA, mesuré : probe et compilation 3 863 sur 3 865, les quatre rapports (`docs/reports/{probe,probe_compat,link,abi}_a980f8503.md`) identiques à ceux de `2a82aac14` hors leur ligne d'en-tête, `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c) et `fn_1_7AA50` (0x304) gardent leur taille ; le lien a `.text` 4 574 928, `.rodata` 456 840, `.data` 27 376, `.bss` 20 464 968, `.fzgx_gamedata` 451 488 (les mêmes que le lien de `2a82aac14`) ; `make test` 37 OK. Runs Ryujinx 1.1.1375 du NRO heapcheck USA (EFB 1, 4:3 stretch) : `d320513f3`, 220 s, image 5 400 dans une course (mode 9, sous-mode 140) ; `a980f8503`, 111 s, image 4 200 dans la même course ; aucun marqueur de faute ni plainte du heapcheck dans l'un ou l'autre, Ryujinx s'est arrêté seul à chaque fois (cause non établie). PAL, mesuré : le lien réussit (3 712 sources sur 3 714 compilent, 49 `arm_files`, 116 membres du repli USA, les mêmes tailles qu'à `2a82aac14`, NRO de 36 130 342 octets). Ryujinx 1.4.0 avec le stub GDB, NRO de stamp `v0.1.0-rc1-90-g5d15f44-dirty` linked 2026-12-21T22:44Z : aucune faute invitée en 337 s. Le journal passe par le titre (mode 10), les menus (modes 1 et 2), un mode de course (mode 9, sous-mode 135 à 146 s), les modes 8 et 5 et la sélection de voiture (mode 1 sous-mode 16, `/stage/selst05.*` ouvert à 307,9 s), image 6 300 à 307 s. La table des banques `unk_104[]` lue par GDB au premier appel de `fn_800686C4` contient des adresses entières (`0x2002dfec0`, `0x2002efec0`, `0x2002ffec0`...) ; dans le run de `d320513f3` la même lecture montrait les `0x2f0000`, `0x300000` tronqués que décrit M-171. Le run s'est terminé à 337 s par une `NullReferenceException` de Ryujinx dans son stub GDB (`BreakpointManager.ClearAll`) après que la limite de 330 s de mon propre GDB eut coupé la connexion : une faute de l'émulateur, pas invitée. Config.json, config.ini, les deux cartes mémoire et la carte EUR sont restaurés par md5 (la carte EUR est `712d223f…`, comme après le run de `2a82aac14`). Pas lancé sur une console.
  - Ronde décomp de `db735dc8e` (tirée à la première ronde du 2026-12-22 ; un commit de la décomp après `a980f8503`, ronde 17, M-172) : quatre outils d'audit pour les classes de bogues de M-168..M-171 (rétrécissement implicite, copies par-dessus du bourrage, membres de repli USA et tailles d'étendue) et des correctifs réservés à l'hôte, les 4 374 objets MWCC inchangés et le shasum dtk 16/16 pour PAL et USA selon la décomp. Les correctifs : `__count_trailing_zerol` (`ansi_fp.c`) utilisait `~0UL >> n`, un masque de 64 bits en LP64, et sa boucle ne finissait jamais ; `fn_80006DAC` (`avfile.c`) a une garde pour un résultat dont les 32 bits bas sont 0 alors que la valeur sur 64 bits ne l'est pas ; `__flush_buffer` prend un `size_t *` ; `CARDUnlock.c` envoie le courrier DSP par `FZGX_MMU_HANDLE(card->workArea)` ; les fragments `Pad` PAL lisent `lbl_801A9E38` là où ils lisaient le deuxième mot de `lbl_801A697C` ; `sel_b_pal43k_regional.c` utilise `lbl_10_bss_51752` ; `AXVPB_pal36_r1.c` définit `lbl_80164D60` sur l'hôte à 0x11800 octets pour que `fn_80022EA4` PAL ne déborde plus de 0x200 octets du membre USA ; `fn_1_C00EC` de `memcard.c` a un bras PAL et `ranking_b_pal35_regional.c` porte les tables de crédits PAL et 25 chaînes PAL. Rien à changer dans le port : `fzgx_platform_mmu_address` (`src/platform/os/os_mmu.c`) est le consommateur dont le changement de `CARDUnlock.c` a besoin, les références indéfinies du lien vers le port nomment toujours 26 symboles, dans 139 objets au lieu de 138. Restent en suspens dans la décomp, selon son rapport (`docs/NRO_REGIONS.md`, « Held or open after round 17 ») : l'image DSP PAL, les fonctions faibles de `GXAttr.c`, le débordement de `AXVPB.c` USA, 14 lignes de copie de bourrage, `coli_host_alloc`, deux symboles `title` définis deux fois, et des noms réservés au propriétaire ; l'écran 50 / 60 Hz n'est toujours pas montré. Le pair demandait si le lien PAL prend le membre USA pour les fonctions de `GXAttr.c` : non, la carte de lien a `dol__gx__GXAttr.o` et les fragments `GXAttr_pal36_r*` de l'archive PAL (`libfzgx_game.a`), et l'archive de repli USA n'a aucun membre `GXAttr`.
  - Ronde décomp de `b1272836e` (tirée à la deuxième ronde du 2026-12-22 ; un commit de la décomp après `db735dc8e`, ronde 18) : trois outils d'audit de plus (`partinit_audit.py`, `ptrmask_audit.py`, `alloczero_audit.py`, classes de bogues 67 à 69) et des correctifs réservés à l'hôte, les 4 374 objets MWCC inchangés et le shasum dtk 16/16 pour PAL et USA selon la décomp. Les correctifs : `fn_800087F4` (`render_util.c` et son fragment PAL) n'écrivait jamais l'octet alpha du GXColor avant que `fn_800736C0` en range les quatre octets dans le cache de couleurs TEV, il est maintenant à zéro sur l'hôte ; `fn_1_8F62C_part` (`rob.c` et quatre régionaux PAL) met à zéro `Fn8F62CResult::unk_A` (précaution, aucun lecteur trouvé) ; `OSCreateThread` (`OSThread.c`) coupait une adresse de pile de 64 bits par `& 0xFFFFFFF8` et utilise `& ~(uptr)7` ; `title.c` ne définit plus `lbl_8_data_200` ni `lbl_8_data_6C4` pour l'hôte PAL ; les huit fragments `Pad` PAL lisent `lbl_801A9E48`, `lbl_801A9E50` et `lbl_801A9E54` là où ils lisaient trois mots USA, et `dol/data/lbl_801A6990.c` est maintenant un membre d'`arm_files` (49 à 50) ; `coli_host_alloc` (`stcoli.c`) panique sur une demande de plus de 32 bits ; le bras PAL de `fn_80008E30` est gardé par `!defined(VERSION_GFZE01)`. Classés par la décomp comme faux positifs ou sans effet : le débordement d'`AXVPB.c` USA, les lectures de `lbl_1_data_418D4` et `lbl_1_data_3B74C`, 44 lignes de taille `.bss`. Gardés pour le propriétaire, comme la décomp les liste (`docs/NRO_REGIONS.md`, « Held or open after round 18 ») : le fragment de l'image DSP PAL, `SPEC2_MakeStatus` PAL, la nouvelle disposition de `AXPB` sur l'hôte, 14 lignes de copie de bourrage, le fragment K3 4BEA0 et les objets `sel_static_disp`. Rien à changer dans le port. La décomp posait trois questions, répondues par message : l'`ARStartDMA` du port (`src/platform/ar/ar.c`) prend un pointeur hôte plein et ne lit aucun objet de registres, donc le pointeur tronqué que le code AR et EXI de la décomp range dans un objet de registres n'est jamais lu par le port (le port ne définit ni `__ARReadDMA`, ni `__ARWriteDMA`, ni `EXIDma`) ; mes runs n'ont pas atteint l'écran de langue PAL, et apporter ou non les chaînes K7 est la décision du propriétaire ; l'arène du jeu démarre alignée sur 32 octets (`aligned_alloc(32, ...)` dans `game_run.c`), `OSAllocFromArenaLo` arrondit les deux bouts à l'alignement demandé, et aucun fichier n'en dit plus.
  - Ronde décomp de `047814407` (tirée à la troisième ronde du 2026-12-22 ; un commit de la décomp après `b1272836e`, ronde 19) : un audit de classe 70 (`dupdef_audit.py`, deux fichiers de compilation d'une région qui définissent un même global avec des contenus différents), cinq audits branchés dans `auditall` (85 audits), les allocateurs en suspens et `palextent` jugés en entier, et des correctifs réservés à l'hôte, les 4 374 objets MWCC inchangés et le shasum dtk 16/16 pour PAL et USA selon la décomp. Les correctifs : `SPEC2_MakeStatus` PAL a son bras du baril (`lbl_801A9E4C`, un nouvel objet dans `dol/data/lbl_801A6990.c`) et les huit fragments `Pad` PAL partagent les vrais `lbl_8015D0B0` / `lbl_8015D0C0` par `FZGX_OWNER` au lieu de copies statiques privées, si bien que les bornes du stick PAL utilisent l'origine lue sur la manette ; `stcoli.c` garde sa table de partage de collision et ses nombres de cellules de grille sur 64 bits et panique au-delà de 2^27 emplacements / 0x7FFFFFFF cellules ; `fn_8000613C` et `fn_800063AC` (`game_main_disc.c`) vident le bloc de glyphes de 0x120 octets sur l'hôte ; l'enregistrement 3 de `lbl_8_data_318` du titre PAL nomme `fn_8_1400` (l'intro 50 Hz) et `lbl_8_data_62D0` n'est défini qu'une fois, par `title_pal46_regional.c` ; `ranking_b.c` saute `lbl_1_data_4C788` sous l'hôte PAL ; `fn_1_40F54` renvoie son pointeur. Rien à changer dans le port. Restent au propriétaire, selon la liste de la décomp (`docs/NRO_REGIONS.md`, « Held or open after round 19 ») : le correctif de l'image DSP PAL, les chaînes de langue PAL (K7, maintenant avec des octets mesurés : l'hôte affiche « Novice SPA », « Novice ITA » et « Standard GER » là où le PAL d'origine a d'autres mots), trois objets PAL nommés USA, les six objets `sel_static_disp`, `OSInitAlarm`, `OSResetSystem`, `fn_8008C124` et la refonte de `AXPB` côté hôte. La décomp posait quatre questions, répondues par message : l'arène du jeu est remise à zéro par un `memset` dans `game_run.c` avant `fzgx_os_init`, et `fzgx_platform_locked_cache` est une statique à zéro (`os_core.c`) ; le port ne définit pas `__OSReadROM`, aucun build ne le lie ni la boucle de lecture d'`OSFont.c`, et le stub `OSInitFont` du port (`os_sdk.c`) n'écrit aucun tampon de police ; le port n'appelle jamais `__ARChecksize`, et dans la carte de lien PAL sa section est écartée ; pour une fonction qu'un fichier de bras et un fragment sans propriétaire listé définissent tous deux, `src/tools/game_archive.py` garde le fragment et rend l'autre définition faible (lu dans la carte PAL pour `fn_1_AA6D8` et `fn_15_5460` ; les `fn_4_*` et `fn_5_*` suivent la même règle et n'ont pas été lues une par une).
  - Ronde décomp de `85cdaeea0` (tirée à la quatrième ronde du 2026-12-22 ; trois commits de la décomp après `047814407`, ronde 20) : `21e979d5` (M4) apporte l'image DSP PAL `lbl_80128B00` (7 872 octets) comme fragment `pal_split` du module principal, nommée par `fn_80021BB0` sous le bras hôte PAL à la place du `lbl_80126240` de l'USA ; `d6eb19c0` (K7) définit sur l'hôte les six cellules de `lbl_1_data_418D4` (textes PAL), 15 objets de noms de difficulté de `lbl_1_rodata_90F0`, le `lbl_17_data_6445C` PAL de 0x98 octets et fait restaurer par `fn_1_F79C8` la langue enregistrée (octet borné à 0..4), si bien qu'une sauvegarde PAL dont l'octet de langue vaut 1..4 fait maintenant passer l'hôte à cette langue au chargement (les tables provisoires `lbl_1_data_3B74C` et `lbl_8_data_62D0` deviennent atteignables depuis une sauvegarde ; mes runs n'ont atteint ni écran de langue ni chargement d'une telle sauvegarde) ; `85cdaeea0` (M-173, l'entrée de la session en ligne) fait finir `struct fn_1_13A460_Loc` et cinq autres structures de `sel_static_disp.c` et des cinq régionaux par `FONT_PACKET_HOST_TAIL`, avec un nouvel audit `fontpacket_audit.py` (classe 71). Les 4 374 objets MWCC sont inchangés et le shasum dtk est 16/16 pour PAL et USA selon la décomp. Rien à changer dans le port. Gardés par la décomp jusqu'au mot du propriétaire : M-174 du port (ci-dessous) et M-175 ; 39 noms de la famille 4BEA0 (fragment K3). Réponse envoyée à la question de la décomp : les runs du port ne couvrent pas la tranche 646 (les dumps console contre Ryujinx sont ceux de la session en ligne, prévus après la fusion).
  - Ronde décomp de `0f9133b65` (tirée à la cinquième ronde du 2026-12-22 ; un commit de la décomp après `85cdaeea0`) : M-174, le `fn_1_49410` de l'hôte PAL lit ses six valeurs par défaut du texte dans les objets `10C0`, `10D4` et `10E0` par leur nom (nouvel audit `castpast_audit.py`, classe 72) ; M-175, `lbl_1_data_414D8` est maintenant la table propre au PAL, 21 lignes de 6 cases (0x3F0 octets en LP64) dans `data/regional/lbl_1_data_414C0_pal50.c`, si bien que l'identifiant 20 ne lit plus l'objet suivant et que les autres langues ont les textes PAL, avec 72 chaînes statiques propres au PAL ajoutées (nouvel audit `rowindex_audit.py`, classe 73). La décomp rapporte les 4 374 objets MWCC inchangés et le shasum dtk 16/16 pour PAL et USA. Rien à changer dans le port.
  - Ronde décomp de `fbc5b3c4b` (tirée à la sixième ronde du 2026-12-22 ; deux commits de la décomp après `0f9133b65`) : `ad8504993` (M-176) met à zéro tout le `RacerStatus` de pile de `fn_1_32A40` sur l'hôte ; `fbc5b3c4b` corrige deux autres copies de pile trouvées par `partinit_audit.py` devenu sensible aux chemins (classe 74) : le `buf8` de `fn_1_B277C` est d'abord mis à zéro, et `fn_10_23990` copie son paquet de police par défaut depuis `lbl_1_rodata_26F8` au lieu d'exécuter la boucle de mots d'origine, qui débordait d'une variable de pile sur l'hôte. La décomp rapporte les 4 374 objets MWCC inchangés et le shasum dtk 16/16 pour PAL et USA. Rien à changer dans le port.
  - Ronde décomp de `016f811a4` (tirée le 2026-12-29 ; trois commits décomp après `ba799e318` : `fb601268d`, hôtes japonais seulement, `4439f2ff7`, et `016f811a4`, références et témoins de son outillage) : des corrections pour l'hôte seulement, la décomp déclare les objets MWCC inchangés sur les trois versions ; le port n'a pas relancé cette vérification. Les deux régions : `camera_b.c` déclare `fn_1_862D4` avec un `int` (avec un prototype `s16`, un index de machine de -1 arrivait à 65535 dans `car.c`) ; le déclenchement d'une note passe la valeur de `MIXSetFader` sur 32 bits (aucun changement audible ici : `src/platform/ax/mix.c` la ramène déjà en `s16`) ; `fn_1_CFB28`, `fn_1_5B578` et `fn_1_8DD54` n'utilisent plus une valeur ou une ligne de table que rien n'écrit (en mode histoire, la dernière diffère de la version du commerce, dit la décomp). PAL seulement : les bannières de carte mémoire par langue, la langue écrite dans la sauvegarde, les machines gardées dans les modes de sélection 20 et 16, la boîte de confirmation de la pause, les noms de classe des interviews, les suffixes ordinaux, les langues de l'écran titre. Côté port, mesuré : probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat ; abi-check 880 (une déclaration `benign` de moins, deux numéros de ligne de `interview.c` déplacés) ; les rapports probe et link ne diffèrent de ceux de `ba799e318` que par leur titre ; compilation PAL 3 714 sur 3 716. Le NRO, le NRO heapcheck, `abi-check` et le NRO PAL se construisent. Un run Ryujinx 1.4.0 du NRO heapcheck (4:3 stretch, EFB 1, l'`auto_input` story du dossier du jeu) : 481 s d'horloge (la limite de 8 minutes), image 27 000 journalisée (`mode 9 submode 140`), aucune faute invitée, aucun rapport de tas, aucun `GP WAIT Timeout`, deux blocages du renderer absorbés. Les chemins modifiés que ce run a empruntés n'ont pas été vérifiés. Le build PAL n'a pas été lancé ; rien de cette ronde n'a été exécuté sur la console.
  - Ronde décomp de `ba799e318` (tirée le 2026-12-29 ; deux commits décomp après `572c1dec7` : `c9df03411`, un témoin de son propre outillage, et `ba799e318`) : `fn_10_12024` (`src/rel/sel/sel_b.c` et ses fragments PAL `sel_b_pal28_regional.c` et `sel_b_pal43k_regional.c`) lisait l'animation des icônes de joueurs de l'écran des circuits à travers une vue de 0x94 octets sur `GameLinkRec`, 0xE8 sur l'hôte, donc 4 octets trop loin. La décomp l'a trouvé avec son audit des vues de cellules, l'a corrigé pour l'hôte seulement et déclare les objets MWCC inchangés ; le port n'a pas relancé cette vérification. Côté port, mesuré : probe 3 863 fichiers sur 3 865 en ppc32 et en a64 avec src/compat ; abi-check 881, deux numéros de ligne de `sel_b.c` déplacés ; les rapports probe et link ne diffèrent de ceux de `572c1dec7` que par leur titre ; compilation PAL 3 714 sur 3 716. Le NRO, le NRO heapcheck, `abi-check` et le NRO PAL se construisent. Un run Ryujinx 1.4.0 du NRO heapcheck (4:3 stretch, EFB 1, l'`auto_input` story du dossier du jeu) : 245 s d'horloge, image 12 600 journalisée (`mode 9 submode 140`), aucune faute invitée, aucun rapport de tas, aucun `GP WAIT Timeout`, deux blocages du renderer absorbés ; le run s'est terminé quand l'émulateur a reçu une demande d'arrêt (`TerminationRequested`, aucun événement d'erreur Windows), avant la limite de 8 minutes. Le script de ce run ne passe pas par l'écran des circuits, donc la correction n'y est pas exercée ; non exécutée sur la console.
  - Ronde décomp de `572c1dec7` (tirée le 2026-12-27 ; un commit décomp après `d7054f7dd`) : M-179, le plantage de la scène de victoire à deux. `winning.c` (et les quatre fragments PAL) écrivait la position du vainqueur dans son placement à travers une vue privée disposée comme sur PowerPC (`pos` à 0x0C) : sur l'hôte, x tombait dans la moitié haute du pointeur de modèle du placement. La vue prend désormais `pos` dans `ColiSub54`, et la table des quatre placements a quatre entrées. Une victoire en solo n'écrit pas là. Rien à changer dans le port. Les sources qui compilent et les quatre rapports sont ceux de `d7054f7dd` à la tête près et, dans le rapport abi, à quatre numéros de ligne de `winning.c`. Un run Ryujinx du build heapcheck (480 s, EFB à l'échelle 1, 4:3 stretch) : 24 600 images jusqu'au mode histoire (sous-mode 140), sans faute. La victoire à deux elle-même n'a pas été exécutée.
  - Ronde décomp de `d7054f7dd` (tirée le 2026-12-27 ; deux commits décomp après `d6e47122c`) : hôte seulement. Le chapitre 4 PAL exécute la liste de déclencheurs PAL d'origine (827 enregistrements ; les 830 de la version USA étaient exécutés). Douze défauts hôte que la décompilation amont corrige (`docs/PORTABLE_TYPES.md` de la décomp, « Twelve host faults ») : des valeurs hors bornes ou non initialisées que la console tolère, six largeurs de glyphes et les deux convertisseurs YUYV dans le mauvais ordre d'octets, un portrait de l'ordre de course, les attentes du son. Côté port : il ne compensait ni les largeurs de glyphes ni les convertisseurs, rien n'est donc converti deux fois ; en mode déterministe l'horloge avance de 10 microsecondes à chaque lecture, les attentes de 100 ms de `sound.c` se terminent donc toujours, de la même façon sur les deux consoles, et l'hôte efface désormais le drapeau et continue sans redémarrer le système sonore.
USA, mesuré : 3 863 sources sur 3 865 compilent ; les quatre rapports ne diffèrent de ceux de `d6e47122c` que par la tête et deux numéros de ligne dans le rapport abi. Ryujinx 1.4.0, NRO heapcheck, un run de 482 s : 25 800 images jusqu'au mode story (sous-mode 140), aucune faute. Ce run n'est pas déterministe, le nouveau chemin des attentes du son n'y est donc pas exercé, ou pas démontré.
PAL, mesuré : 3 714 sources sur 3 716 compilent ; lié, non exécuté. Rien de cette ronde n'a tourné sur la console.
  - Ronde décomp de `d6e47122c` (tirée le 2026-12-27 ; deux commits décomp après `537217cfe`) : hôte seulement, PAL seulement. Chaque définition PAL hôte de la table des chapitres du mode story `lbl_7_rodata_0` contenait le texte USA dans ses cinq colonnes de langue ; les quatre définitions prennent désormais `include/story/chapters_pal.inc`, généré depuis l'objet PAL retail. Le port lie celle de `story_mode_pal35_regional.c` (la seule définition forte de `libfzgx_game.a`). L'anglais PAL diffère aussi de l'anglais USA (espacement des titres, codes couleur). Rien à changer dans le port. Deux machines qui jouent ensemble doivent avoir le même build.
USA, mesuré : les quatre rapports sont identiques à ceux de `537217cfe` à la tête près, et aucun des 3 863 objets du jeu n'a changé. Pas de run Ryujinx pour cette ronde : le code USA est celui qu'a exécuté le dernier run.
PAL, mesuré : 3 714 sources sur 3 716 compilent et la liste des sources est la même ; quatre objets ont changé (`story_mode`, `story_mode_pal35_regional`, `story_mode_pal45_regional`, `story_mode_pal63w_regional`). Lus dans l'ELF PAL lié, les cinq emplacements de titre du chapitre 1 pointent vers les titres anglais, allemand, français, espagnol et italien ; dans l'ELF de la ronde précédente, les cinq contenaient un même titre anglais. Exécuté ensuite sous Ryujinx 1.4.0 avec le NRO de `910998169` (4:3 stretch, EFB 1, le script du mode Story avec les noms de modules PAL `fzp.*` : avec les noms USA `fze.*`, aucune de ses étapes ne se déclenche) : 481 s, aucune faute, aucun rapport de tas, 0 échec d'adresse GX. Le choix des chapitres a dessiné les titres et résumés anglais du Prologue et du chapitre 1 depuis la nouvelle table, avec leurs codes couleur, et le film du prologue a été ouvert. Non vus : les quatre autres langues, les lettres accentuées, les textes de missions, l'intérieur d'un chapitre. Rien de cette ronde n'a tourné sur la console. Ouvert côté décomp : au chapitre 4, `triggers[3]` de la retail PAL a 3 enregistrements de moins que le tableau USA `lbl_7_data_6E40` qu'exécute le build PAL.
  - Ronde décomp de `537217cfe` (tirée le 2026-12-27 ; un commit décomp après `2cd8f17bc`, ronde 930) : correctifs réservés à l'hôte. PAL : l'écran de profil indexait la table de constantes PAL avec les numéros de mots USA (`fn_16_6834` renvoyait 0 pour chaque ligne, `fn_16_6B24` dessinait son texte à l'échelle -70 ; la référence hôte `rgn_lbl_16_rodata_154` est définie par `profile/data/regional/rodata_pal54_90.c`), et dix fonctions dont la copie n'avait pas le code PAL l'ont désormais (`fn_5_4C8`, `fn_10_24BD0`, `fn_10_1E67C`, `fn_15_5460`, `fn_15_5730`, `fn_4_40C4`, `fn_4_82A0`, `fn_4_7DEC`, `fn_1_2EBB8`, `fn_7_3AB0`). Toutes les versions : `fn_17_72C0` (interview) lisait une table de pointeurs en `u32`, et `fn_1_ED540` (`ghost.c`) ne passe plus à `fn_1_556B8` le modèle d'un niveau de détail qu'une voiture fantôme, conservée d'avant l'augmentation du nombre de fantômes, n'a jamais chargé : elle prend le niveau chargé de la voiture, ou saute l'appel (le retail lit un NULL à cet endroit). Les autres changements ne concernent que le japonais. Ouvert côté décomp : la table des chapitres du mode story répète le texte anglais dans ses cinq colonnes de langue. Rien à changer dans le port. Deux machines qui jouent ensemble doivent avoir le même build.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; abi-check à 881 déclarations discordantes comme avant, une ligne passée de `data` à `benign` (`lbl_1_rodata_D8C8`) ; l'analyse de link est celle de `2cd8f17bc` à la tête près. La liste des sources est la même et deux objets du jeu ont changé : `interview.o` et `ghost.o` (les autres sources que nomme la décomp donnent le même code en USA). `make test` et `make check` passent. Un run du build heapcheck sous Ryujinx 1.4.0 (4:3 stretch, EFB 1, script du mode Story) : 481 s, une course atteinte, fichiers des circuits `st16` et `st45` ouverts, aucune faute, aucun rapport de tas, 60 fps à la fin ; le module interview n'a pas été chargé, et le log ne montre pas si `fn_1_ED540` a tourné.
PAL, mesuré : 3 714 sources sur 3 716 compilent et la liste des sources est la même ; douze objets ont changé (`interview`, `ghost`, `game_pal32k_regional`, `movie_pal64w_regional`, `_prolog_b_pal63w_regional`, `profile`, `profile_pal67_regional`, `profile_pal_regional`, `name_entry_pal63w_regional`, `sel_b_pal43k_regional`, `story_mode_pal63w_regional`, `winning_pal64w_regional`). Le link PAL réussit ; `armshadow.py --check` rend 0 ligne. Lié, non exécuté : aucun des écrans PAL n'a été regardé. Rien de cette ronde n'a tourné sur la console.
  - Ronde décomp de `2cd8f17bc` (tirée le 2026-12-24 ; un commit de la décomp après `69f61a34d`, ronde 920) : des correctifs côté hôte seulement, trouvés par l'audit complet de la décomp. Toutes les versions : le `strcmp` de `dol/runtime/string.c` lit ses mots en big-endian (le portage ne le lie pas, celui de newlib l'emporte, donc rien ne change ici). USA et PAL : les mots de la chronologie d'interview sont lus dans leur ordre. USA : `fn_10_1772C` (`sel_b.c`) lit son minuteur dans `lbl_10_bss_51752`, et non 2 octets après un objet de 1 octet. PAL : deux mots de texte étaient inversés octet par octet, et l'édition de liens gardait les copies japonaises devant les bras PAL de `fn_1_138144` (les constantes d'un panneau) et de `fn_1_4B1D4` (`font.c`, les lettres accentuées) ; les copies sont maintenant gardées hors du PAL (nouveau contrôle `tools/portable/armshadow.py --check`, 0 ligne). Le reste concerne la version japonaise. Le `OSGetFontEncode` du portage renvoie 0 (ANSI), donc un build japonais prendrait le mauvais index de langue ; il n'existe pas de NRO japonais. Rien à changer dans le portage. Deux machines qui jouent ensemble doivent avoir le même build.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les quatre rapports ne diffèrent de ceux de `69f61a34d` que par leur en-tête (881 déclarations en désaccord, comme avant). La liste des sources est la même et quatre objets du jeu ont changé : `game_main.o` (le pointeur du bloc de travail du contrôle M-168 est maintenant un seul objet, partagé avec son fragment PAL), `string.o` (pas lié), `interview.o` et `sel_b.o`. `make test` et `make check` passent. Un run du build heapcheck sous Ryujinx 1.4.0, avec les réglages de la carte SD de l'émulateur (16:9, EFB 2) et son script du mode Story : 476 s, fichiers des circuits `st02`, `st03` et `st45` ouverts, aucune faute et aucun signalement du tas.
PAL, mesuré : 3 714 sources sur 3 716 compilent et la liste des sources est la même ; neuf objets ont changé (`game_main`, `game_main_r2`, `string`, `interview`, `interview_pal46_regional`, `lbl_1_data_370_palonly`, `lbl_1_rodata_97A0_palonly`, `font_regional`, `sel_static_disp_regional`). Dans l'ELF lié, `fn_1_4B1D4` passe de 0x514 à 0x740 octets et `fn_1_138144` de 0x5CC à 0x59C. Lié, non lancé : les lettres accentuées n'ont pas été regardées. Rien de cette ronde n'a été exécuté sur la console.
  - Ronde décomp de `69f61a34d` (tirée le 2026-12-24 ; trois commits de la décomp après `e918c15a7` : les rondes 900 et 910 et un correctif d'outil) : des correctifs côté hôte seulement et davantage de la version japonaise. M-178 : `fn_1_581AC` (`avline.c`) copie le nombre de sommets reçu et met les autres emplacements à zéro. M-177, branche DVD : `fn_1_12A7C4` (`archive.c`) met à zéro ce qui suit la longueur du fichier, et tout le tampon quand le fichier manque. Trouvé par un nouvel audit de la décomp : `fn_1_DCFA4` (`phys.c`) traçait une ligne avec un second sommet hors de son tableau. Cinq lignes PAL (`fn_1_A1FE8`, `fn_10_23284`, `fn_10_25CB0`, `fn_1_5233C`, `fn_1_14037C`). La décomp annonce 16/16 pour les trois versions et les 4 374 objets MWCC USA inchangés. Rien à changer dans le port. Deux machines qui jouent ensemble doivent avoir le même build.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les quatre rapports diffèrent de ceux de `e918c15a7` par leur en-tête, par deux comptes de constructions du probe (`declspec_section` 13 847, `pragma` 23 729) et par des numéros de ligne de l'ABI (881 déclarations en désaccord, comme avant). La liste des sources est la même (3 865) et quatre objets du jeu ont changé : `archive.o`, `avline.o`, `phys.o` et `game.o`. Dans `game.o` seule `fn_1_2D524` diffère (4 octets de moins, 32 octets de pile en moins : la décomp a déplacé deux tampons de noms dans un bloc intérieur pour la branche japonaise) ; l'ancienne source recompilée redonne l'ancien objet à l'octet près. Les réglages générés du pilote CPU sont inchangés et ses deux enveloppes restent utilisées dans les ELF USA, PAL et heapcheck. Un run du build heapcheck sous Ryujinx 1.4.0 (4:3 stretch, EFB 1, `assets/auto_input_vs_race.example`), arrêté par la limite de 10 minutes à l'image 6 000 avec les deux machines conduites par l'ordinateur et la course non terminée (environ 11 images par seconde) : aucune faute et aucun signalement du tas. La branche DVD de `fn_1_12A7C4` sert aux pièces personnalisées, que ce script n'utilise pas.
PAL, mesuré : 3 714 sources sur 3 716 compilent et la liste des sources est la même (3 703) ; neuf objets ont changé (`archive`, `avline`, `phys`, `game`, `font_b_regional`, `sel_static_disp`, `sprite_pal56w_regional`, `sprite_pal59w_regional`, `name_entry_pal63w_regional`). Lié, non lancé. Aucun fichier japonais n'entre dans l'un ou l'autre build, il n'existe pas de NRO japonais, et rien de cette ronde n'a été exécuté sur la console.
  - Ronde décomp de `e918c15a7` (tirée le 2026-12-23 ; quatre commits de la décomp après `818ad51fc`) : la version japonaise `GFZJ01` seulement (deux balayages qui en construisent davantage depuis le C, deux corrections des outils d'audit de la décomp). Rien à changer dans le portage, et rien ne bouge pour USA ni PAL : les listes de sources sont les mêmes (USA 3 865, PAL 3 703), aucun fichier japonais n'entre dans l'un ou l'autre build, et chaque objet du jeu (3 863 USA, 3 714 PAL) est identique octet pour octet à celui de `818ad51fc`. La décomp annonce 16/16 pour les trois versions. Il n'existe pas de NRO japonais, et rien de cette ronde n'a tourné sur la console.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les quatre rapports ne diffèrent de ceux de `818ad51fc` que par leur en-tête, par des numéros de ligne dans la liste ABI et par une occurrence de plus dans le compte de la construction `mwcc_intrinsic` du probe (782). `make test` : tous les tests passent sauf `test_vi`, un test de chronométrage, qui a échoué une fois sur l'hôte chargé puis réussi trois fois seul ; `make check` propre. Un run du build heapcheck sous Ryujinx 1.4.0 (4:3 stretch, EFB 1, hôte occupé à compiler d'autres projets) : 8 400 images en 420 s, aucune faute et aucun signalement du tas.
  - Ronde décomp de `818ad51fc` (tirée à la huitième ronde du 2026-12-22 ; un commit de la décomp après `42d454bf0`) : M-177. La branche archive de `fn_1_12A7C4` (`archive.c`) ne copie plus sur l'hôte que la longueur du fichier au plus et met à zéro le reste de la taille demandée. Tous les appelants de cette branche en profitent, USA et PAL ; la branche DVD, que prennent selon la décomp les pièces personnalisées de `fn_1_14D728`, est inchangée : après un fichier court, son tampon garde ce qu'il contenait avant. La décomp rapporte les 4 374 objets MWCC inchangés et le shasum dtk 16/16 pour PAL et USA. Rien à changer dans le port. Deux machines qui jouent ensemble doivent avoir le même build : les octets après un `.fmi` court sont maintenant à zéro, là où se trouvait le fichier suivant de l'archive.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les quatre rapports sont identiques à ceux de `42d454bf0` hors en-tête ; build LTO : `.text` de 4 579 312 à 4 579 376 octets (`fn_1_12A7C4` de 0xd0 à 0x114), `.rodata`, `.data`, `.bss`, `.fzgx_gamedata` et `__end__` inchangés ; `make test` rc 0. Ryujinx 1.4.0 (mode déterministe, le script VS, le `config.ini` et la carte mémoire du vingtième run console), stamp `v0.1.0-rc1-114-gc4659e5-dirty` linked 2026-12-22T21:25Z : 4 456 ticks, aucune faute invitée ; au tick 1390, `Car` 40 +0x2e0..+0x31f ne reçoit plus d'adresses et reste à zéro. Par rapport au run Ryujinx de `968f14c`, 145 des 4 456 sommes changent ; dans les dumps au tick 2607, chaque mot changé de l'arène, des données et du bss du jeu est soit un pointeur vers la même fonction, déplacée par `fn_1_12A7C4` plus longue (1 898 mots), soit la fin du `.fmi` d'une des deux machines en course, maintenant à zéro (18 mots). PAL non compilé dans cette ronde. Vérifié sur la console le 2026-12-23 (vingt et unième run console) : la tranche 71 est égale au tick 2027.
  - Ronde décomp de `42d454bf0` (tirée à la septième ronde du 2026-12-22 ; un commit de la décomp après `fbc5b3c4b`) : le PAL numérote le mot de drapeaux de `fn_1_13ABA8` (les indications de la barre du bas) un bit plus bas que l'USA à partir du bit 4, et dix appelants des modules story, option, sel et saisie du nom passaient encore le `0x28000000` de l'USA, si bien que l'hôte PAL dessinait `Save changes` à côté de `Return` ; ils passent maintenant les mots du PAL, lus dans l'assembleur PAL d'origine. La décomp rapporte les 4 374 objets MWCC inchangés et le shasum dtk 16/16 pour PAL et USA. Rien à changer dans le port. Sur le bouton Y, la décomp n'a trouvé aucune différence PAL sur le chemin des entrées et n'a rien corrigé.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les quatre rapports sont identiques à ceux de `fbc5b3c4b` hors en-tête ; tailles de sections inchangées ; `make test` rc 0.
PAL, mesuré : 3 714 sources sur 3 716 compilent, 50 `arm_files`, 7 471 définitions en double rendues faibles dans 145 objets, 806 objets USA comme membres faibles ; tailles de sections inchangées, `fn_4_82A0` de 0x33c à 0x32c octets ; dans l'ELF lié, les appels à `fn_1_13ABA8` des fonctions corrigées portent les mots du PAL (`0x24000000` pour `0x28000000`) et aucun appel ne passe une constante USA. Ryujinx 1.4.0 (`HostMapped`, EFB 1, 4:3 stretch, dossier disque `GFZP01`, `auto_input` : START répété, Options, Controller Settings, retour, Story), stamp `v0.1.0-rc1-109-g6ef5762-dirty` linked 2026-12-22T18:40Z : la barre du bas de Select Mode, Options, Controller Settings et Story dessine `Return` et `Enter` sans `Save changes` ; une course PAL (chapitre 1 de Story) à partir de 168 s, la première atteinte ; aucune faute invitée, `heap at start: 0 block(s) lent`. Le run s'est arrêté à 260 s d'horloge quand l'émulateur a reçu une demande d'arrêt (`TerminationRequested`, aucun événement d'erreur Windows ; cause non établie). Non exécuté sur la console avec cette décomp.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les quatre rapports sont identiques à ceux de `0f9133b65` hors en-tête ; les tailles de sections sont celles du build du port à `1f2bd46` (`.text` 4 578 800, `.rodata` 457 704, `.data` 27 408, `.bss` 20 465 480, `.fzgx_gamedata` 451 488), les changements tenant dans l'alignement (`fn_1_32A40` de 0x634 à 0x63c octets, `fn_10_23990` de 0x53c à 0x52c, `fn_1_B277C` de 0xdac à 0xdb4) ; `make test` rc 0.
PAL, mesuré : 3 714 sources sur 3 716 compilent, 50 `arm_files`, 7 471 définitions en double rendues faibles dans 145 objets, 806 objets USA comme membres faibles ; `.text` 4 601 840, `.rodata` 545 528, `.data` 27 408, `.bss` 20 691 912, `.fzgx_gamedata` 426 048, NRO de 36 130 342 octets, tout comme à `1f2bd46`. Ryujinx 1.4.0 (`HostMapped`, EFB 1, 4:3 stretch, dossier disque `GFZP01`, `auto_input` : START répété puis Story), stamp `v0.1.0-rc1-108-g1f2bd46-dirty` linked 2026-12-22T17:04Z : 333 s, aucune faute, `heap at start: 0 block(s) lent` ; Select Mode à partir de 58 s, Story, la cinématique du prologue, une sauvegarde sur carte mémoire, puis l'écran du chapitre 1 jusqu'à la fin (dernière ligne d'image 12 000 à 322 s). Aucune course atteinte. Non exécuté sur la console avec cette décomp.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les quatre rapports sont identiques à ceux de `85cdaeea0` hors en-tête ; le lien a les mêmes `.text` (4 577 936), `.rodata` (457 512), `.data`, `.bss` et `.fzgx_gamedata` ; `make test` rc 0.
PAL, mesuré : le lien réussit (3 714 sources sur 3 716 compilent, 50 `arm_files`, 7 471 définitions en double rendues faibles dans 145 objets et 806 objets USA ajoutés comme membres faibles, comme à `85cdaeea0`) ; `.text` 4 601 104 (64 octets de plus), `.rodata` 545 304 (208 de moins), `.data` 27 376, `.bss` 20 691 656, `.fzgx_gamedata` 426 048 (1 568 de plus) ; NRO de 36 130 342 octets ; `fn_1_49410` fait 0x94 octets (0x84 avant) et `lbl_1_data_414D8` 0x3F0 (0x3C0). Ryujinx 1.4.0 (`memory_manager_mode` `HostMapped`, EFB 1, 4:3 stretch, dossier disque `GFZP01`, `auto_input` : START répété puis Practice), stamp `v0.1.0-rc1-105-g7d252fa-dirty` linked 2026-12-22T14:58Z : 235 s, aucune faute ; le titre, puis les menus (`mode 1`) de 59 s à la fin, dernière ligne d'image 7 200 à 233 s ; les écrans Select Cup dessinent `[ PRACTICE ]` et `[ RUBY CUP ]` dans la couleur claire, et non plus en bleu foncé, et la barre du bas dessine `Save changes` (identifiant de texte 20). Non exécuté sur la console avec cette décomp.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les rapports probe et probe_compat (`docs/reports/{probe,probe_compat}_85cdaeea0.md`) diffèrent de ceux de `047814407` par leur en-tête et par un compte (`asm_block`, 1 919 au lieu de 1 918), le rapport de lien est identique, le rapport abi ne diffère que par des numéros de ligne (48 lignes brutes, 0 une fois les numéros normalisés) ; `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c), `fn_1_7AA50` (0x304) et `fn_80009830` (0x100) gardent leur taille ; le lien a `.text` 4 577 936 (2 688 octets de plus), `.rodata` 457 512 (416 de plus), `.data` 27 376, `.bss` 20 465 224 (256 de plus), `.fzgx_gamedata` 451 488 ; `make test` rc 0. Ryujinx 1.1.1375, NRO heapcheck USA (EFB 1, 4:3 stretch, `auto_input` : le script du propriétaire sans le préfixe de région des noms de modules, pour que le même fichier pilote les deux régions, une image capturée sur 300), stamp `v0.1.0-rc1-100-gbea6783-dirty` linked 2026-12-22T11:55Z : 482 s, dernière ligne d'image 24 300 à 480 s, une course (mode 9, sous-mode 140) de 61 s à la fin, aucun marqueur de faute, aucune plainte du heapcheck.
PAL, mesuré : le lien réussit (3 714 sources sur 3 716 compilent, 50 `arm_files`, 7 471 définitions en double rendues faibles dans 145 objets et 806 objets USA ajoutés comme membres faibles, comme à `047814407`) ; `.text` 4 601 040 (2 816 octets de plus), `.rodata` 545 512 (384 de plus), `.data` 27 376, `.bss` 20 691 656 (256 de plus), `.fzgx_gamedata` 424 480 (80 de plus) ; NRO de 36 126 246 octets ; `fn_1_49410` fait 0x84 octets (USA 0x68). Ryujinx 1.4.0 avec le même `auto_input`, stamp linked 2026-12-22T11:56Z : 422 s, dernière ligne d'image 13 800 à 409 s, aucune faute invitée ; le titre (mode 10) puis la démo d'attente (mode 8, sous-mode 131) dès 375 s ; aucun menu atteint parce que le START du script est parti à l'image 655, avant que le titre le prenne. Un deuxième run PAL avec un START répété (`650 START 1500 150`) a atteint `mode 1` à 44 s, puis Ryujinx 1.4.0 lui-même a planté (événement Windows 1000, 0xC0000005 dans `ARMeilleure.Translation.Translator.Execute`), sans message dans son propre log ; un troisième run avec `memory_manager_mode` à `HostMapped` (le `Config.json` de référence remis par md5) a rapporté la faute invitée `Invalid memory access at 0x643000` dans `fn_1_4B1D4`, appelée par `fn_1_13ABA8` avec un argument de texte de 0x3f80000000643125 : l'identifiant de texte 20, propre au PAL, de `DRAW_CASE_PAL`, une ligne après les 20 de `lbl_1_data_414D8` (M-175, ouvert). Les runs PAL plus tôt le même jour avec ce NRO (stamp `v0.1.0-rc1-99-g366eb11`) et un script Practice ont montré les écrans Select Cup avec un texte bleu foncé sous Ryujinx comme sur la console du propriétaire, alors que le build USA l'a en blanc : `fn_1_49410` lit ses valeurs par défaut au-delà des 0xF0 octets de `lbl_1_rodata_FD0` (M-174, ouvert). Non exécuté sur la console avec cette décomp.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les rapports probe et probe_compat (`docs/reports/{probe,probe_compat}_047814407.md`) diffèrent de ceux de `b1272836e` par leur en-tête et par un compte (`declspec_section`, 13 795 au lieu de 13 794), le rapport de lien est identique, le rapport abi ne diffère que par trois numéros de ligne de `title.c` ; `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c), `fn_1_7AA50` (0x304) et `fn_80009830` (0x100) gardent leur taille ; le lien a `.text` 4 575 248 (192 octets de plus), `.rodata` 457 096 (192 de plus), `.data` 27 376, `.bss` 20 464 968, `.fzgx_gamedata` 451 488 ; `make test` rc 0. Ryujinx 1.1.1375, NRO heapcheck USA (EFB 1, 4:3 stretch), stamp `v0.1.0-rc1-95-g2954059-dirty` linked 2026-12-22T09:24Z : arrêté à 484 s par la limite de temps, dernière ligne d'image 15 000 à 470 s (les rondes précédentes atteignaient 23 400 à 24 900 en 481 s : ce run a donc dessiné moins d'images par seconde, la cause n'a pas été cherchée), une course (mode 9, sous-mode 140) de 91 s à la fin, aucun marqueur de faute, aucune plainte du heapcheck.
PAL, mesuré : le lien réussit (3 713 sources sur 3 715 compilent, 50 `arm_files`, 7 471 définitions en double rendues faibles dans 145 objets et 806 objets USA ajoutés comme membres faibles) ; `.text` 4 598 224 (64 octets de moins), `.rodata` 545 128 (192 de plus), `.data` 27 376, `.bss` 20 691 400, `.fzgx_gamedata` 424 400 ; NRO de 36 122 150 octets. Ryujinx 1.4.0 sans le stub GDB et sans entrée, NRO de stamp `v0.1.0-rc1-95-g2954059-dirty` linked 2026-12-22T09:26Z : 420 s, dernière ligne d'image 12 600 à 400 s, aucune faute invitée ; le titre (mode 10, sous-modes 158, 165, 154, 156) dès 12 s, la démo d'attente (mode 8, sous-mode 131) de 401,8 s à la fin. Comme aux deux rondes précédentes, aucun menu ni aucune course n'a été atteint parce que rien n'appuyait sur un bouton. Non exécuté sur la console.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les rapports probe et probe_compat (`docs/reports/{probe,probe_compat}_b1272836e.md`) diffèrent de ceux de `db735dc8e` par leur en-tête et un compte (`declspec_section`, 13 794 au lieu de 13 791), le rapport de lien est identique, le rapport abi ne diffère que par trois numéros de ligne de `title.c` ; `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c), `fn_1_7AA50` (0x304) et `fn_80009830` (0x100) gardent leur taille ; le lien a `.text` 4 575 056 (64 octets de plus), `.rodata` 456 904 (64 de plus), `.data` 27 376, `.bss` 20 464 968, `.fzgx_gamedata` 451 488 ; `make test` rc 0. Ryujinx 1.1.1375, NRO heapcheck USA (EFB 1, 4:3 stretch), stamp `v0.1.0-rc1-94-ga5b6c87-dirty` linked 2026-12-22T05:03Z : 481 s, image 23 400 dans une course (mode 9, sous-mode 140), aucun marqueur de faute, aucune plainte du heapcheck.
PAL, mesuré : le lien réussit (3 713 sources sur 3 715 compilent, 50 `arm_files`, 7 473 définitions en double rendues faibles dans 145 objets et 806 objets USA ajoutés comme membres faibles) ; `.text` 4 598 288 (64 octets de plus), `.rodata` 544 936 (64 de plus), `.data` 27 376, `.bss` 20 691 400, `.fzgx_gamedata` 424 400 ; NRO de 36 122 150 octets. Ryujinx 1.4.0 sans le stub GDB et sans entrée, NRO de stamp `v0.1.0-rc1-94-ga5b6c87-dirty` linked 2026-12-22T05:05Z : 422 s, image 17 100, aucune faute invitée ; le titre (mode 10) dès 12,7 s, la démo d'attente (mode 8, sous-mode 131) de 293,9 s à 378,7 s, puis le titre de nouveau. Comme au run de `db735dc8e`, aucun menu ni aucune course n'a été atteint parce que rien n'appuyait sur un bouton. Non exécuté sur la console.
USA, mesuré : probe et compilation 3 863 sur 3 865 ; les rapports probe et probe_compat (`docs/reports/{probe,probe_compat}_db735dc8e.md`) sont identiques à ceux de `a980f8503` hors leur ligne d'en-tête, le rapport de lien diffère par un compte (139 objets référents, ci-dessus) et un numéro de ligne (`CARDUnlock.c:20` pour `lbl_801A6510`), le rapport abi par le même numéro de ligne seulement ; `fn_1_A0978` (0x11c), `fn_1_A3A1C` (0x1dc), `fn_1_7BB80` (0x10c), `fn_1_7AA50` (0x304) et `fn_80009830` (0x100) gardent leur taille ; le lien a `.text` 4 574 992 (64 octets de plus), `.rodata` 456 840, `.data` 27 376, `.bss` 20 464 968, `.fzgx_gamedata` 451 488 ; `make test` rc 0. Ryujinx 1.1.1375, NRO heapcheck USA (EFB 1, 4:3 stretch), stamp `v0.1.0-rc1-93-g045aa0a-dirty` linked 2026-12-22T01:11Z : 481 s, image 24 900 dans une course (mode 9, sous-mode 140), aucun marqueur de faute, aucune plainte du heapcheck.
PAL, mesuré : le lien réussit (3 712 sources sur 3 714 compilent, 49 `arm_files`, 7 475 définitions en double rendues faibles dans 145 objets et 807 objets USA ajoutés comme membres faibles, comme à `a980f8503`) ; `.text` 4 598 224 (64 octets de plus), `.rodata` 544 872 (32 de plus), `.data` 27 376, `.bss` 20 691 400 (32 de moins), `.fzgx_gamedata` 424 400 (5 312 de moins) ; NRO de 36 122 150 octets. Ryujinx 1.4.0 sans le stub GDB et sans entrée, NRO de stamp `v0.1.0-rc1-93-g045aa0a-dirty` linked 2026-12-22T01:12Z : 422 s, image 16 200, aucune faute invitée ; le titre (mode 10, sous-modes 158, 165, 154, 156) dès 12 s, la démo d'attente (mode 8, sous-mode 131) de 313,6 s à 398 s, puis le titre de nouveau. Aucun menu ni aucune course n'a été atteint dans ce run parce que rien n'appuyait sur un bouton ; le run de `a980f8503` avait atteint des menus et une course. Non exécuté sur la console.
  - Ronde décomp de `fdd1b514c` (tirée à la sixième ronde du 2026-12-21, M-166, un commit côté décomp après `919588c0a`) : du C réservé à l'hôte ; `fn_1_548AC` d'`ord_tbl.c`, seul allocateur de la réserve, efface la taille arrondie qu'il rend sous `!FZGX_RETAIL_LAYOUT`, si bien que le remplissage d'`ObjPutNode` après `unk_3C` (et celui de tout autre enregistrement de la réserve) ne garde plus les octets d'un pointeur précédent ; la décomp a mesuré le texte MWCC inchangé. USA, mesuré : les rapports probe, probe_compat, link et abi sont ceux de `919588c0a` à la tête près (3 863 fichiers sur 3 865, abi-check 881) ; `docs/reports/{probe,probe_compat,link,abi}_fdd1b514c.md`. Un run Ryujinx 1.1.1375 avec le NRO heapcheck (stamp `v0.1.0-rc1-69-g16b10f5-dirty`, lié le 2026-12-21T19:51Z, l'arbre sale du seul en-tête généré par le probe) : le jeu a atteint l'image 3 600 en course (mode 9, sous-mode 140) sans marqueur de faute ; Ryujinx a noté une demande d'arrêt à 138 s d'une limite de 150 s, cause non établie (le run de `919588c0a` finissait de même à 166 s). M-165 et M-166 ne sont pas encore vérifiés par un run console contre Ryujinx. Non mesuré : la PAL sur cette tête.
  - Essai : `uam` lui-même construit pour la Switch (2026-12-12, sur la suggestion du propriétaire ; jetable, hors de l'arbre ; intégré ensuite comme la ligne Shaders du launcher, voir Launcher). Le `uam` 1.1.0 de devkitPro (`5a5afc2`, licence zlib pour son propre code, MIT de Mesa pour `mesa-imported/`) se compile en croisé avec devkitA64 par un fichier croisé meson, sans autre changement de source que le retrait d'un contrôle `distutils` du fichier de build : 187 étapes, 2 min 23 s, aucune erreur ; lié statiquement avec un petit lanceur, il pèse 2,38 Mo de code. Aucun éditeur de liens dynamique n'est nécessaire pour cela (`libnx-dlink`, Unlicense avec une notice ISC, a été lu et laissé de côté). Un NRO de test a compilé trois de nos shaders spécialisés sur Ryujinx et écrit des fichiers DKSH identiques octet pour octet à ceux du `uam` du PC lancé sans randomisation d'adresses (les fichiers `.uam` du build) : une petite clé TEV 13,4 s (PC 0,87 s), la plus grosse clé TEV 56,4 s (PC 8,8 s), la plus grosse clé XF 4,4 s (PC 0,65 s) ; le malloc utilisé est passé de 104 à 159 Ko sur les quatre compilations (le pic n'a pas été mesuré). Exécuté sur la console par le propriétaire (le NRO de test déposé sous `/switch/uamtest.nro`, md5 `f9419e28…`, mode application, son `out.log` et trois fichiers DKSH récupérés) : la petite clé TEV 2,35 s, la plus grosse clé TEV 33,5 s, la plus grosse clé XF 2,0 s (2,7, 3,8 et 3,1 fois le PC), les trois fichiers identiques octet pour octet à ceux du PC. Mémoire, mesurée par cette seconde version du test sur la console comme sur Ryujinx : le malloc utilisé reste à 14 Mo après chaque compilation, mais l'arène prise au système monte à 74 Mo pour la petite clé TEV et à 800 Mo pour la plus grosse, donc une compilation a sa place dans le launcher (mode application, avant que le jeu prenne sa mémoire), jamais dans le jeu. Ouvert avant toute intégration : le premier appel par `main` qui renvoie 0 sans sortie (l'état de son `getopt` ; la classe `DekoCompiler` peut être appelée directement à la place), et les deux étapes qui sont en Python aujourd'hui et devraient exister en C sur la console : la source spécialisée d'une clé (`tev_spec.py` `shader_source`) et la réécriture des control words (`dksh_mesa_schedule.py`).
    Le lot 5 du pair (analyse en lecture seule de la libération sous le rendu, aucun défaut côté décomp) : le jeu d'origine attend le drapeau de fin de dessin (`fn_8006FDEC`, le rappel `fn_800700F4`) avant chaque écriture sur de la mémoire libérée (changements de module, chargements de banques, destruction des sous-tas de bitmaps, libération du tampon de copie EFB), et la décomp garde ces 26 appels. Dans le port le drapeau veut dire « décodé » (le thread de décodage le pose au marqueur), pas « dessiné » : le rendu peut donc encore lire une texture que le jeu a libérée puis écrasée. Suggéré pour le port, non fait : envelopper `fn_8006FDEC` (`-Wl,--wrap`, `src/tools/wrap_trace.py`) pour qu'elle attende aussi que le thread de rendu ait consommé les frames d'avant le marqueur (cela couvre aussi le chemin du délai de 1 s ; le coût est à mesurer, l'appel termine aussi chaque frame). Le pair dit que cela n'explique pas seul le crash du thread de rendu : l'arène est un seul `aligned_alloc` jamais libéré, donc un défaut sur le premier octet d'une source que `readable()` avait acceptée désigne un pointeur hors de l'arène. Prochain détecteur, ouvert : journaliser le décalage dans l'arène, l'adresse GX et le `svcQueryMemory` de la source fautive dans `fzgx_tex_hash`. Le crash reste ouvert.
  - Ronde décomp 746026a3a (tirée sur le « go ronde » du propriétaire) : un commit de docs seulement du côté décomp, au-dessus de r770 (`docs/PORTABLE_TYPES.md` : M-153 clos, la cause était celle du port, aucun changement de
    décomp). Rapports probe, probe_compat, link et abi identiques à `e58bb25f4` (3 861 fichiers sur 3 863 ; 882 déclarations abi) ; `game-nro` et `heapcheck-nro` compilent ; un run Ryujinx a refait le `GP WAIT Timeout` connu à 18,8 s (9 runs sur 11 depuis r710).
  - Ronde décomp r770 (`e58bb25f4`, tirée sur le « go ronde » du propriétaire) : aucun changement de source côté hôte. Trois coupes d'unités de traduction bougent (`fn_1_D123C` de `enemy_ctrl_c` vers `face`, `fn_1_A5AA0` de `sound`
    vers `relocation`, `MWSST_StartSj` vers `mwsfdsst`, l'unité `MWSST_StartSj.c` renommée `cftyp422_ppc.c`), avec les corps de fonctions octet pour octet ; deux nouveaux audits dans `auditall` de la décomp (`uidx`, classe 53 de M-155 ;
    `aliasarm`, classe 52 de M-154). `make probe` : 3 861 fichiers sur 3 863 sur les deux cibles, les rapports probe et probe_compat identiques à `b0bbc69ae` ; le rapport de link identique ; `abi-check` : 882 déclarations (885 avant :
    une `data`, une `benign` et une `unparsed` de moins ; la recoupe retire la ligne de `lbl_12_data_E90` et les lignes des autres fonctions déplacées changent de fichier ou de ligne) ; `game-nro` et `heapcheck-nro` compilent. Un run
    Ryujinx : `GP WAIT Timeout` à 20,7 s (image 374 environ, l'intermittent connu, 8 runs sur 10 depuis r710). Le `port_logmemory.patch` du pair était déjà appliqué ; les lignes `OSCheckHeap` sont la propre sonde du port sur les
    tas 2 et 3 jamais créés.
  - Run console du build diag v8 (2026-12-10, `46249c6-dirty` lié à 21:09Z, log `console_dec10_i.log`) : Practice et le Grand Prix dessinent les mêmes copies et lectures dans le port (voir M-153), donc la trace `[cf]` ne les
    sépare pas. Elle a trouvé un défaut du port : deux copies EFB de tailles différentes à une même adresse (0x00b98f40) et une map qui lisait la périmée, parce que `texture_handle` associait une image de copie par l'adresse
    seule ; il prend maintenant l'image de l'adresse et de la taille de la map, sinon la plus récemment copiée (`copy_lookup`). Le build diag v9 (lié à 21:38Z, sur la décomp d'essai de `b0bbc69ae`) porte ce correctif et des lignes
    `[cf] pixels` : les texels de chaque grosse image de copie relus une image sur 30 (texels allumés, couleur moyenne, plage d'alpha, boîte ; 80 lignes au plus). Non exécuté sur la console.
  - Run console du build diag v9 (2026-12-10, `46249c6-dirty` lié à 21:38Z, log `console_dec10_j.log`) : **M-153 est résolu et confirmé**, le propriétaire dit que l'écran Machine Settings en Practice est juste. La cause était dans le
    port : `texture_handle` associait une image de copie EFB par l'adresse seule, et la copie de 560x400 du mode 1 sous-mode 18 partage l'adresse de l'instantané 640x480 de l'écran de grille, si bien que le sprite montrait l'instantané
    périmé. `fzgx_copy_pick` (dans `gx_copy.c`, testé sur l'hôte avec les valeurs du log : il échouait avec l'ancienne règle, en choisissant l'image 1 là où l'image 3 était attendue) prend maintenant l'image de l'adresse et de la
    taille de la map, sinon la plus récemment copiée à cette adresse ; `gx_copy.c` rejoint les sources du NRO. La trace `[cf]` et sa relecture de pixels ont servi et ne sont pas gardées dans le code (une copie d'essai reste hors de
    l'arbre). La faute GPU de Machine Settings du Grand Prix n'est pas apparue dans les runs des diag v6 à v9 (quatre visites) et reste ouverte comme défaut intermittent.
  - Le NRO a sa propre icône : `assets/icon.jpg` (256x256, dessinée par `src/tools/make_icon.py`, une image originale), prise par chaque règle `elf2nro` par `APP_ICON`. Le propriétaire l'a vue sur la console le 2026-12-10 (builds diag) et l'a approuvée. Depuis le 2026-12-22 il y en a une par région (voir le tableau des fichiers).
  - Les nouveaux hooks plateforme de la décomp, `fzgx_platform_init_context` (pc et sp en `uptr`)
    et `fzgx_platform_set_context_entry`, ne sont appelés que par `dol/os/OSContext.c` et
    `dol/os/OSThread.c`, que le port remplace (`src/platform/os/os_thread.c`) : l'analyse
    d'édition de liens les liste comme non définis, l'édition de liens du jeu n'en a pas besoin.
  - L'endroit du plantage bougeait à chaque build de trace, ce qui ressemblait à une concurrence
    entre le thread principal et le callback audio ou les threads ADX. C'était la disposition :
    chaque build de trace place les objets autrement. Deux éléments l'ont tranché : un registre du
    dump (`X[08]` = 0xFFFF0000FFFF0000), qui est exactement le motif `00 00 ff ff` des pistes, et
    `nm -S` autour de `lbl_801A6730`. Écartés en chemin : le code du tas (le `heap.c` de la décomp,
    rejoué sur l'hôte avec les mêmes appels, fonctionne) et un écrasement de la GOT (la garde
    ci-dessous n'en a vu aucun).
  - Ryujinx arrête l'invité sur un accès non mappé et affiche lui-même sa pile d'appels et ses
    registres, en offsets `rtld:` que `addr2line` résout sur `fzerogx_game.elf`. Un
    `mov x0, #0x0` suivi d'une lecture de `[x0]` dans le désassemblage est le piège de GCC pour un
    comportement indéfini, pas un pointeur calculé par le jeu.

## Flux de données à l'exécution

```
disque de l'utilisateur (ISO/GCM/RVZ) --fzgx_disc.py extract--> sdmc:/switch/fzerogx/disc/<GAMEID>/{sys,files}
                                      --fzgx_disc.py convert-le--> .../le/** + le/manifest.json
launcher (NRO) --choisit un disque, écrit config.ini--> jeu (même process)
appels DVD du jeu --> platform/dvd : copie le/ si le manifest liste le fichier, sinon files/ (swappé au chargement)
appels CARD du jeu --> platform/card --> sdmc:/switch/fzerogx/MemoryCardA.<USA|EUR|JAP>.raw
```

## Launcher (`src/launcher/`)

`make nro` produit `$(BUILD_DIR)/nx/fzerogx.nro` (`DEBUG=1` lie `deko3dd`, la version qui valide
les appels). Tout se trouve sous `sdmc:/switch/fzerogx/` :

| Fichier | Rôle |
|---|---|
| `disc/<GAMEID>/` | disque extrait par `fzgx_disc.py` (`sys/boot.bin` l'identifie) ; les `*.iso`/`*.gcm` posés à côté de `config.ini` sont trouvés aussi |
| `config.ini` | `disc`, `aspect` (`4:3 stretch` par défaut depuis le 2026-12-12, `16:9`, `4:3`), `refresh` (`60` par défaut, `50` pour un disque PAL seulement), `memcard_blocks` (taille d'une carte créée par le launcher : 59 … 2043, 251 par défaut), `efb_scale` (`1` par défaut depuis le 2026-12-12 : l'EFB à la résolution de la console ; `2` : quatre fois plus de pixels), `show_fps` (`1` par défaut : « NN FPS » en haut à droite, dessiné sur l'image d'écran après la copie de l'EFB, sur les 0,5 s de frames présentées les plus récentes ; `0` le cache), `audio` (`1` par défaut, `0` : ni thread audio ni audout, le jeu tourne muet : le rappel de trame AX ne tourne jamais, la course démarre quand même sur Ryujinx ; pour distinguer un coût du son d'une autre limite), `debug_<nom>` (`off` par défaut, `once`, `always` : la vue Debug options du lanceur, voir Options de debug plus bas), `frame_skip` (`auto` par défaut depuis le 2026-12-12 ; `off`, `half`, `third` : la ligne « Frame skip » du lanceur, voir Saut de frames plus haut), `overclock` (`0` par défaut : les horloges du système ; `1`, ligne « Clocks » du lanceur : CPU 1785 MHz et GPU 768 MHz pendant le jeu, par clkrst, `nx_clock.c` ; les fréquences sont journalisées au départ quelle que soit la valeur (`clock: system: cpu …`), vérifiées et reposées toutes les 10 s avec la ligne `mem:`, et remises à la fin du jeu ; Ryujinx annonce 0 MHz et n'implémente pas `GetPossibleClockRates` : seule la console tranche) |
| `MemoryCardA.<USA\|EUR\|JAP>.raw` | la carte de sauvegarde, créée formatée au démarrage si elle manque ; une carte illisible est signalée et jamais écrasée |
| `fzerogx.log` | le log (envoyé aussi à `svcOutputDebugString`) ; sa première ligne donne le commit et l'heure de link tirés de `romfs:/build.txt`, la deuxième `image at <adresse>` (le début relogé de l'exécutable : avec elle toute adresse d'un log de la console se résout dans l'ELF de ce build) ; les lignes `pad: port 1 buttons A -> B` (400 au plus) montrent les boutons que le jeu reçoit de la manette, et les lignes `card: <appel> -> <résultat>` (300 au plus, chaque appel CARD qui se termine) disent ce que le jeu a reçu quand il juge une sauvegarde corrompue, et `OSCreateThread: host thread failed (N): entry …, game stack …, host stack …, priority …` nomme un thread que l'hôte a refusé (12 = `ENOMEM`), et `vi: N retraces in 2 s; thread 0: K waits, work A ms avg / W worst, wait X avg; thread 1: …; audio: N callbacks, A ms avg / W ms worst, game threads blocked by them B ms; gx decode (its own thread unless the SD file sync_decode): F flushes, D ms in 2 s, K KiB` (300 au plus ; D est la part du travail du thread 0 passée à décoder le FIFO GX, le reste est le code du jeu lui-même) partage, pour chaque thread qui attend les retraces (il y en a trois : le thread principal du jeu est le thread 0), le temps entre son propre travail et l'attente du vsync : un travail au-dessus de 16,7 ms explique un jeu bloqué à 30 fps qui rate un retrace sur deux ; la partie audio donne le coût du rappel de trame audio (il tient les threads du jeu hors de `OSDisableInterrupts`) et le temps qu'ils l'ont attendu ; les lignes `gx_dk: perf` du thread de rendu disent si le GPU est la limite. Toutes les 10 s, une ligne `mem: process P MiB of T MiB, malloc in use ... game arena A of 32 MiB used; heap N F of S MiB free; gpu B blocks, images/data/code/cmd MiB; textures N in U of 96 MiB (R resets; uploaded since start: A RGBA8, B BC1, C R8, D RG8, E with mip maps, F CMPR kept RGBA8), EFB copies N in U of 64 MiB (R resets); draw cache N draws, M MiB` (le chiffre du process vient de `mallinfo` et inclut les blocs deko3d, pris dans le même tas ; les heaps sont ceux du jeu, lus avec son `OSCheckHeap`). |
| `skip_menu` | s'il existe, le launcher démarre tout de suite le disque configuré (runs Ryujinx scriptés) |
| `gx_selftest` | s'il existe, le launcher lance d'abord l'auto-test GX ; les captures vont dans `gx_selftest*.ppm` |
| `trace_boot` | s'il existe, la trace de démarrage du jeu est active : le premier appel de chaque point d'entrée SDK des couches OS, DVD et VI, chaque changement d'arène et chaque fichier ouvert, en lignes `trace:` |
| `trace_draws` | un numéro de frame rendue, éventuellement suivi d'un nombre et d'un pas (`1300 30 50` : 30 frames, 50 d'écart) : chaque commande de ces frames est loguée (lignes `trace N:` : état, projection, viewport, scissor, clé TEV, textures ; un draw de 200 sommets ou plus ajoute un bloc `detail` : les cartes de texture lues avec format, taille, wrap et adresse, les registres TEV, les mots de combinaison de chaque étage TEV, les texgens avec leurs lignes de matrice et ses quatre premiers sommets ; chacune de ces textures est aussi écrite en `captures/tex_<adresse>_f<format>_<l>x<h>.ppm`) ; le jeu supprime le fichier une fois lu, il ne vaut que pour un run (un `1300 30 50` oublié sur la console coûtait 0,5 à 3,5 s de log à une frame sur 50) |
| `draw_filter` | `skip <hash>` ou `only <hash>` (hexadécimal, le champ `tev` d'une ligne `trace N:`) : le run cache les draws de triangles de ce hash TEV, ou tous les autres, pour voir de quoi une surface est faite ; `cull none` / `cull swap` coupent le culling des faces, ou échangent avant et arrière, pour tous les draws ; `scissor N` (2 à 64) fait dessiner une fenêtre de perf de 2 s sur deux seulement 1/N de la largeur de l'EFB (la ligne `gx_dk: perf` dit `[scissor: 1/N of the width]` ou `[scissor: off]`) : mêmes sommets, mêmes draws et mêmes changements de shader pour une fraction des pixels, donc un temps GPU qui baisse avec lui est limité par le remplissage et un qui reste l'est par les draws et les changements de shader ; `cost` fait parcourir aux fenêtres de perf trois sortes de frame (la ligne de perf la nomme et compte les binds de shader par frame) : comme dessinée, chaque draw de triangles réduit à un triangle (les draws, changements d'état et changements de shader restent, les sommets et les pixels partent), et chaque draw avec un fragment shader de couleur constante (ni TEV ni lecture de texture, les vertex shaders restent), pour trouver où va le temps GPU qui ne suit pas le nombre de pixels ; l'image est fausse exprès dans les deux dernières ; `ab noblend`, `ab nozwrite` ou `ab nocolor` font tourner une fenêtre de perf sur deux avec le mélange, les écritures de profondeur ou de couleur coupés pour chaque draw (l'image est fausse exprès ; le temps GPU qui baisse est ce que coûte cette part du raster) ; consommé par le run comme `trace_draws` |
| `auto_input` | un script de boutons (`pad_script.h`), port 1 sauf si une étape commence par `P2` à `P4` : `@<texte>` attend que le jeu ouvre un fichier du disque dont le chemin contient ce texte, `<frames> <BOUTON[+BOUTON]> [maintien [tous]]` attend ce nombre de frames présentées puis maintient les boutons pendant `maintien` frames (6 par défaut) ; avec `tous`, il les presse à la place pendant les min(6, tous / 2) premières frames de chaque période de `tous` frames (`240 A 1800 50` : A toutes les 50 frames pendant 30 s). Le mot `CPU` à la place d'un bouton (`900 CPU 60`) ne presse rien : tant qu'il est tenu pendant une course, les machines des joueurs passent au pilote ordinateur du jeu (`cpu_drive.c`), qui les mène à l'arrivée ; le log affiche alors `game: machines 0x3 handed to the computer driver at tick N`. Le mot `NXL` est le L de la Switch, la touche du pilote CPU (option de debug `cpu_pilot`), pour le port de l'étape. Le log affiche `game: auto_input step N at frame F`. `assets/auto_input.example` va de l'écran titre à SELECT MACHINE et laisse le reste au joueur (la vraie manette marche tout le temps) ; `assets/auto_input_race.example` va jusqu'à la course pour les runs de test scriptés (son étape `@init/race.gma` est le repère « course chargée ») ; `assets/auto_input_vs2.example` lance une course VS. BATTLE à deux joueurs, `assets/auto_input_vs_race.example` la mène à l'arrivée puis revient à SELECT MODE |

- Options de debug : la ligne « Debug options » du lanceur (A ouvre une vue, B revient) liste `trace_boot`,
  `capture_frames`, `gpu_profile`, `sync_decode`, `frame_uncached`, `no_draw_cache` (chaque draw décodé à neuf, un
  interrupteur A/B pour un défaut de rendu), `no_native_tex`, `no_mips`, `draw_cache_ab`, `state_stats`, `cpu_profile` (plus bas), `keep_logs` (plus bas), `uber_only`, `no_fmt_reuse`, `dl_copy_all`, `desc_rewrite`, `desc_inplace` (plus bas), `dl_check` (le détecteur de display lists changées avant leur décodage), `state_hash` et `deterministic` (le test de déterminisme et le mode déterministe, dans leur propre section) et `backlog_skip` (interrupteurs A/B pour les
  formats de texture et les mip maps, cache de draws décodés coupé une fenêtre de 2 s sur deux (la ligne `vi:` dit `[draw cache: on]` ou `[draw cache: off]`, et son temps de décodage et le profil de décodage sont ceux de cette fenêtre), compte des changements d'état entre draws, et déclencheur par retard optionnel du saut de frames auto), chacune `off`, `once` (« next run only », au prochain
  lancement seulement) ou `always`, puis le compteur de FPS, le son et l'échelle de l'EFB, qui sont des réglages simples.
  Ce sont les clés `debug_<nom>` du `config.ini`. Au Start le lanceur passe au jeu les options à `once` ou `always`
  (`fzgx_launch.debug`, `fzgx_dbg_set_run`) et enregistre le config avec les `once` remises à `off` ; un jeu qui ne démarre
  pas les rend. Le jeu interroge `fzgx_dbg_on(id)` (`src/compat/fzgx_debug.c`), vrai pour le choix du lanceur ou si le
  fichier SD du même nom existe, donc les fichiers ci-dessous marchent toujours (runs scriptés) ; le log nomme la source de
  chaque option active (`game: debug option X on (launcher)` ou `(SD file)`). `trace_draws` et `auto_input` portent une
  valeur (numéros de frames, un script) et restent des fichiers SD ; `trace_draws` est toujours consommé par le run.
- Fichiers ouverts : chaque fichier que le jeu ouvre est journalisé en `dvd: open <chemin sur le disque>` (2 000 au plus,
  puis une ligne qui le dit), quelles que soient les options de debug : un log dit quelle course, quel modèle ou quel son
  chaque écran charge, ce que les numéros de `DVDFastOpen(n)` du boot trace ne disaient pas.
- Images de disque : les `*.iso` et `*.gcm` à côté de `config.ini` sont scannés comme les dossiers ; quand les deux existent
  pour un jeu, la ligne Disc les parcourt et nomme chacun (`folder <nom>` ou `image <fichier>`), et le choix est gardé dans
  `config.ini`. `fzgx_disc.py pack <dossier> <image.iso>` reconstruit une image depuis un dossier écrit par `extract`
  (chaque fichier à l'offset que le FST du disque lui donne ; compacte par défaut, `--full-size` complète à 1 459 978 240
  octets), pour essayer le lecteur d'images avec le disque de l'utilisateur ; il refuse un dossier dont les fichiers ne
  correspondent pas à son FST. Les images RVZ, WIA et GCZ passent d'abord par `extract`. Run depuis une image sur Ryujinx (le dossier extrait du même disque, empaqueté par `pack`,
  1 459 978 240 octets, 4 605 fichiers, 40 vérifiés contre `disc.json`) : le jeu la monte, atteint la frame rendue 3 420
  (150 s) sans faute, et les captures sont celles du dossier. Le même run avait `debug_gpu_profile = once` dans `config.ini` :
  le log dit `debug option gpu_profile on (launcher)` et le config est ensuite revenu à `off`. La course Histoire de ce run
  charge `/stage/st26.gma.lz` (et `COLI_COURSE26.lz`, `bg_san.gma.lz`).
- Ligne Shaders (`shader_build.c`, demande du propriétaire du 2026-12-12 : un joueur qui rencontre de nouveaux shaders les compile sans PC et
  sans rien envoyer). Le jeu ajoute chaque clé qu'aucun pack ne contient à `shaders/<kind>_keys_new.txt` (section GX) ; au démarrage le launcher
  compte les clés de ces fichiers qui ne sont ni dans le pack du NRO, ni dans le pack de la SD (quand son tampon est celui du NRO), ni dans
  `<kind>_keys_failed.txt`, écrit `shaders: N tev and N xf keys waiting to be compiled`, et la ligne affiche `N new · A to compile` ou
  `up to date`. A les compile une à une : la source spécialisée depuis `romfs:/shaders/src/` (les six fichiers sur lesquels le tampon des packs
  est calculé) et la clé (`fzgx_spec_source`), `fzgx_uam_compile` vers `shaders/compile.tmp`, la réécriture des control words (`fzgx_dksh_fix` ;
  un module qui demande de la mémoire scratch est refusé), puis le pack de la SD réécrit par un `.tmp` et un renommage après chaque module :
  un arrêt ou une coupure de courant perd un shader au plus. Une clé qui ne compile pas va dans `<kind>_keys_failed.txt` et n'est pas
  réessayée. L'écran affiche `Compiling shader i of N`, une barre, le temps du dernier, et reste figé pendant chaque compilation (uam ne rend la
  main qu'à la fin) ; B maintenu arrête après celle en cours. uam est lié dans le NRO (2,4 Mo de code) et ne tourne que dans le launcher : sur la
  console une compilation a porté l'arène à 800 Mo pour la plus grosse clé TEV (l'essai ci-dessus), mémoire dont le jeu a besoin. Le compilateur
  est appelé par `DekoCompiler`, jamais par le `main` d'uam (son état `getopt` faisait revenir un premier appel sans sortie).
  `fzgx_spec_pack_load` refuse en entier un pack dont un module sort du fichier (coupé pendant sa copie). Vérifié : `tests/test_spec_build.py`
  (la source C d'une clé, la réécriture et le fichier pack égaux à ceux des outils Python sur des clés et des modules synthétiques ; à la main
  sur les 2 498 clés tev et 354 clés xf et sur leurs 2 852 modules bruts, tous égaux) ; sur Ryujinx, un NRO dont les packs n'avaient que la
  moitié des clés et cinq clés placées dans les fichiers de clés : la ligne a compté 3 tev et 2 xf, les cinq compilées en 18,7 s sans échec,
  leurs modules dans les packs de la SD sont octet pour octet les `.dksh` du PC, et le démarrage suivant a compté 0 et chargé `3 more
  specialised tev shaders` et `2 more specialised xf shaders` depuis la SD, la frame 374 atteinte comme d'habitude. Sur la console (runs du propriétaire avec le NRO `c4b65cc`, 2026-12-12) : le jeu a écrit deux clés tev, la ligne a compté `2 tev and 0 xf`, les deux compilées en 2,5 et 1,5 s et le démarrage suivant du jeu a chargé `2 more specialised tev shaders` depuis le pack de la SD ; une seconde visite en a compilé huit de plus en 29,6 s (1,4 à 5,6 s chacune, sans échec) dans le pack qui contenait les deux, et le jeu en a alors chargé 10. Le pack récupéré sur la console porte le tampon du NRO et ses dix modules sont octet pour octet ceux que l'`uam` du PC construit depuis le même fichier de clés.
- Écran : `ui.c` tient le côté deko3d : un buffer RGBA8 linéaire copié dans l'image du swapchain (1280×720, intervalle de swap 1). Aucun shader, donc le
  launcher n'a pas besoin de sortie uam. Les menus sont dessinés par le CPU avec rien de plus que libdeko3d (décision du propriétaire, 2026-12-12 : deko3d,
  aucune nouvelle dépendance ; Plutonium, qui demande SDL2 avec EGL, et Dear ImGui ont été écartés). `menu_model.c` tient les lignes, ce que chacune change
  (`menu_change`, `menu_change_debug`) et la description de l'écran, un `fzgx_view` ; `menu_view.c` la dessine (l'en-tête avec la ligne de build, la fiche
  du disque, la barre de la carte mémoire, les quatre joueurs, la liste avec une surbrillance qui glisse vers la ligne choisie et une liste de debug qui
  défile, le bandeau de message, les aides de boutons en pied, la fenêtre d'arrêt, l'écran de refus) avec `paint.c`, un petit peintre 2D (rectangles
  arrondis lissés, dégradés, halos calculés depuis la distance à la forme, cercles, triangles, texte UTF-8 tiré des bitmaps Lato de `font_data.c`, coupé
  par une ellipse pour tenir) ; `main.c` garde les entrées, la SD et le démarrage du jeu. Un NRO ne fait tourner qu'une version de disque, celle dont son code de jeu est issu (`built_id.h` : GFZE01 pour le NRO USA, GFZP01 pour le build EUR) : le modèle marque un disque d'une autre version dans la ligne Disc et dans la fiche du disque (« not for this NRO », « Needs the EUR NRO »), grise Start, le refuse avec un message qui nomme le NRO qu'il faut (`menu_can_start`, le même texte va au log sous `launch refused`), et démarre sur le premier disque qu'il peut lancer (`menu_first_compatible`) quand celui qui était enregistré ne l'est pas ; le contrôle compare les identifiants de jeu, écrit le 2026-12-22 après qu'un NRO USA a été lancé sur le disque EUR et a planté dans `OSLink` (le log disait `GFZP01 is not the version the code was built from`). Non exécuté sur la console. Le lanceur lit d'abord les disques de `sdmc:/switch/fzerogx/`, puis ceux du dossier d'où le NRO a été lancé (`fzgx_scan_disc_dirs`, le dossier tiré de `argv[0]` ; le même dossier, quelle que soit sa casse, est lu une seule fois) ; réglages, cartes, logs et shaders restent dans `sdmc:/switch/fzerogx/`, donc un NRO PAL dans `sdmc:/switch/fzerogx_pal/` les partage avec le NRO USA, et le log dit `discs: N found, looked in ... (started as ...)`. Écrit le 2026-12-22 et exécuté sur la console le soir même (les deux NRO de `6b02af7` : le PAL, lancé depuis `sdmc:/switch/fzerogx_pal/`, a trouvé les 3 disques de `sdmc:/switch/fzerogx/` et a tourné environ 20 s ; l'USA a listé les mêmes 3 disques une seule fois, a tourné environ 13 minutes et demie, lancé 4 s après la sortie du PAL ; les deux sont sortis proprement avec 0 bloc de heap prêté). Trois canevas de 1280×720 (le fond, les panneaux de l'écran en
  cours, l'image) sont alloués au premier dessin du menu et libérés avant le démarrage du jeu. Le fond et les panneaux, dont les ombres coûtent le plus,
  sont peints une fois par écran ; chaque image les copie, dessine le texte, la surbrillance et les surcouches, et `fzgx_ui_blit` la copie dans le buffer
  (la console libnx reste le périphérique de stdout ; les menus n'y impriment rien). Le log dit ce que cela coûte : `gui: backdrop painted in N ms`,
  `gui: panels of screen S painted in N ms`, et les six premières images et toute image de plus de 50 ms sous la forme `gui: frame F drawn in N ms,
  presented after N ms`. Mesures sur l'hôte : fond 27 ms, panneaux 11 ms, une image 3,5 ms (7 ms avec la fenêtre d'arrêt) ; sur Ryujinx, dont le CPU émulé
  ne donne qu'une borne haute : 350 ms, 211 ms, 28 à 35 ms et environ 80 ms avec la fenêtre d'arrêt. Les écrans sont les mêmes sur Ryujinx (capturés en
  pilotant le menu aux touches : sélection, une valeur qui change, la fenêtre d'arrêt) que dans `make ui-preview`, qui les dessine en fichiers PPM sur
  l'hôte avec le code que la console exécute. Non exécuté sur la console. Tests hôte : `test_paint` (le peintre et le texte, avec les sanitizers :
  chaque glyphe de chaque police dessiné, le rognage, l'ajustement) et `test_menu_view` (les cycles des lignes, l'animation, chaque écran dessiné dans des
  canevas de leur taille exacte, et qu'aucune chaîne, si longue soit-elle, ne sorte de son panneau ni n'atteigne son libellé). Les polices sont Lato (SIL
  OFL 1.1) rendues par `src/tools/gen_font.py` ; le fichier généré est versionné et le texte de la licence est `assets/fonts/LICENSE-Lato.txt`.
- `fzgx_game_run()` a une définition faible dans `game_stub.c` qui logge et renvoie -1 tant que
  le code du jeu n'est pas lié (étape 4) ; le launcher affiche alors l'erreur et reste au menu.
- Refuse le mode applet (album) avec un message : le mode application est nécessaire pour la mémoire.
- `nx_abort.c` remplace le `diagAbortWithResult` faible de libnx pour logger le résultat et la
  chaîne de frame records (offsets depuis `_start` : `__start__` vaut 0 en absolu dans une
  édition de liens PIE, donc les offsets calculés à partir de lui étaient des adresses
  d'exécution) avant le break.
- L'étape de link échoue si l'ELF contient `cntvct_el0`.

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

### API CARD (`src/platform/card/card_api.c`)

Les fonctions SDK qu'appelle le jeu (liste tirée de `src/rel`), avec les prototypes du
`dolphin/card.h` de la décomp, implémentées au-dessus de `gcmc` : montage/démontage, probe,
vérification (libère les blocs orphelins et réécrit la carte), formatage, blocs libres, numéro de
série, code résultat, open/close, création, lecture/écriture, lecture/écriture du statut (offsets
de bannière, d'icônes et de données calculés depuis les formats), suppression par nom ou par
numéro, renommage.

- `fzgx_card_configure(chan, chemin, jeu, éditeur, encodage)` branche une image dans le slot A ou
  B (`card_port.h`) ; les fichiers du jeu sont ceux des codes jeu et éditeur du disque. Le fichier
  d'un autre jeu n'est visible par `CARDGetStatus` que s'il est public, et n'est jamais ouvert ni
  supprimé.
- `fzgx_card_force_wide(on)` : avec `on` (le lanceur l'active quand l'aspect est 4:3 étiré), une lecture de `f_zero.dat` rend la sauvegarde avec l'option Wide Screen du jeu activée
  (`lbl_1_bss_718E0.unk_3`, offset 0x2063 du fichier : 0 normal, 1 wide, trouvé le 2026-12-09 en comparant deux cartes de la console enregistrées option activée puis coupée) et le
  CRC-16 du fichier (2 octets à l'offset 0, polynôme 0x8408, valeur initiale et xor final 0xFFFF, sur le reste du fichier) recalculé, si bien que le contrôle du jeu passe. L'image
  de carte n'est pas modifiée, un fichier dont la somme est déjà fausse ou trop court est rendu tel quel, et choisir normal dans le menu d'options ne vaut que pour la session. Le CRC
  a été vérifié sur les deux vraies sauvegardes ; sur Ryujinx avec la vraie carte de la console (`04b2d1e-dirty`, option coupée dans le fichier) le champ `wide mode` du log
  vaut 0 jusqu'à la lecture de la sauvegarde puis 1, tous les appels CARD à 0. Sur la console (log de `aa99710`, 4:3 étiré) le log porte la ligne de forçage et `wide mode` vaut 1 dès la première ligne `state:` après la lecture de la carte. Les données après l'offset 0x2260 sont chiffrées et ne sont pas touchées.
- Chaque changement est réécrit tout de suite dans le fichier (`gcmc_save`).
- `CARDProbeEx` sur une carte non montée lit l'image une fois et garde sa taille (le jeu sonde à
  chaque image) ; une sauvegarde par cette couche l'oublie, une nouvelle configuration aussi.
- Les appels asynchrones font le travail tout de suite, puis lisent `BUSY` jusqu'à ce que
  `fzgx_card_pump()` (une fois par frame, et depuis `CARDGetResultCode`) les termine et appelle
  leur callback, jamais dans l'appel qui les a lancés. Un appel fait pendant qu'un autre est en
  attente renvoie `BUSY`. Un fil du jeu qui tourne sur `BUSY` tient le seul CPU, donc aucun retrace ne finirait l'appel en attente : après 4 096 réponses `BUSY` d'affilée (`BUSY_SPIN_LIMIT`), l'appel qui répond livre la fin, comme l'interruption du SDK ; un appelant qui interroge entre deux retraces n'y arrive jamais (trouvé pour le callback PAL `fn_1_ABFD0`, qui tourne sur `CARDGetSerialNo` ; les boucles USA de `CARDMount`, `CARDCheck` et `CARDFreeBlocks` avaient le même blocage).
- Un fichier qui n'est pas une image de carte se monte en `BROKEN` et reste intact jusqu'à ce que
  le jeu le formate (251 blocs). Une image dans l'autre encodage se monte en `ENCODING`.
- Contrôles d'arguments comme le SDK : noms de 32 octets au plus (`NAMETOOLONG`), tailles en
  secteurs entiers, lectures alignées sur 512 octets et écritures sur 8 Kio (`FATAL_ERROR`),
  au-delà de la fin `LIMIT`.
- Les dates du directory sont en secondes UTC depuis 2000 (`fzgx_card_set_clock` remplace l'horloge).
- Les appels CARD du jeu passent par le `dolphin/card.h` de la décomp (demande M-003, corrigée
  dans `7cd31b32e`), avec les prototypes que cette couche implémente.

## Outil disque (`src/tools/fzgx_disc.py`)

- `info` / `extract` lisent ISO et GCM directement, et CISO aussi (sa carte de blocs dépliée en ISO
  dans `--work` : DolphinTool refuse de convertir un CISO, dont il ne connaît pas la taille de
  disque). RVZ, WIA et GCZ passent par
  `DolphinTool convert` (programme externe, trouvé dans le `PATH` ou via `FZGX_DOLPHINTOOL` ;
  jamais lié ni copié).
- L'image n'est pas fiable : magic `0xC2339F3D`, chaque offset et taille contre la taille de
  l'image, imbrication du FST et noms de fichiers (`..`, séparateurs, noms vides refusés) sont
  vérifiés avant usage.
- `extract` écrit `sys/{boot.bin,bi2.bin,apploader.img,main.dol,fst.bin}`, `files/**` et
  `disc.json` (ID du jeu, région, SHA-1 de chaque fichier).
- `convert-le` lance les convertisseurs enregistrés dans l'outil (un par format d'asset, ajoutés à
  mesure que la couche plateforme rencontre chaque format) vers `le/`, avec `le/manifest.json`.
  Aucun n'est enregistré.
- Ordre des octets des données du disque (décision du propriétaire, 2026-12-01) : les analyseurs
  propres au jeu lisent les structures big-endian du disque avec `include/fzgx_endian.h` de la
  décomp (`FZGX_BE*_LOAD`, accès directs sous MWCC). Chaque analyseur que le jeu atteint fait
  l'objet d'une entrée de `DECOMP_REQUESTS`. Le port ne convertit aucun fichier d'asset.
  `convert-le` reste disponible pour un format qu'un profil montrerait coûteux à lire en
  big-endian. Les données de texture restent big-endian dans tous les cas, puisque le décodeur GX
  les lit telles qu'elles sont stockées.

## Jeu en ligne : le test de déterminisme (étape 0)

Le jeu en ligne est prévu en lockstep d'entrées entre deux consoles qui exécutent le même NRO : les deux démarrent le jeu
ensemble et échangent les pads de chaque tick, ce qui ne marche que si les mêmes entrées donnent le même jeu des deux
côtés. Cette étape mesure d'abord cette propriété, sur une seule console, avec deux runs du
même script de boutons.

- Ce qui est enregistré (option de debug `state_hash`, `src/launcher/state_hash.c`, branchée dans le hook de retrace de
  `game_run.c`) : tous les 60 ticks du thread principal du jeu (le nombre dans le fichier SD `state_hash` fixe un autre
  intervalle), un hash par page de 4 Kio de l'arène de 32 Mio du jeu (entière : le jeu crée ses tas entre `OSGetArenaLo` et
  `OSGetArenaHi`, donc ce milieu est là où vivent ses objets ; une première version l'excluait et hashait 5,2 Mio qui ne
  changent jamais) et des variables du programme (de `__data_start` à `__end__` : celles du jeu et celles du port),
  ajoutés à `sdmc:/switch/fzerogx/state_hash.bin`, 600 échantillons au plus. L'enregistrement du run précédent est gardé
  sous `state_hash.prev.bin`, donc deux runs de suite laissent la paire à comparer. Le log reçoit une ligne par échantillon
  (`state hash: sample N at tick T (retrace R, frame F, mode M submode S): 0x..., X ms`). Un tick est une attente de
  retrace du thread principal, ce par quoi le jeu compte ses frames ; le compte de retraces est celui de l'horloge murale.
  Un second nombre dans le fichier SD (`60 600`) écrit aussi toute la mémoire de ce tick dans `state_dump.bin` (59 Mio, le
  dump précédent gardé sous `state_dump.prev.bin`), avec les adresses du run.
- Adresses : le tas du processus (qui contient l'arène) et l'image du programme sont placés au hasard à chaque lancement,
  donc un pointeur stocké ferait différer sa page à chaque run. Le hash lit des mots de 64 bits alignés et remplace un mot
  qui tombe dans l'arène ou dans l'image par son offset, et un mot qui tombe ailleurs dans le tas du processus par une
  constante (cette disposition n'est pas la même à chaque run). Un pointeur stocké non aligné, ou vers la pile d'un thread,
  n'est pas reconnu et apparaît comme une différence.
- Lecture : `python3 src/tools/state_diff.py state_hash.prev.bin state_hash.bin --elf <l'ELF du build> --game-lib
  <BUILD_DIR>/game/libfzgx_game.a` affiche, par tick commun, combien de pages diffèrent dans l'arène, dans les variables du
  jeu et dans celles du port (une page est au jeu quand tous ses symboles sont définis dans l'archive du jeu, mixte quand
  seuls certains le sont), puis le
  premier tick où la mémoire du jeu diffère et les pages de ce tick avec leurs symboles. Code de sortie 0 quand la mémoire
  du jeu est la même dans tous les échantillons communs. `state_diff.py --dumps state_dump.prev.bin state_dump.bin` compare
  deux dumps mot par mot et classe chaque mot différent : donnée, pointeur vers un autre endroit, pointeur d'un seul côté,
  pointeur stocké à une adresse qui vaut 4 modulo 8 ; il liste les symboles qui les portent et les écarts les plus
  fréquents entre les deux valeurs (un écart très répété est un bloc de pointeurs que les plages ne connaissent pas).
  `--who-points arena+0x...` liste les mots de chaque dump qui pointent vers un endroit (ce qui y mène).
- Ce qu'on sait déjà différer sans correctif (lu dans le decomp `8f532c4e3`, non mesuré) : le jeu tire des choix
  aléatoires de `OSGetTick` (`rel/title/_prolog.c:295`, `rel/main_rel/replay.c:1108`, `rel/pilotpoint/pilotpoint.c:3735`,
  `dol/av/game_main.c:277`), qui est ici l'horloge réelle ; les fins de lecture disque et carte sont livrées au retrace qui
  suit la fin du thread hôte, quel qu'il soit ; `VIGetRetraceCount` suit l'horloge murale. La mesure dit lesquels
  atteignent l'état de la course, et quoi d'autre.
- Tests : `tests/test_state_hash.c` (deux faux runs dont toutes les adresses diffèrent donnent le même hash ; un pointeur
  déplacé, un bit changé et un pointeur devenu donnée non ; la disposition de l'enregistrement et du dump, les fichiers
  précédents gardés, la limite d'échantillons) et `tests/test_state_diff.py`.
- Premier résultat, Ryujinx seulement (2026-12-19, NRO `13506a0-dirty` lié à 03:45Z, decomp `8f532c4e3`,
  `assets/auto_input_race.example`, le PC chargé par d'autres compilations ; **non exécuté sur la console**) : deux runs
  dumpés au tick 600 (boot, mode 10) ne sont pas dans le même état. Dans l'arène 1 981 920 mots diffèrent sur 4 068 pages,
  pour la plupart un fichier qu'un run avait chargé et l'autre pas encore (à partir de `arena+0x2e00` : des données d'un
  côté, des zéros de l'autre) ; dans les variables du jeu l'état aléatoire de `effect.c` (`lbl_801A63C0`, `0x70a998bf`
  contre `0xc513d06b`) et un compteur de `lbl_1_data_2A7E0` décalé de un (`0xdc` / `0xdd`) ; dans celles du port, `g_aram`
  (520 064 mots : des données de son chargées plus loin dans un run). Le jeu tel qu'il tourne aujourd'hui n'est donc pas
  déterministe à partir de ses entrées, pour les raisons listées plus haut : les fins de lecture disque et l'horloge sont
  les deux premières à corriger (étape 1 : une horloge virtuelle et des fins livrées à des ticks fixes), et la mesure est à
  refaire après. Les plages de pointeurs ne peuvent pas être jugées avant : des mots `pointer moved` et `pointer or data`
  (356 et 27 670 dans l'arène) sont attendus entre deux états différents. Un échantillon coûte 300 à 600 ms sur Ryujinx
  sous cette charge (59 Mio hashés) ; le chiffre de la console n'est pas mesuré.
- État : testé sur l'hôte, enregistreur et dump vus fonctionner sur Ryujinx. **Non exécuté sur la console.**

### Le mode déterministe (étape 1)

Option de debug `deterministic` (`game_run.c` bascule chaque couche ; éteinte par défaut, le mode normal est inchangé).
Avec elle plus rien de ce que le jeu peut voir ne suit le rythme de l'hôte :

- Horloge (`fzgx_platform.c`) : `fzgx_platform_get_time_base`, d'où viennent `OSGetTime`, `OSGetTick` et les lectures de
  la time base du decomp, est virtuelle : elle part de 0 (2026-01-01 00:00:00 pour `OSGetTime`), avance d'une période
  vidéo à chaque retrace et de 10 microsecondes à chaque lecture, donc le code qui boucle sur l'horloge (les attentes de
  100 ms de `sound.c`, celle de 1 s d'`avsystem.c`) la voit toujours avancer. Le cadencement et les statistiques de la
  port lisent `fzgx_platform_real_time_base`.
- Retrace (`os_thread.c`, `vi.c`) : trois threads du jeu attendent le retrace ; celui que l'hôte réveillait en premier
  décidait de ce qui tournait entre deux retraces. `fzgx_os_retrace_wait` fait du retrace un seul événement : une fois
  que tous les threads du jeu attendent (ou sont suspendus), l'un d'eux fait l'attente hôte, puis tous sont prêts d'un
  coup et tournent par priorité. `VIGetRetraceCount` compte ces événements (il suivait l'horloge murale), les callbacks
  de retrace et le hook de la port tournent sur le thread principal seulement, et un thread qui lit le compte 1 000 fois
  sans attendre reçoit un retrace (le jeu attend aussi en bouclant dessus). Un thread garde le CPU pendant une attente
  disque ou rendu (`fzgx_os_block_begin/end` ne font rien).
- Disque (`dvd.c`) : une lecture est faite avant le retour de son appel ; seul son callback attend le pump suivant.
- GX (`gx_misc.c`) : les handlers de token et de draw-done tournent sur le thread du jeu à l'appel qui les envoie, pas sur
  le thread de décodage quand il les atteint. Le décodeur tourne toujours sur son thread.
- Audio (`ax_out.c`) : le thread du jeu rend les frames AX à chaque retrace, 200 par seconde quelle que soit la cadence
  vidéo (3, 3, 4 à 60 Hz), avec ou sans sortie ; le thread de sortie les joue depuis un anneau de 64 frames (du silence
  quand il est vide). `fzgx_os_irq_enter` laisse un thread exécuter le callback malgré ses propres interruptions coupées.
- Manettes (`pad.c`) : `PADRead` rend l'échantillon du poll du retrace ; le script de boutons avance une fois par retrace.
- Carte mémoire (`card_api.c`) : une carte de session, l'image lue au montage ; aucun appel n'écrit le fichier. Son
  horloge est la virtuelle.
- Tests : `test_os_thread` (trois threads sortent du retrace dans le même ordre quelle que soit la durée de l'attente
  hôte de chacun), `test_vi`, `test_dvd`, `test_ax`, `test_pad`, `test_card_api`, `test_compat` (l'horloge virtuelle).
- Résultat, Ryujinx seulement (2026-12-19, NRO `2afd71d-dirty` lié à 12:53Z avec le decomp `e86c72736`,
  `assets/auto_input_race.example` ; **non exécuté sur la console**) : deux runs donnent le même jeu du boot jusque dans
  la course. Dans les 99 échantillons communs (ticks 60 à 5 940, la course à partir du tick 1 500 environ) aucune page de
  l'arène ne diffère et aucune page de variables du jeu seul ; la ou les deux pages mixtes qui diffèrent portent des mots
  de la port. Le dump du tick 6 000 : 0 mot différent dans l'arène, 19 469 dans les variables du programme, aucun au jeu
  (l'état de `malloc`, le `g` du rendu, des compteurs et des chronos). Les deux runs n'ont pas gardé le même rythme (tick
  3 300 après 175 s dans l'un, 127 s dans l'autre). Au tick 600 la même comparaison donnait 0 et 844 mots.
- Deux joueurs en VS. BATTLE (2026-12-19, Ryujinx seulement, NRO `cb0c8b3-dirty` lié à 15:16Z, decomp `a731bc4e0` ;
  **non exécuté sur la console**) : un script qui va à VS. BATTLE et appuie tour à tour sur les ports 1 et 2 (étapes `P2`)
  atteint vers le tick 2 400 une course en écran partagé avec les deux machines (capturée au tick 3 000). Trois runs : A et
  B avec le même script (A avec captures d'images, B sans) ont la même mémoire du jeu dans les 74 échantillons communs et
  la même chaîne de checksum léger à chaque ligne de log jusqu'au tick 4 500 ; C, dont le seul changement est un appui
  sur B au lieu de A par le joueur 2 au tick 3 550, a la même mémoire jusqu'à l'échantillon du tick 3 540 et diffère à
  partir du tick 3 600 (12 pages de l'arène, 19 pages de variables du jeu), et sa chaîne diffère à partir de la ligne du
  tick 3 600.
- Le checksum léger (`src/launcher/net_sum.c`, calculé à chaque tick du mode déterministe) : hashés en entier à chaque
  tick, les blocs des machines (un enregistrement de 0x620 octets par machine, que `car.c` donne par `fn_1_8C994` et
  `fn_1_86624` ; aucun hors course), l'état aléatoire du jeu et son mode ; et une tranche de 64 Kio de la mémoire du jeu
  par tick (l'arène, puis les data et le bss du jeu : le script de lien de `game_archive.py` réunit toutes les variables
  du jeu entre `fzgx_gamedata_start/_end` et `fzgx_gamebss_start/_end`, la partie bss ouvrant le `.bss` de libnx pour que
  le chargeur la remette toujours à zéro), donc tout est hashé tous les 652 ticks (10,9 s). La somme de chaque tick est
  écrite dans `net_sum.bin` (4 octets par tick, le run précédent gardé sous `net_sum.prev.bin`) et repliée dans une
  chaîne que le log affiche tous les 300 ticks avec le coût ; `state_diff.py --sums` donne le premier tick où deux runs
  diffèrent. Le fichier est écrit tous les 300 ticks, donc un run tué perd son dernier bloc : finir un run quelques
  centaines de ticks après les ticks à comparer.
- Sa mesure (2026-12-19, Ryujinx seulement, NRO `4a8f167-dirty` lié à 15:41Z, decomp `a731bc4e0` ; **non exécuté sur la
  console**) : deux runs de `assets/auto_input_vs2.example` ont la même somme aux 3 256 ticks communs, et la même mémoire
  au tick 3 560 (0 mot différent dans l'arène, aucun des 1 932 mots différents de l'image n'est au jeu). Un troisième run
  dont le seul changement est un appui du joueur 2 au tick 3 550 a une somme différente dès le tick 3 551. Le coût est de
  0,41 à 0,57 ms par tick en moyenne sur Ryujinx et jusqu'à 6,5 ms (PC chargé par d'autres compilations) ; le chiffre
  console n'est pas mesuré. Une première version (tranches de 256 Kio, sans les blocs des machines) coûtait 2,1 à 3,3 ms
  et ne voyait une différence qu'en une période : l'état aléatoire d'`effect.c` ne bouge pas pendant une course VS.
- Console contre Ryujinx (2026-12-19, NRO `45d60f2`, decomp `a731bc4e0`, la carte mémoire de la console copiée vers
  Ryujinx, les mêmes réglages du launcher, le script VS des deux côtés) : le checksum coûte 100 à 160 us par tick sur la
  console (295 us au pire), un échantillon de hash de pages 108 ms. Les sommes différaient dès le tick 22, mais c'était
  la faute du checksum, pas du jeu : chaque machine prenait pour des pointeurs les mots qui tombent dans ses propres
  plages d'adresses, et celles de Ryujinx sont basses (`0x8500000..`, `0x2_00000000..`), donc il neutralisait des données
  ordinaires (`0x0a000000`, un 10 big-endian) que la console hashait telles quelles : les octets des tranches 22 à 27
  étaient égaux des deux côtés. Le jeu range aussi certains pointeurs de 8 octets à 4 octets d'une frontière de 8 (148 mots
  au tick 3 560), qu'un test des mots alignés ne voit jamais. Corrigé : le hash lit une fenêtre de 64 bits à chaque pas de
  4 octets, une plage a une étiquette de sorte (arène 1, image 2, tas 3), et chaque machine teste ses propres plages puis
  celles du pair (`net_sum_peer.txt` sur la SD, copie de la ligne de log `net sum: ranges` de l'autre machine, jusqu'à ce
  que la poignée de main en ligne les transporte). Recalculée hors ligne sur les deux vidages du tick 3 560 avec cette
  règle, l'arène ne diffère que d'une tranche, celle des objets lumière de `DECOMP_REQUESTS` M-161 (mots de `GXLightObj`
  non initialisés). Le bss du jeu diffère dans le bss des modules REL pas encore liés (restes du menu sur la console, zéros
  sur Ryujinx : l'enregistrement le remet maintenant à zéro, `os_module.c`) et dans quelques variables de rendu et d'audio
  (`gxData`, `FifoObj`, `fzgx_ord_tbl_pool`, `axrna_obj`, quelques `lbl_8019...`, tenues par `dol/av`). Elles ne suivent
  pas les images dessinées : deux runs Ryujinx du même NRO, l'un sans saut d'images et l'autre qui laissait 1 382 images
  sur 3 674 non dessinées, ont la même somme à chaque tick. Les objets texture et `gxData` tiennent des adresses GX qui
  diffèrent d'une constante (`0x6D000`, `0x93000`, le mot d'image tenant l'adresse décalée de 5 bits) : le port associait
  les données statiques à la première utilisation, en prenant le bloc de 1 Mio autour du pointeur, rogné selon l'endroit
  où le noyau avait chargé le programme, donc la base GX de chaque région suivante dépendait de l'adresse de chargement.
  L'image du programme est maintenant associée en entier juste après l'arène au démarrage (`game_run.c`, test modèle dans
  `test_gx_api.c`) ; non exécuté sur aucune des deux machines. Encore ouvert : l'objet FIFO GX du jeu `lbl_8019E18C` est à
  zéro sur la console et tient une FIFO dans l'arène sur Ryujinx, alors que `game_main.c:196` la demande toujours, et
  `FifoObj`, `lbl_801A6CD8` et `axrna_obj` diffèrent d'un seul côté ; cause inconnue. Les plages de Ryujinx sont les mêmes à
  chaque lancement ; celles de la console changent. Encore ouvert pour deux consoles : un mot dans l'arène d'une console
  et seulement dans le tas de l'autre reçoit une étiquette différente de chacune (ses propres plages sont testées
  d'abord), et deux plages de tas de 3 Go rendent ce cas probable. **Le nouveau hash n'a encore tourné sur aucune des
  deux machines.**
- Deuxième run console contre Ryujinx (2026-12-19, NRO `58c621d`, decomp `4e6283bd7` avec M-161, le nouveau hash, chaque
  machine ayant les plages de l'autre, la carte et les réglages de la console des deux côtés) : 46 des 3 300 sommes par
  tick diffèrent (1 033 au premier run), l'arène est égale au tick 3 560 (0 mot), et le checksum coûte 125 à 150 us par
  tick en course sur la console (327 au pire). Les ticks qui diffèrent à chaque période sont les tranches du bss du jeu
  qui tiennent : les trous d'alignement de 16 octets entre les bss des modules REL (restes du menu sur la console, remis à
  zéro module par module mais pas entre les modules : toute la plage de `fzgx_gamebss_start` au `.bss` de libnx est
  maintenant remise à zéro avant l'enregistrement des modules, `game_run.c`) ; la table des handles d'archive
  `lbl_1_bss_8B56C`, où un pas LP64 incohérent laisse la moitié haute d'un pointeur sous un handle (`DECOMP_REQUESTS`
  M-162) ; et les objets FIFO GX, `fzgx_ord_tbl_pool` et `axrna_obj` (encore ouvert). La tranche 309 de l'arène ne diffère
  qu'aux ticks 961, 1 613 et 2 265, dans les menus, et redevient égale avant la course.
- Troisième run console contre Ryujinx (2026-12-21, NRO `96c52d0`, decomp `a945a2e00` avec M-162, les trous remis à zéro
  entre les bss des modules REL, le même script et la même préparation qu'au deuxième run) : 34 des 3 300 sommes par
  tick diffèrent, et l'arène est égale au tick 3 560. Les tranches 616/617 (les trous REL) et 634 (la table des handles
  d'archive, M-162) ne diffèrent plus : les deux corrections tiennent sur la console. Diffèrent encore : les tranches
  632/633, 640/641 et 648/649 (les objets FIFO GX, `fzgx_ord_tbl_pool`, `axrna_obj` et `FifoObj`, 5 ticks chacune), la
  tranche 309 aux trois mêmes ticks de menu, et un tick chacune dans les tranches 71, 646 et 651. Les tranches de l'image
  du dump qui diffèrent sont l'état du rendu propre au port (`g` de `gx_dk.c`, le pool de la table d'ordre, la pile
  d'exception) et quelques variables GX de `dol`. La console a fauté pendant l'écriture du dump du tick 3 560, à ce run
  et, d'après les mêmes fichiers tronqués, au deuxième : le rapport de crash d'Atmosphère montre le fil du jeu dans le
  `fwrite` de `fzgx_sh_dump` (`state_hash.c:188`, appelé depuis `det_wait`) et un autre fil dont l'exception a fait fauter
  l'entrée d'exception de libnx elle-même pendant qu'elle rangeait `__nx_exceptiondump`, si bien que l'endroit de la
  première faute est perdu. Ryujinx écrit le même dump en 145 ms ; la durée de l'écriture sur la console n'est pas
  connue, et si elle dépasse les 5 s de silence du log du chien de garde, `nx_watchdog.c` met le fil du jeu en pause au
  milieu. Détecteur : le log donne l'identifiant noyau de chacun des fils du port (game, render, copier, keys, decode,
  audio out, watchdog, cpuprof) au départ et avant le dump, et date l'écriture du dump (`game_run.c`). (Lister tous les
  fils du processus avec `svcGetThreadList` arrêtait Ryujinx 1.1.1375 : le SVC 0x66 n'y est pas implémenté.) Son run
  console (NRO `f636edb`, 2026-12-21) a fauté de nouveau pendant l'écriture, et le rapport de crash nomme le fil fautif :
  `0x4c7`, le fil de sortie audio, pas le chien de garde. Son entrée d'exception a fauté sur un simple `str` vers
  `__nx_exceptiondump`, une variable du bss de l'image. Le dump passait à `fwrite` les 27 Mio de variables de l'image
  telles quelles ; newlib transmet le tampon d'une grosse écriture, le `fsdev_write` de libnx l'envoie au service FS
  comme tampon d'IPC, et le noyau retire au processus les pages entières d'un tel tampon pendant l'appel. Le fil audio a
  alors fauté à sa lecture suivante de `g_stop`, et l'entrée d'exception sur `__nx_exceptiondump`, dans les mêmes
  pages ; Ryujinx laisse les pages en place et n'a jamais fauté. Correction : le dump sort par un tampon de copie de
  256 Kio aligné sur la page, alloué avec l'enregistrement (`state_hash.c`) ; `test_state_hash.c` écrit un dump dans un
  flux sans tampon qui note chaque tampon reçu et échoue quand l'un d'eux est dans une région (il échouait sur l'ancien
  code). Confirmé sur la console (NRO `825232b`, 2026-12-21) : le dump entier (61 948 200 octets) écrit en 3 156 ms,
  le jeu a continué jusqu'au tick 3 900 et au-delà, et le log finit par `Shutdown complete`.
- Quatrième run console contre Ryujinx (2026-12-21, NRO `825232b` des deux côtés, même script et même préparation) :
  111 des 3 556 sommes par tick diffèrent et 23 tranches de l'arène diffèrent au tick 3 560, toutes dans les marques de
  pointeur seulement (les mots de données sont égaux). Ce lancement a placé la plage de tas de la console à
  `0x1c4082000..0x289000000`, qui couvre l'arène de Ryujinx (`0x20001be40..0x20201be40`). Un mot ordinaire identique sur
  les deux machines, `0x20060c000` par exemple (deux `u32` lus comme une fenêtre de 64 bits), est alors le tas propre de
  la console sur la console (étiquette 3) et l'arène propre de Ryujinx sur Ryujinx (étiquette 1 avec son décalage) : la
  règle « ses propres plages d'abord » donne deux étiquettes à une même valeur dès qu'une plage d'une machine chevauche
  une plage d'un autre type sur l'autre machine. Au troisième run, le tas de la console était à `0x776082000..`, à
  l'écart des plages de Ryujinx. Ce sont de fausses différences de la règle de hash, pas du jeu. Corrigé : une fenêtre
  va maintenant à la plage de la plus petite étiquette qui la contient (arène, puis image, puis tas), les siennes d'abord
  dans une même étiquette (`fzgx_sh_hash`, `state_hash.c`), si bien que les deux machines classent une valeur de la même
  façon ; `test_overlap` dans `test_state_hash.c` hache les mots de ce run avec les plages des deux machines et échouait
  avec l'ancienne règle. Recalculée hors ligne sur les deux dumps de ce run avec la nouvelle règle, l'arène diffère dans
  0 tranche (23 avec l'ancienne). Pas encore exécuté sur aucune des deux machines. Des plages d'une même étiquette qui se
  chevauchent (les deux arènes de 32 Mio, les deux images) seraient encore classées selon l'ordre.
- Cinquième run console contre Ryujinx (2026-12-21, NRO `e087ceb` des deux côtés, decomp `3443539d8`, la nouvelle règle,
  même script et même préparation) : 34 des 3 556 sommes par tick diffèrent, dans les mêmes tranches qu'au troisième
  run (632/633, 640/641, 648/649, 309 aux trois ticks de menu, un tick chacune dans 71, 646 et 651), et l'arène est
  égale au tick 3 560. La console a écrit le dump entier en 4 828 ms et s'est arrêtée proprement. Ce lancement a placé
  le tas de la console à `0x3e5483000..`, à l'écart des plages de Ryujinx : le run montre que la nouvelle règle ne
  change rien là où les plages ne se chevauchent pas ; le cas du chevauchement n'est vérifié que hors ligne, sur les
  dumps du quatrième run.
- Détecteur de la FIFO GX (les tranches 632/633 et 648/649 qui diffèrent encore, cause inconnue) : en mode déterministe,
  chaque tick compare au tick précédent les octets des objets FIFO du jeu (`lbl_8019E18C`, `FifoObj`), de
  `lbl_801A6CD8`, `lbl_801A6CD4`, `lbl_801A6CE0`, `lbl_801A6CE4` et `lbl_801A6D30` d'`avsystem.c` et de la table qu'il
  désigne quand elle est dans l'arène (les FIFO et la table d'images d'`avsystem.c:551-568`), et note un changement
  sous la forme `fifo watch: change tick N nom: mots` (150 lignes au plus), puis l'état de tous tous les 300 ticks
  (`game_run.c`). Un pointeur s'écrit en décalage dans l'arène ou l'image (`a+...`, `i+...`) ou `heap`, si bien que les
  logs de la console et de Ryujinx se comparent ligne à ligne. Sur Ryujinx (NRO avec les sources d'`e087ceb`) : au
  tick 1, `lbl_8019E18C` et `FifoObj` contiennent des FIFO de l'arène, et leurs pointeurs de lecture et d'écriture
  bougent à chaque tick.
- Sixième run console contre Ryujinx (2026-12-21, NRO `669e8bd` des deux côtés, decomp `3443539d8`, Ryujinx 1.4.0 à la
  demande du propriétaire, même script et même préparation) : 29 des 3 556 sommes par tick diffèrent (tranches
  632/633, 640/641, 648, 309, et un tick chacune dans 71, 646 et 651), et les logs du détecteur FIFO se séparent au
  tick 2. Sur la console, la base, la fin et les pointeurs de lecture et d'écriture de `FifoObj` passent à 0 et le
  pointeur d'écriture de `lbl_8019E18C` à 0, avec un compte de `0xe66461c0` ; ensuite ils valent 0 ou le premier octet
  de l'arène. Sur Ryujinx, chaque pointeur de FIFO avance d'exactement `0x1be40` à chaque sauvegarde (`a+1e9b000`,
  `a+1eb6e40`, `a+1ed2c80`). Cause, lue dans la décomp à `3443539d8` : `GXSetCPUFifo` (`GXFifo.c:109-111` et
  `:122-124`) range la base, la fin et le pointeur d'écriture d'une FIFO dans les registres PI avec le masque du retail,
  `(uptr)p & 0x3FFFFFFF`, alors que `__GXSaveCPUFifoAux` et `GXGetFifoPtrs` (`:175-177`, `:182`, `:210`, `:216`) les
  relisent par `FZGX_GX_CPU_POINTER`, la table d'adresses GX du port. Sur l'hôte le masque garde les 30 bits bas d'un
  pointeur 64 bits, ce qui n'est pas une adresse GX : l'arène de Ryujinx à `0x20001be40` laisse `0x1be40`, une adresse
  GX dans l'arène, donc un pointeur revient `0x1be40` plus loin à chaque aller-retour ; l'arène de la console à
  `0x117c9ee40` laisse `0x17c9ee40`, hors de la table GX, donc il revient NULL. Les deux machines tiennent des
  pointeurs de FIFO faux, et différemment. La correction revient à la décomp : ranger `FZGX_GX_ADDRESS(p)` (la table de
  la plateforme que le côté lecture reflète) avec les mêmes bits d'alignement. Demandé dans `DECOMP_REQUESTS` M-165
  (2026-12-21).
- Détecteur de la réserve de la table d'ordre (tranche 641 de la somme réseau, `fzgx_ord_tbl_pool`, statique dans
  `ord_tbl.c`, cause inconnue) : dans les deux dumps du tick 3 560 du sixième run, les seuls mots de la réserve qui
  diffèrent (9 sur 24 576) sont des adresses arrondies à 64 Kio, 16 bits bas à 0 ou 1, dans l'image ou l'arène
  (`i+da8000` sur la console pour `i+da0000` sur Ryujinx, `i+148001` pour `i+140001`, `a+10511c1` pour `a+10441c1`) :
  l'arrondi se fait sur l'adresse absolue, donc la valeur tombe à un autre décalage de la plage de chaque machine (l'image
  de la console commençait à `0x...48000` à ce lancement, celle de Ryujinx à `0x8500000`). Le détecteur (`game_run.c`,
  avec `src/launcher/ord_pool.c`, qui lit l'`OrdTblWork` de la décomp dans un fichier à part parce que le `types.h` de
  la décomp et libnx déclarent `u64` différemment) parcourt toute la réserve à chaque tick déterministe (le jeu
  rembobine l'allocateur à chaque image, donc à la retrace les nœuds d'avant sont encore là), note chaque nouvelle
  valeur de ce genre une fois avec son décalage dans la réserve, les deux mots d'avant et celui d'après (48 valeurs au
  plus), et le compte tous les 300 ticks. Sur Ryujinx (NRO de ce changement) : 16 valeurs dans les menus (ticks 381 à
  654) et 5 en course (ticks 2 793 à 3 367), 6 à 10 mots de ce genre dans la réserve à la fois ; les mots d'avant se
  lisent comme des paires de flottants et celui d'après comme `0xffffffff`, pas comme des nœuds `{next, drawFunc}`. Le
  parcours coûte environ 300 us par tick sur Ryujinx. Septième run console contre Ryujinx (2026-12-21, NRO `d1fbad4` des
  deux côtés, Ryujinx 1.4.0, même script et même préparation) : 24 des 3 556 sommes par tick diffèrent (632/633,
  640/641, 309, et un tick chacune dans 71, 646 et 651 ; la console a continué jusqu'au tick 39 000 et s'est arrêtée
  proprement, son checksum à 149 us par tick). Les 16 valeurs notées par la console apparaissent sur Ryujinx au même
  tick et au même décalage de la réserve avec les mêmes mots voisins, au bit près ; seul le mot arrondi diffère
  (`i+143000` sur la console pour `i+140000`, `i+da3001` pour `i+da0001`, `a+d101c1` pour `a+d141c1`), et les
  enregistrements qui les contiennent sont espacés de 0xa0 octets. Ryujinx en note 3 de plus, de vrais pointeurs qui y
  tombent par hasard sur une frontière de 64 Kio. La différence de la réserve est donc un champ par enregistrement qui
  contient une adresse absolue arrondie à 64 Kio, avec un indicateur au bit 0, dans des enregistrements dont les autres
  mots sont égaux. Auteur trouvé (2026-12-21) : les enregistrements sont des `ObjPutNode`
  (`include/rel/main_rel/objput_node.h:58-66`), que `objput.c:167`, `:216`, `:330` et `:368` allouent dans la réserve.
  Compilé pour l'hôte (devkitA64, l'en-tête de la décomp), un `ObjPutNode` fait 0xa0 octets : la matrice à 0x18 (les
  deux mots de flottants avant le champ), le `u16 unk_3C` à 0x48, puis 6 octets de remplissage, puis `state` à 0x50 (sa
  couleur, le `0xffffffff` après le champ). Le champ n'est donc pas une adresse que le jeu arrondit : ses 16 bits bas
  sont `unk_3C` (`fn_1_7BE94()`, 0 ou 1, écrit en `objput.c:173`, `:222`, `:336`, `:374`), et ses 6 autres octets sont
  du remplissage que rien n'écrit. L'allocateur rend la mémoire de la réserve telle que les images d'avant l'ont laissée
  (`fn_1_548AC` ne l'efface pas), si bien que ces octets gardent les octets hauts d'un pointeur qu'une allocation
  précédente y avait rangé, et les pointeurs diffèrent d'une machine à l'autre. Le jeu ne lit pas le remplissage ; ces
  octets font seulement différer la réserve en mémoire. La correction revient à la décomp (effacer le bloc à
  l'allocation sur l'hôte, ou le remplissage), demandée dans `DECOMP_REQUESTS` M-166 (2026-12-21) ; rien ne change dans le port.
  La tranche 640 ne diffère dans les cinquième, sixième et septième runs qu'aux ticks 640, 1292 et 1944 (intro et menus),
  et elle est égale à partir de 2596 et dans les dumps du tick 3560 (comparés selon la règle du hash, pas mot à mot) : un
  dump ne peut donc pas la montrer. Un détecteur la note (2026-12-21) : à chaque tick qui hashe la tranche,
  `fzgx_ns_pieces` (`net_sum.c`, le parcours de `fzgx_ns_tick`, un morceau s'arrêtant aussi où finit son bloc) hashe ses
  morceaux de 128 octets avec la même règle et les mêmes plages, et `slice_watch` dans `game_run.c` note le décalage de
  la tranche dans l'image et les 512 hash, 32 par ligne `slice watch:`. Les morceaux qui diffèrent entre les logs de
  deux machines donnent les adresses, `nm` de l'ELF de ce build les symboles.
  Huitième run console contre Ryujinx (2026-12-21, NRO `e54fe6a` des deux côtés, décomp `3443539d8`, Ryujinx 1.4.0, même
  script et même mise en place) : 24 des 3 856 sommes par tick diffèrent, aux mêmes ticks qu'au septième run (632/633,
  640/641, 309, 71, 646, 651 ; l'enregistrement `i` de `net_sum.bin` est le tick `i + 1`). La tranche 640 est l'image
  0xd6cb00..0xd7cb00 (dans `d1fbad4` aussi) ; ses 0xc20 derniers octets sont le début de `fzgx_ord_tbl_pool` (0xd7bee0,
  0x30000 octets, le reste dans la tranche 641). Sur ses 512 morceaux, un seul diffère à chacun des ticks 640, 1292 et
  1944 : réserve+0x2a0..0x320 à 640, réserve+0x320..0x3a0 à 1292 et 1944 ; aucun à 2596 et 3248, comme le disent les
  sommes. Ces morceaux contiennent, pour des enregistrements de 0xa0 octets depuis le début de la réserve, le
  remplissage des `ObjPutNode` 4 (réserve+0x2ca..0x2d0) et 5 (réserve+0x36a..0x370) : la tranche 640 est donc elle aussi
  la réserve de M-166, pas une autre cause. M-166 est corrigée dans la décomp en `fdd1b514c` (avec M-165, 2026-12-21 :
  `fn_1_548AC` efface chaque bloc qu'il rend) ; pas encore tirée dans le port, pas vérifiée sur une machine.
  Neuvième run console contre Ryujinx (2026-12-21, NRO `0eb425e` des deux côtés, décomp `fdd1b514c` avec M-165 et
  M-166, Ryujinx 1.4.0, même script et même mise en place) : 11 des 3 556 sommes par tick diffèrent (24 avec `e54fe6a`).
  Les tranches 632/633 (les objets de la FIFO GX) et 640/641 (la réserve) ne diffèrent plus : les 247 lignes du
  détecteur de FIFO aux ticks notés par les deux machines sont égales, le détecteur de réserve ne trouve aucun mot
  semblable à une adresse sur la console (9 aux ticks 3000 et 3900 avec `e54fe6a`), et aucun morceau de la tranche 640
  ne diffère. Ce qui diffère encore : la tranche 648 aux ticks 648, 1300, 1952, 2604 et 3256, la tranche 309 aux trois
  ticks des menus, et un tick chacune dans les tranches 71, 646 et 651. Dans les dumps du tick 3560, les seuls mots
  différents de la tranche 648 sont six mots d'`axrna_obj` (`dol/adx/ax_rna.c:227`, 16 `AXRNAHandle` de 0x158 octets
  sur l'hôte) : +0x8c et +0x9c du handle 0, +0x6c, +0x7c, +0x8c et +0x9c du handle 1, `3` sur la console et `0` sur
  Ryujinx. Cause inconnue ; la console a fini proprement (dump en 4 881 ms, `Shutdown complete`).
  Ces six mots sont du remplissage (2026-12-21, décalages vérifiés avec devkitA64 sur une copie des premiers champs de la
  structure) : `AXRNAHandle` contient `SJCK input_chunks[2]` à +0x60 et `buffer_chunks[2]` à +0x80, et un `SJCK`
  (`ax_rna.c:15`, un pointeur et un `int len`) fait 16 octets en LP64 : +0x6c, +0x7c, +0x8c et +0x9c sont les 4 octets
  qui suivent chaque `len`. Qui les écrit n'est pas établi. Un détecteur les note (`axrna_watch` dans `game_run.c`) :
  un changement de l'octet `used` d'un handle ou d'un de ses quatre mots de remplissage, avec les `len` des morceaux
  (150 lignes au plus), et les handles utilisés tous les 300 ticks : les logs de deux machines montrent alors à quel
  tick et dans quel handle le remplissage se sépare.
  Dixième run console contre Ryujinx (2026-12-21, NRO `48562ea` des deux côtés, décomp `22d7b12f8`, Ryujinx 1.4.0, même
  script et même mise en place) : 11 des 3 556 sommes par tick diffèrent, aux mêmes ticks ; dans ce build `axrna_obj` est
  la tranche 632 et `FifoObj` la 633 (le bss a bougé), donc les 5 ticks de la tranche 632 sont `axrna_obj`. Une fois les
  mots de remplissage masqués, les lignes du détecteur concordent : les deux machines notent les mêmes handles (0 et 1),
  ticks et valeurs de `len` ; la console note plus de changements seulement parce que son remplissage change plus
  souvent. Les deux ont du remplissage parasite : la console `a` dans les morceaux de tampon à partir du tick 382,
  `30000000` dans les morceaux d'entrée au tick 384 des deux côtés. Auteur trouvé (2026-12-21, source) : `ax_rna.c:309`
  et `:310` (`axrna_transfer`) et `:339` (`axrna_flash`) affectent des `SJCK` entiers depuis des locales de la fonction
  (`ax_rna.c:278-281`, `:321`). Rien n'écrit le remplissage de ces locales : le `get_chunk` du tampon circulaire
  (`sj_rbf.c:211-233`) et celui du flux mémoire (`sj_mem.c:172-193`) n'écrivent que `len` et `data`, et `fn_800589BC`
  (`SJ_SearchTag.c:55`) copie le morceau sur lui-même et écrit `len` et `data` du reste. Les 4 octets après `len` portent
  donc ce que la pile contenait à cet endroit, qui diffère d'une machine à l'autre. La correction revient à la décomp
  (locales mises à zéro sur l'hôte, ou copie de `data` et `len` seuls) ; rien ne change dans le port.
  Le détecteur de tranche surveille maintenant une liste (2026-12-21) : la tranche 309 (arena+0x1350000, différente aux
  ticks 309, 961 et 1613, intro et menus, dans chaque run depuis le cinquième ; cause inconnue) et la tranche 640 (gardée
  comme contrôle de M-166). Le début d'une tranche de l'arène est noté en décalage d'arène ; ses morceaux donnent des
  décalages d'arène, pas des symboles. Un run Ryujinx 1.4.0 du NRO de ce changement a noté la tranche 309 aux ticks 309,
  961, 1613, 2265, 2917 et 3569, et la tranche 640 entre les deux.
  Onzième run console contre Ryujinx (2026-12-21, NRO `fcdb294` des deux côtés, décomp `22d7b12f8`, Ryujinx 1.4.0, même
  script et même mise en place, le dump au tick 961 au lieu de 3560) : la tranche 309 est égale au tick 309 cette fois et
  diffère à 961, dans 17 de ses 512 morceaux, arena+0x135b780..0x135c280, trois morceaux sur quatre. Dans les dumps du
  tick 961, ces octets sont des enregistrements espacés de 0x208 octets (depuis arena+0x135b7c0) qui contiennent des
  pointeurs à des décalages alignés sur 4 octets (le pointeur image `fn_1_407C`, i+0x7f900 sur les deux machines, et des
  pointeurs du tas), hashés pareil, et une valeur de 32 bits qui diffère, à +0x4 et +0x10c de chaque enregistrement :
  `0x435069f0` sur la console, `0x081019f0` sur Ryujinx. Les deux sont la moitié basse d'une adresse du tas de leur
  machine (`0x8435069f0` et `0x2081019f0` tombent dans les plages du tas), si bien que le champ ressemble à un pointeur
  du tas gardé sur 32 bits. Non établi : de quelle structure sont ces enregistrements, qui écrit le champ, et si le jeu
  le relit comme un pointeur.
  Recherche de l'auteur (2026-12-21, source et carte de lien de `fcdb294`), pas encore trouvé. Lus comme des valeurs de 64
  bits à des décalages alignés sur 4 octets, les 0x48 premiers octets de chaque enregistrement contiennent le champ de 32
  bits, puis quatre paires d'une adresse de l'image et d'une adresse du tas : i+0x7f900 (`fn_1_407C`+0xb0 de
  `main_rel/_prolog_b.o`, l'instruction après `blr x25`, son appel d'une fonction de tâche, donc une adresse de retour),
  i+0xd210b8 deux fois (`lbl_1_bss_D7C`) et i+0x780b6c (`__OSBusClock`) ; le reste est fait de mots de 32 bits qui
  ressemblent à des flottants et des couleurs. Des valeurs qu'une fonction garde dans des registres sauvegardés par
  l'appelé, mais à des décalages qu'un cadre AArch64 natif n'utilise pas (4 modulo 8), et pas sur la pile d'un thread
  du jeu : le port exécute chaque thread du jeu sur une pile de l'hôte et ignore celle que le jeu donne
  (`os_thread.c:363`). Étape suivante : trouver quelle allocation contient arena+0x135b7c0 et qui la remplit.
  L'allocateur d'arène du port ne la donne pas : dans le log Ryujinx de ce run, le seul gros bloc d'`OSAllocFromArenaLo`
  est arena+0x2e40 (0x249ee4 octets), et le jeu prend le reste par `OSSetArenaLo` / `OSSetArenaHi` pour ses propres
  tas. Un détecteur d'allocation (`src/debug/alloc_watch.c`, 2026-12-21, NRO du jeu seulement : le lien heapcheck
  enveloppe les mêmes fonctions dans `heap_check.c`) enveloppe les allocateurs du jeu `fn_80009830` (tas, taille,
  fichier, ligne) et `fn_80008E34` (tas, taille) et, en mode déterministe, note un bloc qui recouvre
  arena+0x135b7c0..+0x820 avec le tick, le tas, la taille, le décalage, le fichier et la ligne passés et la chaîne des
  cadres : les seuls appelants de `fn_80009830` sont les enveloppes de main_rel `fn_1_45D0` et `fn_1_4630`, donc c'est
  la chaîne, pas l'appelant direct, qui nomme le code demandeur. `game_state.h` lui donne la base de l'arène, le tick et
  si la somme réseau tourne.
  Douzième run console contre Ryujinx (2026-12-21, NRO `2d79f3e` des deux côtés, décomp `9e803249d` avec M-168 et M-169,
  Ryujinx 1.4.0, le dump au tick 961) : M-169 vérifiée, le détecteur `axrna_obj` note 0 dans chaque mot de remplissage
  sur les deux machines et aucune somme par tick des 856 premiers ticks ne diffère (le tick 632, `axrna_obj`, différait
  avant). La tranche 309 diffère toujours au tick 961, dans les mêmes 17 morceaux. Le détecteur d'allocation note les
  mêmes blocs aux mêmes ticks sur les deux machines : tas 1, 0x6590 octets à arena+0x135b700 au tick 374
  (`avline.c:288`, 100 `AvLine` de 0x104 octets), puis tas 1, 0x16e3dc0 octets à arena+0x6e0400 au tick 675
  (`sel.c:2015`, `lbl_10_data_578`, tout le tas 1 moins 0x10000, passé à `fn_1_46BA0` avant le chargement de
  `vehicle/vehicle_sel.arc.lz`), et sur la console un troisième au tick 1438 (`sel.c`, l'étiquette `0x16AD`). Au tick
  961, les enregistrements différents sont dans le bloc de `sel.c`, à son décalage 0xc7b3c0 ; un `AvLine` ne contient
  aucun pointeur (deux `u16` et 16 sommets de trois flottants et une couleur) et sa période est 0x104, pas 0x108 : le
  tableau avline ne les a pas écrits. `fn_80009830` n'efface pas ce qu'il rend, donc ces octets sont soit écrits par
  l'utilisateur du bloc de `sel.c`, soit laissés par un utilisateur précédent de cette mémoire ; lequel n'est pas établi.
  Le détecteur de tranche surveille aussi la tranche 71 (2026-12-21) : arena+0x470000, qui diffère une fois dans les
  runs de `e54fe6a`, `0eb425e` et `48562ea`, au tick 2027 (son quatrième passage, en course), et que les runs arrêtés au
  tick 961 n'atteignaient pas. Cause inconnue ; un dump au tick 2027 (`state_hash` `2027 2027`) la couvre.
  Treizième run console contre Ryujinx (2026-12-21, NRO `14ac030` des deux côtés, décomp `9e803249d`, Ryujinx 1.4.0, le
  dump au tick 2027) : 4 des 2 056 sommes par tick diffèrent, ticks 961 et 1613 (tranche 309, les mêmes 17 morceaux,
  M-170), 1950 (tranche 646) et 2027 (tranche 71). La tranche 71 est égale aux ticks 71, 723 et 1375 et diffère à 2027
  dans un morceau, arena+0x47a680..0x47a700. Dans les dumps du tick 2027, ce morceau commence par des noms ASCII
  (`..._rainbow_phenix_...`, `steem1_r`) et ses octets différents sont en arena+0x47a6c0..0x47a6f8 (et +0x47a718,
  +0x47a738 juste après) : des mots qui ressemblent à des adresses de chaque machine (un 4 sur la console là où Ryujinx
  a un 2, comme dans les moitiés hautes de leurs adresses d'arène et de tas) mais qui ne sont pas rangés comme des
  pointeurs 64 bits petit-boutistes. Quelle allocation les contient et qui les écrit n'est pas établi ; le détecteur
  d'allocation ne surveille que la fenêtre de la tranche 309. Il surveille maintenant une liste (2026-12-21) :
  la fenêtre de la tranche 309 et arena+0x47a680..0x47a740.
  Quatorzième run console contre Ryujinx (2026-12-21, NRO `8bf8644` des deux côtés, le dump au tick 2027) : le
  détecteur d'allocation note les mêmes blocs aux mêmes ticks sur les deux machines jusqu'au tick 2165. Autour
  d'arena+0x47a680, le tas 1 donne tour à tour `som.c` 0x8000 au tick 7, `sound.c` 0x78480 à 10, `objput.c` 0x4da80 à
  arena+0x460100 à 374, `sound.c` 0x44b220 à arena+0x46c620 à 675, puis au même tick `sel.c` 0xcf90 à arena+0x46d960
  (l'étiquette 682 est `sel.c:1973`, `lbl_10_bss_49380`, 41 `Car` de 0x510 octets sur l'hôte, `sizeof(Car)` vérifié
  avec devkitA64 et gdb), le bloc vivant au tick 2027. Les octets différents sont dans son dernier `Car` (indice 40, à
  arena+0x47a3e0), en +0x2e0..+0x314 : dans `CarJoint unk_208[10..13]` (`car_types.h:181-184`, un `Vec3` et 8 octets
  de remplissage, 20 octets, dont le jeu lit le vecteur), où une adresse de l'hôte de 64 bits ne peut pas être un champ.
  Ils se lisent comme des adresses de chaque machine dont la moitié haute a ses octets inversés. `Car.parts` (+0x338)
  pointe au même décalage de l'arène sur les deux machines et se hashe pareil. Qui a écrit ces octets n'est pas établi :
  `fn_80009830` rend le tableau sans l'effacer (M-170) sur une mémoire que les blocs d'`objput.c` et de `sound.c`
  utilisaient avant, ils peuvent donc être périmés, et la correction de M-170 les supprimerait aussi.
  Le détecteur de tranche surveille aussi la tranche 646 (2026-12-21) : bss du jeu, image 0xdccb00..0xddcb00 dans
  `8bf8644`, qui diffère au tick 1950 (son troisième passage, en course) dans les cinq runs qui l'atteignaient
  (`e54fe6a`, `0eb425e`, `48562ea`, `14ac030`, `8bf8644`), et à aucun autre tick. Cause inconnue ; un dump au tick 1950
  la couvre.
  Quinzième run console contre Ryujinx (2026-12-22, NRO `10962d2` des deux côtés, décomp `047814407` avec M-170,
  Ryujinx 1.4.0, le `config.ini` et la carte mémoire de la Switch copiés sur Ryujinx, le dump au tick 1950) : 2 des
  2 056 sommes par tick diffèrent, aux ticks 1950 (tranche 646) et 2027 (tranche 71). La tranche 309 ne diffère plus aux
  ticks 961 et 1613 : M-170 est vérifié sur la console. La tranche 71 diffère toujours au tick 2027 dans le même
  morceau, arène+0x47a680..0x47a700 (ouvert). Dans la tranche 646, quatre morceaux diffèrent, image 0xdd6180..0xdd6380 :
  les quatre premiers `FontDrawPacket` du tampon `lbl_1_bss_4E6D0` de `sprite.c` (0x400 paquets de 0x68 octets sur
  l'hôte). Dans chacun, `vertex_callback` (+0x58) contient une valeur de 32 bits dont la moitié haute est nulle
  (0x6029f4c0 sur la console, 0x081034c0 sur Ryujinx), et `unk_54` avec le remplissage qui le suit (+0x60) contient une
  adresse de l'image à 0xb0 octets dans `fn_1_407C`, pas un début de fonction : on dirait une adresse de retour laissée
  sur une pile. Les autres mots de la tranche qui diffèrent dans les dumps sont des moitiés hautes de pointeurs que le
  hash reconnaît. Qui construit ces paquets n'est pas établi : le modèle `lbl_1_rodata_26F8` fait 0x68 octets avec des
  zéros à cet endroit, et le z (160) et les drapeaux (0xa avant les bits qu'ajoute `fn_1_4FC50`) des paquets ne
  correspondent pas à `fn_10_12C14` (`sel_b.c:3575`, z 0,4). Un appelant passe probablement un paquet de pile dont il ne
  remplit jamais les 16 derniers octets.
  Le premier run Ryujinx de cette vérification utilisait la carte et les réglages de Ryujinx (16:9, EFB 2, saut
  d'images off) et a été écarté : les runs de comparaison copient maintenant d'abord sur Ryujinx le `config.ini` de la
  Switch (en gardant la ligne `disc` de Ryujinx) et sa carte mémoire, et les lignes `launch:` des deux logs doivent
  être identiques.
  Un détecteur de paquets (`src/debug/packet_watch.c`, 2026-12-22, NRO du jeu seulement) enveloppe `fn_1_4FC50` et
  `fn_1_4F734` : en mode déterministe, il journalise une fois par appelant un paquet dont le `vertex_callback` n'est ni
  0 ni une adresse de l'image, avec les 16 octets à +0x58, les drapeaux, z, le format, la taille et la chaîne des
  appelants. Les 15 appels de `fn_1_4FC50` passent par lui ; 30 appels de `fn_1_4F734` internes à `sprite.c` non.
  Seizième run console (2026-12-22, NRO `ac58fc0` sur la Switch seule, le même script VS) : le détecteur de paquets
  journalise un seul appelant, au tick 1680 : `fn_1_4FC50` depuis `fn_1_8D3F8` (`car.c:9705`), depuis `fn_1_13A460`
  (`sel_static_disp.c`), dont le paquet local `struct fn_1_13A460_Loc` fait 0x58 octets (taille d'origine) alors que
  `fn_1_4FC50` en copie 0x68 : 16 octets au-delà sur la pile arrivent dans le tampon. Demandé en M-173 (terminer la
  structure par `FONT_PACKET_HOST_TAIL`).
  Dix-septième run console (2026-12-22, NRO `da1d08b` avec la décomp `85cdaeea0`, le même script VS, contre Ryujinx
  1.4.0 avec le `config.ini` et la carte mémoire de la Switch, les deux jusqu'au tick 4500, dumps au tick 1950) : sur
  les 4 456 ticks enregistrés des deux côtés, deux diffèrent : 2027 (tranche 71, le morceau à a+47a680, toujours
  ouvert) et 2607 (tranche 651, la dernière tranche du bss du jeu ; égale aux ticks 651, 1303, 1955, 3259 et 3911 ;
  pas encore surveillée, cause ouverte). La tranche 646 est égale au tick 1950 et le détecteur de paquets ne journalise
  rien : M-173 est vérifié sur la console. La tranche 309 est aussi égale pendant la course (ticks 2265, 2917 et 3569).
  Le détecteur de tranche surveille aussi la tranche 651 (2026-12-22) : ses morceaux au tick 2607 dans deux logs donnent
  les adresses qui diffèrent, et nm les symboles.
  Dix-huitième run console (2026-12-22, NRO `95e4d24`, la même installation ; le run console s'est arrêté au tick 4232) :
  de nouveau les ticks 2027 (tranche 71, le même morceau) et 2607 (tranche 651) diffèrent, et aucun autre. Dans la
  tranche 651 un morceau de 128 octets diffère, `ranking_entries`+0x38..+0xb8 (`RankingEntry`, 0x58 octets sur l'hôte) :
  la fin de l'entrée 0 et toute l'entrée 1, qui contiennent les 0x1c octets que `fn_1_1566F8` (`ranking.c:823`) copie
  depuis le `RacerStatus` de pile de `game.c` (`game.c:4430`) une fois par image pour chaque coureur. `RacerStatus` fait
  0x1a octets de champs complétés à 0x1c, et sa branche `else` ne remplit que `unk_0` : des octets de pile périmés peuvent
  y être copiés. Quels octets diffèrent n'est pas établi : un dump au tick 2607 les montre.
  Dix-neuvième run console (2026-12-22, NRO `95e4d24`, la même installation, dumps au tick 2607) : de nouveau seuls les
  ticks 2027 et 2607 diffèrent. Dans `ranking_entries`, seuls `unk_34` + 4..+0xc de l'entrée 0 diffèrent, soit
  `RacerStatus.unk_4`..`unk_C` de `fn_1_32A40` (`game.c:4373`), dont la branche `else` (`game.c:4428`) ne remplit que
  `unk_0` : ils contiennent des octets de pile périmés, la moitié haute d'un pointeur hôte (0xb sur la console, 0x2 sur
  Ryujinx, une adresse du tas de Ryujinx) et l'adresse de `lbl_1_bss_6D84A` (le même décalage d'image des deux côtés, non
  alignée). Établi : des pointeurs hôtes laissés sur la pile arrivent dans la copie. Demandé en M-176 (remplir tout le
  `RacerStatus` sur l'hôte).
  Un détecteur d'arène (`arena_watch` dans `game_run.c`, 2026-12-22) surveille le morceau qui diffère dans la tranche 71,
  arena+0x47a680..0x47a740 : à chaque tick déterministe il le compare au tick d'avant et journalise un changement avec le
  tick, le mode du jeu et chaque mot de 8 octets qui a changé, brut (lignes `arena watch:`, 64 changements au plus). Les
  logs de deux machines donnent le tick de l'écriture qui fait différer la tranche 71 au tick 2027.
  Vingtième run console (2026-12-22, NRO `968f14c` avec la décomp `42d454bf0`, le même script VS, contre Ryujinx 1.4.0
  avec le `config.ini` et la carte mémoire de la Switch, dumps au tick 2607) : sur les 3 952 ticks enregistrés des deux
  côtés, seul le tick 2027 (tranche 71) diffère. La tranche 651 est égale au tick 2607 : M-176 est vérifié sur la console ;
  les tranches 646 et 309 restent égales, et les corrections de pile de `memcard.c` et `name_entry.c` dans la décomp ne
  font bouger aucune somme. Le détecteur d'arène journalise les mêmes ticks sur les deux machines (9, 11, 375, 676, 1390,
  2161, 2166) ; seuls des mots écrits au tick 1390 diffèrent, à `Car` 40 +0x2e0, +0x2e8, +0x308
  et +0x310 (et deux pointeurs de tas ordinaires, +0x338 et +0x358, que la somme reconnaît). À ce tick
  `fn_10_924C` (`sel.c`) charge les 41 machines depuis `vehicle/vehicle_sel.arc`, et `fn_1_80294` (`car.c`) copie le
  `.fmi` de chacune dans sa `Car` par `fn_1_12A7C4(fmi, car, 0x320)`, qui copie 0x320 octets quelle que soit la longueur
  du fichier. Les fichiers `.fmi` font 0x2a0..0x2dd octets (mesurés sur le disque du propriétaire) ; le dernier de
  l'archive, celui de la `Car` 40, commence 0x2e0 octets avant la fin du bloc de l'archive, donc la copie lit 0x40 octets
  après le bloc : des adresses de tas de chaque machine, dont l'échange des joints (`fzgx_fmi_swap`, joints 11..13)
  retourne ensuite la moitié haute. Établi ; demandé comme M-177 (copier la longueur du fichier et mettre le reste à
  zéro sur l'hôte).
  Vingt et unième run console (2026-12-23, NRO `6b02af7` avec la décomp `818ad51fc`, le même script VS, contre Ryujinx
  1.4.0 avec le même NRO, le `config.ini` et la carte mémoire de la Switch, dumps au tick 2607) : aucun des 3 151 ticks
  enregistrés des deux côtés ne diffère, le premier run de ce script sans aucune différence. La tranche 71 est égale au
  tick 2027 : M-177 est vérifié sur la console. Dans les deux dumps, chaque mot de l'arène, des données et du bss du jeu
  qui diffère est un pointeur hôte, vers le même décalage quand il vise l'arène ou l'image ; les autres différences sont
  dans les variables du port. Cela couvre un script d'environ 53 secondes de temps de jeu, une console contre un émulateur, et ce
  que contiennent les sommes et les dumps : l'arène et les variables du jeu, pas le tas du port, et un pointeur dans le
  tas seulement comme « un pointeur de tas ».
- Une course entière (2026-12-23, `assets/auto_input_vs_race.example`, d'abord sous Ryujinx 1.4.0 seulement, puis sur la
  console, plus bas) : un script presse des boutons et ne sait pas diriger (une machine dont le joueur ne faisait que tenir A
  pendant 32 100 ticks est restée contre un mur du premier tour), et un ghost ne peut pas la conduire non plus : il
  contient des positions et des angles, pas les manettes. Le mot de script `CPU` (`src/launcher/cpu_drive.c`) confie donc
  les machines des joueurs au pilote ordinateur du jeu, par `fn_1_8D894`, la fonction que le jeu appelle lui-même pour une
  machine qui passe la ligne, depuis le callback qui termine l'étape des entrées de chaque machine. L'interrupteur de
  debug du jeu pour le même passage (`lbl_1_bss_6D820` et X sur le port 2) n'est pas utilisé : tant qu'il est allumé, A
  sur le port 2 écrit un fichier `lineNN.bin`. Les deux machines sont confiées au tick 3239, finissent les trois tours de
  Fire Field vers le tick 15 000, et le script quitte vers SELECT MODE (chargé avant le tick 16 200) sans aucun vrai
  bouton pressé ni faute invitée ; le run continue jusqu'au tick 17 356. Deux runs dont les scripts ne diffèrent qu'après
  l'arrivée ont la même somme aux 16 067 ticks qui précèdent le premier appui différent. Les boutons d'une vraie manette
  s'ajoutent à ceux du script : ne pas y toucher pendant un tel run.
  Vingt-deuxième run console (2026-12-23, NRO `90117c1` avec la décomp `e918c15a7`, ce script, contre Ryujinx 1.4.0 avec
  le même NRO, le `config.ini` et la carte mémoire de la Switch, dumps au tick 13035) : la console joue tout le script,
  17 755 ticks, et le jeu rend 0. Sur ces 17 755 ticks, tous enregistrés des deux côtés, 17 735 ont la même somme, et
  chaque somme contient les blocs des concurrents en entier : la course est la même des deux côtés. Les 20 autres sont les
  ticks de la tranche 319 pendant la course (3579 à 15967, tous les 652). Dans les dumps, les seuls mots de l'arène, des
  données et du bss du jeu qu'aucun pointeur vers le même endroit n'explique sont 49 copies d'une même adresse de pile
  dans cette tranche, dans la réserve de lignes que dessinent les effets (`lbl_1_bss_6C840`) : `fn_1_581AC` copie 16
  sommets depuis un tableau de pile de 12 entrées. Le jeu ne dessine que les 12 ; demandé en M-178. Cela reste une console
  contre un émulateur, un script et un circuit.
- Pilote CPU (2026-12-23, option de debug `cpu_pilot`, demandée par le propriétaire) : le L de la Switch, qu'aucun
  bouton GameCube n'utilise, confie la machine de ce joueur au pilote ordinateur et la lui rend. `cpu_drive.c` le fait
  depuis le même rappel : un appui bascule le souhait du port, la machine passe par `fn_1_8D894` à son pas d'entrée
  suivant, et revient par `fn_1_8DAB4`, la restitution du jeu lui-même. Celle-ci rend d'un coup la machine de chaque
  port, donc les autres que l'ordinateur conduit (un autre pilote, un joueur arrivé) lui sont reconfiées dans le même
  appel. Une machine arrivée ne revient jamais, et une machine conduite par un enregistrement n'est jamais prise. Un appui ne
  compte que tant que la machine du port reçoit ses pas d'entrée (pas en pause ni aux résultats) et vaut pour une
  course : le jeu appelle la même restitution à un retry, à un quit et à la fin de la course, et une machine retrouvée
  aux mains de son joueur efface le choix du port. Le
  niveau est un seul objet pour toute la course (`lbl_1_bss_7AC64`) : l'édition de liens enveloppe donc la préparation
  et le pas du pilote (`fn_1_C487C`, `fn_1_C4ABC`, `--wrap` ; le pointeur de fonction de la tâche est aussi l'enveloppe,
  vérifié dans l'ELF) et n'y met le niveau maximal (3, ou 7 en mode histoire) que pendant que tourne la machine du
  pilote. Les réglages viennent de `enemy_ctrl.c` de la décomp à la compilation (`gen_cpu_rates.py`). Coupé en mode
  déterministe, dont deux machines qui jouent ensemble ont besoin. Vérifié sous Ryujinx 1.4.0 avec un script en VS. BATTLE à deux joueurs (les deux confiés à l'ordinateur, le joueur 1 repris puis reconfié : l'inscription, la machine rendue arrêtée à 0 km/h faute de commandes, aucune faute invitée). Un second run, sur le build heapcheck, fait Retry puis Quit avec le joueur 1 piloté : à chaque fois la machine revient au joueur et n'est pas reprise avant l'appui suivant, aucun signalement du tas et aucune faute. Premier run console (2026-12-24, NRO PAL `20b3e27`, le propriétaire) : le L a confié la machine et l'a reprise, mais un Grand Prix fini par le pilote ne se terminait jamais (pas d'écran de résultats, Continue ne faisait que fermer le menu pause). Le rappel d'état (`fn_1_32A40`) lit le port de la machine avant de compter un joueur arrivé, et la machine du pilote portait -1. `cpu_drive.c` enveloppe désormais `fn_1_835E0`, qui enregistre ce rappel (`--wrap`), et montre le port du pilote pendant l'appel jusqu'à ce que l'arrivée soit traitée ; l'entrée de classement du joueur est tenue à jour de la même façon pendant la course. Reproduit, puis vérifié, sous Ryujinx 1.4.0 avec un script de Grand Prix (USA) : avec `20b3e27` la caméra d'arrivée est toujours là 75 s après la ligne ; avec le correctif l'écran de résultats vient (aucun bouton pressé au-delà). Le mot de script `CPU` reste comme il était : une course qu'il termine n'est pas comptée non plus, et les scripts de test la quittent par Quit. Vérifié sur la console (2026-12-24, NRO PAL `cf597e4`, le propriétaire) : un Grand Prix de cinq courses avec le pilote activé dans chacune ; il a terminé les courses 2 à 5 (aucun appui sur L avant que l'inscription parte), chaque course suivante s'est chargée, l'écran de victoire (mode 14) est venu et le jeu a rendu 0. La course 1 a été reprise avec L. Le NRO USA de ce commit n'a pas été exécuté sur la console, et l'effet du niveau maximal sur les temps au tour n'est pas mesuré.
- Pas encore couvert : une sauvegarde pendant la session, d'autres circuits et modes, les pièces personnalisées,
  deux consoles différentes (deux runs d'une même machine partagent son CPU et
  son build). Les hash de pages coûtent 480 à 590 ms par
  échantillon sur Ryujinx : un outil de diagnostic, pas un contrôle de netplay.

### La session en ligne (étape 2)

Lockstep à délai : au tick T chaque console met sa propre manette en file pour le tick T + `delay` (2 par défaut, choisi
par l'hôte) et joue T avec ce que les deux ont mis en file pour lui. Les ticks 1 à `delay` se jouent les deux manettes au
repos. Une session en ligne allume le mode déterministe ; rien d'autre que les manettes ne passe par le réseau pendant le
jeu. Une manette par console : l'hôte est le joueur 1, l'invité le joueur 2 (la gateway et un joueur par écran : étape 3, plus bas).

| Fichier | Rôle |
|---|---|
| `src/platform/net/net_session.c` | le protocole, sans socket, horloge ni thread : poignée de main, carte partagée, lockstep, sommes |
| `src/platform/net/net_udp.c` | une socket UDP et un pair (port 41990) ; celle de l'invité est connectée et utilise `recv`, car Ryujinx 1.1.1375 s'arrête sur un `recvfrom` qui rend une adresse |
| `src/platform/net/net_play.c` | ce que le launcher et le jeu appellent ; l'attente de la manette de l'autre console |
| `src/launcher/net_lobby.c` | le réseau de la console, son identité, la carte partagée par l'hôte et la copie de l'invité |
| `src/tools/net_peer.c` | un hôte ou un invité sans jeu, sur le PC, pour essayer une console ou la gateway seule (`make $BUILD_DIR/tools/net_peer`) |
| `src/tools/gateway.py` | un hôte pour deux consoles qui le rejoignent toutes les deux ; enregistre leurs manettes et leurs sommes |
| `src/tools/gateway_ui.py` | l'écran curses de la gateway : vues état, manettes, synchro et journal ; il ne fait que lire |
| `src/launcher/one_view.c` | un joueur par écran : la disposition des caméras et l'affichage de la vue de la console |

- Rencontre (`main.c`, `meet_online`) : la ligne « Online » du launcher vaut Off, Host ou Join (A tape l'adresse de l'hôte
  sur le clavier du système) ; clés de config `online` (`off`, `host`, `join`), `online_address` (`a.b.c.d` ou
  `a.b.c.d:port`) et `online_delay` (1 à 10). Start ouvre alors la session et un écran dit où elle en est ; B abandonne.
  L'invité est refusé, avec la raison sur son écran, si les deux n'ont pas la même ligne de build (heure de link
  comprise), le même ID et la même révision de disque, et le même fichier `auto_input`. Il prend la fréquence, l'option
  Wide Screen, le réglage du son, le délai et la carte mémoire de l'hôte : la carte arrive par morceaux de 1 Kio, est
  vérifiée par CRC-32 et écrite dans `online_card.raw`, jamais sur celle de l'invité. Aucune carte n'est écrite pendant la
  session (le mode déterministe).
- Départ : une console ne sait où est sa mémoire qu'une fois son jeu en place, donc les deux échangent les plages de
  pointeurs de la somme (`net_sum_peer.txt` le faisait à la main) juste avant le premier tick, chacune attendant celles de
  l'autre (90 s au plus).
- Chaque tick : l'échantillon de `pad.c` passe par `fzgx_np_exchange` (`fzgx_pad_set_exchange`), sur le thread principal du
  jeu, dans le hook de retrace. Il met la manette de cette console en file, envoie toutes celles que l'autre n'a pas
  confirmées, et attend. Pendant l'attente il répète son paquet toutes les 15 ms, si bien qu'un paquet perdu coûte
  quelques millisecondes, et sert toujours Moins et HOME. La console en avance attend l'autre : la paire va au rythme de
  la plus lente. Les vibrations du port de cette console vont à sa première manette. D'un script `auto_input` chaque
  console n'envoie que les boutons de son port, donc les deux peuvent avoir le même script.
- Fin : une console qui part dit au revoir, une console muette pendant 15 s est abandonnée. L'autre continue seule, la
  manette du joueur absent débranchée.
- Sommes : chaque paquet porte les sommes `net_sum.c` des 16 derniers ticks ; un tick qui diffère est journalisé avec sa
  tranche (`online: tick N differs`), le jeu continue. Tous les 600 ticks le log dit combien
  cette console a attendu et combien de sommes ont été comparées.
- Tests : `test_net_session` (un lien qui perd 20 % des paquets, les répète et les mélange, du bruit, des paquets forgés, les
  refus, le silence ; seize fautes mises exprès dans le protocole sont toutes vues), `test_net_play` (deux processus sur
  127.0.0.1, avec un inconnu qui envoie tout du long), `test_pad` (l'échange), `test_launcher`, `test_menu_view`, `test_arena`.
- Premiers runs (2026-12-23, Ryujinx 1.4.0 invité de `net_peer` sur le même PC, un build de ce changement avec la décomp
  `e918c15a7` ; **non exécuté sur la console, ni entre deux jeux**) : la carte de 2 Mio arrive en 2 s environ, les deux
  côtés sont prêts 1 s plus tard, et les boutons du script VS, ceux du joueur 1 depuis le PC et ceux du joueur 2 depuis
  l'émulateur, mènent à la course à deux. Deux tels runs ont la même somme aux 4 156 ticks que contiennent les deux
  fichiers. Dans le second l'hôte est parti au tick 4 239 de la course : le jeu l'a journalisé et a continué au-delà du
  tick 5 100. Aucune somme n'a été comparée entre les deux côtés, puisque `net_peer` n'a pas de jeu.
- Première session entre deux jeux (2026-12-24, NRO `8fb59c3`, décomp `69f61a34d`, `assets/auto_input_vs_race.example` ; la
  Switch du propriétaire en hôte, Ryujinx 1.4.0 sur un PC du même réseau en invité) : la course VS entière et le retour à
  SELECT MODE. La Switch est partie au tick 16 685 et les deux logs l'ont à ce tick. Ryujinx est le plus lent : la Switch
  a attendu à la plupart des ticks. Sur les 16 685 sommes que contiennent les deux `net_sum.bin`, 550 diffèrent, toujours dans
  les mêmes 28 tranches et jamais à cause des machines en course (elles sont dans chaque somme, et les sommes entre ces
  tranches sont égales). La tranche 319 est égale à ses 26 ticks : M-178 est corrigée. Le log ne liste que les 200 premiers
  ticks qui diffèrent, les fichiers les ont tous.
- Cause des 550 : l'arène n'était alignée que sur 32 octets, et le jeu arrondit la fin de l'arène vers le bas à 0x1000
  (`_prolog.c:838`), donc la taille de son tas dépend de l'endroit où la bibliothèque C a mis l'arène. Elle était en `...a40`
  sur la Switch et en `...9e0` sur Ryujinx : la première grosse allocation (`sel.c:749`) faisait 0x16e41c0 et 0x16e4220
  octets, soit 0x60 d'écart, comme les deux adresses. La Switch avait `...e40` dans les cinq runs comparés avant, avec la même taille que
  Ryujinx dans le dernier. L'arène commence maintenant sur une page (`arena.h`, `ARENA_ALIGN` ; `test_arena` échoue avec 32).
- Deuxième session (2026-12-24, NRO `bed9393` avec l'arène sur une page, mêmes décomp, script, machines et rôles) : aucune
  somme ne diffère. Le log de la Switch a 17 222 ticks comparés et 0 différent, et les deux `net_sum.bin` sont égaux à leurs
  17 056 ticks communs, course entière et retour à SELECT MODE compris ; les 550 venaient toutes de l'arène. Ryujinx a été
  arrêté après la course : la Switch a journalisé que l'autre côté ne répond plus au tick 17 226 et a continué seule au-delà
  du tick 22 000.
- Pas fait à cette étape : plus d'un joueur par console, un message dans
  le jeu quand l'autre console part (le log seulement), une session par Internet (le port UDP 41990 de l'hôte doit être
  joignable), le rollback.

### La gateway et un joueur par écran (étape 3)

- Protocole 2 (`net_session.c`) : le message d'accueil porte le numéro de joueur de la console et `one_view` ; une gateway retient une
  console qui a la carte avec des paquets `WAIT` jusqu'à ce que l'autre l'ait aussi, et en refuse une troisième. Une console qui
  héberge donne le numéro 2 à son invité.
- `src/tools/gateway.py` est l'hôte de deux consoles qui le rejoignent toutes les deux : il donne la carte et les réglages, relaie les
  paquets `READY` et `INPUT` et écrit ce qu'ils portent : chaque manette de chaque tick et les sommes de contrôle des deux côtés, au
  format de `net_sum.bin`. `tests/test_gateway.py` le fait tourner avec deux consoles qui sont le vrai code du protocole
  (`net_peer join`), une fois à travers une ligne qui perd et mélange leurs paquets de manettes : les enregistrements n'ont pas de
  trou (une console ne prend les ticks que dans l'ordre, et la gateway lit chaque paquet avant que l'autre console le reçoive). Son écran (`gateway_ui.py`) est dessiné toutes les 100 ms
  (5,6 ms au pire, Python 3.13 Windows avec `windows-curses`) et lit le clavier toutes les 20 ms : lu à chaque paquet, il
  ralentissait le relais.
- Un joueur par écran, d'après `views.c` de FZGX-Native (CC0) : tant qu'il y a des pilotes en course, une disposition à deux vues,
  l'une au-dessus de l'autre ou côte à côte, devient les quatre quarts du jeu (`one_view.c`), qui ont la forme de l'écran, de la même
  façon sur les deux consoles. Le moteur de rendu montre le quart de la console sur tout l'écran et dessine l'autre sans rien écrire
  (`fzgx_fr_one_view`, `gx_frame.c`) ; un viewport agrandi qui commencerait hors de l'écran devient l'écran entier. L'affichage n'est
  modifié que le temps de son dessin puis remis (`--wrap` de `fn_1_5948`, `fn_1_627C`, `fn_1_4FD64`). Seul, en mode déterministe, un
  fichier `one_view` (0 ou 1) sur la SD choisit une vue, pour comparer deux runs.
- Mesuré sous Ryujinx 1.4.0 avec le script VS (2026-12-27) : deux runs d'un même build, un par vue, n'ont aucune somme différente sur
  les 9 856 ticks que les deux contiennent (le second s'est arrêté à la limite de temps sous le stub GDB ; pas une course entière).
  Ryujinx a perdu sa carte graphique (`ErrorDeviceLost`) dans le run de la vue 2 de chacun de deux builds précédents ; un compteur a ensuite
  montré des viewports commençant à x -640 (216 états). Ceux-ci remplacés, et l'autre vue n'étant plus dessinée avec une zone de
  découpe vide, une course entière de la vue 2 a tourné sans faute ; lequel des deux était la cause n'est pas établi. Par la gateway,
  un jeu l'a rejointe en joueur 1 avec `net_peer` en joueur 2 : 17 661 ticks enregistrés, et le `net_sum_p1.bin` de la gateway est
  égal au `net_sum.bin` du jeu sur les 17 356 ticks communs (les sommes de `net_peer` sont inventées, chaque tick est donc signalé
  différent).
- Ouvert : après la course, tout SELECT MODE, fond compris, est dessiné dans le quart en haut à gauche de l'écran. La disposition
  des caméras du jeu est alors sa vue unique, le changement de disposition n'est donc pas resté ; on n'a pas regardé si l'écran
  partagé fait de même, ni une seconde course dans la même session. Le NRO PAL compile et n'a pas été exécuté.
- Sur la console (2026-12-27, build `6f5ce6a`, USA) : la gateway sur un PC (Python Windows), une Switch en joueur 1 et Ryujinx 1.4.0
  sur ce PC en joueur 2. Les deux fichiers de sommes de la gateway et les `net_sum.bin` de la Switch et de Ryujinx concordent sur
  les 7 116 ticks qu'ils contiennent tous. Le jeu a eu environ 58 de ses 60 ticks par seconde sur la session ; la Switch, la plus
  rapide des deux, a fait l'attente (jusqu'à 4,9 s en tout sur 600 ticks) et a dessiné de 34 à 60 images par seconde en course
  (médiane 55 ; Ryujinx de 26 à 57, médiane 41). La session
  a été quittée depuis la Switch après environ 70 s de course : l'arrivée et le menu qui suit n'ont pas été atteints ; le joueur 2
  a peu appuyé. Aucune faute d'un côté ni de l'autre.

## Affichage et cadence

- Sortie 1280×720, swapchain deko3d de trois images avec `presentInterval = 1` : 60 Hz par défaut. (Avec deux images, le `dkQueueAcquireImage` de la copie d'affichage, appelé pendant l'enregistrement, attendait le basculement de l'image affichée : une image dont l'enregistrement et le temps GPU dépassaient ensemble un retrace en prenait deux, un jeu bloqué à 30 fps avec le CPU et le GPU à moitié libres ; le propriétaire ne voyait 60 fps que dans la vue du cockpit, 2026-12-04.) Un disque PAL
  tourne dans son mode 60 Hz (EURGB60) sauf si l'utilisateur choisit 50 Hz dans le launcher.
- 16:9 par défaut : les projections perspective sont mises à l'échelle 0,75 horizontalement
  ((4/3)/(16/9)) dans le vertex shader et l'image remplit l'écran ; le dessin orthographique (HUD,
  menus) est étiré. Une option du launcher remet le 4:3. Le renderer a l'interrupteur
  (`fzgx_dk_set_wide`) ; le réglage du launcher l'atteindra quand le jeu tournera.

## Règles Switch suivies par ce code

Tirées de `.claude/rules/switch-homebrew.md` : arbres de build sur ext4 (`BUILD_DIR`),
`-fsigned-char`, `armGetSystemTick` uniquement (jamais `cntvct_el0`), mode application obligatoire,
un seul writer de log par process plus `svcOutputDebugString`, sous-allocation deko3d depuis
quelques gros blocs mémoire, deux frames en vol, fences avec timeout, scissor toujours posé, RGBA8
à la place des render targets RGB565/RGB5A1, uam lancé sous `setarch -R` avec ses control words
réécrits avant usage.
