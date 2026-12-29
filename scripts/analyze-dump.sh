#!/usr/bin/env bash
# 离线分析固件 dump（只读）：分区布局、固件版本号、关键设备节点、资源解包。
# 本脚本不连接播放器、不读写 flash，只读取本地备份文件的一份只读副本。
#
# 用法:
#   ./scripts/analyze-dump.sh [dump文件] [输出目录]
#   不给 dump 文件时自动取 backups/ 下最新的 firmware_*.bin。
#   依赖 tools/SL6801_player（缺失时自动浅克隆），以及带 Pillow 的 Python 3。
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SLP_DIR="$ROOT_DIR/tools/SL6801_player"

usage() {
  echo "用法: $0 [dump文件] [输出目录]" >&2
  echo "  未给 dump 文件时自动使用 backups/ 下最新的 firmware_*.bin" >&2
}

if [ ! -f "$SLP_DIR/tools/slfw.py" ]; then
  echo "==> 拉取 dbrant/SL6801_player（只读取其 tools/ 脚本，不执行其刷机相关代码）"
  mkdir -p "$ROOT_DIR/tools"
  git clone --depth 1 https://github.com/dbrant/SL6801_player.git "$SLP_DIR"
fi
SLP_TOOLS="$SLP_DIR/tools"

PY=""
for cand in python3 "$ROOT_DIR/.venv/bin/python" "$SLP_DIR/.venv/bin/python"; do
  if command -v "$cand" >/dev/null 2>&1 && "$cand" -I -c 'import PIL' >/dev/null 2>&1; then
    PY="$cand"
    break
  fi
done
if [ -z "$PY" ]; then
  echo "==> 未找到带 Pillow 的 Python，创建本地 venv 并安装 pillow（不改系统环境）"
  python3 -m venv "$ROOT_DIR/.venv"
  "$ROOT_DIR/.venv/bin/pip" install -q pillow
  PY="$ROOT_DIR/.venv/bin/python"
fi

DUMP="${1:-}"
if [ -z "$DUMP" ]; then
  DUMP="$(ls -t "$ROOT_DIR"/backups/*/firmware_*.bin 2>/dev/null | head -n1 || true)"
fi
if [ -z "$DUMP" ] || [ ! -f "$DUMP" ]; then
  usage
  exit 1
fi

OUT_DIR="${2:-$ROOT_DIR/analysis/$(basename "${DUMP%.*}")-$(date +%Y%m%d-%H%M%S)}"
mkdir -p "$OUT_DIR"

COPY="$OUT_DIR/firmware_copy.bin"
cp -- "$DUMP" "$COPY"
chmod a-w "$COPY"
sha256sum "$DUMP" "$COPY" | tee "$OUT_DIR/SHA256SUMS.txt"

SIZE=$(stat -c %s "$COPY")
if [ "$SIZE" -ne 2097152 ]; then
  echo "提示：dump 大小为 $SIZE 字节（SL6801 正常应为 2MB=2097152），请确认备份是否完整。" >&2
fi

echo "==> [1/5] slfw.py info：分区布局与 CRC 校验"
"$PY" -I "$SLP_TOOLS/slfw.py" "$COPY" info > "$OUT_DIR/slfw-info.txt" 2>&1 \
  && cat "$OUT_DIR/slfw-info.txt" \
  || echo "slfw.py info 失败（详见 $OUT_DIR/slfw-info.txt），继续后续步骤"

echo "==> [2/5] 查找固件版本号（yp3_x.x.xx）"
strings -a -n 4 "$COPY" \
  | grep -oE '[A-Za-z0-9]{0,12}yp3_[0-9]+(\.[0-9]+)+' \
  | sort | uniq -c | sort -rn > "$OUT_DIR/version.txt" || true
if [ -s "$OUT_DIR/version.txt" ]; then
  cat "$OUT_DIR/version.txt"
else
  echo "未找到 yp3_ 版本串，请手动在机器关于页查看版本号" | tee "$OUT_DIR/version.txt"
fi

echo "==> [3/5] 查找关键设备节点（确认 /dev/tp 触摸屏等驱动存在）"
strings -a -n 4 "$COPY" | grep -oE '/dev/[a-z0-9_]+' | sort -u > "$OUT_DIR/devnodes.txt" || true
cat "$OUT_DIR/devnodes.txt"

echo "==> [4/5] assets.py unpack：解包图片/字体/字符串/铃声（只写分析目录内的副本）"
if "$PY" -I "$SLP_TOOLS/assets.py" unpack "$COPY" "$OUT_DIR/work" > "$OUT_DIR/unpack.txt" 2>&1; then
  cat "$OUT_DIR/unpack.txt"
else
  echo "assets.py unpack 失败（详见 $OUT_DIR/unpack.txt）"
fi

echo "==> [5/5] 生成汇总报告"
"$PY" -I - "$OUT_DIR" <<'PY' | tee "$OUT_DIR/REPORT.txt"
import json, os, sys

out = sys.argv[1]
work = os.path.join(out, "work")
lines = []

for name in ("slfw-info.txt", "version.txt", "unpack.txt"):
    p = os.path.join(out, name)
    if os.path.exists(p):
        lines.append(f"===== {name} =====")
        lines.append(open(p, encoding="utf-8", errors="replace").read().rstrip())
        lines.append("")

manifest = os.path.join(work, "manifest.json")
if os.path.exists(manifest):
    m = json.load(open(manifest, encoding="utf-8"))
    lines.append("===== 资源汇总 =====")
    imgs = m.get("images", {})
    sizes = {}
    for info in imgs.values():
        k = f"{info.get('w')}x{info.get('h')}"
        sizes[k] = sizes.get(k, 0) + 1
    lines.append(f"图片: {len(imgs)} 张；尺寸分布: {dict(sorted(sizes.items()))}")
    biggest = sorted(imgs.items(), key=lambda kv: kv[1].get("w", 0) * kv[1].get("h", 0), reverse=True)[:5]
    lines.append("最大图片: " + ", ".join(f"{k}({v.get('w')}x{v.get('h')})" for k, v in biggest))
    fonts = m.get("fonts", {})
    lines.append(f"字体: {len(fonts)} 个；kind 分布: "
                 + str({k: sum(1 for f in fonts.values() if f.get('kind') == k)
                        for k in {f.get('kind') for f in fonts.values()}}))
    lines.append(f"铃声: {list(m.get('tone', {}).keys())}")

    sp = os.path.join(work, "strings.json")
    if os.path.exists(sp):
        s = json.load(open(sp, encoding="utf-8"))
        lines.append(f"界面字符串: {len(s.get('strings', []))} 条 x {len(s.get('languages', []))} 种语言 "
                     f"({', '.join(s.get('languages', []))})")

    devnodes = open(os.path.join(out, "devnodes.txt"), encoding="utf-8").read().split() \
        if os.path.exists(os.path.join(out, "devnodes.txt")) else []
    if devnodes:
        lines.append("设备节点: " + " ".join(devnodes))
        if "/dev/tp" in devnodes:
            lines.append("✓ 固件含 /dev/tp 设备节点，触摸屏驱动在该固件内")
print("\n".join(lines))
PY

echo
echo "完成。分析结果位于: $OUT_DIR"
echo "  REPORT.txt / slfw-info.txt / version.txt / unpack.txt"
echo "  work/ 解包资源（可直接打开 work/images 预览）"
echo "原始 dump 未被修改；分析只用只读副本 $COPY"
