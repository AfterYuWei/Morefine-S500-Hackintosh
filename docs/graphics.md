# 图形适配

## 当前核显驱动

当前 EFI 使用 [NootedRed v1.0.0-pre-release.3](https://github.com/steve12311/NootedRed/releases/tag/v1.0.0-pre-release.3) 的 RELEASE 构建，经本地 ad-hoc 签名。发布包与签名后二进制的 SHA-256 见 [验证摘要](current-validation.json)。配置保留 `-NRedDisplayFix` 和 `-NRedVideoFix`。

## 历史 v0.9.0 构建

EFI 中的 NootedRed 取自 steve12311/NootedRed v0.9.0 提交 `89090e3`，使用本地 x86_64 构建。`-NRedDisplayFix` 启用原生 RB+ 双源混合和 OpenGL/Metal 拓扑修正，`-NRedVideoFix` 启用上游 VCN 与 VP9 路径。当时的 EFI 使用 NootedRed 内置图形修补。 [正式版发布说明](https://github.com/steve12311/NootedRed/releases/tag/v0.9.0)

macOS 26.7.1 (`25G241`) 上，SD 会话加载了预期的 NootedRed UUID `661A8418-0112-37A9-934C-E3EFD68D7AF8`。同一二进制已写入 SSD 的 RELEASE EFI。2026-12-05 从 SSD 独立启动后，系统识别到 AMD Radeon RX Renoir Graphics（2 GB）。实际视频编码、像素回读和长期应用回归待验证。 [构建来源](../Sources)

## pre15 历史配置

NootedRed 0.9.1 本地修订负责 AMD 核显兼容与 VCN 试验桥接，GLDualQuadFix 0.3.5 提供全局 OpenGL、Metal 和 AMD VA 页面修补。2026-11-03 重启加载与全部目标页面已核验，用户反馈“软件正常”，初步使用验证通过；具体应用动作、Main10 实际编码与长期稳定性未验证。范围仍为 macOS 26.7.1 / 25G241、Darwin 25.6 与单核显 `1002:15e7`。新增条件 DualQuad、SE/CU 与实验性 Main10 的范围见 [pre15 合入说明](pre15-backport.md)。

### 渲染与运行时适配

| 项目 | 行为 |
| --- | --- |
| 原生同步 | 撤回旧的强制即时同步，保留原生同步策略及已有 SRD / LegacyBlend 修补 |
| ComputeScratch | 使用本机 15e7 对应的 Scratch 计算修补，保留既有分配/释放路径 |
| SubmitGuard | 只填充命令缓冲未使用的尾部；同批相邻缓冲、范围、对齐与容量受限检查通过后处理 |
| 运行时缓存适配 | 从已通过原生校验的映像头识别布局，按当前文件位置定位完整代码页，不依赖固定缓存编号和原文件页偏移 |

原生 `cs_validate_page` 先执行，输出保持原值。只有校验有效、未污染、可执行的代码页才能改写；映像元数据证明可为 NX。映像安装名、Mach-O UUID、命令结构和节 ABI 必须符合记录，各段须保持统一地址偏移；代码页完整 4KB 内容匹配，只允许经过字段验证的 Mach-O 重定位元数据变化，写入时仅替换载荷字节。新实现或不满足约束的布局不自动套用。

SubmitGuard 使用现有可执行映像留白，入口和守卫通过相对跳转连接；入口须等待同一 vnode 与代次的映像证明及守卫页就绪。没有进程名白名单、私有 COW、进程签名放行或系统缓存磁盘改写。无锁资源时保留原静态渲染/视频基线，停用自动适配与 SubmitGuard。

### 视频试验

历史配置使用 `-XianVCNEncodeTrial`，将 NootedRed 的试验桥接与 GLDualQuadFix 的 21 项 AMD VA 页面修改配合使用。2026-10-22 完成 H.264 720p/1080p 与 HEVC 1080p 的短时硬件选择、8 帧输出及已知图案像素对照，并记录了实际 UU HEVC 会话产帧。UU 的 HEVC 额外排队、低延迟与长期稳定性仍待解决或验证。

2026-10-25 更新使用相同核心与 21 项视频载荷，验证范围为当时的启动页面、运行时路径和 Edge 原视频基本使用。

### 0.3.4 历史验证

2026-10-25 本机已从 SSD 重启进入 0.3.4：两个映像证明均确认，16 个缓存模板、GL、SubmitGuard 跳转与 RX 权限符合预期；驱动写入的 Metal/视频执行位图完整。一次小型 Metal 命令缓冲的 64 项整数输出与 CPU 参考一致，用户确认 QQ/Codex、网易云原歌单和 Edge 原视频均正常。所选启动后签名/GPU 日志无匹配错误或对应新诊断报告。

这次初步验收覆盖当时的本机缓存。用户逐项操作时长、实际 Scratch 分配及命令尾写入未直接测量，其他真实缓存布局、睡眠唤醒和长期稳定性也待验证。

历史源码与工具见 [GLDualQuadFix](../Sources/GLDualQuadFix) 和 [缓存匹配工具](../Tools/CacheMatch/检查动态缓存匹配.command)。 [pre15 历史验证摘要](https://github.com/AfterYuWei/Morefine-S500-Hackintosh/blob/5a0b70ae1683b56c3c169efd2433c3d34cd4532c/docs/current-validation.json)
