# 第三方许可与来源

本仓库是多组件 EFI 配置集合，没有一个统一许可证可以替代各组件的原始许可。组件、修改和再分发应遵循各自许可与固件声明。

- NootedRed 及本地派生版本：见 `NootedRed-TSNPL-1.5.txt`、`NootedRed-FIRMWARE-LICENSE.txt` 及 `Sources/NootedRed-Current-Source.zip`。本地派生版本保留 TSNPL 1.5，含非商业分发条件；AMD 固件声明另行保留。
- OpenCore、Lilu、VirtualSMC、RestrictEvents、BlueToolFixup、Intel 无线与蓝牙：本目录保留取得的上游许可原文。具体分发版本和依赖版本见根目录 README 与源码说明。
- ForbiddenItlwm 与 BTLEAdvFixup 分别沿用固定标签下的 GPL 2.0 和 GPL 3.0 许可，随附 Intel 无线固件声明。 [ForbiddenItlwm 许可](ForbiddenItlwm-LICENSE.txt) · [BTLEAdvFixup 许可](BTLEAdvFixup-LICENSE.txt) · [固件声明](ForbiddenItlwm-iwlwifi-firmware-license.txt) · [对应源码](https://github.com/retropineaple/ForbiddenItlwm/archive/refs/tags/v0.7.0-beta.4.tar.gz)
- RyzenHV 0.7.8 使用 PR #12 的固定提交构建，随附上游 MIT 许可。 [RyzenHV 许可](RyzenHV-LICENSE.txt) · [固定源码](https://github.com/OverlordDev/ryzen-hypervisor.framework/pull/12/commits/031cb540965d2d638e2b1a5877a68e1e63620d60)
- 历史 GLDualQuadFix 的源码和说明见 `Sources/GLDualQuadFix/`，保留 Lilu 的 BSD 许可及署名。原生 Apple 页面与函数匹配数据沿用原权属。
- NVMeFix 1.1.3：上游原始二进制；保留 `acidanthera-NVMeFix-LICENSE.txt` 的完整许可与 Linux 相关声明，固定来源见 `Sources/Kext-Addons/`。
- AMDRyzenCPUPowerManagement / SMCAMDProcessor：trulyspinach 官方 0.7.2f1 发布包原始二进制；保留 `trulyspinach-SMCAMDProcessor-LICENSE.txt` 的 BSD 3-Clause 许可与作者署名。配套 AMD Power Gadget 在本仓库提供官方发布链接与下载散列。
- RealtekRTL8111 / LucyRTL8125Ethernet：感谢 Mieze；GPL 声明见上游源码，本目录保留对应 GPL 原文和来源摘录。
- USBToolBox、AMD_Vanilla、OcBinaryData、AppleMCEReporterDisabler：按上游仓库、包内署名及各文件声明使用，不自行赋予这些组件一个未经上游声明的许可证。
- AMFIPass 1.4.1 的实际取得来源是 [OpenCore-Legacy-Patcher payload](https://github.com/dortania/OpenCore-Legacy-Patcher/blob/main/payloads/Kexts/Acidanthera/AMFIPass-v1.4.1-RELEASE.zip)，保留包内原始署名。OCLP 的许可证不自动替代其第三方 payload 的许可。

各组件的对应源码链接位于根目录“参考与致谢”。历史版本 NootedRed v0.9.0 的完整源码、固定依赖及构建说明随仓库提供，二进制保留作者信息。

`LICENSE-FULL.txt` 补齐原 Dortania 许可摘要引用的完整法律文本，取自 [OpenCore-Install-Guide 官方仓库](https://github.com/dortania/OpenCore-Install-Guide/blob/master/LICENSE-FULL.txt)，原摘要保持原文。

运行时缓存规范化数据及只读匹配器的 NootedRed 派生许可原文保存在 `Sources/GLDualQuadFix/Upstream-NootedRed-LICENSE` 和 `Sources/Cache-Match/LICENSE`。原生 Apple 页面与函数匹配数据不被重新赋予本地原创许可。
