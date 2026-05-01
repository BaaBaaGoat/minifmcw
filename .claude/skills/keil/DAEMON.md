# Python 程序化调试 — UVSOCK 守护进程

通过 UVSOCK 协议以 Python 脚本远程控制 Keil 调试会话，无需人工操作 GUI。

## 文件说明

| 文件 | 说明 |
|------|------|
| `.claude/skills/keil/scripts/keil_daemon.py` | 后台守护进程，维持 UVSOCK 长连接，监听命令文件 |
| `.claude/skills/keil/scripts/keil_cmd.py` | 一次性命令客户端，写入命令文件并读取结果 |
| `.claude/skills/keil/scripts/keil_cmd.json` | 命令输入文件（由 keil_cmd.py 写入）|
| `.claude/skills/keil/scripts/keil_result.json` | 结果输出文件（由守护进程写入）|

通信方式：`keil_cmd.py` 将 JSON 命令写入 `keil_cmd.json`，守护进程检测到文件变化后执行，结果写入 `keil_result.json`。

## 前置条件

Keil 必须以 `-s<port>` 标志启动，UVSOCK 端口才会开放：

```bat
"C:\Keil_v5\UV4\UV4.exe" F:\FMCW\MDK-ARM\FMCW.uvprojx -s4828
```

## 启动守护进程

```bash
# 自动启动 Keil 并连接（等待 12 秒初始化）
python .claude/skills/keil/scripts/keil_daemon.py

# 连接到已运行的 Keil（跳过启动步骤）
python .claude/skills/keil/scripts/keil_daemon.py --no-launch

# 指定端口（默认 4828）
python .claude/skills/keil/scripts/keil_daemon.py --no-launch --port 4828

# 后台运行，日志重定向到文件
python .claude/skills/keil/scripts/keil_daemon.py --no-launch > .claude/skills/keil/scripts/keil_daemon.log 2>&1 &
```

启动后守护进程会在 `keil_result.json` 中写入初始状态：

```
Connected to Keil UVSOCK, version=e5000000
Daemon ready. CMD_FILE: F:\FMCW\.claude\skills\keil\scripts\keil_cmd.json
```

## 发送命令

```bash
python .claude/skills/keil/scripts/keil_cmd.py <命令> [参数]
```

## 支持的命令

| 命令 | 参数 | 说明 |
|------|------|------|
| `status` | — | 获取 Keil 版本，验证连接 |
| `enter_debug` | — | 进入调试模式（加载固件、复位 MCU）|
| `exit_debug` | — | 退出调试模式 |
| `start` | — | 开始运行（等效于 Go）|
| `stop` | — | 停止运行，暂停 MCU |
| `create_bp` | `<symbol>` | 在符号处设执行断点 |
| `exec_cmd` | `<cmd_text>` | 发送任意 Keil 调试命令 |
| `eval` | `<expression>` | 计算 C 表达式，返回类型和数值 |
| `wait_break` | `[timeout_secs]` | 阻塞等待断点命中，默认超时 60 秒 |
| `quit` | — | 停止守护进程 |

## 典型调试流程

```bash
# 1. 启动守护进程（Keil 已开启）
python .claude/skills/keil/scripts/keil_daemon.py --no-launch > .claude/skills/keil/scripts/keil_daemon.log 2>&1 &

# 2. 进入调试模式（下载固件，等待约 30 秒）
python .claude/skills/keil/scripts/keil_cmd.py enter_debug

# 3. 清除所有断点（调试初始化脚本可能自动设断点）
python .claude/skills/keil/scripts/keil_cmd.py exec_cmd "BK *"

# 4. 运行一段时间让设备初始化
python .claude/skills/keil/scripts/keil_cmd.py start
sleep 10
python .claude/skills/keil/scripts/keil_cmd.py stop

# 5. 在目标位置设断点
python .claude/skills/keil/scripts/keil_cmd.py create_bp radar_laser_fusion

# 6. 恢复运行，等待断点命中
python .claude/skills/keil/scripts/keil_cmd.py start
python .claude/skills/keil/scripts/keil_cmd.py wait_break 60

# 7. 读取变量
python .claude/skills/keil/scripts/keil_cmd.py eval dist_filted
python .claude/skills/keil/scripts/keil_cmd.py eval signal_quality

# 8. 退出调试
python .claude/skills/keil/scripts/keil_cmd.py exit_debug
```

## 命令返回格式

所有命令返回 JSON，`ok` 字段表示成功/失败：

```json
// 成功示例
{"ok": true, "cmd": "eval", "expr": "dist_filted", "vtype": 10, "value": 1.234, "string": "dist_filted"}

// 失败示例
{"ok": false, "cmd": "eval", "error": "Timeout waiting for daemon response"}
```

`eval` 返回的 `vtype` 对应 C 类型：

| vtype | C 类型 |
|-------|--------|
| 1 | char |
| 3 | uint8_t（uchar）|
| 4 | int |
| 5 | unsigned int |
| 8 | long |
| 9 | unsigned long |
| 10 | float |
| 11 | double |
| 19 | int64_t |
| 20 | uint64_t |

## 注意事项

- **UVSOCK 同时只允许一个客户端连接**，守护进程连接后其他程序无法再连接
- `enter_debug` 会复位 MCU 并重新下载固件，等待固件下载完成后才能设断点（`create_bp` 超时设为 60s）
- 若工程配置了调试初始化脚本，进入调试时脚本会自动执行（可能自动设断点或运行），建议进入后先执行 `exec_cmd "BK *"` 确认断点状态
- `wait_break` 会阻塞直到断点命中或超时，期间不能发送其他命令
- 守护进程崩溃或 Keil 关闭后需重启守护进程
