/*
 * Specialisation mask of the TEV uniform words (fzgx_tev_uniforms.cfg): the bits a specialised
 * fragment shader takes as constants. A zero word is data the shader keeps reading from the
 * uniform block (fog parameters, indirect matrices and scales, texture sizes, z bias); a partial
 * word keeps only its structural fields (GENMODE: TEV and indirect stage counts; alpha compare:
 * functions and logic, not the references; fog: projection and function; z texturing: format and
 * operation; word 94: which texgens have a q to divide by). Shared by gx_tev.c (fzgx_tev_spec_key) and src/tools/tev_spec.py, which reads the
 * literals below in order: no other hexadecimal literal may appear in this file.
 */
    0x00073C00u, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FF0000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    0x0000000Fu, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu,
    0x00FFFFFFu, 0x00FFFFFFu, 0x00FFFFFFu, 0x00000000u, 0x00000000u, 0x00FFFFFFu,
    0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
    0x00000000u, 0x00000000u, 0x00000000u, 0x0000000Fu, 0x000000FFu, 0x00000000u,
