# Lightweight Updater

轻量 Windows 单文件自动更新器。主程序释放并启动 `updater.exe`，更新器负责下载新 `exe`、校验 `SHA256`、备份旧文件、替换目标文件，并启动新版本。

## 参数

```powershell
updater.exe `
  --url "https://example.com/app.exe" `
  --sha256 "<64位sha256>" `
  --target "C:\Path\App.exe" `
  --launch "C:\Path\App.exe" `
  --args "--updated" `
  --title "正在更新" `
  --timeout 120
```

必填参数：`--url`、`--sha256`、`--target`。

## 退出码

- `0`：成功
- `10`：参数错误
- `20`：下载失败
- `30`：校验失败
- `40`：目标程序占用或等待退出被取消
- `50`：替换失败
- `60`：启动失败

## 构建

推荐使用 Visual Studio Build Tools 的 x64 开发者环境：

```powershell
cmake -S . -B build-msvc -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build-msvc
ctest --test-dir build-msvc --output-on-failure
```

当前目标是 Release/MinSizeRel 产物小于 `500KB`。
