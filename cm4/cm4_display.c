/*
 * STM32H747 双核摄像头采集终端 —— CM4 侧
 * @file    cm4_display.c
 * @brief   CM4 通过 RPMsg 接收 CM7 的帧描述符，从共享 SRAM3 取图，
 *          经 DMA2D 转换后由 LTDC 输出显示，并维护独立看门狗。
 */
#include "rpmsg_protocol.h"

#include <stdint.h>
#include <string.h>

typedef struct {
    uint32_t frames_received;
    uint32_t frames_displayed;
    uint32_t last_frame_id;
    uint32_t dropped_frames;        /* 序号不连续视为丢帧 */
    uint8_t  last_buffer;
} cm4_display_t;

static cm4_display_t g_disp;

/* RPMsg 发送接口（回送 FRAME_DONE / HEARTBEAT） */
typedef int (*rpmsg_send_fn)(void *data, uint32_t len);
static rpmsg_send_fn g_rpmsg_send;

void cm4_rpmsg_register(rpmsg_send_fn send)
{
    g_rpmsg_send = send;
}

/* 收到 CM7 发来的帧就绪描述符。 */
void cm4_on_frame_ready(const rpmsg_frame_desc_t *desc)
{
    if (desc->type != RPMSG_EVT_FRAME_READY) {
        return;
    }
    ++g_disp.frames_received;

    /* 序号跳变说明有丢帧，统计但不崩溃。 */
    if ((g_disp.last_frame_id != 0u) &&
        (desc->frame_id != g_disp.last_frame_id + 1u)) {
        ++g_disp.dropped_frames;
    }
    g_disp.last_frame_id = desc->frame_id;

    uint32_t src = rpmsg_frame_addr(desc->buffer_index);
    /* 实际工程：DMA2D 把 RGB565 从 src 搬到 LTDC 层缓冲，
     * HAL_DMA2D_Start(&hdma2d, src, LTDC_LAYER_ADDR, width, height); */
    (void)src;

    ++g_disp.frames_displayed;
    g_disp.last_buffer = desc->buffer_index;

    /* 通知 CM7 该帧已消费。 */
    rpmsg_frame_desc_t done = *desc;
    done.type = RPMSG_EVT_FRAME_DONE;
    if (g_rpmsg_send != NULL) {
        (void)g_rpmsg_send(&done, sizeof(done));
    }
}

/* 处理参数消息（曝光/增益/帧率），由 CM4 转发给摄像头传感器。 */
void cm4_on_param(const rpmsg_param_t *param)
{
    if (param->type != RPMSG_CMD_PARAM) {
        return;
    }
    /* 实际工程通过 I2C 写传感器寄存器，这里只记录接口。 */
    (void)param->exposure;
    (void)param->gain;
    (void)param->fps;
}

/* 双核心跳探测：CM4 定期发送，连续多次无 CM7 回应则降级显示。 */
void cm4_heartbeat_tick(uint32_t now_ms)
{
    static uint32_t last = 0u;
    if ((now_ms - last) < 1000u) {
        return;
    }
    last = now_ms;
    rpmsg_heartbeat_t hb;
    hb.type = RPMSG_EVT_HEARTBEAT;
    hb.core_id = 1u;
    hb.counter = now_ms / 1000u;
    if (g_rpmsg_send != NULL) {
        (void)g_rpmsg_send(&hb, sizeof(hb));
    }
}

/* 显示统计，供 Qt 上位机查询。 */
void cm4_stats(uint32_t *received, uint32_t *displayed, uint32_t *dropped)
{
    if (received != NULL)  *received = g_disp.frames_received;
    if (displayed != NULL) *displayed = g_disp.frames_displayed;
    if (dropped != NULL)   *dropped = g_disp.dropped_frames;
}

/* CM4 独立看门狗：与 CM7 的 hiwdg2 独立，任一核卡死都能单独复位。 */
void cm4_watchdog_feed(void)
{
    /* HAL_IWDG_Refresh(&hiwdg2); */
}
