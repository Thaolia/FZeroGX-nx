/*
 * Specialisation key of the XF uniform words (fzgx_xf_uniforms.w): {word, mask} pairs, in key
 * order, of the words a specialised vertex shader takes as constants. Every other word (matrices,
 * projection, material and ambient colours, lights, the 16:9 scale, the point size) stays data the
 * shader reads from the uniform block. Shared by gx_xf.c (fzgx_xf_spec_key) and
 * src/tools/tev_spec.py, which reads the pairs in order.
 *
 * A word with a partial mask (the counts, the dual transform controls, VCD low) is read by the shader only in the masked
 * bits: a specialised shader gets just those bits, as a constant, so the code of what is off folds away. A read of
 * other bits of such a word in gx_xf_core.inc would get zeros there: widen the mask first.
 */
    {745u, 0x00000003u}, /* XF 0x1009 */
    {750u, 0xFFFFFFFFu}, /* XF 0x100E */
    {751u, 0xFFFFFFFFu}, /* XF 0x100F */
    {752u, 0xFFFFFFFFu}, /* XF 0x1010 */
    {753u, 0xFFFFFFFFu}, /* XF 0x1011 */
    {754u, 0x00000001u}, /* XF 0x1012 */
    {774u, 0xFFFFFFFFu}, /* XF 0x1026 */
    {799u, 0x0000000Fu}, /* XF 0x103F */
    {800u, 0xFFFFFFFFu}, /* XF 0x1040 */
    {801u, 0xFFFFFFFFu}, /* XF 0x1041 */
    {802u, 0xFFFFFFFFu}, /* XF 0x1042 */
    {803u, 0xFFFFFFFFu}, /* XF 0x1043 */
    {804u, 0xFFFFFFFFu}, /* XF 0x1044 */
    {805u, 0xFFFFFFFFu}, /* XF 0x1045 */
    {806u, 0xFFFFFFFFu}, /* XF 0x1046 */
    {807u, 0xFFFFFFFFu}, /* XF 0x1047 */
    {816u, 0x0000013Fu}, /* XF 0x1050 */
    {817u, 0x0000013Fu}, /* XF 0x1051 */
    {818u, 0x0000013Fu}, /* XF 0x1052 */
    {819u, 0x0000013Fu}, /* XF 0x1053 */
    {820u, 0x0000013Fu}, /* XF 0x1054 */
    {821u, 0x0000013Fu}, /* XF 0x1055 */
    {822u, 0x0000013Fu}, /* XF 0x1056 */
    {823u, 0x0000013Fu}, /* XF 0x1057 */
    {824u, 0x0001E000u}, /* CP VCD low: which colours the vertices carry */
    {825u, 0xFFFFFFFFu}, /* the light loop bound */
