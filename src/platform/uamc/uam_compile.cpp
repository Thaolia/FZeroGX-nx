#include "uam_compile.h"

#include <string.h>

#include "compiler_iface.h"

int fzgx_uam_compile(const char *glsl, const char *stage, const char *out_path)
{
    pipeline_stage s = !strcmp(stage, "vert") ? pipeline_stage_vertex : pipeline_stage_fragment;
    DekoCompiler compiler{s};
    if (!compiler.CompileGlsl(glsl)) return -1;
    compiler.OutputDksh(out_path);
    return 0;
}
