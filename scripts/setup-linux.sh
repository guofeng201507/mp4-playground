#!/usr/bin/env bash
# 准备 Linux 下 SL6801 工具链：只安装依赖、编译 smtlink_dump、配置 udev 权限。
# 本脚本不与播放器通信，不读写任何闪存。
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS_DIR="$ROOT_DIR/tools"
mkdir -p "$TOOLS_DIR"

if ! command -v apt-get >/dev/null 2>&1; then
  echo "本脚本针对 Debian/Ubuntu (apt-get)。其它发行版请手动安装: gcc make git libusb-1.0-devel python3-arm-none-eabi 等。" >&2
  exit 1
fi

echo "==> 安装编译依赖（可能需要输入 sudo 密码）"
sudo apt-get update
sudo apt-get install -y gcc make git pkg-config libusb-1.0-0-dev gcc-arm-none-eabi python3-venv python3-pil

echo "==> 配置 udev 规则（301a:2800 bootloader / 301a:2801 卡读，免 sudo 访问）"
sudo tee /etc/udev/rules.d/80-smtlink.rules >/dev/null <<'EOF'
SUBSYSTEMS=="usb", ATTRS{idVendor}=="301a", ATTRS{idProduct}=="2800", MODE="0666", TAG+="uaccess"
SUBSYSTEMS=="usb", ATTRS{idVendor}=="301a", ATTRS{idProduct}=="2801", MODE="0666", TAG+="uaccess"
EOF
sudo udevadm control --reload-rules
sudo udevadm trigger

echo "==> 拉取并编译 smartlink_flash"
if [ ! -d "$TOOLS_DIR/smartlink_flash/.git" ]; then
  git clone https://github.com/ilyakurdyukov/smartlink_flash.git "$TOOLS_DIR/smartlink_flash"
fi
make -C "$TOOLS_DIR/smartlink_flash"

echo
echo "完成。工具位于: $TOOLS_DIR/smartlink_flash/smtlink_dump"
echo "查看 USB 枚举: lsusb | grep -i 301a"
echo "下一步（只读备份）: ./scripts/dump-readonly.sh"
