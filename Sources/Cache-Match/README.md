# 只读缓存匹配与整页重建

本工具独立于内核驱动，用于更新前的完整函数、引用绑定和缓存文件布局核对。兼容实现通过唯一性扫描与有界读取后生成审查页面，不生成/安装 kext，不改 EFI、系统缓存或进程页面，不提交 GPU。

设置 `CXX` 与 `SDKROOT`，运行 `python3 build.py`；运行 `python3 test_inventory.py` 检查文件布局拒绝条件。预编译工具与入口位于 [Tools/CacheMatch](../../Tools/CacheMatch)。

174 项解析器对照在常规/UBSan 下通过，另有 22 项缓存文件布局测试；本机 16 页重建与现用载荷一致。不同 UUID/搬移的成功用例为合成对照，不代表任意真实系统版本兼容。运行时自动适配的范围见 [图形说明](../../docs/graphics.md)。上游固定于 steve12311/NootedRed `ac1a08e234b0f0c5391217746d0a72b0375e6c91`，许可原文随目录保留。
