#!/usr/bin/env python3
"""Prints the include and define flags third_party/uam's own sources are compiled with (from the compile_commands.json of
its meson build directory), so that the port's wrapper (src/platform/uamc/uam_compile.cpp) sees its headers the same way.

    python3 -I src/tools/uam_cflags.py BUILD_DIR
"""
import json
import os
import shlex
import sys


def main():
    build = sys.argv[1]
    with open(os.path.join(build, "compile_commands.json")) as f:
        commands = json.load(f)
    for entry in commands:
        if entry["file"].replace("\\", "/").endswith("source/main.cpp"):
            out = []
            for arg in shlex.split(entry["command"]):
                if arg.startswith("-I"):
                    path = arg[2:]
                    out.append("-I" + (path if os.path.isabs(path) else os.path.normpath(os.path.join(entry["directory"], path))))
                elif (arg.startswith("-D") or arg.startswith("-std=")) and not any(c in arg for c in " \"'"):
                    out.append(arg)   # a define with a space or a quote (the version string) would not survive the shell
            print(" ".join(out))
            return 0
    print("uam_cflags: source/main.cpp not found in %s" % build, file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
