"""Host tests for src/tools/abi_check.py (classifying GCC's -Wlto-type-mismatch output),
src/tools/wrap_trace.py (the call tracer's assembly) and src/tools/link_game.py (split objects)."""
import io
import sys
import unittest
from contextlib import redirect_stdout
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / "src" / "tools"))
sys.path.insert(0, str(HERE / "src"))
import abi_check  # noqa: E402
import wrap_trace  # noqa: E402
import link_game  # noqa: E402


def block(decl_file, decl_line, sym, decl_text, def_file, def_line, note, def_text):
    return (f"{decl_file}:{decl_line}:13: warning: type of '{sym}' does not match original declaration "
            f"[-Wlto-type-mismatch]\n   {decl_line} | {decl_text}\n      |             ^\n"
            f"{def_file}:{def_line}:6: note: {note}\n   {def_line} | {def_text}\n      |      ^\n"
            f"{def_file}:{def_line}:6: note: '{sym}' was previously declared here\n")


class LinkGameTests(unittest.TestCase):
    def test_scaffold_names(self):
        self.assertTrue(link_game.is_scaffold_name("fn_1_ECC__fzgx_obj_lbl_1_bss_960"))
        self.assertTrue(link_game.is_scaffold_name("fn_1_E9CFC__lbl_1_bss_7C584__fzgx_offset_1FC"))
        self.assertTrue(link_game.is_scaffold_name("fn_1_ECC__lbl_1_bss_968"))  # no fzgx marker
        self.assertFalse(link_game.is_scaffold_name("lbl_1_bss_968"))  # the retail object itself
        self.assertFalse(link_game.is_scaffold_name("fzgx_pool_init_fzgx_obj_lbl_3_data_11D4"))
        self.assertFalse(link_game.is_scaffold_name("fn_1_ECC"))


class AbiCheckTests(unittest.TestCase):
    def kinds(self, log):
        return {r["sym"]: r["kind"] for r in abi_check.classify(log)}

    def test_struct_by_value_against_pointer(self):
        log = block("a.c", 95, "f", "extern void f(Color);", "b.c", 37, "type mismatch in parameter 1",
                    "void f(u32 *arg0) {")
        self.assertEqual(self.kinds(log)["f"], "struct_by_value")

    def test_first_note_is_not_the_worst(self):
        # GCC names the return type only; the parameters hold the real breakage.
        log = block("a.c", 97, "fog", "extern u32 fog(u32, void *, f32, f32);", "b.c", 11,
                    "return value type mismatch",
                    "void fog(GXFogType type, f32 startz, f32 endz, f32 nearz, f32 farz, GXColor color) {")
        self.assertEqual(self.kinds(log)["fog"], "pointer")

    def test_function_pointer_object(self):
        # An object holding a function pointer is data, not a function: what matters is its storage.
        log = (block("m.c", 152, "cb", "extern void (*cb)(MoviePlayer *);", "d.c", 13, "type mismatch",
                     "__declspec(section \".data\") uptr cb __attribute__((aligned(32)));")
               + block("m.c", 153, "cb4", "extern s32 (*cb4)(MoviePlayer *);", "d.c", 14, "type mismatch",
                       "u32 cb4;")
               + block("m.c", 154, "tbl", "extern void (*tbl[4])(void);", "d.c", 15, "type mismatch",
                       "u32 tbl[4];")
               + block("m.c", 155, "cb2", "extern void (*cb2)(Foo *);", "d.c", 16, "type mismatch",
                       "void (*cb2)(Bar *) = 0;"))
        kinds = self.kinds(log)
        self.assertEqual(kinds["cb"], "benign")
        self.assertEqual(kinds["cb4"], "pointer_storage")
        self.assertEqual(kinds["tbl"], "pointer_storage")
        self.assertEqual(kinds["cb2"], "benign")

    def test_value_expected_from_a_void_function(self):
        # MWCC left r3 in place through a void wrapper that tail-calls a hook; AArch64 does not.
        log = (block("a.c", 1, "alloc", "extern u32 alloc(u32);", "b.c", 2, "return value type mismatch",
                     "void alloc(u32 lab_unused0) {")
               + block("a.c", 3, "f", "extern void f(int);", "b.c", 4, "return value type mismatch",
                       "s32 f(int x) {"))
        kinds = self.kinds(log)
        self.assertEqual(kinds["alloc"], "void_return")
        self.assertEqual(kinds["f"], "benign")  # a caller that ignores the value loses nothing

    def test_value_used_from_a_void_function_in_sources(self):
        # GCC's LTO merging is silent when only the return type differs: the sources are scanned.
        sources = {
            "load.c": "void alloc(u32 size) {\n    hook();\n}\nvoid quiet(int a) {\n}\n",
            "mat.c": "extern u32 alloc(u32);\nextern u32 quiet(int);\nvoid f(void) {\n"
                     "    table = alloc(n * 48);\n    quiet(1);\n}\n",
        }
        rows = abi_check.void_value_uses(sources)
        self.assertEqual([(r["sym"], r["decl"], r["def"], r["kind"]) for r in rows],
                         [("alloc", "mat.c:4", "load.c:1", "void_return")])

    def test_function_taking_a_function_pointer_is_a_function(self):
        log = block("a.c", 1, "reg", "extern void reg(void (*cb)(int), Color c);", "b.c", 2,
                    "type mismatch in parameter 2", "void reg(void (*cb)(int), u32 *c) {")
        self.assertEqual(self.kinds(log)["reg"], "struct_by_value")

    def test_pointer_against_pointer_wide_integer_is_benign(self):
        log = block("a.c", 1, "g", "extern void g(uptr);", "b.c", 2, "type mismatch in parameter 1",
                    "void g(void *p) {")
        self.assertEqual(self.kinds(log)["g"], "benign")

    def test_float_double_and_widths(self):
        log = (block("a.c", 1, "h", "extern f64 h(f32);", "b.c", 2, "type mismatch in parameter 1",
                     "f64 h(f64 angle) {")
               + block("a.c", 3, "k", "extern void k(u16);", "b.c", 4, "type mismatch in parameter 1",
                       "void k(u32 v) {"))
        kinds = self.kinds(log)
        self.assertEqual(kinds["h"], "float_double")
        self.assertEqual(kinds["k"], "benign")

    def test_missing_arguments_and_data(self):
        log = (block("a.c", 1, "m", "extern void m(int a);", "b.c", 2, "type mismatch in parameter 2",
                     "void m(int a, int b) {")
               + "t.h:107:11: warning: type of 'tbl' does not match original declaration [-Wlto-type-mismatch]\n"
                 "  107 | extern u8 tbl[0x18];\n      |           ^\n"
                 "d.c:188:50: note: 'tbl' was previously declared here\n  188 | Data_tbl tbl = {\n")
        kinds = self.kinds(log)
        self.assertEqual(kinds["m"], "arg_count")
        self.assertEqual(kinds["tbl"], "data")

    def test_pointer_over_four_bytes(self):
        def data(sym, decl, defn):
            return (f"a.h:1:11: warning: type of '{sym}' does not match original declaration [-Wlto-type-mismatch]\n"
                    f"    1 | {decl}\n      |           ^\n"
                    f"d.c:9:33: note: '{sym}' was previously declared here\n    9 | {defn}\n")
        log = (data("p", "extern Entry *p;", '__declspec(section ".sdata") u8 p[4] __attribute__((aligned(4)));')
               + data("q", "extern void *q[];", "u32 q[6];")
               + data("r", "extern Entry *r;", "u8 r[8];")
               + data("s", "extern u32 s;", "Entry *s;"))
        kinds = self.kinds(log)
        self.assertEqual(kinds["p"], "pointer_storage")
        self.assertEqual(kinds["q"], "pointer_storage")
        self.assertEqual(kinds["r"], "data")  # room for the pointer
        self.assertEqual(kinds["s"], "data")

    def test_multiline_declaration(self):
        log = block("a.c", 1, "n", "extern void n(void *stream, const char *name, int offset,", "b.c", 2,
                    "type mismatch in parameter 1", "void n(uptr a, u32 b, u32 c, u32 d) {")
        self.assertEqual(self.kinds(log)["n"], "pointer")  # const char * against u32


class WrapTraceTests(unittest.TestCase):
    def test_one_wrapper_per_name(self):
        out = io.StringIO()
        with redirect_stdout(out):
            self.assertEqual(wrap_trace.main(["GXSetFog fn_800725DC", "GXSetFog"]), 0)
        text = out.getvalue()
        self.assertEqual(text.count("\nWRAP "), 2)
        self.assertIn("WRAP fn_800725DC", text)
        self.assertIn("b __real_\\name", text)

    def test_rejects_bad_names(self):
        with redirect_stdout(io.StringIO()):
            self.assertEqual(wrap_trace.main(["bad-name"]), 2)
            self.assertEqual(wrap_trace.main([]), 2)


if __name__ == "__main__":
    unittest.main()
