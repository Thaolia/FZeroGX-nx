/* Until the platform layer links the decomp's game code (step 4), the launcher links this
 * weak definition, which reports that there is no game in the build. */
#include "launch.h"
#include "log.h"

__attribute__((weak)) int fzgx_game_run(const fzgx_launch *launch)
{
    fzgx_log("game: %s from %s requested, but this build has no game code", launch->disc.game_id,
             launch->disc.path);
    return -1;
}
