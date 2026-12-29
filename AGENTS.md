# 给接手 Qoder 会话的上下文说明

本仓库记录一台国产触摸屏 MP4 播放器（Smartlink **SL6801** 芯片方案）的逆向与自定义固件调研。完整细节请先读 `README.md`。

## 已确认的事实（不要重复调研，直接采信）

- 卡读模式 USB ID `301A:2801`、inquiry `SMTLINK CARDREADER 1.00`、序列号 `20201111000001` —— 与 SL6801 指纹完全吻合。
- Bootloader（ROM 刷机）模式 USB ID `301A:2800`、`SMTLINK DEVICE 2.00`。进法：关机 → 按住某个按键（机型间不同，常见是左键或“下一曲”键，需逐个试）→ 插 USB。
- 芯片：QFN-48 双核 Cortex-M4F（CPU0 FreeRTOS + 外设/解码/蓝牙，CPU1 UI），片内 2MB flash，无外部闪存；原固件为 FreeRTOS + LVGL v8.3 + FatFs，视频只支持 MJPEG AVI（不支持 mp4）。
- 本机是**触摸屏 + 更大屏**（疑似 240×320 或 320×240，未最终确认）。**社区现成的自定义 UI 固件（MAV-MP3、yp3-nova-os、dbrant 的 out.bin）全部只适配 128×160 屏 + 实体键 + 特定固件版本，绝不能直接刷到本机。**
- 当前尚未读取过本机固件 dump，本机固件版本号未知（需要用户在机器关于页查看，或从 dump 里 strings 找 `yp3_`）。

## 安全红线（执行任何写操作前必须遵守）

1. **默认只做只读操作。** 未经用户在当前会话明确确认“可以写固件/刷入”，**禁止执行** `write_flash`、`erase_flash`、`write_mem`、`simple_exec`/`exec`（加载 payload 进卡读模式会导致挂死）。
2. 使用 `smtlink_dump` 时：bootloader 模式（2800）命令前必须加 `init`；卡读模式（2801）用 `--id 301a:2801` 且**绝对不加 `init`**。
3. **永远不写 flash `0x000000–0x012000`**（boot 引导区）。自定义代码只能放确认空闲的分区后区域。
4. 写操作前必须存在本机完整 2MB 备份且 sha256 校验通过；写入时直插 USB 不经过 Hub，保持供电稳定，严禁中断。
5. 刷机前用 `lsblk` 找到 SMTLINK 对应磁盘并只执行 `unmount`（卸载文件系统），**绝不**对该设备执行格式化/mkfs/dd 覆盖，注意别认错别的硬盘盘符。

## 当前阶段的任务

1. 帮用户跑通本仓库脚本完成环境准备与首次**只读固件备份**（`scripts/setup-linux.sh`、`scripts/dump-readonly.sh`）。
2. 拿到备份后，克隆 `https://github.com/dbrant/SL6801_player`，在其 Python 环境（venv 装 `Pillow`）中**只对 dump 文件的本地副本**执行 `tools/slfw.py info` 与 `tools/assets.py unpack` / `preview`，确认分区布局、固件版本号、UI 资源结构。
3. 向用户汇报屏幕分辨率/固件版本对应的可行性评估（换资源皮肤 vs hook 注入自定义应用），给出方案和风险，由用户决定是否进入写入阶段。
