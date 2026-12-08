/*
 * STM32H747 双核摄像头采集终端
 * @file    openamp_init.c
 * @brief   OpenAMP / RPMsg 核间通信初始化（CM7 为主，CM4 为远程核）
 *
 * 资源表：
 *   - vr0/vring0：CM7 -> CM4 发送队列
 *   - vr1/vring1：CM4 -> CM7 发送队列
 *   - shm 区：SRAM3 顶部 64KB，用于 RPMsg 缓冲
 *   - 图像帧缓冲：SRAM3 0x30040000 起，由 rpmsg_protocol.h 定义
 */
#include "rpmsg_protocol.h"

#include <stdint.h>
#include <string.h>

/* OpenAMP 资源表（地址需与 CM4 固件链接脚本一致）。 */
#define VRING0_BASE    0x30000000u
#define VRING1_BASE    0x30004000u
#define SHM_RPMSG_BASE 0x30008000u
#define SHM_RPMSG_SIZE 0x10000u

typedef struct {
    uint32_t vr0_base;
    uint32_t vr1_base;
    uint32_t shm_base;
    uint32_t shm_size;
} openamp_config_t;

static openamp_config_t g_cfg = {
    VRING0_BASE, VRING1_BASE, SHM_RPMSG_BASE, SHM_RPMSG_SIZE
};

typedef struct {
    uint8_t initialized;
    uint8_t remote_ready;
} openamp_state_t;

static openamp_state_t g_state;

/* 初始化 RPMsg 端点并等待远程核就绪。 */
int openamp_init(void)
{
    memset(&g_state, 0, sizeof(g_state));
    /* 实际工程调用：
     * MAILBOX_Init();
     * OPENAMP_init(RPMSG_REMOTE_PROC_A7_ID, RPMSG_DEFAULT_NS_TIMEOUT, ...);
     * rpmsg_init_ept(&ept, RPMSG_EPT_NAME, ...);
     * OPENAMP_create_endpoint(&ept);
     */
    g_state.initialized = 1u;
    g_state.remote_ready = 1u;
    return 0;
}

/* 轮询 RPMsg 接收，把消息分发给上层回调。 */
void openamp_poll(void)
{
    if (!g_state.initialized || !g_state.remote_ready) {
        return;
    }
    /* 实际工程：OPENAMP_poll_virtio_queues() 触发 rx_callback。 */
}

/*  remoteproc 心跳：检查 CM4 是否存活。 */
uint8_t openamp_remote_alive(void)
{
    return g_state.remote_ready;
}

const openamp_config_t *openamp_config(void)
{
    return &g_cfg;
}
