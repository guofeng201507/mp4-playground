#!/usr/bin/env bash
# 只读固件备份脚本（Smartlink SL6801）
# 保护设计：
#   - 只调用 inquiry / flash_id / read_flash，绝不调用 write/erase/exec/init(在卡读模式)。
#   - 默认要求处于 bootloader 模式 (301a:2800)；卡读模式需显式 --card-reader（此时不加 init）。
#   - 只卸载 SMTLINK 卡读器对应的分区挂载点，绝不格式化或写入块设备。
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DUMP_BIN="$ROOT_DIR/tools/smartlink_flash/smtlink_dump"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/backups/$(date +%Y%m%d-%H%M%S)}"
MODE="bootloader"
SIZE="${SIZE:-2M}"

if [ "${1:-}" = "--card-reader" ]; then
  MODE="card-reader"
fi

if [ ! -x "$DUMP_BIN" ]; then
  echo "找不到 $DUMP_BIN，请先运行 ./scripts/setup-linux.sh" >&2
  exit 1
fi

echo "==> 当前 301a 设备列表："
if ! lsusb | grep -i "301a"; then
  echo "未检测到 301a 设备。请检查连接；bootloader 模式需关机后按住引导键再插 USB。" >&2
  exit 1
fi

if [ "$MODE" = "bootloader" ]; then
  if ! lsusb | grep -i "301a:2800"; then
    echo "未检测到 301a:2800 (bootloader)。当前不是刷机引导模式，脚本退出以免误操作卡读模式。" >&2
    exit 1
  fi
  ID_ARG=()
  INIT_ARG=(init)
else
  if ! lsusb | grep -i "301a:2801"; then
    echo "未检测到 301a:2801 (卡读模式)。" >&2
    exit 1
  fi
  ID_ARG=(--id 301a:2801)
  INIT_ARG=()
fi

# 若 SMTLINK 存储设备有分区被自动挂载，卸载它们（只 unmount，不格式化）
mapfile -t PARTS < <(lsblk -nrpo NAME,MODEL,MOUNTPOINT 2>/dev/null | awk '$2 ~ /SMTLINK/ && $3 != "" {print $1}')
for part in "${PARTS[@]:-}"; do
  [ -z "$part" ] && continue
  echo "==> 卸载已挂载分区 $part（仅卸载文件系统）"
  if command -v udisksctl >/dev/null 2>&1; then
    udisksctl unmount -b "$part" || sudo umount "$part"
  else
    sudo umount "$part"
  fi
done

mkdir -p "$OUT_DIR"
echo "==> 输出目录: $OUT_DIR"
echo "==> 读取 flash_id"
"$DUMP_BIN" "${ID_ARG[@]}" "${INIT_ARG[@]}" flash_id

echo "==> 读取 $SIZE 闪存（只读，可能需要几十秒）"
"$DUMP_BIN" "${ID_ARG[@]}" "${INIT_ARG[@]}" read_flash 0 "$SIZE" "$OUT_DIR/firmware_${SIZE}.bin"

cd "$OUT_DIR"
sha256sum "firmware_${SIZE}.bin" > SHA256SUMS.txt
sync
echo "==> 完成。备份与校验和位于: $OUT_DIR"
ls -lh "$OUT_DIR"
echo "提示：请复制一份到安全位置（如 U 盘/云盘）再考虑任何后续修改。"
