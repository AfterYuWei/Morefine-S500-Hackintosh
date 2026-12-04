# 固定第三方组件来源

[upstream-assets.json](upstream-assets.json) 记录当前 NVMeFix、AMD 电源和 SMC 插件、无线、有线及 RyzenHV 组件的固定来源。蓝牙固件使用 lshbluesky 的 IntelBluetoothFirmware 2.5.3。Wi‑Fi 与低功耗蓝牙广播使用同一发布标签的 ForbiddenItlwm 和 BTLEAdvFixup Tahoe 构建。两种无线发布包已逐项核对原始散列，包中的驱动为上游未签名版本。 [无线组件发布](https://github.com/retropineaple/ForbiddenItlwm/releases/tag/v0.7.0-beta.2) · [Intel 蓝牙固件发布](https://github.com/lshbluesky/IntelBluetoothFirmware/releases/tag/v2.5.3)

无线驱动与广播补丁的对应源码位于固定标签内。RyzenHV 0.7.8 使用 PR #12 的 `031cb54` 本地构建。 [ForbiddenItlwm 对应源码](https://github.com/retropineaple/ForbiddenItlwm/archive/refs/tags/v0.7.0-beta.2.tar.gz) · [RyzenHV 对应源码](https://github.com/OverlordDev/ryzen-hypervisor.framework/pull/12/commits/031cb540965d2d638e2b1a5877a68e1e63620d60) · [第三方许可证](../../LICENSES)
