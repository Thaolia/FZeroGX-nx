FZeroGX-nx @TAG@: native Nintendo Switch port of F-Zero GX (homebrew, Atmosphere)
================================================================================

This archive holds no file of the game: you need your own F-Zero GX disc, @VERSION@ version
(game ID @GAMEID@).
@OTHER@

CONTENTS
  switch/@FOLDER@/fzerogx.nro   the port: launcher and game
  tools/fzgx_disc.py           optional, on a PC: checks or unpacks a disc image (Python 3)
  LICENSE                      MIT licence of the port's code

INSTALL
  1. Copy this archive's "switch" folder to the ROOT of the SD card (it merges with /switch):
     /switch/@FOLDER@/fzerogx.nro
@DATANOTE@
  2. Add your disc, either way:
     IMAGE    an .iso or .gcm image, put straight into /switch/fzerogx/
              An .rvz, .wia or .gcz image must be converted to ISO first, with Dolphin
              (right-click the game, Convert File, format ISO).
     FOLDER   the unpacked disc in /switch/fzerogx/disc/@GAMEID@/ (it holds sys/ and files/):
              python3 -I tools/fzgx_disc.py extract "F-Zero GX (@IMAGE@).iso" @GAMEID@
              then copy the @GAMEID@ folder there.
     To check an image: python3 -I tools/fzgx_disc.py info "F-Zero GX (@IMAGE@).iso"  (game ID @GAMEID@)

STARTING (application mode required)
  From the HOME menu, HOLD R while starting an installed game: the Homebrew Menu opens with all
  the memory. Choose FZeroGX-nx. Started from the album, the port refuses to run (not enough memory).
  In the launcher, the Disc row chooses the disc, then Start game.

CONTROLS
  A, B, X, Y as printed; ZR and ZL: the R and L triggers; R: Z; plus: START; left stick: main
  stick; right stick: C stick; D-pad: D-pad. Hold minus 3 seconds to quit.
  Two to four players: the launcher's Controllers row (a Pro Controller or a pair of Joy-Cons each).

NETWORK (experimental): two players, one per console
  The launcher's Online row: Host on one console, Join on the other (A types the host's address,
  shown on the host's screen after Start game). Both need the very same NRO file (the same release
  archive) and the same disc. The host is player 1; choose VS. BATTLE. UDP port 41990.
  @NETNOTE@

FILES THE PORT WRITES IN /switch/fzerogx/
  MemoryCardA.@CARD@.raw   your saves, a memory card image in Dolphin's format (it can go to and from
                        Dolphin's GC folder)
  shaders/              drawing states met while playing; the launcher's Shaders row compiles them
                        on the console (A), the game uses them from its next start
  fzerogx.log           the log of the last run: send it back if something goes wrong
                        (https://github.com/Thaolia/FZeroGX-nx/issues)

UPDATING
  Replace /switch/@FOLDER@/fzerogx.nro; keep the memory card, shaders/ and your disc.

Build: @STAMP@ (first line of fzerogx.log). A release marked "Pre-release" on GitHub has not been
run on a console yet.
