#!/usr/bin/env python3
"""RISC-Wind C compiler driver for picolibc's Meson build.

The C frontend is clang targeting riscv64-unknown-elf (used only to produce
LLVM IR).  Wind's LLVM backend (windllc-llvm) then selects WindAssembly and
windasm assembles a relocatable RWINDOBJ object.
"""
from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
PICOLIBC_ROOT = SCRIPT_DIR.parent


def find_wind_root() -> Path:
    env = os.environ.get("WIND_ROOT")
    if env:
        return Path(env).resolve()
    for candidate in [PICOLIBC_ROOT.parent.parent, Path.cwd(), *Path.cwd().parents]:
        if (candidate / "Compiler" / "llvm" / "build" / "windllc-llvm.exe").exists():
            return candidate.resolve()
    return PICOLIBC_ROOT.parent.parent.resolve()


WIND_ROOT = find_wind_root()


def find_tool(env_name: str, names: list[str], candidates: list[Path]) -> str:
    env = os.environ.get(env_name)
    if env:
        return env
    for name in names:
        found = shutil.which(name)
        if found:
            return found
    for candidate in candidates:
        if candidate.exists():
            return str(candidate)
    raise SystemExit(f"windcc: cannot find tool {names[0]} (set {env_name})")


CLANG = find_tool("WIND_CLANG", ["clang"], [])
WINDLLC = find_tool(
    "WIND_LLVM_WINDLLC",
    ["windllc-llvm"],
    [WIND_ROOT / "Compiler" / "llvm" / "build" / "windllc-llvm.exe"],
)
WINDASM = find_tool(
    "WIND_WINDASM",
    ["windasm"],
    [WIND_ROOT / "build" / "windasm.exe"],
)
WINDLD = find_tool(
    "WIND_WINDLD",
    ["windld"],
    [WIND_ROOT / "build" / "windld.exe"],
)


def find_picolibc_build() -> Path | None:
    env = os.environ.get("WIND_PICOLIBC_BUILD")
    if env:
        return Path(env).resolve()
    candidates = [
        PICOLIBC_ROOT.parent / "picolibc-build",
        PICOLIBC_ROOT / "build",
    ]
    for candidate in candidates:
        if (candidate / "libc.a").exists():
            return candidate.resolve()
    return None


def split_output(args: list[str]):
    output = None
    rest: list[str] = []
    i = 0
    while i < len(args):
        a = args[i]
        if a == "-o" and i + 1 < len(args):
            output = args[i + 1]
            i += 2
        elif a.startswith("-o") and len(a) > 2:
            output = a[2:]
            i += 1
        else:
            rest.append(a)
            i += 1
    return output, rest


def is_info_query(arg: str) -> bool:
    return arg in (
        "--version",
        "-v",
        "-dumpmachine",
        "-dumpversion",
        "-print-search-dirs",
        "--print-multi-lib",
        "-print-sysroot",
        "-dumpspecs",
    )


def handle_info(args: list[str]) -> int | None:
    if len(args) == 1 and args[0] in ("--version", "-v", "-dumpversion", "-dumpmachine", "-print-search-dirs", "--print-multi-lib", "-print-sysroot", "-dumpspecs"):
        query = args[0]
    elif len(args) == 1 and is_info_query(args[0]):
        query = args[0]
    else:
        return None
    if query == "-dumpmachine":
        print("wind-unknown-none")
        return 0
    if query == "-dumpversion":
        out = subprocess.run(
            [CLANG, "--target=riscv64-unknown-elf", "-dumpversion"],
            capture_output=True,
            text=True,
        )
        sys.stdout.write(out.stdout)
        return out.returncode
    if query == "-print-search-dirs":
        print(f"install: {SCRIPT_DIR}")
        print("programs: =")
        print("libraries: =")
        return 0
    if query == "--print-multi-lib":
        print(".;")
        return 0
    if query == "-print-sysroot":
        print("")
        return 0
    if query == "-dumpspecs":
        return 0
    # --version / -v
    return subprocess.run([CLANG, "--version"]).returncode if query == "--version" else subprocess.run([CLANG] + args).returncode


def temp_dir() -> Path:
    base = WIND_ROOT / ".temp"
    base.mkdir(parents=True, exist_ok=True)
    return base


def filter_compile_args(args: list[str], source: str, output: str | None):
    filtered: list[str] = []
    skip_next = False
    i = 0
    while i < len(args):
        a = args[i]
        i += 1
        if skip_next:
            skip_next = False
            continue
        if a == "-c" or a == source:
            continue
        if a == "-o":
            # output already split, normally not present
            i += 1
            continue
        if a.startswith("-o") and len(a) > 2:
            continue
        if a.startswith("-Wl,") or a in ("-nostdlib", "-nostartfiles", "-nodefaultlibs", "-shared", "-static", "-pie", "-no-pie", "-r"):
            continue
        if a in ("-T", "-L", "-l", "-lc", "-lm"):
            if a in ("-T", "-L", "-l"):
                skip_next = True
            continue
        if a.startswith("-T") or a.startswith("-L") or a.startswith("-l"):
            continue
        if a.startswith("-g"):
            continue
        if a.startswith("-ffunction-sections") or a.startswith("-fdata-sections"):
            continue
        if a in ("-MD", "-MMD", "-MP", "-MF", "-MT", "-MQ"):
            if a in ("-MF", "-MT", "-MQ"):
                filtered.append(a)
                if i < len(args):
                    filtered.append(args[i])
                    i += 1
            else:
                filtered.append(a)
            continue
        if a.startswith("-MF") or a.startswith("-MT") or a.startswith("-MQ"):
            filtered.append(a)
            continue
        filtered.append(a)
    return filtered


def clang_common_args() -> list[str]:
    args = [
        "--target=riscv64-unknown-elf",
        "-D__wind__=1",
        "-D__WIND__=1",
        # The Wind LLVM backend has no 128-bit integer operations; let
        # picolibc use its two-word fallback implementations instead.
        "-U__SIZEOF_INT128__",
        "-ffreestanding",
        "-fno-builtin",
        "-fno-stack-protector",
    ]
    resource_dir = os.environ.get("WIND_CLANG_RESOURCE_DIR")
    if resource_dir:
        args.extend(["-resource-dir", resource_dir])
    return args


def run(cmd: list[str]) -> int:
    proc = subprocess.run(cmd)
    return proc.returncode


def is_wind_assembly(source: Path) -> bool:
    try:
        text = source.read_text(encoding="utf-8", errors="ignore")[:4096]
    except OSError:
        return False
    return "@[" in text or "SADD " in text or "SSUB " in text


def write_depfile(args: list[str], source: str, output: str | None) -> None:
    depfile = None
    target = output or source
    i = 0
    while i < len(args):
        a = args[i]
        if a == "-MF" and i + 1 < len(args):
            depfile = args[i + 1]
            i += 2
            continue
        if a == "-MT" and i + 1 < len(args):
            target = args[i + 1]
            i += 2
            continue
        if a == "-MQ" and i + 1 < len(args):
            target = args[i + 1]
            i += 2
            continue
        i += 1
    if depfile:
        Path(depfile).write_text(f"{target}: {source}\n", encoding="utf-8")


def handle_relocatable_link(rest: list[str], output: str | None) -> int:
    if output is None:
        print("windcc: -o is required when linking", file=sys.stderr)
        return 1
    inputs: list[str] = []
    skip_next = False
    i = 0
    while i < len(rest):
        a = rest[i]
        i += 1
        if skip_next:
            skip_next = False
            continue
        if a in ("-T", "-L", "-l", "-MF", "-MT", "-MQ", "-Xlinker"):
            skip_next = True
            continue
        if a.startswith("-"):
            continue
        if a.endswith((".o", ".rwo", ".obj")):
            inputs.append(a)
    if len(inputs) != 1:
        print(
            f"windcc: -r linking currently expects exactly one RWINDOBJ input, got {len(inputs)}",
            file=sys.stderr,
        )
        return 1
    data = Path(inputs[0]).read_bytes()
    if len(data) < 8 or data[:8] != b"RWINDOBJ":
        print(f"windcc: input '{inputs[0]}' is not a Wind object", file=sys.stderr)
        return 1
    out_path = Path(output)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(data)
    return 0


def handle_link(rest: list[str], output: str | None) -> int:
    if output is None:
        print("windcc: -o is required when linking", file=sys.stderr)
        return 1
    build_dir = find_picolibc_build()
    nostdlib = "-nostdlib" in rest
    nostartfiles = "-nostartfiles" in rest or nostdlib
    nodefaultlibs = "-nodefaultlibs" in rest or nostdlib
    script = os.environ.get("WIND_LDSCRIPT") or str(PICOLIBC_ROOT / "scripts" / "wind.ld")
    entry = "_start"
    inputs: list[str] = []
    lib_dirs: list[str] = []
    i = 0
    while i < len(rest):
        a = rest[i]
        i += 1
        if a in ("-T",):
            if i >= len(rest):
                print("windcc: -T requires an argument", file=sys.stderr)
                return 1
            script = rest[i]
            i += 1
            continue
        if a in ("-e",):
            if i >= len(rest):
                print("windcc: -e requires an argument", file=sys.stderr)
                return 1
            entry = rest[i]
            i += 1
            continue
        if a in ("-L",):
            if i >= len(rest):
                print("windcc: -L requires an argument", file=sys.stderr)
                return 1
            lib_dirs.append(rest[i])
            i += 1
            continue
        if a.startswith("-L") and len(a) > 2:
            lib_dirs.append(a[2:])
            continue
        if a == "-l" and i < len(rest):
            a = "-l" + rest[i]
            i += 1
        if a.startswith("-l") and len(a) > 2:
            name = a[2:]
            if name == "c" and build_dir is not None:
                inputs.append(str(build_dir / "libc.a"))
            elif name == "m" and build_dir is not None:
                inputs.append(str(build_dir / "empty-libs" / "libm.a"))
            elif name == "picocrt" and build_dir is not None:
                inputs.append(str(build_dir / "picocrt" / "libcrt0.a"))
            else:
                candidates = [Path(d) / f"lib{name}.a" for d in lib_dirs]
                if build_dir is not None:
                    candidates.append(build_dir / f"lib{name}.a")
                found = next((c for c in candidates if c.exists()), None)
                if found is None:
                    print(f"windcc: cannot find library -l{name}", file=sys.stderr)
                    return 1
                inputs.append(str(found))
            continue
        if a.startswith("-"):
            continue
        inputs.append(a)

    if build_dir is None:
        print(
            "windcc: cannot locate picolibc build directory (set WIND_PICOLIBC_BUILD)",
            file=sys.stderr,
        )
        return 1
    final_inputs: list[str] = []
    if not nostartfiles:
        crt0 = build_dir / "picocrt" / "crt0-semihost.o"
        if crt0.exists():
            final_inputs.append(str(crt0))
    final_inputs.extend(inputs)
    if not nodefaultlibs:
        default_libs = [
            build_dir / "libc.a",
            build_dir / "libos" / "semihost" / "libsemihost.a",
            build_dir / "libos" / "fallback" / "libos-fallback.a",
        ]
        already = {str(Path(p).resolve()) for p in final_inputs if p.endswith(".a")}
        for lib in default_libs:
            if lib.exists() and str(lib.resolve()) not in already:
                final_inputs.append(str(lib))
    out_path = Path(output)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    cmd = [
        WINDLD,
        "-T",
        script,
        "-o",
        str(out_path),
        "-e",
        entry,
        *final_inputs,
    ]
    return run(cmd)


def main(argv: list[str]) -> int:
    args = argv[1:]
    info = handle_info(args)
    if info is not None:
        return info
    if "-Wl,--version" in args or "-Wl,-v" in args:
        print("LLD 18.0.0 (compatible with GNU linkers)")
        return 0

    output, rest = split_output(args)
    compile_only = "-c" in rest
    preprocess = any(a in ("-E", "-M", "-MM") for a in rest)

    source = None
    for a in rest:
        if a.endswith((".c", ".i", ".S", ".s")):
            source = a
    link_inputs = [a for a in rest if a.endswith((".o", ".rwo", ".obj", ".a"))]
    if not compile_only and not preprocess and source is None and link_inputs:
        if "-r" in rest:
            return handle_relocatable_link(rest, output)
        return handle_link(rest, output)
    if source is None:
        # Let clang handle stdin or unusual invocations.
        cmd = [CLANG] + clang_common_args() + rest
        if preprocess:
            return run(cmd)
        return run(cmd)

    if preprocess:
        cmd = [CLANG] + clang_common_args() + rest
        return run(cmd)

    if not compile_only:
        # Meson configuration probes (cc.compiles / cc.links).  Validate the
        # C frontend accepts the arguments and source; Wind links are handled
        # separately by the picolibc build helpers.
        check_args = filter_compile_args(rest, source, output)
        cmd = [CLANG] + clang_common_args() + check_args + ["-fsyntax-only", source]
        return run(cmd)

    if output is None:
        print("windcc: -o is required for -c", file=sys.stderr)
        return 1

    out_path = Path(output)
    out_path.parent.mkdir(parents=True, exist_ok=True)

    src_path = Path(source)
    if src_path.suffix in (".S", ".s"):
        if not is_wind_assembly(src_path):
            print(f"windcc: unsupported non-Wind assembly input {source}", file=sys.stderr)
            return 1
        write_depfile(rest, source, output)
        return run([WINDASM, "-c", source, "-o", output])

    # Remove stale output so failures don't leave an old object behind.
    try:
        out_path.unlink()
    except FileNotFoundError:
        pass

    filtered = filter_compile_args(rest, source, output)
    base = temp_dir() / (out_path.name + f".{os.getpid()}")
    ll_path = Path(str(base) + ".ll")
    asm_path = Path(str(base) + ".s")
    try:
        clang_cmd = [CLANG] + clang_common_args() + filtered + [
            "-S",
            "-emit-llvm",
            "-o",
            str(ll_path),
            source,
        ]
        if run(clang_cmd) != 0:
            return 1
        if run([WINDLLC, str(ll_path), "-o", str(asm_path)]) != 0:
            return 1
        if run([WINDASM, "-c", str(asm_path), "-o", output]) != 0:
            return 1
        return 0
    finally:
        if os.environ.get("WINDCC_KEEP") != "1":
            for p in (ll_path, asm_path):
                try:
                    p.unlink()
                except FileNotFoundError:
                    pass


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
