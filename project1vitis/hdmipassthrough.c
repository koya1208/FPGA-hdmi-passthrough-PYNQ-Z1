#include <stdio.h>
#include "xil_printf.h"
#include "sleep.h"
#include "xparameters.h"
#include "ddynclk.h"
#include "xvtc.h"
#include "xaxivdma.h"
#include "xil_cache.h"

// =====================
// Video format
// =====================
#define VIDEO_W     1920
#define VIDEO_H     1080
#define BYTES_PP    3
#define STRIDE      (VIDEO_W * BYTES_PP)
#define HSIZE_BYTES (VIDEO_W * BYTES_PP)

// DDR frame buffers
#define FB0_ADDR    0x10000000U
#define FB1_ADDR    0x11000000U
#define FB2_ADDR    0x12000000U

// =====================
// DynClk
// =====================
static int DynClk_InitAndSetRate(DDynClk *pDyn, u32 baseaddr, u32 freq)
{
    DDynClk_Config Cfg = {
        .DeviceId = 0,
        .BaseAddress = baseaddr
    };

    if (DDynClk_CfgInitialize(pDyn, &Cfg, baseaddr) != XST_SUCCESS)
        return XST_FAILURE;

    xil_printf("DynClk init SUCCESS\r\n");

    DDynClk_SetRate(pDyn, freq);

    while (DDynClk_ReadReg(baseaddr, DDYNCLK_STATUS) == 0) {
        usleep(100000);
    }

    xil_printf("DynClk LOCKED\r\n");
    return XST_SUCCESS;
}

// =====================
// VTC OUT
// =====================
static int VtcOut_Start1080p(u32 baseaddr)
{
    XVtc Vtc;
    XVtc_Config *Cfg = XVtc_LookupConfig(baseaddr);
    if (!Cfg) return XST_FAILURE;

    XVtc_CfgInitialize(&Vtc, Cfg, baseaddr);

    XVtc_Timing T = {
        .HActiveVideo = 1920,
        .HFrontPorch  = 88,
        .HSyncWidth   = 44,
        .HBackPorch   = 148,
        .HSyncPolarity = 1,
        .VActiveVideo = 1080,
        .V0FrontPorch = 4,
        .V0SyncWidth  = 5,
        .V0BackPorch  = 36,
        .VSyncPolarity = 1,
        .Interlaced = 0
    };

    XVtc_SourceSelect S;
    memset(&S, 1, sizeof(S));

    XVtc_Disable(&Vtc);
    XVtc_SetGeneratorTiming(&Vtc, &T);
    XVtc_SetSource(&Vtc, &S);
    XVtc_EnableGenerator(&Vtc);
    XVtc_Enable(&Vtc);

    xil_printf("VTC started\r\n");
    return XST_SUCCESS;
}

// =====================
// VDMA
// =====================
static int Vdma_Start(u32 baseaddr)
{
    XAxiVdma Vdma;
    XAxiVdma_Config *Cfg = XAxiVdma_LookupConfig(baseaddr);
    if (!Cfg) return XST_FAILURE;

    XAxiVdma_CfgInitialize(&Vdma, Cfg, baseaddr);

    XAxiVdma_Reset(&Vdma, XAXIVDMA_WRITE);
    XAxiVdma_Reset(&Vdma, XAXIVDMA_READ);
    while (XAxiVdma_ResetNotDone(&Vdma, XAXIVDMA_WRITE));
    while (XAxiVdma_ResetNotDone(&Vdma, XAXIVDMA_READ));

    // DDR clear
    memset((void*)FB0_ADDR, 0, STRIDE * VIDEO_H);
    memset((void*)FB1_ADDR, 0, STRIDE * VIDEO_H);
    memset((void*)FB2_ADDR, 0, STRIDE * VIDEO_H);
    Xil_DCacheFlushRange(FB0_ADDR, STRIDE * VIDEO_H);
    Xil_DCacheFlushRange(FB1_ADDR, STRIDE * VIDEO_H);
    Xil_DCacheFlushRange(FB2_ADDR, STRIDE * VIDEO_H);

    XAxiVdma_DmaSetup CfgCommon = {
        .VertSizeInput = VIDEO_H,
        .HoriSizeInput = HSIZE_BYTES,
        .Stride = STRIDE,
        .EnableCircularBuf = 1
    };

    XAxiVdma_DmaConfig(&Vdma, XAXIVDMA_WRITE, &CfgCommon);
    XAxiVdma_DmaConfig(&Vdma, XAXIVDMA_READ,  &CfgCommon);

    UINTPTR BufAddr[3] = {FB0_ADDR, FB1_ADDR, FB2_ADDR};
    XAxiVdma_DmaSetBufferAddr(&Vdma, XAXIVDMA_WRITE, BufAddr);
    XAxiVdma_DmaSetBufferAddr(&Vdma, XAXIVDMA_READ,  BufAddr);

    // ★ 書き込み → 待ち → 読み出し
    XAxiVdma_DmaStart(&Vdma, XAXIVDMA_WRITE);
    sleep(1);
    XAxiVdma_DmaStart(&Vdma, XAXIVDMA_READ);

    xil_printf("VDMA started (stable)\r\n");
    return XST_SUCCESS;
}

// =====================
// main
// =====================
int main(void)
{
    xil_printf("=== HDMI Passthrough Stable ===\r\n");

    DDynClk DynClk;
    DynClk_InitAndSetRate(&DynClk, XPAR_AXI_DYNCLK_0_BASEADDR, 148500000);
    VtcOut_Start1080p(XPAR_V_TC_OUT_BASEADDR);
    Vdma_Start(XPAR_AXI_VDMA_0_BASEADDR);

    xil_printf("HDMI passthrough active\r\n");

    while (1) sleep(1);
}