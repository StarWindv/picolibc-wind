#!/usr/bin/env python3
"""Archive driver for Wind RWINDOBJ objects.

Delegates to an LLVM/GNU ar capable of storing arbitrary object payloads.
"""
from __future__ import annotations

import os
import shutil
import subprocess
import sys
from pathlib import Path


def find_ar() -> str:
    env = os.environ.get("WIND_AR")
    if env:
        return env
    for candidate in ["llvm-ar", "ar"]:
        found = shutil.which(candidate)
        if found:
            return found
    raise SystemExit("wind-ar: cannot find llvm-ar or ar")


def prepare_archive(args: list[str]) -> None:
    """Start fresh archives when invoked with the ar `c` operation.

    Meson always names the complete member list on each static-library link
    using `csrD`.  GNU/LLVM ar keeps stale members that are no longer listed,
    which is especially confusing when a machine source overrides a fake one.
    """
    if not args:
        return
    op = args[0].lstrip("-")
    if "c" not in op or len(args) < 2:
        return
    try:
        Path(args[1]).unlink()
    except FileNotFoundError:
        pass


if __name__ == "__main__":
    args = sys.argv[1:]
    prepare_archive(args)
    raise SystemExit(subprocess.run([find_ar()] + args).returncode)
