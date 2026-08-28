# OpenOCD 启动脚本使用指南

## 概述

本目录包含用于启动OpenOCD并连接到SpacemiT芯片的脚本。

### 支持的芯片

- **K1/K3**
- **V100**

---

## K1 芯片脚本

K1芯片启动脚本支持连接不同的目标（X60、RCPU）。

### 快速启动脚本

| 脚本 | 说明 |
|------|------|
| `k1.bat/sh` | 快速连接X60 |
| `k1-rcpu.bat/sh` | 快速连接RCPU |
| `k1-1x1.bat/sh` | 快速连接X60 cluster0 core0 |

### 参数说明

| 参数 | 说明 | 示例 |
|------|------|------|
| `SPEED` | JTAG适配器速度(kHz) | `8000` |
| `SECJTAG` | 使用SECJTAG口 | `0` (禁用) 或 `1` (启用) |
| `TARGET` | 连接的目标处理器 | `acpu`, `rcpu` |
| `CLUSTERS` | X60要连接的clusters | `{0 1}` 或 `{0}` |
| `CLUSTER*_COREIDS` | 各clusters要连接的cpu coreID | `{0 1 2 3}` 或 `{0 1}` |

### 常用场景

**只连接RCPU:**
```bash
./k1-rcpu.sh
```

**只连接X60:**
```bash
./k1.sh
```

**连接X60的cluster0 cpu0 cpu3和cluster1 cpu1 cpu2:**
编辑 `k1.sh`，修改：
```bash
-c "set CLUSTERS {0 1}" \
-c "set CLUSTER0_COREIDS {0 3}" \
-c "set CLUSTER1_COREIDS {1 2}" \
```

---

## K3 芯片脚本

K3芯片启动脚本支持连接不同的目标（X100、A100、RCPU）。

### 快速启动脚本

| 脚本 | 说明 |
|------|------|
| `k3.bat/sh` | 默认连接ACPU，即X100和A100 |
| `k3-rcpu.bat/sh` | 快速连接RCPU |
| `k3-x100.bat/sh` | 快速连接X100 |
| `k3-a100.bat/sh` | 快速连接A100 |
| `k3-1x1.bat/sh` | 快速连接X100 cluster0 core0 |

### 参数说明

| 参数 | 说明 | 示例 |
|------|------|------|
| `SPEED` | JTAG适配器速度(kHz) | `8000` |
| `SECJTAG` | 使用SECJTAG口 | `0` (禁用) 或 `1` (启用) |
| `TARGET` | 连接的目标处理器 | `acpu`, `rcpu` |
| `CLUSTERS` | ACPU要连接的clusters | `{0 1 2 3}` 或 `{0 1}` |
| `CLUSTER*_COREIDS` | 各clusters要连接的cpu coreID | `{0 1 2 3}` 或 `{0 1}` |

### 常用场景

**只连接RCPU:**
```bash
./k3-rcpu.sh
```

**只连接X100:**
```bash
./k3-x100.sh
```

**连接ACPU的cluster0 cpu0 cpu3和cluster2 cpu1 cpu2:**
编辑 `k3.sh`，修改：
```bash
-c "set CLUSTERS {0 2}" \
-c "set CLUSTER0_COREIDS {0 3}" \
-c "set CLUSTER2_COREIDS {1 2}" \
```

---

## V100 芯片脚本

`openocd_v100_run.bat` 是用于在Windows上启动OpenOCD并连接到V100芯片的半自动化脚本。
支持自动检测扫描链，判断多chip多tap。

---

### 快速启动脚本

| 脚本 | 说明 |
|------|------|
| `openocd_v100_run.bat/sh` | 默认连接X100、KMH和RCPU |
| `v100-rcpu.bat/sh` | 快速连接RCPU |
| `v100-x100.bat/sh` | 快速连接X100 |
| `v100-kmh.bat/sh` | 快速连接KMH |

### 常用场景示例

**只连接RCPU**
```cmd
openocd_v100_run.bat --chip0-targets "{rcpu}" ^
                     --chip1-targets "{rcpu}"
```

**只连接X100**
```cmd
openocd_v100_run.bat --chip0-targets "{x100}" ^
                     --chip1-targets "{x100}"
```

**只连接KMH**
```cmd
openocd_v100_run.bat --chip0-targets "{kmh}" ^
                     --chip1-targets "{kmh}"
```

**组合使用**
```cmd
openocd_v100_run.bat --chip0-targets "{rcpu x100 kmh}" ^
                     --chip1-targets "{rcpu x100 kmh}"
```

**只连接X100 chip0 cluster0 {1 3} 和 chip1 cluster6 {0 2}**
```cmd
openocd_v100_run.bat --chip0-targets "{x100}" ^
                     --chip0-clusters "{0}" ^
                     --chip0-cluster0-coreids "{1 3}" ^
                     --chip1-targets "{x100}" ^
                     --chip1-clusters "{6}" ^
                     --chip1-cluster6-coreids "{0 2}"
```

---

## 使用方法一：修改参数后直接运行

### 步骤

1. **用文本编辑器打开** `openocd_v100_run.bat`

2. **修改以下参数**（根据需要）：

```batch
REM Targets try to connect (rcpu dap ehsm x100 kmh)
set C0_TARGETS={rcpu x100 kmh}
set C1_TARGETS={rcpu x100 kmh}

REM ACPU clusters try to connect (0-15 for each chip)
set C0_CLUSTERS={0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15}
set C1_CLUSTERS={0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15}

REM ACPU X100 clusters cores try to connect (0-3 for each cluster)
set C0_CLUSTER0_COREIDS={0 1 2 3}
set C0_CLUSTER1_COREIDS={0 1 2 3}
REM ... 其他cluster配置 ...

set GDB_PORT=1024
set TELNET_PORT=4444
set ADAPTER_SPEED=10000
```

3. **保存文件**

4. **双击** `openocd_v100_run.bat` 运行脚本

### 参数说明

| 参数 | 说明 | 示例 |
|------|------|------|
| `C0_TARGETS` | Chip0要连接的目标 | `{rcpu}` 或 `{rcpu x100}` |
| `C1_TARGETS` | Chip1要连接的目标 | `{rcpu}` 或 `{rcpu x100}` |
| `C0_CLUSTERS` | Chip0要连接的ACPU clusters | `{0 1 2 3}` 或 `{0 1}` |
| `C1_CLUSTERS` | Chip1要连接的ACPU clusters | `{0 1 2 3}` 或 `{0 1}` |
| `C0_CLUSTER*_COREIDS` | 各clusters要连接的cpu coreID | `{0 1 2 3}` 或 `{0 1}` |
| `GDB_PORT` | GDB服务器端口 | `1024` |
| `TELNET_PORT` | Telnet服务器端口 | `4444` |
| `ADAPTER_DRIVER` | JTAG适配器驱动 | `jlink` 或 `ftdi` |
| `SELECTED_SERIAL` | 适配器序列号 | `123456` |
| `ADAPTER_SPEED` | JTAG适配器速度(kHz) | `10000` |
| `DEBUG_LEVEL` | Debug level | `-3~4` |
| `LOG_OUTPUT` | 重定向log输出到文件 | `filename` |

---

## 使用方法二：命令行参数运行

### 命令行参数详解

| 参数 | 类型 | 说明 | 示例 |
|------|------|------|------|
| `--help` | 标志 | 显示帮助信息 | `openocd_v100_run.bat --help` |
| `--scan-only` | 标志 | 扫描TAP并打印命令，不启动OpenOCD | `openocd_v100_run.bat --scan-only` |
| `--disable-interactive-mode` | 标志 | 禁用交互模式（多个适配器时） | `openocd_v100_run.bat --disable-interactive-mode` |
| `--adapter-driver DRIVER` | 值 | 设置适配器驱动 | `openocd_v100_run.bat --adapter-driver ftdi` |
| `--adapter-serial SERIAL` | 值 | 指定适配器序列号 | `openocd_v100_run.bat --adapter-serial 230710775` |
| `--speed KHZ` | 值 | 设置JTAG适配器速度(kHz) | `openocd_v100_run.bat --speed 10000` |
| `--gdb-port PORT` | 值 | 设置GDB服务器端口 | `openocd_v100_run.bat --gdb-port 1024` |
| `--telnet-port PORT` | 值 | 设置Telnet服务器端口 | `openocd_v100_run.bat --telnet-port 4444` |
| `--debug-level LEVEL` | 值 | 设置debug level | `openocd_v100_run.bat --debug-level 3` |
| `--log-output FILENAME` | 值 | 重定向log输出到文件 | `openocd_v100_run.bat --log-output ocd.log` |
| `--chip0-targets TARGETS` | 值 | 设置Chip0要连接的目标 | `openocd_v100_run.bat --chip0-targets "{rcpu x100}"` |
| `--chip1-targets TARGETS` | 值 | 设置Chip1要连接的目标 | `openocd_v100_run.bat --chip1-targets "{rcpu x100}"` |
| `--chip0-clusters CLUSTERS` | 值 | 设置Chip0要连接的ACPU clusters(0-15) | `openocd_v100_run.bat --chip0-clusters "{0 1 2 3}"` |
| `--chip1-clusters CLUSTERS` | 值 | 设置Chip1要连接的ACPU clusters(0-15) | `openocd_v100_run.bat --chip1-clusters "{0 1 2 3}"` |
| `--chip0-cluster0-coreids COREIDS` | 值 | 设置Chip0 Cluster0要连接的coreID(0-3) | `openocd_v100_run.bat --chip0-cluster0-coreids "{0 1}"` |
| `--chip1-cluster0-coreids COREIDS` | 值 | 设置Chip1 Cluster0要连接的coreID(0-3) | `openocd_v100_run.bat --chip1-cluster0-coreids "{0 1}"` |

### 查看帮助

在CMD中执行：

```cmd
openocd_v100_run.bat --help
```

### 常用命令示例

**1. 扫描TAP并打印命令，不启动OpenOCD**
```cmd
openocd_v100_run.bat --scan-only
```

**2. 指定J-Link适配器序列号**
```cmd
openocd_v100_run.bat --adapter-serial 123456
```

**3. 设置JTAG速度**
```cmd
openocd_v100_run.bat --speed 5000
```

**4. 指定Chip0要连接的目标**
```cmd
openocd_v100_run.bat --chip0-targets "{rcpu x100}"
```

**5. 指定Chip0 cluster0的cpu coreID**
```cmd
openocd_v100_run.bat --chip0-cluster0-coreids "{0 1}"
```

**6. 禁用交互模式（多个适配器时）**
```cmd
openocd_v100_run.bat --disable-interactive-mode
```

---

## 参数格式说明

### 集合参数格式

所有包含多个值的参数都需要用大括号 `{}` 和空格分隔：

- ✅ 正确：`"{rcpu x100}"` 或 `"{0 1 2 3}"`
- ❌ 错误：`"rcpu,x100"` 或 `"0,1,2,3"`

### 引号处理

- 在CMD中使用参数时，**必须用双引号** `"` 包围参数值
- 例如：`--chip0-targets "{rcpu x100}"`

---

## 常见问题

### Q: 如果存在两个chip，如何只连接chip0？

A: 修改参数或使用命令行：
```cmd
openocd_v100_run.bat --chip0-targets "{rcpu}" ^
                     --chip1-targets "{}"
```

### Q: 如何只连接特定的cluster？

A: 修改 `C0_CLUSTERS` 参数，例如只连接cluster0和1：
```cmd
openocd_v100_run.bat --chip0-targets “{x100}” ^
                     --chip0-clusters "{0 1}"
```

### Q: 如何只连接特定cluster的部分cpu core？

A: 使用 `--chip0-cluster*-coreids` 参数：
```cmd
openocd_v100_run.bat --chip0-targets “{x100}” ^
                     --chip0-clusters "{0 1}" ^
                     --chip0-cluster0-coreids "{0 1}" ^
                     --chip0-cluster1-coreids "{2 3}"
```

### Q: 如何使用FDTI适配器

A: 设置好FDTI驱动后, 修改 `ADAPTER_DRIVER` 参数, 或使用 `--adapter-driver` 指定：
```cmd
openocd_v100_run.bat --adapter-driver ftdi
```

### Q: 多个适配器时如何指定？

A: 脚本会自动检测并提示选择，或修改 `SELECTED_SERIAL` 参数, 或使用 `--adapter-serial` 指定：
```cmd
openocd_v100_run.bat --adapter-serial 230710775
```

---

## 输出说明

脚本运行时会输出：

1. **检测到的J-Link适配器** - 如果有多个会提示选择
2. **检测到的TAP** - 显示JTAG链上的所有设备
3. **最终执行的OpenOCD命令** - 用于调试
4. **OpenOCD运行日志** - 连接状态和调试信息

---

## 故障排除

### Multiple devices found, specify the desired device
1. 确认哪个jlink连着目标硬件
2. 使用 `-c "adapter serial xxx"` 指定目标设备

### 无法检测到J-Link

1. 检查J-Link驱动是否正确安装
2. 检查USB连接
3. 检查电压是否为0，如果是0，请检查接线
4. 尝试使用 `--scan-only` 查看检测结果

---
