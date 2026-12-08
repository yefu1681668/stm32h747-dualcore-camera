# STM32H747 双核摄像头采集终端

> 个人独立项目 · 2026.06 — 2026.07 · STM32H747 双核（CM7 + CM4）

基于 STM32H747 双核 MCU 的摄像头采集与显示终端：CM7 负责 DCMI 摄像采集，CM4 负责 LTDC 显示与交互，两核通过 OpenAMP/RPMsg 传递帧缓冲描述符，共享 SRAM3 存放图像数据避免大块拷；双核各自独立看门狗，单核异常不会拖垮整机。

## 技术栈

`C/C++` · `STM32H747` · `ARM Cortex-M7 + M4` · `OpenAMP` · `RPMsg` · `FreeRTOS` · `DCMI` · `DMA2D` · `LTDC` · `RGB565`

## 双核职责划分

| 核 | 职责 | 外设 |
| --- | --- | --- |
| **CM7** | DCMI 采集、DMA 双缓冲、帧序号管理、RPMsg 发送 | DCMI、DMA、SRAM3 |
| **CM4** | 接收帧描述符、DMA2D 格式转换、LTDC 显示、心跳与看门狗 | RPMsg、DMA2D、LTDC、IWDG2 |

## 核间通信设计

图像数据（320×240 RGB565，约 150 KB/帧）不走 RPMsg 逐字节拷贝，而是在共享 SRAM3 开双缓冲，RPMsg 只传 16 字节的**帧缓冲描述符**：

```
CM7 采集 ──> 写入 SHM 缓冲0 ──> RPMsg{EVT_FRAME_READY, idx=0, frame_id=42}
                                      │
CM4 收到 ──> 从 rpmsg_frame_addr(0) 取图 ──> DMA2D ──> LTDC 显示
                                      │
CM4 回送 ──> RPMsg{EVT_FRAME_DONE, idx=0} ──> CM7 复用缓冲
```

关键点：

- **双缓冲**：CM7 写 buffer A 时 CM4 读 buffer B，避免读写冲突
- **序号检测**：CM4 检查 `frame_id` 连续性，统计丢帧而不崩溃
- **心跳**：CM4 每秒发 `HEARTBEAT`，CM7 无回应时降级显示
- **独立看门狗**：CM7 用 IWDG1、CM4 用 IWDG2，任一核卡死单独复位

## 内存布局

| 区域 | 地址 | 用途 |
| --- | --- | --- |
| VRING0 | `0x30000000` | CM7 → CM4  virtio 队列 |
| VRING1 | `0x30004000` | CM4 → CM7  virtio 队列 |
| RPMsg 共享区 | `0x30008000` | 消息缓冲，64 KB |
| 帧缓冲 0 | `0x30040000` | RGB565 帧，150 KB |
| 帧缓冲 1 | `0x30066C00` | RGB565 帧，150 KB |

## 目录结构

```
common/     rpmsg_protocol.h（消息协议）+ openamp_init.c（核间初始化）
cm7/        cm7_camera.c    DCMI 采集侧
cm4/        cm4_display.c   LTDC 显示侧
docs/       双核调试与内存配置说明
```

## 调试要点

- CM7 与 CM4 的链接脚本必须把 SRAM3 区域对齐到相同地址，否则 RPMsg 收不到数据
- 先让 CM4 进入 `HardFault` 陷阱再启动 CM7，可验证 remoteproc 加载流程
- 用 ST-Link 同时连接两核时，调试器需配置为 "both cores" 模式
- 帧率上不去时先查 DMA2D 传输完成中断优先级，再查 LTDC 层配置

> 说明：本仓库提供核间协议、采集/显示状态机与 OpenAMP 框架代码；HAL 外设初始化与传感器驱动由 STM32CubeMX 生成，集成时把对应句柄接入标注位置即可。
