# mp4-playground：一台触摸屏 MP4 播放器的固件调研与刷机记录

> 调研日期：2026-12-29。本文档由 Windows 机器上的 Qoder 会话整理，供后续在 Linux 机器上用 Qoder 继续研究时直接接手（无需依赖原会话上下文）。

## 1. 一句话结论

- 这台机器的主控基本可以确定是 **Smartlink SL6801**（芯片丝印常为 `Jointbees MP3`，深圳神州聚芯 / 深圳新聚方案，固件版本号通常以 `yp3_` 开头）。
- **刷不了 Android / 通用 Linux**：它是双核 Cortex-M4F + 片内 2MB SPI NOR 闪存的微控制器，音乐存在 TF 卡里，算力和内存跑不动通用 OS。
- **换界面、加自己的应用是可行的**（已有开源社区在做），但现有开源方案**都针对 1.8" 128×160 小屏 + 5 个实体按键**的机型；本机是**240×320 触摸屏**（2026-12-30 已从固件全屏 UI 图确认，固件为 `yp3_2.0.43` 的另一构建），**不能直接刷别人的成品固件**，否则大概率黑屏/按键无响应。
- 推荐路线：**先做完整只读备份 → 确认本机固件版本与硬件参数 → 评估在原厂固件里 hook（换资源/加应用/换界面）**，底层继续用原厂固件的解码、蓝牙、读卡驱动。风险最低的是只改资源（图标/文字/字体/主题）。

## 2. 硬件与连接指纹（已实测）

在 Windows 上连接时（通过 USB Hub，VID_2109&PID_2817）：

| 项目 | 实测值 |
|---|---|
| USB VID:PID（卡读模式） | `301A:2801`（REV_0100） |
| 总线报告描述符 | `USB2.0 Device` |
| USBSTOR 标识 | `Ven_SMTLINK&Prod_CARDREADER&Rev_1.00` |
| 序列号 | `20201111000001` |
| 挂载盘符 | `D:\`（约 270GB 总量，已用约 5.7GB） |
| 其他识别信息 | Windows 将其识别为 U 盘 + `SMTLINK CARDREADER USB Device`，**没有** MTP/WPD 模式设备 |

对比 `smartlink_flash` 官方文档：

- **SL6801**：卡读模式 `id=301a:2801`，inquiry `SMTLINK CARDREADER 1.00`，serial `20201111000001` —— **与本机完全一致**。
- **SL6801 bootloader 模式**：`301a:2800`，inquiry `SMTLINK DEVICE 2.00`，serial `20201111000001`（ROM 内置 USB 刷机模式，擦写闪存也碰不到 mask ROM）。
- **SL6806**（区分项，不是本机）：卡读模式为 `301a:2800` 且 inquiry 是带错别字的 `SSTLINK DDVICE 2.02`，序列号 `20221008000002`；闪存为 4MB。

### SL6801 芯片架构（来自社区拆机与逆向，dbrant/SL6801_player）

- 封装：QFN-48，**2MB 闪存封装在芯片内部**，无外部闪存芯片；丝印如 `Jointbees MP3 R14181B6A0`。
- CPU：两个 Cortex-M4F 核。**CPU0 跑 FreeRTOS 内核 + 外设/解码/文件系统服务，CPU1 跑 UI 任务**。双核之间通过共享内存邮箱通信（自写 UI 时不能直接调 FatFs/音频接口，必须走 CPU0 代理，否则随机卡死）。
- 官方固件栈：**FreeRTOS + LVGL v8.3 + FatFs（支持 exFAT，4 个 MBR 主分区，不支持 GPT）+ libjpeg + 多种音频解码（MP3/FLAC/APE/WMA/AAC/OGG）+ 经典蓝牙（A2DP source/sink、AVRCP、HFP）**。
- 驱动节点含 `/dev/lcd`、`/dev/tp`（**触摸屏节点**，说明 SL6801 平台本身支持触摸）、`/dev/audio0`、`/dev/audio1`、`/dev/fm`、`/dev/usbd`、`/dev/key_io` 等。
- 典型功能：音乐（数据库 + lrc 歌词 + 封面）、**视频只支持 MJPEG 编码的 AVI（非 MP4 容器）**、看图、电子书、英汉词典、录音（WAV/ADPCM 存到 `0:\record`）、FM（RDA5807M）、闹钟、EQ。
- 已公开机型示例：128×160 ST7789/ST7735S 屏、RDA5807M 收音机芯片、8002D 功放、PCB 测试点 `5V DM DP G ADC`。

## 3. 卡上实测内容（佐证与排除）

- **没有任何 `.mp4` 文件**（用户最初找 mp4 的原因：机器不支持 mp4 容器）。全卡媒体只有根目录两个 AVI：
  - `OTG链接教程.avi`：240×320，MJPEG 视频（约 13fps），PCM 音频 22050Hz，约 30.8MB。
  - `otg连接教程.avi`：128×160，MJPEG 13fps，22050Hz 音频，约 21.5MB。
  - 两个视频内容都是手机实拍 OTG 连接教学，不是系统界面录屏（抽帧看过）。
- 目录与固件功能一一对应：
  - `音乐/`（290 文件）、`听力/`（422 个 MP3 + 422 个 LRC，新概念英语等）
  - `小说/`（1558 个 txt，含 3 个未下完的 `.txt.qkdownloading`）、`语文/`（135）、`历史/`（119）、`政治/`（97）
  - `dict/dict.id`（头部 `ZZZ`，词条索引）+ `dict.pcm`、`DICT.BMK`（`AA 55 FF...` 魔数的书签格式）
  - `DBROOT/`：设备自建数据库（非标准 SQLite），如 `db_audio.db` 内是纯路径字符串（如 `0:\音乐\Always Online - 林俊杰.mp3`），`db_video.db` 里是 `0:\OTG链接教程.avi` —— 说明**固件把卡挂载为 `0:` 盘**
  - `record/`（空）、`名著/`（空）、`DBROOT/ebook/`（`.idx`/`.lix` 电子书索引）
  - 工具文件：`SetupPxConverter(2.0.10).exe`（NSIS 3.08 安装包，内含 PyInstaller 打包的 `PxConverter.exe` + `ffmpeg.exe`）、`内存卡视频转换工具(2.0.10).zip`（44MB，**中央目录损坏/不完整**，`zipfile` 报 BadZipFile，但开头是有效 `PK\x03\x04`；建议只用根目录 exe 安装）、`视频转换简易说明.docx`（**文件头不是 ZIP/PK 而是高熵字节 `06708b4a...`，疑似被加密或损坏，在 Windows 上直接读不出来**）。
- 两张转换设置截图（`2.0尺寸转换设置.jpg`、`3.2尺寸以上.png`）显示 PxConverter 设置界面：
  - “芯片平台”单选项：`手表` / `MP4播放器` / `MP3播放器`
  - 2.0 尺寸示例：`MP3播放器` + 输出分辨率 `160x128` + 旋转 `90°`
  - 3.2 尺寸以上示例：`MP3播放器` + 输出分辨率 `320x240` + 旋转 `90°`
  - 推论：本机视频转换时要选对档位并注意 90° 旋转（很多小屏机器竖屏装横屏逻辑，分辨率是横过来的，如 240×320 的屏要转 320×240）。**本机屏幕分辨率已确认为 240×320**（2026-12-30 从固件解出的两张 240×320 全屏图确认，见第 9.3 节；机身物理方向是竖屏）。

## 4. 社区项目现状（2025–2026 起活跃）与对本机的适配性

| 项目 | 作用 | 关键限制 / 风险 | 链接 |
|---|---|---|---|
| `ilyakurdyukov/smartlink_flash` | 基础 USB 工具 `smtlink_dump`：读/写 flash、读内存、执行 payload、flash_id、CRC 校验等 | 官方只写 Linux + Windows(MSYS2)，但实测源码可在 macOS 用 libusb 编译（见第 6 节）。Linux 下也可走 `ftdi_sio` 串口模式（`LIBUSB=0`） | https://github.com/ilyakurdyukov/smartlink_flash |
| `dbrant/SL6801_player` | 最完整的逆向资料 + 自定义 SDK：解包/重打包资源（10 国语言字符串、图片、字体、闹钟铃声，自动修 checksum），编译 C 应用注入到主界面 APP 菜单（已做出俄罗斯方块、Flappy Bird 类、曼德博等），含 Ghidra 工程脚本（约 350 个固件函数已命名）、`slfw.py` 解析 flash 布局 | SDK 代码注入只针对作者那台 `yp3_2.0.43`（128×160 屏）；`slfw.py`/`assets.py` 对其它版本做了启发式定位（`.data`、字符串表、字体、空闲 flash 区），重打包镜像**只在 PC 上验证过，没在其它机型上机验证**。刷写命令：`smtlink_dump.exe init write_flash 0 0 0 out.bin` | https://github.com/dbrant/SL6801_player |
| `MrDavidAlv/MAV-MP3` | 最像“新 OS”的完整替代界面（音乐库、虚拟宠物、6 个游戏、蓝牙配对、调音器等，Apache-2.0）。不替换原固件，只占 flash 空闲区（0x18F000 起）+ 3 个 4KB 扇区 patch（自启 hook、菜单过滤、开机 logo），`make restore` 一键还原。双核模型参考好：UI 跑 CPU1，音频/蓝牙/SD 通过邮箱交给 CPU0 | **只支持固件 `K177_yp3_1.6.23`**，工具会逐字节检查版本不匹配就拒绝；只支持 128×160 ST7735S + 5 按键（MENU/VOL/⏮/⏭/中键）；不支持视频/图片/电子书界面 | https://github.com/MrDavidAlv/MAV-MP3 |
| `victormrreis/yp3-nova-os` | LVGL 8.0.2 自绘界面研究，含大量文档（flash 布局、`update.up` 升级包格式、bootloader、RTOS 任务、显示链路） | **作者明确声明：不是完整 OS、实验性、暂停开发**。只针对 `YP3 2.0.43`；上机仅渲染出第一帧，按键不工作，进入约 5 秒自发重启；非启动状态恢复从未验证过 | https://github.com/victormrreis/yp3-nova-os |
| `victormrreis` 之外的其它探索 | `OpenPod`（GN-438 等机型的定制固件尝试）、`anton-veretenenko/smartlink-sl6801-emulator`（SL6801 模拟器） | 都处早期，同样绑定特定机型/固件 | https://github.com/anton-veretenenko/smartlink-sl6801-emulator |

### 对本机（触摸屏 + 较大屏）的现实判断

1. **不能直接刷 MAV / NOVA / dbrant 的成品 `out.bin`**：分辨率不对、触摸没驱动（那些固件按按键矩阵读输入）、hook 地址因固件版本不同而错位。
2. **能复用的是方法论和底层基础设施**：
   - 用 `smtlink_dump` 读/写/备份（工具层与屏幕无关）。
   - 用 `dbrant` 的 `tools/slfw.py`（分区/CRC 解析）和 `tools/assets.py`（资源解包重打包）处理**自己的固件 dump** —— 先做只解包 + 预览（`unpack`、`preview`），在 PC 上确认可行再考虑写回。
   - 若要做自定义界面，参考 MAV 的“驻留原厂固件 + patch 接管 UI + CPU0/CPU1 邮箱”架构，但需要针对本机 dump 用 Ghidra 重新定位函数地址，并处理 LCD 分辨率与触摸输入（`/dev/tp` 或原厂触摸事件队列）。
3. **本机固件版本已确认为 `yp3_2.0.43`**（2026-12-30 从备份固件 strings 找到，flash 0x503ff）；注意虽与 dbrant 原机同版本串，但应用区是不同构建（见第 9.3 节），所以 hook 地址依然不可直接照搬。

## 5. 风险与救砖（两方经验都要看）

- **有利因素**：USB 下载模式在**掩膜 ROM（mask ROM，地址 0 起，内容到约 0x5BEB4，约 384KB）**里，正常 flash 擦写碰不到它。闪存布局上 `0x000000–0x012000` 是 boot ROM 加载的引导区，**永远不写这一段**；原厂固件在 flash 偏移 `0x012000` 开始（分区名 `FIRM`，另有 `PSMP` 设置区等，详见 dbrant 文档）。原厂也有卡内升级机制（`update.up` 包格式已在 nova-os 仓库有文档）。
- **救砖操作**：关机 → 按住“boot 键”（**各机型不同**：dbrant 那台是左键，MAV 那台是 NEXT/下一曲键，本机需逐个按键试）→ 插 USB → 枚举为 `301A:2800`（`SMTLINK DEVICE 2.00`）→ 用 `init` + `write_flash` 重刷备份。`smtlink_dump` 的 `write_flash` 只重写有差异的扇区，较快。若关机后卡死在 bootloader 模式且没有物理开关，**长按电源键退出 bootloader**。
- **失败案例警示**：
  - 有 Reddit 用户刷写中断后连 `301A:2800` 都进不去（需要 mask-ROM bootstrap），说明“ROM 刷机永远能救”并非 100% 无前提。
  - 因此铁律：**写之前必须先做一次完整备份并校验 SHA256；写入过程绝不拔线、不中断程序、保证电量充足/外部供电稳定；任何自定义镜像绝不覆盖 0–0x12000。**
  - 极端变砖兜底：外部 SPI NOR 编程器（2MB SPI flash 芯片在片内封装或独立封装因板而异，dbrant 拆的机型是片内 2MB，那种情况只能靠 ROM USB 模式）。所以**务必先拿到完整备份再谈写操作**。

## 6. 平台选择结论（Linux > macOS ≈ Windows）

- **Linux（首选，Ubuntu/Debian）**：
  - `smartlink_flash` 原生支持：libusb 模式自动 detach 内核驱动；也可 `make LIBUSB=0` 走 `ftdi_sio` 串口模式（需 `sudo modprobe ftdi_sio && echo 301a 2800 | sudo tee /sys/bus/usb-serial/drivers/generic/new_id`，每次重启要做）。
  - 桌面环境会自动挂载 U 盘，跑工具前先用 `lsblk` 找到 SMTLINK 对应分区并 `udisksctl unmount -b /dev/sdXN`（只卸载，绝不格式化）。
  - MAV-MP3 的 Makefile 直接用 `pkexec` 提权，dbrant 的 Python 工具也是 Python + `arm-none-eabi-gcc` 一条命令装好。
- **macOS（可行，省事在免换驱动）**：
  - 无需 Zadig。源码单文件 + libusb，`brew install libusb pkg-config` 后用 clang 直接编译：
    ```bash
    P=$(brew --prefix libusb)
    clang -O2 -std=c99 -DUSE_LIBUSB=1 -I"$P/include" -o smtlink_dump smtlink_dump.c \
          -L"$P/lib" -lusb-1.0 -Wl,-rpath,"$P/lib"
    ```
  - 注意：必须**用 libusb 模式**（`USE_LIBUSB=1`，Mac 不支持其 Linux 的 `ftdi_sio` 串口模式）；先 `diskutil unmountDisk` 卸载卷宗再用 `sudo` 运行；进 bootloader 模式若弹“磁盘不可读”对话框，**点“忽略”或“推出”，绝对不要点“初始化”**。
  - 后期构建脚本（MAV 的 `pkexec` 等）偏 Linux，需要小改或放 Linux 虚拟机里。
- **Windows（作者 dbrant 实际使用环境：Win11 + Git Bash）**：
  - 需 MSYS2 UCRT64（`pacman -S mingw-w64-ucrt-x86_64-libusb make`，`make CC=gcc`，把 `libusb-1.0.dll` 放 exe 旁）。
  - 驱动：在 bootloader 模式下 `301A:2800` 会绑定 Windows 大容量存储驱动，用 **Zadig（Options → List All Devices）只给 `301A:2800` 换成 WinUSB**（不影响卡读 `301A:2801`）。

## 7. 常用工具命令速查（来自 smartlink_flash README 与源码）

默认 PID 是 `2800`（bootloader 模式）；卡读模式要显式加 `--id 301a:2801`。

```bash
# ---- bootloader 模式（默认 301a:2800）：init 必须先加 ----
./smtlink_dump init inquiry
./smtlink_dump init flash_id
./smtlink_dump init read_flash 0 2M firmware_backup.bin     # 完整 2MB 备份（SL6806 是 4MB）
./smtlink_dump init read_mem 0 0x60000 bootrom.bin          # 读 mask ROM（供 Ghidra 用，可选）

# ---- 卡读模式（301a:2801）：不要加 init（会挂死），不要加载 payload ----
./smtlink_dump --id 301a:2801 flash_id
./smtlink_dump --id 301a:2801 read_flash 0 2M dump_cardmode.bin

# ---- 危险写命令（确认备份无误、版本匹配、已规划好 flash 空闲区后才用）----
# 全量恢复备份：
# ./smtlink_dump init write_flash 0 0 0 firmware_backup.bin
# 只写局部修改区间（dbrant 的 assets.py pack 会打印需要写入的区间）：
# ./smtlink_dump init write_flash <addr> 0 0 <部分镜像文件>
```

其他命令：`erase_flash <addr> <size>`（4KB 对齐）、`check_flash <addr> <size>`（CRC16）、`read_mem` / `read_mem2`（后者需先 `simple_exec 0x820000 payload.bin` 加载自带 payload，**卡读模式禁止加载 payload**）、`serial`（打印 USB 序列号，反映芯片版本）。

## 8. 接手后建议的推进顺序

1. 在 Linux 上运行本仓库的 `scripts/setup-linux.sh` 准备好工具（只装包编译，不碰设备）。
2. ~~在机器上记录固件版本号和屏幕分辨率~~ —— 已完成（2026-12-30）：版本 `yp3_2.0.43`（flash 0x503ff），分辨率 240×320（见 9.3、第 10 节）。若 boot 键未知，可关机后按住候选键插 USB，用 `lsusb | grep 301a` 看是否出现 `301a:2800`（可长期插着电或保持供电尝试）。
3. 直插电脑 USB 口（绕开 Hub），运行 `scripts/dump-readonly.sh` 完成只读备份并生成 sha256（脚本内含防误写保护）。
4. 把 `firmware_2M.bin`（重命名自备份）和版本号交给 Linux 上的 Qoder：先检查固件布局（克隆 `dbrant/SL6801_player`，用 `tools/slfw.py info` 和 `tools/assets.py unpack` 在**副本**上解包预览，绝不先写机），确认屏幕分辨率与触摸驱动相关函数，再决定“只换皮肤资源”还是“注入自定义应用/界面”。
5. 任何 `write_flash` 之前：先跑一遍备份恢复演练的准备工作（确认备份可完整读取校验），确保电量充足，写后工具会自动或手动 `check_flash` 校验，确认无误再断电重启。

## 9. 2026-12-30 进展：本机固件已备份并完成初步分析（Linux 机）

### 9.1 备份

- 路径 `backups/20261230-001246/firmware_2M.bin`（2,097,152 字节），SHA256 `6d7dbf4f9174919292c40e1d34f901e6800103bd5c48c742e56109d386070895`（`sha256sum -c` 通过，`flash_id: 0x14851485`）。
- 方式：**卡读模式** `./scripts/dump-readonly.sh --card-reader`（内部 `smtlink_dump --id 301a:2801 read_flash 0 2M`，约 2.5 秒）。连续两次独立读取逐字节一致。未做任何写操作；尚未进入过 bootloader 模式（301a:2800）。
- 分析输出在 `analysis/firmware_2M-20261230-001310/`（`scripts/analyze-dump.sh <dump>` 一键重跑：`slfw.py info`、版本串、`/dev/*` 节点、`assets.py unpack`、`REPORT.txt`）。

### 9.2 卡读模式在 Linux 上的坑（已解决）

- 每次枚举出 `301a:2801` 后，Linux `usb-storage` 的分区探测会向卡尾发 `READ(10)`（LBA 0x1F3FFFFD），播放器挂死 15 秒后 USB 复位 → 约每 30 秒循环掉线。Windows 只读 MBR，不触发。
- 主机侧修复（可逆）：`/etc/udev/rules.d/80-smtlink.rules`（与 `setup-linux.sh` 相同）+ `/etc/modprobe.d/smtlink-usb-storage.conf` 写入 `options usb-storage quirks=301a:2801:i`，重载 `usb_storage`（该设备被 usb-storage 忽略，不再生成 `/dev/sda`，节点权限 0666）。之后 `smtlink_dump --id 301a:2801` 直接可读，设备不再掉线。删除该 conf 并重载模块即可恢复原状。

### 9.3 固件结构（`slfw.py info`，全部 CRC 校验通过）

| 分区 | 偏移 | 大小 | 说明 |
|---|---|---|---|
| bootloader | 0x000000 | 0x60+0xc8ec | crc 0x759d —— 与 dbrant 原机**完全一致** |
| 分区表 | 0x00d000 | - | HLKJ 头 `u32@0x20` 指向 |
| FIRM | 0x00e000 | 0x1ea8f0 | RAM block 0x1000→0x804c00，entry 0x804c01（与原机同）；`.data` flash 0x39470-0x474a0 → 0x80cc40-0x81ac70 |
| TONE | 0x1f9000 | 0x2038 | alarm1.mp3（7224 B，crc 与 dbrant 相同） |
| PSMP | 0x1fc000 | 0x4000 | 设置区 |
| 空闲 | — | **0**（指分区外无空闲 4KB 扇区） | 分区表层面无空闲扇区（TONE 尾到 PSMP 仅 4040 B 未对齐空隙）；但 **FIRM 内部有一段 133,602 B 零填充代码间隙**可用于 XIP 注入，见第 11 节 |

- **固件版本 `yp3_2.0.43`**（flash 0x503ff，全镜像唯一）：版本号与 dbrant 原机相同，但**应用区是不同构建**（FIRM 更大、`.data` 略不同、字符串表 318×6 而非 219×10）。bootloader 相同、TONE 相同。
- **屏幕 240×320**：解出 12 张 LVGL 图，其中 2 张 240×320 全屏图（磁贴/应用网格风格主界面）、1 张 199×224 应用页、240×146 唱片图、154×32 `welcome`、5 张 51×51 彩色图标、30×18 `x`、24×24 刷新图标。（另有 1 张 cf=RAW 图被扫描器跳过）
- 界面文本 **318 条 × 6 语言**（zh/de/en/fr/it/es）：音乐、电子书、视频、图片、录音机、收音机、闹钟、文件夹、蓝牙、设置、词典（含 28 条节气/生肖词条）。
- **触摸**：固件有 `/dev/tp` 节点，字符串里有 `page_home_touch_event_cb`、`page_bt_menu_touch_event_cb` 等触摸事件回调。
- **字体**：`assets.py unpack` 解出 9 个小号 "sl" 字体（符号/图标/数字）；**主 UI 中文字体未被它识别** —— 在 flash 0x46588（1bpp，7023 字形，含字符串用到的全部 399 个中文字符，仅缺 `¡°¿` 等 4 个西文标点），其 `lv_font_t` 在 `.data`（0x465b0，回调指针 0x80df57/0x80df15 是 RAM 地址），不满足 dbrant `find_fonts` 的"回调指针在 flash"假设。因此 unpack 把数字字体误标为 `ui_font`、pack 时有 458 字符无字形的误报。
- **`assets.py pack` PC 侧实测**：同尺寸图片原地替换可以打包成功（换 1 张 30×18 图，仅 image 扇区和分区表 CRC 扇区变化，输出 `slfw.py info` 全部 CRC 通过）；改字符串、重建字体、改图片尺寸都要走空闲 flash 的 `Allocator`，本机空闲为 0，会被 `out of free flash space` 拒绝。tone 可原位替换/略增大（上限约 0x2c00 字节）。

### 9.4 可行性评估（未进入写入阶段，等用户决定）

1. **换皮肤（低风险）**：同尺寸图片原位替换（240×320 背景、51×51 图标、welcome 图等）或替换 `tone/alarm1.mp3`。不改代码/字符串，PC 侧已验证可打包。写入前建议先进入 bootloader 模式再取一份 2MB 备份并与本次备份比对，然后 `write_flash`。
2. **改界面文字**：用现有字形改字可以，但 `pack` 把新字符串写到空闲 flash → 本机没有空闲，需先扩展工具（复用原位字符串空间、缩 TONE、或寻找可重定位空闲区）；新增汉字还需补丁 `find_fonts` 识别上述 7023 字形大字体。
3. **注入自定义应用 / 改 UI 逻辑（高风险）**：dbrant 的 SDK 地址绑定其 128×160 实体键构建，本机是不同构建 + 240×320 触屏。**第 1 步纯离线适配已完成**（SDK 地址重定位、FIRM 内 130.5 KB 零间隙验证、触屏菜单与弹窗 demo 离线编译打包通过，见第 11 节）；上机写入仍未做，必须先过 11.5 节的安全前提。

## 10. 本机硬件功能清单（2026-12-30，基于固件证据）

分析方法：对本机 2MB 固件副本做离线字符串/符号与设备节点分析（`firmware_2M.bin`），**全程只读、未对机器做任何写入**。固件保留了大量函数名与调试日志字符串，配合 `/dev/*` 节点名和 318 条界面字符串（zh/de/en/fr/it/es）可以还原出相当完整的硬件配置。

重要背景：固件里有 `watch_view_init`、`watch_sdcard_init`、`watch_key_*` 等符号 —— 它的界面框架与该厂**智能手表产品线同源**（主屏 UI 图长得像手表磁贴/应用网格就是这个原因），这不代表本机有手表上的传感器。

### 10.1 已确认的硬件功能

| 模块 | 功能 | 固件证据（字符串 / 节点 / 函数名） |
|---|---|---|
| **主控与存储** | SL6801（双核 Cortex-M4F），片内 2MB 闪存只装固件；**microSD/TF 卡槽**（SDIO 接口、插拔检测、机器内格式化 SD 卡），音乐等媒体全部存 TF 卡 | `sdmmc_wrap_init/deinit`、`HAL_sd_disk_init/read`、`watch_sdcard_init` 系列、`/dev/sd`；菜单「格式化 sd 卡」「SD 卡已满」；实测挂 250GB 卡 |
| **屏幕** | **240×320** 彩色 LCD；背光亮度调节、定时息屏、屏幕常亮、背光 PWM 控制、自动背光定时 | 解出的两张 240×320 全屏 UI 图；菜单「亮度」「息屏设置」「屏幕常亮」；`backlight`、`set_backlight_auto`、`/dev/pwm_ch0`–`ch5` |
| **触摸屏** | 电容触摸，触控 IC 驱动为 **CST726**；带驱动开关/写接口，UI 有触摸事件回调，界面有「TP version:」条目（触摸固件版本） | `tp_drv_cst726_reset`、`drv_tp_open/close/write`、`/dev/tp`、`page_home_touch_event_cb`、`page_bt_menu_touch_event_cb`、id 156 `TP version:` |
| **音频输出** | **内置扬声器**（外放开关、扬声器设置页）+ **耳机插孔（带插入检测）** | `page_set_speaker_*`、`/dev/audio0` 与 `/dev/audio1`、菜单「外响」、`speaker`、`-earphone check is %x`、`-earphone: %d`、`record Error -- no earphone` |
| **麦克风与录音** | **内置麦克风**，录音存 WAV(ADPCM)。功能很完整：高/普通品质、录音比特率、录音场景（采访/会议/车站/教学）、分段录音、**声控录音（VAD）**、**定时录音**（开始/结束时间/周期）、**耳机监听**（需插耳机） | 菜单 id 19–22、111、141–142、164–178、182 等；`-wav save to adpcm, bytes_per_sec: %d`、`pstr_audio_start_record` |
| **FM 收音机** | **FM 调频收音**：自动搜台、预设电台管理、日本/欧洲/普通频段切换、频段/频偏设置；**必须插耳机当接收天线** | `/dev/fm`、`fm_init`/`fm_clk_init over` 日志、`page_fm_*` 页面函数、`pstr_fm_preset_init`、PSMP `freq_drift`、「Please Insert Earphone as FM Antenna.」、id 134–138 频段/预设 |
| **音频解码与音效** | **MP3 / WAV / FLAC / APE / WMA / AAC(.m4a) / OGG** 解码（部分解码器在芯片 ROM）；7 种 EQ（普通/流行/摇滚/爵士/经典/舞曲/乡村）、变速/倍速播放、音乐数据库（艺术家/专辑/最爱/LRC 相关） | `codec.mp3` `.wav` `.flac` `.ape` `.wma` `.aac` `.m4a` `.ogg` 等字符串、`-open 6801 %d rom decoder success`、EQ 菜单 id 100–107、`codec.resample` |
| **视频与图片** | 视频仅支持 **MJPEG 编码的 AVI**（`audsMJPGvidst#`、`.avi`/`*.avi`），**不支持 mp4 容器**（坐实最初用户找 mp4 的原因）；图片支持 **JPG/JPEG/BMP**（未见 PNG 扩展名字符串）；libjpeg 在固件内 | `audsMJPGvidst#`、`Improper call to JPEG library...`、扩展名字符串列表；全卡也只有两个 `.avi` 教程视频 |
| **蓝牙（经典蓝牙）** | 蓝牙协议栈 SPARK，默认蓝牙名 **`YP3_a5`**（PSMP 存 `bt_name`、`bt_addr`）。① **A2DP Source**：本机当音源连蓝牙耳机/音箱放歌（提示文案也提到蓝牙耳机）；② **HFP 免提通话**：接/打电话、来电提示、拒接、SCO 开关、通话音量调节（菜单有「音乐模式」「通话模式」「来电」）；③ **蓝牙通话录音**：有通话录音状态与保存任务代码；④ A2DP Sink / AVRCP TG（被手机推歌/控制）有代码（`spark_bt_avrcp_tg_entry` 状态机与 `-a2dp snk`），但日志里有 `audio sink is not supported`，**是否对本产品启用不确定**。另有 RFCOMM/L2CAP/SDP 入口 | `spark_bt_a2dp_src_entry`、`a2dp_src_send_stream`、`-hfp sco on/off`、`-hf answer incoming call`、`-call incoming/outgoing`、`cvsd_decoder_open`、`CALL volume`、`PHONERECORD`、`call save task`；id 179–183、65 提示文案 |
| **电池与充电管理** | 锂电池 + PMU 充电管理：充电插入/拔出/充满/低电/异常事件、低电提醒、低于 10% 提醒、电量不足先充 10 分钟保护；USB 充电状态判断（`charge only` / `charger`） | `/dev/pmu`、`pmu_isr_bh`、`-pmu event battery full/low`、`charge in/out` 日志、「Power is Lower than 10%, Please Recharge!」 |
| **RTC 与闹钟** | 硬件 RTC，2 路硬件闹钟资源（alarm0/1）；单次/每日/工作日重复；**关机时若闹钟开启有确认提示**（支持关机闹钟能力）；日期时间设置、日历（含农历/干支/生肖字串） | `/dev/rtc`、`app_register_alarm0/1`、菜单 id 23–28、36、41–42、69–74、112 及 234–317 |
| **实体按键与按键灯** | 电源/开关机键 `onoff`（短按/长按事件：开关背光、开关机）；key manager 中另有 `pvsync` 键逻辑，并使用 ADC 按键通道 `/dev/kadc_ch1`（节点列表有 `kadc_ch0`–`ch9`）；**按键灯（Key light）设置**（按键/开机键背光灯） | `/dev/key_onoff`、`open /dev/kadc_ch1 failed` 日志、`key id onoff key`、`key id pvsync key`、菜单 id 202「按键灯(Key light)」 |
| **USB 与升级通道** | USB **设备模式**（把 TF 卡映射成 U 盘给电脑读写、边充电边传输；连接时可选「传输文件 / 仅充电」类型，英文对应 `Charge & Transfer` / `Charge & Play`）。**固件升级有三条路径**：① 从存储介质本地升级（id 46「从本机存储器更新固件」，对应 SD 升级标志 `HAL_pmu_sd_update_flag_set`）② 电脑升级（id 45，`HAL_pmu_uart_update_flag_set`）③ 串口升级（节点 `/dev/uart0`–`uart2`、`HAL_uart_register_rx_callback`） | `driver_usbd_sd_params_init`、`usbd_mw_pc_arrival_detect_init`、`/dev/usb`、`/dev/usbd`、id 39/45/46/55/56/94/157/195 字符串 |
| **其它芯片外设节点** | 外部中断 `/dev/exti`、定时器 `/dev/timer`、看门狗 `/dev/wdog`、GPIO 开关/事件等基础外设在固件中都有驱动接口 | `/dev/*` 节点字符串表与 `HAL_*` 符号 |

### 10.2 固件里有线索但**不能确定硬件贴片/配置**的

- **LCD 具体控制器型号**：`gc9306_lcd_init`（GC9306）和 `st7789s_lcd_init`（ST7789S）两套驱动都编进固件（两者都是 240×320 控制器）。哪一颗实际贴在屏上，需拆机看排线/模组丝印，或在代码里跟 init 调用路径才能定。
- **FM 芯片型号**：有 FM 驱动初始化日志，但固件字符串里没有芯片型号名。SL6801 机型常见配 RDA5807M（dbrant 那台即 RDA5807M），**本机未证实**。
- **蓝牙 A2DP Sink（当蓝牙音箱被手机推歌）**：协议代码存在，但 `-audio sink is not supported, destroy a2dp` 日志说明可能被产品配置关闭，需在真机蓝牙菜单里连手机实测。
- **实体按键数量与用途**：固件逻辑里有 `onoff` 和 `pvsync` 键，但 `pvsync` 具体对应机身上哪个键、机身到底有几个实体键，需看实物按键确认（本机以触屏为主操作）。
- **物理接口形态**（USB 口是 Micro-USB 还是 Type-C、耳机孔是 3.5mm 还是其他规格）、电池容量、充电功率：固件里无从得知。
- **OTG 主机能力存疑/倾向没有**：卡里有《OTG链接教程》视频，但固件内只有 USB device 栈（`usbd_*`），没找到 USB host（`usbh`）驱动字符串。所谓 OTG 更可能是用 OTG 线**让手机/别的设备读这台机器**（本机仍当 U 盘），或纯充电/数据配件教程；本机插 U 盘读取的功能未找到证据。

### 10.3 **没有发现硬件功能证据**的（避免被 UI 图片或同源代码误导）

- **没有摄像头硬件功能的证据**：两张 240×320 主屏背景图里虽有像「相机」的应用图标，但那只是背景图片的一部分；固件无 camera/拍照/录像相关驱动与页面函数。
- **没有陀螺仪/加速度计/计步、震动马达、心率/健康传感器、NFC、红外发射、Wi-Fi、GPS** 的迹象（相关符号搜索均无有效命中）。
- 再次提醒：`watch_*` 函数名来自同源的手表 UI 框架，不能据此推断本机有手表的传感器或硬件。

### 10.4 对后续玩法的意义

- 这台机器比 dbrant 那台（128×160、5 键）硬件更全：**240×320 触屏 + CST726 触控 + 按键灯 + 蓝牙通话(HFP)/A2DP 双模式 + 完整录音(含 VAD/定时/监听) + FM + RTC 双闹钟**。
- 若以后只做「换皮肤」（同尺寸图片原位替换），只改壁纸/图标不影响任何硬件驱动。
- 若以后想注入自定义应用，可用的硬件入口在本固件里都有迹可循（LCD 驱动函数、触摸事件回调、BT/音频通过 CPU0 服务邮箱），但都需要按本机构建重新定位地址（见第 9.4 节）。

## 11. 自定义 C 应用 SDK 本机适配：第 1 步纯离线分析、编译与测试打包（2026-12-30）

本节全部为**纯离线工作**：只读 `backups/20261230-001246/firmware_2M.bin`（原备份 sha256 始终为 `6d7dbf4f...070895`，未变），**未执行任何 USB/设备命令、未刷机、未修改 `tools/SL6801_player`**。可复现代码与数据放在仓库跟踪目录 `sdk-touch/`（构建产物 `sdk-touch/build/` 和 `*.bin` 已被 gitignore）。

### 11.1 本机构建的完整运行时内存映射（解开“代码分支指向零间隙”的假象）

用 Ghidra 式人工反汇编 + Capstone 在本机备份上追完 bootloader 启动链和固件自拷贝后，确认本机**不是简单的“flash 偏移 + 0xC00000 全部原地执行”**，而是分六类段运行（证据见 `sdk-touch/gap_audit.json` 的 `memory_map_model`）：

| 段 | Flash 文件偏移 | 运行时 CPU 地址 | 装载者 / 链接基址说明 |
|---|---|---|---|
| HLKJ + bootloader | `0x60 .. 0xC94C`（0xC8EC B） | RAM `0x81FBC0`（`B_DELTA = 0x81FB60`） | Mask ROM 加载；向量 SP `0x83BE90` |
| FIRM 向量表 | `0xE030 .. 0xE430` | RAM `0x804800 .. 0x804C00` | `DELTA1 = 0x7F67D0`；`vec[0]=0x86F840` 初始 SP，`vec[1]=0x804C41` Reset |
| Boot 4KB RAM 代码块 | `0xE430 .. 0xF430` | RAM `0x804C00 .. 0x805C00` | bootloader `0x820470` 按 FIRM 头 `[+0x10]=ram_load=0x804C00`、`[+0x18]=ram_size=0x1000` 拷贝；`entry=0x804C01` 处是 `0x0000` NOP 滑梯，滑入 `0x804C40` Reset（清 `.bss` `0x81AC70..0x86F840`） |
| Overlay 按需模块（6 组切片） | `0xF470 .. 0x18A92` 内的 6 个 rel 切片 | 固定覆盖缓冲 RAM `0x805C40` 起 | XIP 加载器 `0xDC3180(mode)`（`r0` = 1/2/3/4/5/6/0x3E8）调 `flash_read_ram` 读入同一 `0x805C40` 缓冲；各切片链接基址 = `0x805C40 - 切片文件起点`（delta 各不相同），调用它们的代码运行时 PC 在 `0x80xxxxx` |
| `.data`（内含 RAM 驻留代码） | `0x39470 .. 0x474A0` | RAM `0x80CC40 .. 0x81AC70`（0xE030 B） | FIRM `0x80554C` 在 `0x805586` 调 `flash_read_ram` 拷贝（如 `0x813FA4` 的 `rev/rbit/vsqrt` 代码） |
| 高 XIP 原地执行代码与资源 | `0x474A0 .. 0x1F88F0`（FIRM 尾） | `0xC474A0 .. 0xDF88F0` | 真 XIP，CPU 地址 = `0xC00000 + 文件偏移` |

**关键教训**：此前用 `PC = 0xC00000 + file_off` 去解码 `0xE030..0x18A92` 的代码，解出了“62 个 BL 指向零间隙”——全部是把 RAM 链接代码（boot 4KB 和 overlays）用错误的 XIP PC 解码造成的假分支。按上表真实运行时 PC 逐段解码后，这些“跨段调用”全部落在合法 RAM/overlay 函数地址上。

### 11.2 零填充 FIRM 代码间隙与四重交叉引用审计

- **精确最大全零区间**：文件 `[0x18A8E, 0x39470)`，大小 **`0x209E2` = 133,602 字节（约 130.5 KB）**，CPU XIP 地址 `0xC18A8E .. 0xC39470`。
- **选用注入窗口**：文件 `[0x19000, 0x39000)`（128 KB），CPU **`0xC19000 .. 0xC39000`**。它不与任何 RAM 装载段重叠（所有 RAM 装载源只来自 `0xE030..0x18A92` 与 `0x39470..0x474A0`），离下方 overlay 尾 `0x18A92` 留 `0x56E` 余量，离上方 `.data` 头 `0x39470` 留 `0x470` 余量。
- **四重交叉引用审计**（按 11.1 正确运行时映射对 10 个代码段建 CFG 并扫描全 2MB）：
  1. **CFG 指令边界上的真实分支**：约 26.8 万条指令、21,585 个 `BL`，指向零间隙 / 128KB 窗口的 `BL` 与尾调用 `b.w` 均为 **0**；
  2. **LDR 字面量池**：CFG 中 `ldr [pc]` 实际加载到的字面量值，指向间隙或窗口的 **0 个**；
  3. **半字滑窗原始 BL/b.w/b16 超集扫描**：原始命中 5 个，但**没有一个落在 CFG 指令边界上**（全是数据/字面量字节被半字对齐误读成指令）；
  4. **全镜像 u32 扫描（含非 4 对齐）+ `movw/movt` 合成地址**：`movw/movt` 命中 0；4 对齐 u32 共 16 个候选，逐一核对上下文全部是字模渐变表、字节表或数据常量（无一被 LDR 字面量加载，也不是指针表项），函数覆盖区也没有任何指令地址落入间隙。
- 结论：把自定义代码 XIP 放在 `0xC19000` 起不会覆盖任何已知代码/资源，也没有固件代码或指针表引用该区间。审计结果 JSON 见 `sdk-touch/gap_audit.json`（生成脚本为本地工作副本 `analysis/sdk_port/audit_gap.py`，依赖本地 `func_cache.pkl`，故不入 git）。

### 11.3 SDK 地址重定位与 240×320 触屏适配

- **地址映射表**：`sdk-touch/local_fw_map.json` 记录全部已验证本机地址、对应 ref 地址、证据与 CPU1 安全性；`sdk-touch/include/fw.h` 只使用逐一验证过的地址。Mask ROM（`<0x60000`）与 TCM 全局（`0x800A28`/`0x800C64` 等）跨构建不变。相对 dbrant `fw.h` 的重要本机差异：
  - `FW_VIEW_CTX` 全局指针在 **`0x81D008`**；本机 `*(FW_VIEW_CTX + 0x30)` 是当前页 `lv_obj_t*`，**`lv_group_t*` 在 `+0x34`**（`fw_view_group()` 已改为 `+0x34`）。
  - 字体（均已在 `.data`/XIP 中核验 `lv_font_t`）：`FW_FONT_UI = 0x819D70`（lh=18、bpp=2，CJK+ASCII，标签首选）、`FW_FONT_ICONS = 0x819DC0`（lh=16、bpp=8 FontAwesome）、大数字 `0x819DF8`（lh=42）、数字+冒号 `0xCB2978`（lh=32）。
  - **厂商 LVGL 的 `LV_ALIGN_*` 枚举非标准**：本机 `fw.h` **故意不提供 `lv_obj_align`**，所有控件一律 `lv_obj_set_pos` 显式定位。
  - `lv_event_t` 布局与原版一致（`code` 在 `+8`、`user_data` 在 `+0xC`、`param` 在 `+0x10`，已用 `lv_event_get_code`/`param` 反汇编核实）；`lv_obj_add_event_cb(obj, cb, filter, user_data)` 参数 `r0–r3`；flags 在 `obj+0x1C`（`HIDDEN=1`、`CLICKABLE=2`、`SCROLLABLE=0x10`）；`lv_obj_set_style_bg_color` 读 `r1` 低 16 位（`LV_COLOR_16_SWAP=1`）；style setter 末参 selector 传 `0`。
- **注入点（只打 1 个 4 字节 BL patch）**：`view_page_create`（本机 `0xD7D4E8`）对页 ID 1（主页）的 TBB case 入口在 **`0xD7D566`**，原指令为 `bl 0xD89AE0`（`page_home_create`），紧跟 `mov r4, r0; b 0xD7D5DE`。
  - 不沿用原 SDK 的 `0xD04C04`（那是 ref 128×160 实体键 “APP 列表页” `page_home_menu_create` 的 hook，本机是触屏主页网格，模型完全不同）。
  - 已反汇编确认：`page_home_create` 成功返回 **0**（失败 `-1`）；固件切页前的清理函数 `0xD7D3BC`（对 `lv_scr_act()`、`lv_layer_top()` 等调 `lv_obj_clean`）在 TBB 分发**之前**执行。因此 `hook_home_create` 先调原 `page_home_create()`，返回 0 时在 `lv_scr_act()` 右下角放一个 `"MENU"` 按钮；切页时固件自动销毁它，下次回主页重新挂，不累积对象。
  - 点击按钮（filter `LV_EVENT_CLICKED = 7`，CST726 → LVGL pointer indev）在 `lv_layer_top()` 弹全屏模态菜单，列出链接脚本 `__fw_menu_start..__fw_menu_end` 收集的所有 `FW_MENU_ITEM`（原 `fw_menu_item_t` 12 字节结构不变）加 Close 按钮；菜单项回调 `open(lv_obj_t *parent)` 可再弹子窗口（见 `sdk-touch/apps/hello/hello.c`）。
  - **CPU1 安全约束**：所有代码只跑在 UI 核 CPU1，**不调用** `fw_os_*`/`fw_task_*`/`fw_sem_*`/`f_*`/`fw_dev_*`/`rom_task_states`/ROM 临界区，也不用 `lv_group_*` 做交互；零可写全局（`app.ld` 强制 `ASSERT(SIZEOF(.data)==0)` 与 `.bss==0`）。`overlay.c` 原样保留以便 `fw_label`/`fw_rect`/`fw_put_*` 可用（其 `fw_overlay_open/close` 不被调用时由 `--gc-sections` 裁掉）。

### 11.4 离线构建与测试镜像打包（PC 侧已跑通）

本机 rootless 交叉工具链位于 `tools/sysroot/usr/bin/arm-none-eabi-gcc`（14.2.1，`libgcc.a` 在 `tools/sysroot/usr/lib/gcc/arm-none-eabi/14.2.1/`，通过 `-B` 传入）。编译参数与 dbrant 一致（Cortex-M4F 硬浮点、Thumb、`-Os -ffreestanding -fno-pic -ffunction-sections -fdata-sections` 等），链接 `-nostdlib --gc-sections -lgcc`，只编 `aeabi.c`、`libc.c`、`overlay.c`、触屏 `menu.c` 和 app 目录的 `.c`（**绝不全编 `src/*.c`**，避免引入 CPU0 按键服务/worker 等依赖）。`app.ld` 的 `ORIGIN = 0xC19000`、`LENGTH = 0x20000`。

在仓库根目录执行（全程不碰设备）：

```bash
python3 -I sdk-touch/build_local.py sdk-touch/apps/hello
python3 -I sdk-touch/pack_test_image.py
```

实测结果：
- `app.bin` 仅 **1,648 字节（0x670）**，加载地址 `0xC19000`，`hook_home_create` 在 `0xC19000`（Thumb 调用 `|1`），含 2 个 `FW_MENU_ITEM`（`Build / heap info`、`Hello custom C`，各弹一个带 uptime/heap 信息的模态框和 Close 按钮）。
- 指令级核验 `app.bin` 所有经函数指针的 `blx`/`bx` 目标：共 29 个固件函数常量（含 GCC 用 `base+addw` 合成的地址），**全部精确命中已验证地址，0 个非预期目标**；2 个菜单项的 `symbol/text` 字符串指针均在 `.text` 内、`open` 指针均为窗口内奇数 Thumb 地址。
- `pack_test_image.py` 先在原备份上核对全部存储 CRC 与重算值一致（boot `0x759D`、header `0x34DB`、FIRM RAM `0xA9BF`、FIRM `0xC56E`、TONE `0x9177`），再写入 `app.bin` 与 hook（写入前用 `decode_bl` 断言原指令为 `bl 0xd89ae0`），最后 `fix_checksums()`。
- 打包后全部 CRC 重算一致；与原备份逐字节 diff 并做白名单断言，**差异仅出现在 3 处**：
  1. app 代码区文件 `[0x19000, 0x19670)`（原字节全 0）；
  2. hook BL 文件 `[0x17D566, 0x17D56A)`（`0cf0bbfa` → `9bf64bfd`）；
  3. 分区表中 FIRM 分区的 CRC16 字段文件 **`0xD01C..0xD01E`**（`0xC56E` → `0xF1D9`）。
  boot CRC（`0x14`）、header CRC（`0x5C`）、FIRM RAM CRC（`0xE01C`）、TONE CRC 均未变。
- 生成的离线测试镜像 `sdk-touch/test_patched_2M.bin`（2 MiB，sha256 `37d715c01de3edb6eb66f8792e4afc48bf4e97205e95b684bace7a5fd1ebd22c`）仅供 PC 侧复核，不入 git。

### 11.5 上机前必须满足的安全前提（当前仍未做、未获确认）

> **严禁把 `test_patched_2M.bin`（或任何 `fix_checksums()` 整镜像）当作 raw 全片写入物理 flash！**
> `fix_checksums()` 把 FIRM 分区 CRC16 写进了分区表条目（文件 `0xD01C`），落在红线 3 禁写区 **`0x000000–0x012000`** 内。bootloader 在 `0x820470` 跳 FIRM 的路径只校验/读取 FIRM 头与 RAM 段（本次连 FIRM RAM CRC `0xE01C` 都没变），不查分区表 CRC16，因此整片 raw 写入既违反红线又多写了不必要的引导区字节。未来真上机时，只允许写入严格限定在 **FIRM 区域内**的目标区间（hook `0x17D566` 与 app `0x19000`，均远大于 `0x12000`）。

在发起任何 `write_flash` 之前，必须先逐项完成并获得用户在当前会话的明确文字确认：

1. **Bootloader 启动键实测**：关机后按住候选实体键插 USB，确认 `lsusb` 出现 `301A:2800`（smtlink 刷机模式）并能被 `smtlink_dump init` 正常握手（命令前必须加 `init`）。
2. **恢复演练准备**：完整读通 bootloader 模式的只读流程，确认恢复命令可用；本机已有 sha256 校验通过的完整 2MB 备份。
3. **Bootloader 模式备份交叉验证**：在 bootloader 模式再 dump 一份完整 2MB（只读 `read_flash`），与现有卡读模式备份 `backups/20261230-001246/firmware_2M.bin` 比对 **sha256 一致**（排除两种模式读偏移/映射不一致的风险）。
4. **写入方案复核**：直插 USB 不经过 Hub、稳定供电、先 `unmount`（绝不 mkfs/dd）；用局部 `write_flash` 只写 FIRM 内目标区间并 `check_flash` 校验，确认失败时的断电/恢复路径后再由用户明确确认执行。

## 参考链接汇总

- https://github.com/ilyakurdyukov/smartlink_flash （工具与芯片指纹、payload）
- https://github.com/dbrant/SL6801_player （硬件拆解、内存/flash 布局、Boot ROM 分析、SDK 与刷机说明）
- https://github.com/MrDavidAlv/MAV-MP3 （完整替代 UI 案例、双核邮箱模型、备份与还原脚本设计）
- https://github.com/victormrreis/yp3-nova-os （`update.up` 格式、bootloader、flash 布局文档与风险记录）
- https://github.com/anton-veretenenko/smartlink-sl6801-emulator （模拟器）
- https://www.reddit.com/r/embedded/comments/1fxotqs/hacking_chinese_mp3_player/ （最初识别 `301a:2801 SMTLINK` 指纹的来源帖）
- https://www.reddit.com/r/hardwarehacking/comments/1y2iytr/bricked_a_smartlink_sl6801_jointbees_amazon_cason/ （刷写中断变砖案例警示）
