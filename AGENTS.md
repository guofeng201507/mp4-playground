# 给接手 Qoder 会话的上下文说明

本仓库记录一台国产触摸屏 MP4 播放器（Smartlink **SL6801** 芯片方案）的逆向与自定义固件调研。完整细节请先读 `README.md`。

## 已确认的事实（不要重复调研，直接采信）

- 卡读模式 USB ID `301A:2801`、inquiry `SMTLINK CARDREADER 1.00`、序列号 `20201111000001` —— 与 SL6801 指纹完全吻合。
- Bootloader（ROM 刷机）模式 USB ID `301A:2800`、`SMTLINK DEVICE 2.00`。进法：关机 → 按住某个按键（机型间不同，常见是左键或“下一曲”键，需逐个试）→ 插 USB。
- 芯片：QFN-48 双核 Cortex-M4F（CPU0 FreeRTOS + 外设/解码/蓝牙，CPU1 UI），片内 2MB flash，无外部闪存；原固件为 FreeRTOS + LVGL v8.3 + FatFs，视频只支持 MJPEG AVI（不支持 mp4）。
- 本机是**240×320 触摸屏**（2 张 240×320 全屏图确认），触摸 IC 驱动为 **CST726**（`tp_drv_cst726_reset`、`/dev/tp`、`TP version:`）。**社区现成的自定义 UI 固件（MAV-MP3、yp3-nova-os、dbrant 的 out.bin）全部只适配 128×160 屏 + 实体键 + 特定固件版本，绝不能直接刷到本机。**
- **本机硬件功能清单已确认并写入 README 第 10 节**（2026-12-30，全部基于固件字符串/节点/函数符号离线分析，未做写入）：内置扬声器 + 耳机插孔（带插入检测，FM 天线也用它）、内置麦克风录音（WAV/ADPCM，支持声控 VAD/定时/耳机监听）、FM 收音机（频段可切）、经典蓝牙（名 `YP3_a5`，A2DP 外连蓝牙耳机 + HFP 免提通话 + 通话录音代码；A2DP Sink 是否开启不确定）、解码 MP3/WAV/FLAC/APE/WMA/AAC(.m4a)/OGG、图片 JPG/BMP、视频仅 MJPEG AVI、microSD 卡（媒体全在卡上，实测 250GB 正常）、PMU 锂电充放电管理、RTC 双闹钟（含关机闹钟确认提示）、按键灯与 onoff/pvsync 按键逻辑、USB 仅 device 模式（3 条固件升级路径：本机存储/电脑/串口）。**未确定项**：LCD 控制器是 GC9306 还是 ST7789S（两套驱动都在固件里）、FM 芯片具体型号、物理接口形态与实体键数量、OTG host（倾向无，仅见 `usbd_*`）。**无证据项（别被 UI 图或同源代码误导）**：相机图标只是主屏壁纸图片，无摄像头硬件；无陀螺仪/计步/震动马达/心率/NFC/红外/Wi-Fi/GPS；`watch_*` 符号只是与智能手表同源的 UI 框架。
- **本机固件已备份并分析（2026-12-30）**：`backups/20261230-001246/firmware_2M.bin`（sha256 `6d7dbf4f9174919292c40e1d34f901e6800103bd5c48c742e56109d386070895`），卡读模式只读取得、两次读取一致。版本号 **`yp3_2.0.43`**（与 dbrant 原机同版本串），bootloader/TONE 与 dbrant 原机相同但应用区是**不同构建**：FIRM 0xe000 大小 0x1ea8f0、`.data` flash 0x39470-0x474a0、字符串 318 条 × 6 语言（zh/de/en/fr/it/es）、12 张图片（含 2 张 240×320）、**无空闲 flash**（TONE 0x1f9000+0x2038，PSMP 0x1fc000）。主 UI 中文字体在 flash 0x46588（7023 字形，覆盖全部 399 个中文字符），但 dbrant `find_fonts` 因回调指针在 `.data` 而漏识别它。详细数据见 README 第 9 节与 `analysis/firmware_2M-20261230-001310/REPORT.txt`。
- Linux 卡读模式坑：usb-storage 分区探测读卡尾会让播放器挂死 15s 后复位循环；主机侧用 `options usb-storage quirks=301a:2801:i`（/etc/modprobe.d/smtlink-usb-storage.conf）+ udev 规则解决（README 9.2）。

## 安全红线（执行任何写操作前必须遵守）

1. **默认只做只读操作。** 未经用户在当前会话明确确认“可以写固件/刷入”，**禁止执行** `write_flash`、`erase_flash`、`write_mem`、`simple_exec`/`exec`（加载 payload 进卡读模式会导致挂死）。
2. 使用 `smtlink_dump` 时：bootloader 模式（2800）命令前必须加 `init`；卡读模式（2801）用 `--id 301a:2801` 且**绝对不加 `init`**。
3. **永远不写 flash `0x000000–0x012000`**（boot 引导区）。自定义代码只能放确认空闲的分区后区域。
4. 写操作前必须存在本机完整 2MB 备份且 sha256 校验通过；写入时直插 USB 不经过 Hub，保持供电稳定，严禁中断。
5. 刷机前用 `lsblk` 找到 SMTLINK 对应磁盘并只执行 `unmount`（卸载文件系统），**绝不**对该设备执行格式化/mkfs/dd 覆盖，注意别认错别的硬盘盘符。

## 当前阶段的任务

已完成（2026-12-30）：

1. ~~环境准备与首次只读固件备份~~ —— 已用 `scripts/dump-readonly.sh --card-reader` 取得 2MB 备份并校验。
2. ~~克隆 `dbrant/SL6801_player`、用 `tools/slfw.py info` 与 `tools/assets.py unpack/preview` 分析副本~~ —— 已做，见 README 第 9 节；`scripts/analyze-dump.sh` 可一键重跑。

下一步（等用户决定，未获明确确认前禁止任何写操作）：

1. 用户从 README 9.4 的三个方案里选：**① 同尺寸换皮肤**（低风险，PC 侧已验证可打包）/ ② 改界面文字（需先扩展工具解决无空闲 flash + 字体识别）/ ③ 注入自定义应用（高风险，不建议）。
2. 若选 ①：先验证进入 bootloader 模式（301a:2800；关机按住候选键插 USB）并再取一份 bootloader 模式 2MB 备份与卡读模式备份比对 sha256，确认 `write_flash` 路径可用；再由用户明确确认后写入。
3. 任何分析都继续只操作 `analysis/` 或 `/tmp` 下的副本，原始 `backups/` 只读不动；硬件能力结论以 README 第 10 节为准，新发现补充到该节。
