# mp4-playground：一台触摸屏 MP4 播放器的固件调研与刷机记录

> 调研日期：2026-12-29。本文档由 Windows 机器上的 Qoder 会话整理，供后续在 Linux 机器上用 Qoder 继续研究时直接接手（无需依赖原会话上下文）。

## 1. 一句话结论

- 这台机器的主控基本可以确定是 **Smartlink SL6801**（芯片丝印常为 `Jointbees MP3`，深圳神州聚芯 / 深圳新聚方案，固件版本号通常以 `yp3_` 开头）。
- **刷不了 Android / 通用 Linux**：它是双核 Cortex-M4F + 片内 2MB SPI NOR 闪存的微控制器，音乐存在 TF 卡里，算力和内存跑不动通用 OS。
- **换界面、加自己的应用是可行的**（已有开源社区在做），但现有开源方案**都针对 1.8" 128×160 小屏 + 5 个实体按键**的机型；本机是**触摸屏 + 更大屏（疑似 240×320）**，**不能直接刷别人的成品固件**，否则大概率黑屏/按键无响应。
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
  - 推论：本机视频转换时要选对档位并注意 90° 旋转（很多小屏机器竖屏装横屏逻辑，分辨率是横过来的，如 240×320 的屏要转 320×240）。**本机屏幕实际分辨率尚未确认**（可能是 240×320 或 320×240，待用户在系统“关于/设置”里查看，或拍屏幕照片确认）。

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
3. **本机固件版本未知**：需要在机器“设置 → 关于/版本”里找（形如 `yp3_x.x.xx` 或 `Kxxx_yp3_x.x.xx`）。也可以从 dump 出的固件里用 strings 搜 `yp3_` 确认。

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
2. 在机器上记录 **固件版本号**（关于页）和 **屏幕尺寸/分辨率**（或拍正面照）。若 boot 键未知，可关机后按住候选键插 USB，用 `lsusb | grep 301a` 看是否出现 `301a:2800`（可长期插着电或保持供电尝试）。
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
| 空闲 | — | **0** | 无空闲 4KB 扇区（仅 TONE 尾 0x1fb038 到 PSMP 之间 4040 B 未对齐空隙） |

- **固件版本 `yp3_2.0.43`**（flash 0x503ff，全镜像唯一）：版本号与 dbrant 原机相同，但**应用区是不同构建**（FIRM 更大、`.data` 略不同、字符串表 318×6 而非 219×10）。bootloader 相同、TONE 相同。
- **屏幕 240×320**：解出 12 张 LVGL 图，其中 2 张 240×320 全屏图（磁贴/应用网格风格主界面）、1 张 199×224 应用页、240×146 唱片图、154×32 `welcome`、5 张 51×51 彩色图标、30×18 `x`、24×24 刷新图标。（另有 1 张 cf=RAW 图被扫描器跳过）
- 界面文本 **318 条 × 6 语言**（zh/de/en/fr/it/es）：音乐、电子书、视频、图片、录音机、收音机、闹钟、文件夹、蓝牙、设置、词典（含 28 条节气/生肖词条）。
- **触摸**：固件有 `/dev/tp` 节点，字符串里有 `page_home_touch_event_cb`、`page_bt_menu_touch_event_cb` 等触摸事件回调。
- **字体**：`assets.py unpack` 解出 9 个小号 "sl" 字体（符号/图标/数字）；**主 UI 中文字体未被它识别** —— 在 flash 0x46588（1bpp，7023 字形，含字符串用到的全部 399 个中文字符，仅缺 `¡°¿` 等 4 个西文标点），其 `lv_font_t` 在 `.data`（0x465b0，回调指针 0x80df57/0x80df15 是 RAM 地址），不满足 dbrant `find_fonts` 的"回调指针在 flash"假设。因此 unpack 把数字字体误标为 `ui_font`、pack 时有 458 字符无字形的误报。
- **`assets.py pack` PC 侧实测**：同尺寸图片原地替换可以打包成功（换 1 张 30×18 图，仅 image 扇区和分区表 CRC 扇区变化，输出 `slfw.py info` 全部 CRC 通过）；改字符串、重建字体、改图片尺寸都要走空闲 flash 的 `Allocator`，本机空闲为 0，会被 `out of free flash space` 拒绝。tone 可原位替换/略增大（上限约 0x2c00 字节）。

### 9.4 可行性评估（未进入写入阶段，等用户决定）

1. **换皮肤（低风险）**：同尺寸图片原位替换（240×320 背景、51×51 图标、welcome 图等）或替换 `tone/alarm1.mp3`。不改代码/字符串，PC 侧已验证可打包。写入前建议先进入 bootloader 模式再取一份 2MB 备份并与本次备份比对，然后 `write_flash`。
2. **改界面文字**：用现有字形改字可以，但 `pack` 把新字符串写到空闲 flash → 本机没有空闲，需先扩展工具（复用原位字符串空间、缩 TONE、或寻找可重定位空闲区）；新增汉字还需补丁 `find_fonts` 识别上述 7023 字形大字体。
3. **注入自定义应用 / 改 UI 逻辑（高风险）**：dbrant 的 SDK 地址全部绑定其 128×160 构建，本机是不同构建 + 无空闲 flash + 240×320 触屏 → 需 Ghidra 重新分析定位、找代码空间、适配 LVGL 触摸输入，工程量大，不建议现阶段做。

## 参考链接汇总

- https://github.com/ilyakurdyukov/smartlink_flash （工具与芯片指纹、payload）
- https://github.com/dbrant/SL6801_player （硬件拆解、内存/flash 布局、Boot ROM 分析、SDK 与刷机说明）
- https://github.com/MrDavidAlv/MAV-MP3 （完整替代 UI 案例、双核邮箱模型、备份与还原脚本设计）
- https://github.com/victormrreis/yp3-nova-os （`update.up` 格式、bootloader、flash 布局文档与风险记录）
- https://github.com/anton-veretenenko/smartlink-sl6801-emulator （模拟器）
- https://www.reddit.com/r/embedded/comments/1fxotqs/hacking_chinese_mp3_player/ （最初识别 `301a:2801 SMTLINK` 指纹的来源帖）
- https://www.reddit.com/r/hardwarehacking/comments/1y2iytr/bricked_a_smartlink_sl6801_jointbees_amazon_cason/ （刷写中断变砖案例警示）
