# LightKey 轻钥

Windows 10 / 11 x64 离线密码生成器。单文件运行，无需安装或登录。

[下载 LightKey.exe](https://github.com/YuKiBi0/LightKey/releases/latest/download/LightKey.exe) · [查看版本](https://github.com/YuKiBi0/LightKey/releases)

![LightKey 随机密码模式，密码仅为界面示例](docs/preview.png)

## 使用

双击打开，按 **Enter** 复制密码并收起到托盘。再次按 **Ctrl + Alt + P** 唤起时会生成新密码。单击托盘图标可打开或收起窗口，右键可退出。拖动窗口上沿可调整位置。

| 模式 | 可选项 |
| --- | --- |
| 随机 | 8–128 位，默认 32 位。始终包含大小写字母，勾选的数字和符号各至少出现一次 |
| 易记 | 6–15 个英文单词，用连字符连接。可将首字母大写、在末尾添加一位数字 |
| PIN | 4–12 位数字，允许前导零。仅用于要求数字 PIN 的场景 |

- 点击滑杆右侧的数字可精确输入长度。按 **Enter** 确认，**Esc** 撤销本次编辑，超出范围的数字在确认时会调整到最近的有效值。
- **F5** 换一个，**Ctrl + C** 复制，**Esc** 或右上角的 **×** 收起。
- **Tab** 切换焦点，**空格** 操作按钮，**方向键** 调整滑杆。
- 若全局热键被占用，可单击托盘图标。选项仅在本次运行期间保留。

## 隐私

程序在本机调用 [BCryptGenRandom](https://learn.microsoft.com/windows/win32/api/bcrypt/nf-bcrypt-bcryptgenrandom)，采用拒绝采样。系统随机源失败时停止生成。无需联网，无遥测，不保存密码历史。

**轻钥不会定时清理剪贴板，退出后也会保留已复制的密码。** 程序使用 [Windows 剪贴板排除标记](https://learn.microsoft.com/windows/win32/dataxchg/clipboard-formats) 请求系统跳过历史记录和跨设备同步。能访问当前剪贴板的其他程序仍可读取密码。

易记模式使用 Joseph Bonneau 为 Electronic Frontier Foundation 编制的 [EFF Long Wordlist](https://www.eff.org/dice)，共 7,776 词。构建时校验词表并移除掷骰编号，原词不变。详见 [署名与许可](data/NOTICE.txt)。

## 项目结构

| 目录 | 内容 |
| --- | --- |
| `src/` | 窗口、绘制、剪贴板和密码生成逻辑 |
| `resources/` | Windows 图标、应用清单和资源定义 |
| `data/` | EFF 词表和署名许可 |
| `tests/` | 生成器单元测试与窗口交互测试 |
| `scripts/` | PowerShell 构建脚本 |
| `docs/` | 界面预览 |
| `build/` | 本地构建产物，包含可直接运行的 LightKey.exe |

## 开发

使用 PowerShell 7.3+ 和 MSYS2 的 64 位 GCC、binutils。将对应的 `bin` 目录加入 PATH，然后在项目根目录运行以下命令。

```pwsh
pwsh.exe -File ./scripts/build.ps1
./build/tests/smoke.exe
```

构建脚本运行生成器测试，输出 `build/LightKey.exe` 和 `build/SHA256SUMS.txt`，并检查程序小于 1 MiB。界面测试使用固定示例生成预览。CI 还在临时 Windows 环境中验证复制、收起、等待 31 秒和退出后的剪贴板内容。
