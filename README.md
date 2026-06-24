# Lightweight Updater

轻量 Windows 单文件自动更新器。主程序释放并启动 `updater.exe`，更新器负责下载新 `exe`、校验 `SHA256`/`MD5`、备份旧文件（若存在）、写入目标文件，并启动新版本。

下载阶段会自动探测服务器是否支持 HTTP Range。文件大于等于 `4MB`、服务器返回 `206 Partial Content` 且响应包含可解析的 `Content-Range` 总大小时，更新器最多使用 `4` 个线程分片下载；否则自动退回单线程下载。

更新窗口使用原生 Win32/GDI+ 双缓冲自绘科幻风格界面，固定 `720x480` 无边框窗口并在当前屏幕工作区居中显示，绘制深蓝发光背景、线框立方体、信息卡、霓虹进度条和自绘关闭按钮。界面显示当前状态、文件名称、已下载/总大小、下载速度和百分比。文件名优先来自 `Content-Disposition`，其次来自 URL（支持 UTF-8 百分号编码），最后回退到 `--target`。

## 参数

```powershell
updater.exe `
  --url "https://example.com/app.exe" `
  --sha256 "<64位sha256>" `
  --md5 "<32位md5>" `
  --target "C:\Path\App.exe" `
  --launch "C:\Path\App.exe" `
  --args "--updated" `
  --title "正在更新" `
  --timeout 120 `
  --help
```

必填参数：`--url`、`--target`，以及 `--sha256` / `--md5` 至少一个。若同时传入 `--sha256` 和 `--md5`，两者都必须校验通过。`--target` 不要求预先存在；当下载响应或 URL 可解析出文件名时，更新器会保留 `--target` 的目录并使用下载文件名作为最终落盘文件名；解析不到时才使用 `--target` 自带文件名。目标文件存在时会先备份为 `<目标路径>.bak`，不存在时直接写入新文件。

运行 `updater.exe --help`、`updater.exe -h` 或 `updater.exe /?` 可查看全部参数说明。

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
cmake --preset windows-minsize
cmake --build --preset windows-minsize
ctest --preset windows-minsize
```

当前目标是 Release/MinSizeRel 产物小于 `500KB`。

可选运行本地 HTTP 集成测试：

```powershell
python tests\integration_download.py build\updater.exe
```
