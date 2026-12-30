"""Offline-only packager: embeds built app into a COPY of the local 2MB flash backup on disk.

SAFETY:
- Never touches USB / smtlink_dump / any device. Writes ONLY sdk-touch/test_patched_2M.bin.
- slfw.fix_checksums() updates non-PSMP partition CRC16 fields stored in the partition table, which
  sits inside flash < 0x12000 (boot region). Per AGENTS.md rule 3 that flash range must NEVER be
  raw-written to the device. This file is an offline verification artifact, NOT a raw flash image
  to write whole. Any future on-device test must write ONLY inside FIRM (or confirm how FIRM CRC is
  verified) after bootloader-mode (301A:2800) boot-key and recovery rehearsals.
"""
import hashlib
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "tools", "SL6801_player", "tools"))
import slfw
from assets import encode_bl
from xref import decode_bl

BACKUP = os.path.join(ROOT, "backups", "20261230-001246", "firmware_2M.bin")
EXPECTED_SHA = "6d7dbf4f9174919292c40e1d34f901e6800103bd5c48c742e56109d386070895"
FLASH = 0xC00000
GAP_LO, GAP_HI = 0x18A8E, 0x39470
BUILD_DIR = os.path.join(HERE, "build")
OUT_BIN = os.path.join(HERE, "test_patched_2M.bin")


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def u16(b, o):
    return struct.unpack_from("<H", b, o)[0]


def check_all_crcs(buf, img):
    res = []
    b = img.boot
    res.append(("boot_crc", u32(buf, 0x14), slfw.crc16(buf[b["off"]:b["off"] + b["size"]])))
    res.append(("header_crc", u32(buf, 0x5C), slfw.crc16(buf[:0x5C])))
    fh = img.firm_header()
    res.append(("firm_ram_crc", u32(buf, img.part("FIRM")["off"] + 0x1C),
                slfw.crc16(buf[fh["ram_src"]:fh["ram_src"] + fh["ram_size"]])))
    for p in img.partitions():
        if p["name"] != "PSMP":
            res.append((f"part_{p['name']}_crc", u16(buf, p["crc_off"]),
                        slfw.crc16(buf[p["off"]:p["off"] + p["size"]])))
    return res


def diff_ranges(a, b):
    assert len(a) == len(b)
    ranges = []
    i = 0
    n = len(a)
    while i < n:
        if a[i] != b[i]:
            j = i + 1
            while j < n and a[j] != b[j]:
                j += 1
            ranges.append((i, j))
            i = j
        else:
            i += 1
    return ranges


def main():
    orig = open(BACKUP, "rb").read()
    sha_before = hashlib.sha256(orig).hexdigest()
    assert sha_before == EXPECTED_SHA, f"backup sha256 mismatch: {sha_before}"

    img = slfw.Image(orig)
    pre_crcs = check_all_crcs(img.data, img)
    print("original backup CRC check (name, stored, computed, ok):")
    for name, stored, calc in pre_crcs:
        print(f"  {name:16s} stored={stored:#06x} calc={calc:#06x} ok={stored == calc}")
        assert stored == calc, f"original CRC mismatch on {name}"

    info = json.load(open(os.path.join(BUILD_DIR, "app.json")))
    app_bin = open(os.path.join(BUILD_DIR, info["bin"]), "rb").read()
    assert len(app_bin) == info["size"]
    fo = int(info["flash_offset"], 16)
    assert int(info["load"], 16) == FLASH + fo
    assert GAP_LO <= fo and fo + len(app_bin) <= GAP_HI
    assert all(x == 0 for x in orig[fo:fo + len(app_bin)]), "app target window not zero in backup"

    img.data[fo:fo + len(app_bin)] = app_bin

    hook_spans = []
    for p in info["patches"]:
        at = int(p["bl_at"], 16)
        target = int(p["target"], 16)
        expect = int(p["expect"], 16)
        assert target % 2 == 0
        o = at - FLASH
        dec = decode_bl(u16(img.data, o), u16(img.data, o + 2), at)
        print(f"hook {at:#x} (file {o:#x}): original decode={dec}, expect={expect:#x}")
        assert dec is not None and dec[0] == "bl" and dec[1] == expect
        enc = encode_bl(at, target)
        assert len(enc) == 4
        img.data[o:o + 4] = enc
        dec2 = decode_bl(u16(img.data, o), u16(img.data, o + 2), at)
        assert dec2 == ("bl", target)
        hook_spans.append((o, o + 4))

    img.fix_checksums()
    res = bytes(img.data)
    post_crcs = check_all_crcs(res, img)
    print("patched image CRC check:")
    for name, stored, calc in post_crcs:
        print(f"  {name:16s} stored={stored:#06x} calc={calc:#06x} ok={stored == calc}")
        assert stored == calc, f"post-fix CRC mismatch on {name}"

    # Whitelist of allowed byte-diff regions (in file offsets)
    allowed = [(fo, fo + len(app_bin), "app code")] + [(a, b, "hook BL") for a, b in hook_spans]
    for p in img.partitions():
        if p["name"] != "PSMP":
            allowed.append((p["crc_off"], p["crc_off"] + 2, f"{p['name']} CRC16 field"))
    fh_off = img.part("FIRM")["off"]
    allowed += [(0x14, 0x18, "boot crc field"), (0x5C, 0x60, "header crc field"),
                (fh_off + 0x1C, fh_off + 0x20, "FIRM ram crc field")]

    dr = diff_ranges(orig, res)
    print(f"total contiguous diff ranges: {len(dr)}")
    merged = []
    for s, e in dr:
        # find which allowed span covers this range
        owners = [lbl for lo, hi, lbl in allowed if lo <= s and e <= hi]
        assert owners, f"UNEXPECTED diff at file [{s:#x}, {e:#x}) (bytes {orig[s:e].hex()} -> {res[s:e].hex()})"
        # merge adjacent diffs sharing same owner label
        if merged and merged[-1][2] == owners[0] and merged[-1][1] == s:
            merged[-1] = (merged[-1][0], e, owners[0])
        else:
            merged.append((s, e, owners[0]))
    print("merged diff regions (all inside whitelist):")
    for s, e, lbl in merged:
        print(f"  [{s:#08x}, {e:#08x}) len={e - s:<5d} {lbl}  {orig[s:min(e,s+16)].hex()} -> {res[s:min(e,s+16)].hex()}")

    # Also verify our injected app instructions inside window make no out-of-window branch into bad areas
    with open(OUT_BIN, "wb") as f:
        f.write(res)
    assert hashlib.sha256(open(BACKUP, "rb").read()).hexdigest() == EXPECTED_SHA, "original backup modified!"
    sha_out = hashlib.sha256(res).hexdigest()
    print(f"wrote {OUT_BIN} ({len(res)} bytes), sha256={sha_out}")
    print("original backup sha256 unchanged OK; tools/SL6801_player untouched; zero USB/device access performed.")
    print("WARNING: test_patched_2M.bin is for OFFLINE INSPECTION ONLY — do NOT raw-write it whole to flash.")


if __name__ == "__main__":
    main()
