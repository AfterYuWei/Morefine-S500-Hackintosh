# Morefine S500+ Hackintosh

Morefine S500+ 的 macOS Tahoe EFI，基于 **OpenCore 1.0.8 RELEASE**。当前版本包含 AMD 核显驱动、Intel AX200 Wi‑Fi 和蓝牙、两块 Realtek 有线网卡、USB 映射及 AMD 电源管理。

## 硬件与系统

| 项目 | 配置 |
| --- | --- |
| 主机 | Morefine S500+ |
| 处理器 | AMD Ryzen 7 5825U，8 核 16 线程 |
| 核显 | AMD 集成显卡，PCI ID `1002:15e7` |
| Wi‑Fi / 蓝牙 | Intel AX200 |
| 有线网卡 | Realtek RTL8111、RTL8125 |
| 存储 | NVMe SSD |
| SMBIOS | `iMacPro1,1` |
| 验证系统 | macOS 26.7.1 / 25G241，Darwin 25.6.0 |

## 功能状态

| 功能 | 本机验证情况 |
| --- | --- |
| OpenCore 引导 | 2026-12-23 移除 `cpuname` 与调试启动参数以规避 macOS 26.7.5 APFS 密封卷哈希校验失败；`ocvalidate` 校验通过，待写入 SSD 并重启验证 |
| SD 备用启动 | 已用相同机型和驱动启动 macOS 26.7.1。备用卡保留独立启动入口 |
| 核显 | NootedRed 1.0.0 预发布版，启用 DisplayFix 和 VideoFix |
| 无线与蓝牙 | 已更新 AX200 驱动，当前版本的连续互通和隔空投送待复测 |

### 早期版本的测试记录

以下结果来自此前的 SD 测试，供对照使用。

| 功能 | 历史结果 |
| --- | --- |
| Wi‑Fi 与蓝牙 | SD 会话下 AX200 已联网，蓝牙与连续互通补丁已加载 |
| 通用剪贴板 | SD 会话下 iPad → Mac、Mac → iPad 均实测通过 |
| 隔空投送 | 已观察到 AWDL 在 149 信道双向收发，文件完整传输待验证 |
| 有线网络 | 两个驱动均已加载，RTL8125 端口观察到 1 Gbps 链路 |
| USB、NVMe 与 CPU 电源管理 | USB 映射已配置，NVMeFix 和 AMD CPU 电源管理与传感器插件已加载 |
| 3.5mm 音频、休眠与 DRM | 3.5mm 音频未配置，休眠与 DRM 待实测 |

在本机实际环境中，AX200 在 `CN` 地区把 149 标为被动信道。附近缺少 149–161 信标时曾回到 6，出现 iPad 能发现 Mac、投送停在等待中的情况。后续已观察到 149 信道和直连收发。 [上游信道排查](https://github.com/retropineaple/ForbiddenItlwm/blob/v0.7.0-beta.4/docs/TROUBLESHOOTING.md) · [验证摘要](docs/current-validation.json)

## 主要组件

| 组件 | 版本 | 用途 |
| --- | --- | --- |
| Lilu | 1.7.2 | 补丁框架 |
| VirtualSMC | 1.3.8 | SMC 兼容 |
| NootedRed | v1.0.0-pre-release.3 | AMD 核显、DisplayFix 与 VideoFix |
| AMFIPass | 1.4.1 | Tahoe 签名兼容 |
| RestrictEvents | 1.1.6 | 系统兼容与 OTA 更新支持（`revpatch=sbvmm`，已移除 `cpuname`） |
| AppleMCEReporterDisabler | 1.2 | AMD 平台兼容 |
| ForbiddenItlwm | 0.7.0-beta.4 | AX200 Wi‑Fi 与 AWDL |
| BTLEAdvFixup | 0.9.13 | Intel 低功耗蓝牙广播 |
| IntelBluetoothFirmware | 2.5.4 | lshbluesky 分支的 Intel 蓝牙固件 |
| BlueToolFixup | 2.7.2 | macOS 蓝牙框架兼容 |
| RealtekRTL8111 | 3.0.0，包内 3.0.4 | Realtek 千兆网卡 |
| LucyRTL8125Ethernet | 1.2.4，包内 1.2.400 | Realtek 2.5GbE 网卡 |
| USBToolBox / UTBMap | 1.2.0 / 1.1 | USB 映射框架和本机端口表 |
| NVMeFix | 1.1.3 | NVMe 电源管理 |
| AMDRyzenCPUPowerManagement / SMCAMDProcessor | 0.7.2f1 发布包 | AMD CPU 电源管理与 SMC 传感器 |
| RyzenHV | 0.7.8，`031cb54` | AMD 虚拟化，包含 PR #12 的睡眠和时钟改动 |

各组件的发布来源和散列见 [第三方组件说明](Sources/Kext-Addons)。图形核心及更早的独立 GLDualQuadFix 配置见 [图形说明](docs/graphics.md)。

## 使用方法

1. 备份现有 EFI。下载或克隆仓库，使用 [EFI/](EFI) 目录。
2. 为 `iMacPro1,1` 生成自己的 SMBIOS 身份，在 `EFI/OC/config.plist` 的 `PlatformInfo/Generic` 填写 SystemSerialNumber、MLB、SystemUUID 和六字节 ROM。公开版已清除本机独有的身份和 PVE 磁盘入口。
3. 核对自己的硬件、USB 映射和内核补丁，用 OpenCore 1.0.8 的 `ocvalidate` 检查配置。图形配置保留原有 SIP 设置 `430A0000`，会放宽部分 SIP 保护。
4. 先在备用 U 盘或 SD 卡启动验证，再更新 SSD。`Kernel/Add` 中使用 ForbiddenItlwm 和 BTLEAdvFixup，保留 IntelBluetoothFirmware 与 BlueToolFixup。
5. 启动后用 `kmutil showloaded` 查看驱动。以实际 Wi‑Fi 连接、跨设备粘贴和文件传输结果验收连续互通功能。 [ForbiddenItlwm 安装说明](https://github.com/retropineaple/ForbiddenItlwm/blob/v0.7.0-beta.4/docs/INSTALL.md)

## 目录说明

| 目录 | 内容 |
| --- | --- |
| [EFI](EFI) | OpenCore、ACPI、UEFI 驱动、Kext 和配置 |
| [Sources](Sources) | 当前源码来源及历史本地修订源码 |
| [Tools](Tools) | 附加驱动和历史图形修订的检查工具 |
| [docs](docs) | 验证摘要、EFI 文件散列及历史图形说明 |
| [LICENSES](LICENSES) | 第三方许可与来源说明 |

## 参考与致谢

- 引导、资源和配置参考来自 OpenCorePkg、OcBinaryData、Dortania 和 AMD Vanilla。 [OpenCorePkg](https://github.com/acidanthera/OpenCorePkg) · [OcBinaryData](https://github.com/acidanthera/OcBinaryData) · [Dortania 指南](https://dortania.github.io/OpenCore-Install-Guide/) · [AMD Vanilla](https://github.com/AMD-OSX/AMD_Vanilla)
- 核显工作源自 ChefKissInc/NootedRed 和 steve12311 的维护分支。 [ChefKissInc/NootedRed](https://github.com/ChefKissInc/NootedRed) · [v1.0.0-pre-release.3](https://github.com/steve12311/NootedRed/releases/tag/v1.0.0-pre-release.3)
- 补丁框架、SMC、NVMe 兼容及构建依赖来自 Acidanthera，AMFIPass 使用 OCLP 分发的 dhinakg 组件，AppleMCEReporterDisabler 保留 XLNC 署名。 [Lilu](https://github.com/acidanthera/Lilu) · [VirtualSMC](https://github.com/acidanthera/VirtualSMC) · [RestrictEvents](https://github.com/acidanthera/RestrictEvents) · [NVMeFix](https://github.com/acidanthera/NVMeFix) · [MacKernelSDK](https://github.com/acidanthera/MacKernelSDK) · [OpenCore Legacy Patcher](https://github.com/dortania/OpenCore-Legacy-Patcher)
- Intel 无线与蓝牙组件来自 ForbiddenItlwm、OpenIntelWireless、lshbluesky 及 Acidanthera。 [ForbiddenItlwm](https://github.com/retropineaple/ForbiddenItlwm) · [itlwm](https://github.com/OpenIntelWireless/itlwm) · [IntelBluetoothFirmware](https://github.com/OpenIntelWireless/IntelBluetoothFirmware) · [lshbluesky 分支](https://github.com/lshbluesky/IntelBluetoothFirmware) · [BrcmPatchRAM](https://github.com/acidanthera/BrcmPatchRAM)
- 多谢 Mieze、USBToolBox、trulyspinach、OverlordDev 和 quangnguyenn98 的驱动与工具。 [RTL8111](https://github.com/Mieze/RTL8111_driver_for_OS_X) · [RTL8125](https://github.com/Mieze/LucyRTL8125Ethernet) · [USBToolBox](https://github.com/USBToolBox/kext) · [AMD CPU 插件](https://github.com/trulyspinach/SMCAMDProcessor) · [RyzenHV PR #12](https://github.com/OverlordDev/ryzen-hypervisor.framework/pull/12)

各组件沿用各自的许可证和署名。 [许可证](LICENSES) · [源码与构建](Sources)
