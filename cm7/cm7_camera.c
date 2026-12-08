/*
 * STM32H747 双核摄像头采集终端 —— CM7 侧
 * @file    cm7_camera.c
 * @brief   CM7 负责 DCMI 摄像头采集，把帧写入共享 SRAM3，
 *          再通过 OpenAMP RPMsg 把"帧就绪"描述符发给 CM4。
 *
 * 职责划分：
 *   CM7：DCMI 接口 + DMA 双缓冲 + 帧序号管理 + RPMsg 发送
 *   CM4：接收描述符 + LTDC 显示 + 独立看门狗
 */
#include "rpmsg_protocol.h"

#include <stdint.h>
#include <string.h>

/* 由 HAL 提供的 DCMI/_dma 句柄（工程集成时包含对应头文件） */
extern void *hdcmi;
extern void *hdma_dcmi;

typedef struct {
    uint8_t  active_buffer;         /* 当前 DMA 正在写的缓冲索引 */
    uint32_t frame_id;
    uint8_t  streaming;
    uint32_t last_tick_ms;
} cm7_camera_t;

static cm7_camera_t g_cam;

/* RPMsg 发送接口，由 OpenAMP 初始化后注入 */
typedef int (*rpmsg_send_fn)(void *data, uint32_t len);
static rpmsg_send_fn g_rpmsg_send;

void cm7_rpmsg_register(rpmsg_send_fn send)
{
    g_rpmsg_send = send;
}

/* 初始化 DCMI：RGB565、320x240、DMA 双缓冲循环模式。 */
void cm7_camera_init(void)
{
    memset(&g_cam, 0, sizeof(g_cam));
    g_cam.active_buffer = 0u;
    /* 实际工程调用 HAL_DCMI_Start_DMA(hdcmi, DCMI_MODE_CONTINUOUS,
     *   SHM_FRAME_BASE, SHM_FRAME_SIZE/4)，DMA 在两块缓冲间循环。 */
}

/* 启动采集，向 CM4 通知开始。 */
void cm7_camera_start(void)
{
    g_cam.streaming = 1u;
    /* HAL_DCMI_Start_DMA(...) */
}

/* DMA 半传输/传输完成中断回调：一块缓冲写满，通知 CM4。 */
void cm7_dcmi_frame_callback(uint8_t buffer_index, uint32_t now_ms)
{
    rpmsg_frame_desc_t desc;
    desc.type = RPMSG_EVT_FRAME_READY;
    desc.buffer_index = buffer_index;
    desc.width = 320u;
    desc.height = 240u;
    desc.bytes_per_pixel = 2u;
    desc.frame_id = ++g_cam.frame_id;
    desc.timestamp_ms = now_ms;

    if (g_rpmsg_send != NULL) {
        (void)g_rpmsg_send(&desc, sizeof(desc));
    }
}

/* 收到 CM4 的帧消费完成事件，可复用该缓冲。 */
void cm7_on_frame_done(const rpmsg_frame_desc_t *desc)
{
    if (desc->buffer_index < SHM_FRAME_COUNT) {
        /* 缓冲回到可用队列；双缓冲下由 DMA 循环覆盖，这里只做记录。 */
        g_cam.last_tick_ms = desc->timestamp_ms;
    }
}

/* CM7 独立看门狗：主循环定期喂狗，采集卡死时触发复位。 */
void cm7_watchdog_feed(void)
{
    /* HAL_IWDG_Refresh(&hiwdg1); */
}
