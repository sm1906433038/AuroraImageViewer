# AuroraImageViewer · 晨曦图览

轻量级图片查看器，基于 **Qt 6 + C++17** 构建。

> 项目地址：<https://github.com/sm1906433038/AuroraImageViewer>

## 功能特性

- 支持 JPG / PNG / BMP / GIF / WEBP / ICO / SVG 等常见图片格式
- 文件夹内快速浏览（方向键切换）
- 图片裁剪
- 收藏夹管理
- 全屏查看
- 缩放 / 适应窗口
- 复制图片到剪贴板
- 删除文件（回收站）

## 系统要求

- Windows 10 / 11 (64-bit)
- 如提示缺少 DLL，运行包内 `vc_redist.x64.exe` 或安装 [VC++ 运行时](https://aka.ms/vs/17/release/vc_redist.x64.exe)

## 编译

### 依赖

- Visual Studio 2022（C++ 桌面开发工作负载）
- Qt 6 (≥ 6.5，MSVC 2022 64-bit kit)
- CMake ≥ 3.20
- Ninja（VS 自带）

### 构建步骤

```powershell
cd D:\AuroraImageViewer
.\scripts\build.ps1
```

### 打包分发

```powershell
.\scripts\package.ps1 -Version 1.0.0
```

产物：`dist\ImageViewer-1.0.0-win64.zip`

### 发布到 GitHub Releases

```powershell
.\scripts\publish-release.ps1 -Tag v1.0.0
```

## 快捷键

| 键 | 功能 |
|---|---|
| `←` / `→` | 上一张 / 下一张 |
| `Ctrl+O` | 打开文件 |
| `F11` | 全屏 |
| `Ctrl+C` | 复制图片 |
| `Delete` | 删除当前图片 |
| `+` / `-` | 缩放 |
| `Ctrl+0` | 适应窗口 |

## 项目结构

```
AuroraImageViewer/
├── CMakeLists.txt
├── resources/
│   ├── resources.qrc
│   └── icons/
├── scripts/
│   ├── build.ps1
│   ├── package.ps1
│   └── publish-release.ps1
└── src/
    ├── main.cpp
    ├── MainWindow.{h,cpp}
    ├── ImageCanvas.{h,cpp}
    ├── CropOverlay.{h,cpp}
    ├── FolderNavigator.{h,cpp}
    └── FavoritesStore.{h,cpp}
```

## License

MIT