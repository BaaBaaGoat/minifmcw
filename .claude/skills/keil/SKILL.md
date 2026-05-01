---
name: keil-debug
description: |
  Keil µVision 5 调试与构建参考。当用户需要操作 Keil 调试会话、执行 UV4.exe CLI 命令、设置/管理断点、读取变量或内存，或通过 Python 守护进程（UVSOCK）程序化控制 Keil 时，使用本 Skill。
  涵盖：CLI 标志、调试命令快速参考、Python keil_daemon.py / keil_cmd.py 使用方法。
  本项目工程：MDK-ARM/FMCW.uvprojx，目标：FMCW。
---

# Keil µVision 调试与构建参考

Keil µVision 版本：5.43  
可执行文件：`C:\Keil_v5\UV4\UV4.exe`

---

## CLI 命令行接口

### 语法

```
UV4 [命令] [工程文件] [选项]
```

### 命令标志

| 标志 | 作用 |
|------|------|
| `-b` | 增量编译，完成后退出 |
| `-r` | 全量重编译，完成后退出 |
| `-c` | 清理所有目标编译产物 |
| `-f` | 下载烧录 Flash，完成后退出 |
| `-d` | 启动调试模式（可配合 init 脚本）|

### 选项标志

| 标志 | 含义 |
|------|------|
| `-j0` | 隐藏 GUI、禁止弹窗（批处理/CI 必用）|
| `-t "name"` | 指定目标名称 |
| `-o logfile` | 编译输出写入日志文件 |
| `-s port` | 在指定 TCP 端口启用 UVSOCK |

### 退出码

| 代码 | 含义 |
|------|------|
| 0 | 成功，无错误无警告 |
| 1 | 仅有警告 |
| 2 | 有错误 |
| 3 | 致命错误 |

### 本项目常用命令

```bat
# 增量编译
"C:\Keil_v5\UV4\UV4.exe" -b MDK-ARM\FMCW.uvprojx -j0 -o build.log

# 全量重编译
"C:\Keil_v5\UV4\UV4.exe" -r MDK-ARM\FMCW.uvprojx -j0 -o build.log

# 烧录
"C:\Keil_v5\UV4\UV4.exe" -f MDK-ARM\FMCW.uvprojx -j0 -o flash.log

# 启动调试（UVSOCK 端口 4828，供 keil_daemon.py 连接）
"C:\Keil_v5\UV4\UV4.exe" MDK-ARM\FMCW.uvprojx -s4828
```

---

## 调试命令快速参考

> 以下命令用于 Keil **命令窗口**或调试初始化脚本（.ini 文件）。  
> 命令名中大写字母部分为最短缩写，例如 `BreakSet` → 输入 `BS`。

| 缩写 | 完整命令 | 作用 |
|------|---------|------|
| `BS <sym>` | `BreakSet <sym>` | 在符号/地址设执行断点 |
| `BS \<proj>\<file>\<line>` | `BreakSet` | 在源文件指定行设断点 |
| `BK *` | `BreakKill *` | **删除所有断点** |
| `BK <n>` | `BreakKill <n>` | 删除指定编号的断点 |
| `BL` | `BreakList` | 列出所有断点及其编号 |
| `BD *` | `BreakDisable *` | 禁用所有断点（不删除）|
| `BE *` | `BreakEnable *` | 启用所有断点 |
| `G` | `Go` | 从当前 PC 开始运行 |
| `G ,<addr>` | `Go ,<addr>` | 运行到指定地址停下 |
| `T` | `Tstep` | 单步进入（step into）|
| `P` | `Pstep` | 单步跳过（step over）|
| `O` | `Ostep` | 步出当前函数（step out）|
| `RESET` | `RESET` | 复位 MCU（不退出调试会话）|
| `EVAL <expr>` | `EVALuate` | 计算表达式，hex + 十进制输出 |
| `WS <expr>` | `WatchSet <expr>` | 添加表达式到 Watch 窗口 |
| `WK <n>` | `WatchKill <n>` | 删除指定 Watch 窗口所有表达式 |
| `D <addr>` | `Display` | 查看内存内容 |
| `E dtype <addr> = <val>` | `Enter` | 修改内存内容 |
| `U <addr>` | `Unassemble` | 反汇编指定地址 |

### BreakSet（BS）详细语法

```
BS exp [, cnt [, "cmd"]]           执行断点或条件断点
BS READ exp [, cnt [, "cmd"]]      读访问断点
BS WRITE exp [, cnt [, "cmd"]]     写访问断点
BS READWRITE exp [, cnt [, "cmd"]] 读写访问断点
```

示例：

```
BS main                              在 main 函数入口设断点
BS \FMCW\../Core/Src/main.c\112     在 main.c 第 112 行设断点
BS sindex == 8                       sindex 等于 8 时暂停
BS WRITE savefirst == 5             写 savefirst 且值为 5 时暂停
```

### 常用操作序列

```
BK *                         删除所有断点（进入调试后建议先执行）
BL                           确认断点列表为空
BS radar_laser_fusion        在目标函数入口设断点
G                            开始运行
; (等待断点命中)
EVAL dist_filted             读取浮点变量
EVAL signal_quality          读取 uint8_t 变量
WS uwTick                    添加到 Watch 窗口
RESET                        复位 MCU（不退出调试）
```

---

## Python 程序化调试（UVSOCK 守护进程）

详细说明见 [DAEMON.md](DAEMON.md)。

### 快速启动

```bash
# Keil 已开启并以 -s4828 启动，连接守护进程：
python .claude/skills/keil/scripts/keil_daemon.py --no-launch

# 发送命令：
python .claude/skills/keil/scripts/keil_cmd.py status
python .claude/skills/keil/scripts/keil_cmd.py enter_debug
python .claude/skills/keil/scripts/keil_cmd.py exec_cmd "BK *"
python .claude/skills/keil/scripts/keil_cmd.py start
python .claude/skills/keil/scripts/keil_cmd.py wait_break 60
python .claude/skills/keil/scripts/keil_cmd.py eval dist_filted
python .claude/skills/keil/scripts/keil_cmd.py exit_debug
```
