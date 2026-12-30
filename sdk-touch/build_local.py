"""Offline build for the local touch SDK copy (rootless arm-none-eabi-gcc 14.2.1).

Usage: python3 -I build_local.py <app dir>... [-o OUT]
Compiles ONLY aeabi.c, libc.c, overlay.c, touch menu.c from sdk-touch/src plus <app dir>/*.c.
Never touches the device; writes app.elf/app.bin/app.map/app.lst/app.json under OUT.
"""
import argparse
import json
import os
import struct
import subprocess
import sys

SDK = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(SDK)
FLASH = 0xC00000
BASE = 0xC19000
WINDOW_SIZE = 0x20000
GCC_DIR = os.path.join(ROOT, "tools", "sysroot", "usr", "bin")
LIBGCC_DIR = os.path.join(ROOT, "tools", "sysroot", "usr", "lib", "gcc", "arm-none-eabi", "14.2.1")

FLAGS = [
    "-mthumb", "-mcpu=cortex-m4", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard",
    "-Os", "-std=c11", "-ffreestanding", "-fno-builtin", "-fno-stack-protector",
    "-ffunction-sections", "-fdata-sections", "-fno-pic",
    "-fno-tree-loop-distribute-patterns", "-g", "-Wall", "-Wextra",
    "-Werror=implicit-function-declaration",
    f"-B{LIBGCC_DIR}/", f"-B{GCC_DIR}/",
]

SDK_SOURCES = ["aeabi.c", "libc.c", "overlay.c", "menu.c"]


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f"failed: {cmd[0]}")
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def elf_symbols(path):
    d = open(path, "rb").read()
    shoff, = struct.unpack_from("<I", d, 0x20)
    shentsize, shnum = struct.unpack_from("<HH", d, 0x2E)
    secs = [struct.unpack_from("<IIIIIIIIII", d, shoff + i * shentsize) for i in range(shnum)]
    out = {}
    for s in secs:
        if s[1] != 2:
            continue
        strtab = secs[s[6]]
        for o in range(s[4], s[4] + s[5], 16):
            name, value, _size, _info, _other, shndx = struct.unpack_from("<IIIBBH", d, o)
            if name and shndx:
                n = d[strtab[4] + name:d.index(0, strtab[4] + name)].decode()
                out[n] = value
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("apps", nargs="+")
    ap.add_argument("-o", "--out", default=os.path.join(SDK, "build"))
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    inc = os.path.join(SDK, "include")
    gcc = os.path.join(GCC_DIR, "arm-none-eabi-gcc")

    objs = []
    patches = json.load(open(os.path.join(SDK, "patches.json")))
    for app in map(os.path.abspath, a.apps):
        od = os.path.join(out, "obj", os.path.basename(app))
        os.makedirs(od, exist_ok=True)
        for f in sorted(os.listdir(app)):
            if f.endswith(".c"):
                obj = os.path.join(od, f[:-2] + ".o")
                run([gcc, *FLAGS, "-I", inc, "-I", app, "-c", os.path.join(app, f), "-o", obj])
                objs.append(obj)
    sdk_obj_dir = os.path.join(out, "obj", "sdk_local")
    os.makedirs(sdk_obj_dir, exist_ok=True)
    for f in SDK_SOURCES:
        obj = os.path.join(sdk_obj_dir, f[:-2] + ".o")
        run([gcc, *FLAGS, "-I", inc, "-c", os.path.join(SDK, "src", f), "-o", obj])
        objs.append(obj)

    elf = os.path.join(out, "app.elf")
    binf = os.path.join(out, "app.bin")
    roots = [p["target"] for p in patches]
    keep = [f"-Wl,-e,{roots[0]}"] + [f"-Wl,-u,{r}" for r in roots[1:]]
    run([gcc, *FLAGS, *objs, "-nostdlib", "-T", os.path.join(SDK, "app.ld"), *keep,
         "-Wl,--gc-sections", f"-Wl,-Map={os.path.join(out, 'app.map')}", "-lgcc", "-o", elf])
    objcopy = os.path.join(GCC_DIR, "arm-none-eabi-objcopy")
    objdump = os.path.join(GCC_DIR, "arm-none-eabi-objdump")
    run([objcopy, "-O", "binary", "--only-section=.text", elf, binf])
    with open(os.path.join(out, "app.lst"), "w") as f:
        f.write(run([objdump, "-d", "-S", elf]))

    syms = elf_symbols(elf)
    size = os.path.getsize(binf)
    assert size <= WINDOW_SIZE, f"app.bin {size:#x} exceeds window {WINDOW_SIZE:#x}"
    menu_span = syms["__fw_menu_end"] - syms["__fw_menu_start"]
    assert menu_span % 12 == 0, f"bad .fw_menu size {menu_span}"
    hook_addr = syms["hook_home_create"] & ~1
    assert BASE <= hook_addr < BASE + WINDOW_SIZE, f"hook addr {hook_addr:#x} out of window"

    resolved = []
    for p in patches:
        t = syms[p["target"]]
        assert BASE <= (t & ~1) < BASE + WINDOW_SIZE
        resolved.append(dict(bl_at=p["bl_at"], target=f"{t & ~1:#x}", symbol=p["target"],
                             expect=p.get("expect")))
    info = dict(bin=os.path.basename(binf), load=f"{BASE:#x}", flash_offset=f"{BASE - FLASH:#x}",
                size=size, patches=resolved,
                fw_menu_items=menu_span // 12, fw_menu_bytes=menu_span,
                hook_home_create=f"{hook_addr:#x}")
    with open(os.path.join(out, "app.json"), "w") as f:
        json.dump(info, f, indent=1)
    print(json.dumps(info, indent=1))


if __name__ == "__main__":
    main()
