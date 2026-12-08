/*
 * STM32H747 双核摄像头采集终端
 * @file    rpmsg_protocol.h
 * @brief   CM7/CM4 核间消息协议：基于 OpenAMP RPMsg 的帧缓冲传递约定
 *
 * 设计要点：
 *   - 大图像数据不走 RPMsg 拷贝，只传"帧缓冲描述符"（地址+长度+序号）
 *   - 缓冲区放在共享 SRAM3（0x30040000），两核都可访问
 *   - 控制消息（启动/停止/参数）走短消息通道
 */
#ifndef RPMSG_PROTOCOL_H_
#define RPMSG_PROTOCOL_H_

#include <stdint.h>

/* 共享帧缓冲起始地址与单块大小（放在 SRAM3） */
#define SHM_FRAME_BASE     0x30040000u
#define SHM_FRAME_SIZE     (320u * 240u * 2u)   /* RGB565，320x240 */
#define SHM_FRAME_COUNT    2u                    /* 双缓冲，避免读写冲突 */

/* RPMsg 端点名称 */
#define RPMSG_EPT_NAME     "camera-ctrl"

/* 消息类型 */
typedef enum {
    RPMSG_CMD_START = 0x01u,        /* CM4 -> CM7：请求开始采集 */
    RPMSG_CMD_STOP  = 0x02u,        /* CM4 -> CM7：请求停止采集 */
    RPMSG_CMD_PARAM = 0x03u,        /* CM4 -> CM7：设置曝光/增益 */
    RPMSG_EVT_FRAME_READY = 0x81u,  /* CM7 -> CM4：一帧就绪，附描述符 */
    RPMSG_EVT_FRAME_DONE  = 0x82u,  /* CM4 -> CM7：一帧已消费，可复用 */
    RPMSG_EVT_HEARTBEAT   = 0x83u   /* 双核互相探测存活 */
} rpmsg_msg_type_t;

/* 帧缓冲描述符：RPMsg 只传这个结构，图像本体留在共享内存 */
typedef struct {
    uint8_t  type;                  /* RPMSG_EVT_FRAME_READY */
    uint8_t  buffer_index;          /* 0 或 1，指向 SHM_FRAME_BASE + idx*SIZE */
    uint16_t width;
    uint16_t height;
    uint16_t bytes_per_pixel;       /* RGB565 = 2 */
    uint32_t frame_id;              /* 帧序号，用于检测丢帧 */
    uint32_t timestamp_ms;
} rpmsg_frame_desc_t;

/* 控制参数消息 */
typedef struct {
    uint8_t  type;                  /* RPMSG_CMD_PARAM */
    uint8_t  exposure;              /* 曝光档位 */
    uint8_t  gain;                  /* 增益档位 */
    uint8_t  fps;                   /* 目标帧率 */
} rpmsg_param_t;

/* 简单心跳消息 */
typedef struct {
    uint8_t  type;                  /* RPMSG_EVT_HEARTBEAT */
    uint8_t  core_id;               /* 0=CM7, 1=CM4 */
    uint32_t counter;
} rpmsg_heartbeat_t;

/* 计算第 index 块帧缓冲的地址 */
static inline uint32_t rpmsg_frame_addr(uint8_t index)
{
    return SHM_FRAME_BASE + (uint32_t)index * SHM_FRAME_SIZE;
}

#endif /* RPMSG_PROTOCOL_H_ */
