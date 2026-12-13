<div align="center">

<img src="pics/snaprail.png" width="96" alt="SnapRail 图标">

# SnapRail

**Windows 截图、贴图与本地识别工具**

[English](docs/README.en.md) · [简体中文](#snaprail) · [繁體中文](docs/README.zh-TW.md) · [日本語](docs/README.ja.md) · [한국어](docs/README.ko.md) · [Français](docs/README.fr.md) · [Deutsch](docs/README.de.md) · [Español](docs/README.es.md)

[![版本](https://img.shields.io/github/v/tag/jinmeng3/SnapRail?sort=date&label=%E7%89%88%E6%9C%AC&style=flat-square)](https://github.com/jinmeng3/SnapRail/releases/latest) [![Windows](https://img.shields.io/badge/Windows-10%20%2F%2011-3b82f6?style=flat-square)](#系统要求) [![AGPL-3.0](https://img.shields.io/badge/License-AGPL--3.0-3b82f6?style=flat-square)](LICENSE-AGPL-3.0)

</div>

SnapRail 是一个面向 Windows 的轻量截图工具，支持截图标注、桌面贴图、滚动长截图，以及二维码、文字、表格和公式识别。识别与翻译在本机运行，截图不会上传到 SnapRail 服务。

SnapRail fork 自 [MrTangLuyao/sniplite](https://github.com/MrTangLuyao/sniplite)。本仓库继续开发该上游项目，并在下方列出随项目使用的主要组件和模型来源。

<p align="center">
  <img src="pics/zh/demo-select.png" width="49%" alt="窗口识别、放大镜与像素级选区">
  <img src="pics/zh/demo-edit.png" width="49%" alt="截图标注工具栏与颜色取样放大镜">
</p>
<p align="center">
  <img src="pics/zh/demo-ocr.png" width="49%" alt="OCR 识别文字并保留表格结构">
  <img src="pics/zh/demo-pin.png" width="49%" alt="桌面贴图和标注">
</p>
<p align="center">
  <img src="pics/zh/demo-long.png" width="75%" alt="选取要拼接的滚动页面">
</p>

## 功能

- **截图与标注**：识别窗口和控件，使用放大镜精确选区；绘制矩形、椭圆、线条、箭头、手绘线、文字、序号和马赛克。
- **贴图与收纳**：将截图或剪贴板内容置顶显示、缩放和调节透明度，也可收纳到屏幕边缘的晾衣架。
- **滚动长截图**：上下滚动网页或文档时自动拼接，可复制、保存、贴图或识别。
- **区域录屏**：录制选区并保存为 MP4、WMV 或 GIF。MP4 支持系统声音和麦克风，首选项中可设置帧率和画质。
- **二维码**：识别截图选区中的二维码；结果可复制，SnapRail 不会自动打开识别出的链接。
- **文字与表格**：使用本地 PP-OCRv6 tiny 模型识别文字，保留表格列结构，并可复制为表格或 Markdown。
- **翻译**：将 OCR 结果从英文翻译为中文；表格翻译结合列标题语境并保留行列结构。
- **公式**：使用 Texo-Distill 模型识别公式为 LaTeX，并通过内嵌 MicroTeX 预览和编辑。

## 下载

从 [GitHub Releases](https://github.com/jinmeng3/SnapRail/releases/latest) 下载当前版本：

| 文件 | 内容 |
| --- | --- |
| `SnapRail_setup_full_amd64.exe` | Windows 完整安装包，预装二维码和 FormulaNet 通用 CPU 后端 |
| `SnapRail_setup_amd64.exe` | Windows 联网安装程序，启动后下载完整安装包 |
| `SnapRail_<version>_portable_QR_x64.zip` | 二维码专用便携版 |
| `SnapRail_<version>_portable_OCR_Translation_FormulaNet_CPU_x64.zip` | 通用 CPU 便携版，包含 OCR、英译中和公式识别 |
| `SnapRail_<version>_portable_OCR_Translation_FormulaNet_AVX2_x64.zip` | AVX2 便携版，包含 OCR、英译中和公式识别 |
| `SnapRail_<version>_portable_OCR_Translation_FormulaNet_Vulkan_x64.zip` | Vulkan 便携版，包含 OCR、英译中和公式识别 |
| `SnapRail_ocr.zip` | 可单独安装的 OCR 模块 |

便携版解压后运行 `SnapRail.exe`。QR 专用包内含命令行程序 `SnapRail-cli.com`。Windows 安装版预装二维码与 FormulaNet 通用 CPU 后端；OCR 模块可在首选项安装或删除，公式模块可删除，也可从本机模型和运行库重新安装。全部便携版都包含 MicroTeX 公式预览。

## 快捷键

| 按键 | 作用 |
| --- | --- |
| `F1` | 截图 |
| `F3` | 将剪贴板图片或文字贴到屏幕上 |
| `F4` | 截图并识别文字（需要 OCR 模块） |
| `Ctrl+O` | 识别截图选区中的文字 |
| `Ctrl+Q` | 识别截图选区中的二维码 |
| `Ctrl+L` | 长截图 |
| `Ctrl+Shift+R` | 在截图选区启动录屏 |
| `Ctrl+Shift+G` | 在截图选区启动 GIF 录制 |
| `Ctrl+S` | 保存截图 |
| `Esc` | 取消截图 |

## OCR、公式与后端

OCR 和 FormulaNet 提供通用 CPU、AVX2 和 Vulkan 后端。自动模式优先尝试 Vulkan、AVX2，再回退到通用 CPU；也可在首选项指定后端。OCR、翻译和公式识别在本机处理，不会上传截图或识别文本。

公式预览直接使用内嵌的 MicroTeX。英文 OCR 结果可用随 OCR/Translation 包提供的 Opus-MT 模型翻译为中文；二维码专用包不含翻译模型。

## 性能基准

以下数据来自同一台 Windows 电脑。OCR 与 FormulaNet 各场景先预热 1 次，再用 5 个独立进程运行；表中为 wall-time 中位数。

| 便携包 | QR (ms; 工作集/提交 MiB) | OCR 单行 (ms; 工作集/提交 MiB) | FormulaNet (ms; 工作集/提交 MiB) |
| --- | ---: | ---: | ---: |
| QR-only | 34.5; 9.8/2.1 | — | — |
| QR + OCR CPU | 30.8; 9.8/2.1 | 315.5; 156.1/305.3 | — |
| QR + OCR AVX2 | 30.7; 9.8/2.1 | 237.2; 156.2/305.3 | — |
| QR + OCR Vulkan | 30.5; 9.8/2.1 | 295.9; 84.7/390.2 | — |
| QR + OCR + FormulaNet CPU | 31.7; 9.8/2.1 | 363.8; 156.1/305.3 | 1,428.5; 128.8/288.9 |
| QR + OCR + FormulaNet AVX2 | 32.0; 9.8/2.1 | 249.4; 156.2/305.3 | 477.5; 128.9/288.9 |
| QR + OCR + FormulaNet Vulkan | 31.3; 9.8/2.1 | 343.2; 84.7/390.2 | 386.9; 96.7/351.3 |

QR 使用同一张测试码；OCR 使用 1000×260 RGB 单行文本；FormulaNet 使用 400×100 的 `x² + y² = 1`。计时包括进程启动、模型初始化、预处理和推理。内存为 Windows PSAPI 每 2 ms 采样的进程峰值工作集/峰值提交量，不含专用显存；OCR 峰值包含检测与识别模型。显卡、驱动和系统状态会影响结果。

## 系统要求

- Windows 10 或 Windows 11，x64。
- 截图和标注无需额外运行库。
- AVX2 与 Vulkan 加速取决于处理器、显卡和驱动；通用 CPU 后端可用作回退。
- 安装版和 FormulaNet 便携包包含 FormulaNet 所需模型与 Microsoft Visual C++ x64 运行库。

## 从源码构建

需要 MinGW-w64、CMake 和 Ninja；项目根目录的 `w64devkit` 也可用于构建。运行 `build.bat` 编译程序和本机引擎。运行 `package-all.bat` 生成安装包、QR-only 及 OCR/FormulaNet 便携包和 OCR 模块；完整打包还需要对应 GGUF 模型及 CrispEmbed 运行库。

## 上游项目与第三方许可

SnapRail 是 [MrTangLuyao/sniplite](https://github.com/MrTangLuyao/sniplite) 的 fork；上游项目采用 MIT 许可证。SnapRail 自身采用 [AGPL-3.0](LICENSE-AGPL-3.0)。第三方组件仍按各自许可证分发：

- [CrispEmbed](https://github.com/CrispStrobe/CrispEmbed) 与 [GGML](https://github.com/ggml-org/ggml)：OCR、FormulaNet 与推理运行库；MIT。
- [PaddleOCR](https://github.com/PaddlePaddle/PaddleOCR)：PP-OCRv6 模型来源；Apache-2.0，GGUF 模型由 CrispEmbed 提供。
- [Texo-Distill GGUF](https://huggingface.co/cstr/texo-distill-gguf)：公式识别模型；模型卡标示 AGPL-3.0。
- [Helsinki-NLP/opus-mt-en-zh](https://huggingface.co/Helsinki-NLP/opus-mt-en-zh)：英译中模型；Apache-2.0。翻译引擎适配参考 [CrispASR](https://github.com/CrispStrobe/CrispASR)，MIT。
- [ZXing-C++](https://github.com/zxing-cpp/zxing-cpp)：二维码识别；Apache-2.0。
- [MicroTeX](https://github.com/NanoMichael/MicroTeX)：公式预览；MIT。
- [TinyXML-2](https://github.com/leethomason/tinyxml2)：XML 解析；zlib 许可证。

完整版权声明和组件许可证见源码中的 `third_party/`、`LICENSE-*`、`NOTICE-*` 文件，以及发布包内附带的许可文件。
