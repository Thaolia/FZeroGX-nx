"""Tests of the probe's diagnostic classification (ptr_width in particular), of the full-compile
tool's cause sorting and of the link analysis's symbol kinds, on clang and GCC messages as they
come out. Run: python3 -I tests/test_probe_classify.py"""
import os
import sys
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "src"))
sys.path.insert(0, os.path.join(ROOT, "src", "tools"))
import compile_game  # noqa: E402
import link_game  # noqa: E402
import probe_build  # noqa: E402


class PtrWidth(unittest.TestCase):
    def width(self, msg):
        self.assertEqual(probe_build.classify(msg), "ptr_width", msg)

    def mismatch(self, msg):
        self.assertEqual(probe_build.classify(msg), "type_mismatch", msg)

    def test_scalar_pointees(self):
        self.width("incompatible pointer types assigning to 'u32 *' (aka 'unsigned int *') "
                   "from 'uptr *' (aka 'unsigned long *')")
        self.width("incompatible pointer types assigning to 'sptr *' (aka 'long *') from 's32 *' (aka 'int *')")
        self.width("incompatible pointer types assigning to 'const unsigned long *volatile' "
                   "from 'const u32[1]' (aka 'const unsigned int[1]')")

    def test_arrays_decay(self):
        self.width("incompatible pointer types initializing 'uptr *' (aka 'unsigned long *') "
                   "with an expression of type 'u32[]' (aka 'unsigned int[]')")
        self.width("incompatible pointer types passing 'uptr (*)[137]' (aka 'unsigned long (*)[137]') "
                   "to parameter of type 'u32 *' (aka 'unsigned int *')")

    def test_function_pointers(self):
        self.width("incompatible function pointer types passing 'void (uptr)' (aka 'void (unsigned long)') "
                   "to parameter of type 'ARQCallback' (aka 'void (*)(unsigned int)')")

    def test_not_a_width_mix(self):
        # same type once decayed: a typedef'd function pointer against the function itself
        self.mismatch("incompatible function pointer types assigning to 'GameModeFn' "
                      "(aka 'int (*)(struct Obj3C30 *)') from 'int (Obj3C30 *)' (aka 'int (struct Obj3C30 *)')")
        self.mismatch("incompatible pointer types passing 'u8 *' (aka 'unsigned char *') "
                      "to parameter of type 'u32 *' (aka 'unsigned int *')")
        self.mismatch("incompatible pointer types assigning to 'long long *' from 'int *'")
        self.mismatch("incompatible pointer types passing 'u32 *' (aka 'unsigned int *') "
                      "to parameter of type 'LineColor *'")

    def test_casts_unchanged(self):
        self.assertEqual(probe_build.classify("cast to smaller integer type 'u32' (aka 'unsigned int') "
                                              "from 'void *'"), "ptr_int_cast")


class CompileCauses(unittest.TestCase):
    def test_causes(self):
        c = compile_game.classify
        self.assertEqual(c("x.c:6:18: error: expected '=', ',', ';', 'asm' or '__attribute__' before ':' token"),
                         "mwcc_absolute_address")
        self.assertEqual(c("x.c:9:5: error: expected '(' before 'void'"), "inline_asm")
        self.assertEqual(c("h.h:21:42: error: expected '(' before '{' token"), "inline_asm")
        self.assertEqual(c("x.c:1:1: error: assignment to 'u32 *' from incompatible pointer type 'uptr *' "
                           "[-Wincompatible-pointer-types]"), "incompatible_pointer")
        self.assertEqual(c("x.c:1:1: error: static declaration of 'f' follows non-static declaration"),
                         "conflicting_decl")
        self.assertEqual(c("x.c:1:1: error: lvalue required as left operand of assignment"), "lvalue_cast")
        self.assertEqual(c("x.c:1:1: error: 'return' with no value, in function returning non-void"), "other")


class LinkNames(unittest.TestCase):
    def test_interior_and_tooling(self):
        self.assertTrue(link_game.INTERIOR.search("fn_1_E1A00__fzgx_offset_1E4"))
        self.assertFalse(link_game.INTERIOR.search("fn_1_E1A00"))
        for name in ("fzgx_pool_primer", "fzgx_sink", "fn_8_89B8_primer_c", "pool_f32", "fn_8_8E00_pool_color"):
            self.assertTrue(link_game.TOOLING.search(name), name)
        for name in ("lbl_1_bss_8E530", "OSReport", "fn_1_46B4", "spool_init"):
            self.assertFalse(link_game.TOOLING.search(name), name)


if __name__ == "__main__":
    unittest.main()
