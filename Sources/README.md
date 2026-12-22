# 源码与构建

| 路径 | 内容 |
| --- | --- |
| [NootedRed-Current-Source.zip](NootedRed-Current-Source.zip) | 历史版本 v0.9.0 的完整源码、构建脚本、固定依赖及许可证 |
| [Kext-Addons](Kext-Addons) | 当前第三方组件的固定来源与散列 |
| [ACPI](ACPI) | AX200 电源适配 DSL |
| [GLDualQuadFix](GLDualQuadFix) | 历史图形插件 0.3.5 和回归工具 |
| [Cache-Match](Cache-Match) | 历史图形核心的只读缓存匹配和验证工具 |

当前 EFI 使用 [NootedRed v1.0.0-pre-release.3](https://github.com/steve12311/NootedRed/releases/tag/v1.0.0-pre-release.3) 的 RELEASE 构建，经本地 ad-hoc 签名。发布包与签名后二进制的 SHA-256 见 [验证摘要](../docs/current-validation.json)。

## NootedRed v0.9.0 历史构建

核心固定在 steve12311/NootedRed 的 v0.9.0 正式版提交 `89090e30a918b6fdeaaaad58c162bf18c99f91dc`。源码包保留上游实现，附带本地 x86_64 构建和签名脚本。依赖为 Lilu `0515f40b7f2a096adc85e832a4c6104fbd07f936` 与 MacKernelSDK `7af1933c27aefcbdf4809ee44478829aad30f9c1`。 [固定上游源码](https://github.com/steve12311/NootedRed/tree/89090e30a918b6fdeaaaad58c162bf18c99f91dc)

解压后设置 `SDKROOT`，可选设置 `CLANG`，依次运行 `build-local.py` 和 `package-kext.py`。脚本输出 ad-hoc 签名的 `build-package/NootedRed-Tahoe.kext`。此源码包在 v0.9.0 构建时已独立重建，签名组件与当时的 EFI 逐字节一致。 [验证摘要](../docs/current-validation.json)

早前的 pre15 本地修订与独立 GLDualQuadFix 发布文件可以在历史提交中查阅。 [pre15 历史提交](https://github.com/AfterYuWei/Morefine-S500-Hackintosh/tree/5a0b70ae1683b56c3c169efd2433c3d34cd4532c)
