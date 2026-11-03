# 源码与构建

| 路径 | 内容 |
| --- | --- |
| `NootedRed-Current-Source.zip` | 对应现用核心的完整本地源码、构建/打包与初始化审计、固定 Lilu/MacKernelSDK 依赖及许可证 |
| [GLDualQuadFix](GLDualQuadFix) | 0.3.5 原生签名页面桥接、条件 DualQuad、SE/CU、Main10 参数及真实回调 CPU 对照 |
| [Cache-Match](Cache-Match) | 更新前只读函数/引用匹配、缓存布局验证和审查页面重建 |
| [ACPI](ACPI) | AX200 电源适配 DSL |
| [Kext-Addons](Kext-Addons) | 第三方组件的固定发布来源 |

## NootedRed 核心

直接上游为 [steve12311/NootedRed](https://github.com/steve12311/NootedRed)，核心基线提交 `1983f326ebedda9e5596ee6e8ba47af52420ec11`，派生自 [ChefKissInc/NootedRed](https://github.com/ChefKissInc/NootedRed)。本地版本保留 compute 提交桥接、KernelVersion 优先初始化，以及由 `-XianVCNEncodeTrial` 控制的 VCN 试验桥接。本次选择性合入 pre15 提交 `690e6c528e59adfa0f0daf12628bf2f1bb4cf8bb` 的引擎分配失败处理、rel32 边界检查和 Main10 能力声明，版本为本地 0.9.1，修订 `Clean-Tahoe-Core-2+Pre15-Backport-1`；不是官方 0.9.1 发布。

解压源码 ZIP 后设置 `CLANG` 与 `SDKROOT`，依次运行 `build-local.py` 和 `package-kext.py`。固定 26 个 C++ 单元，打包脚本使用随附的 `bundle-info.plist`。编译器和系统 SDK 需自行准备，不会安装驱动。

固定依赖为 Lilu `0515f40b7f2a096adc85e832a4c6104fbd07f936` 与 MacKernelSDK `7af1933c27aefcbdf4809ee44478829aad30f9c1`。GLDualQuadFix 可共享该依赖目录。0.9.1 核心和 0.3.5 插件的源码包经独立解压重建，整个签名组件均与分发二进制逐字节一致。新版本已通过重启加载、页面核验和用户初步软件使用反馈；Main10 硬件/像素验收及长期稳定性未验证。

渲染及只读解析器参考 [steve12311/NootedRed pre-release.9 固定提交](https://github.com/steve12311/NootedRed/tree/ac1a08e234b0f0c5391217746d0a72b0375e6c91)；本地内核采用全局原生页面校验桥接，运行时仅接受已知实现的兼容布局。实现、许可与验证范围见各目录及 [当前验证摘要](../docs/current-validation.json)。
