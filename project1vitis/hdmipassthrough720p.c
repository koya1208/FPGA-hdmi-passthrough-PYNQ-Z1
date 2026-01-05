#include <stdio.h>
#include "xil_printf.h"
#include "sleep.h"
#include "xparameters.h"

#include "ddynclk.h"
#include "xvtc.h"
#include "xaxivdma.h"
#include "xil_cache.h"

/* -------------------------------------------------
 * Safety checks
 * ------------------------------------------------- */
#ifndef XPAR_AXI_DYNCLK_0_BASEADDR
# error "XPAR_AXI_DYNCLK_0_BASEADDR not defined"
#endif
#ifndef XPAR_AXI_VDMA_0_BASEADDR
# error "XPAR_AXI_VDMA_0_BASEADDR not defined"
#endif
#ifndef XPAR_V_TC_OUT_BASEADDR
# error "XPAR_V_TC_OUT_BASEADDR not defined"
#endif

/* -------------------------------------------------
 * 720p60 Video Parameters
 * ------------------------------------------------- */
#define VIDEO_W     1280
#define VIDEO_H     720
#define BYTES_PP    3               // RGB888
#define STRIDE      (VIDEO_W * BYTES_PP)
#define HSIZE_BYTES (VIDEO_W * BYTES_PP)

/* Frame buffers in DDR (3 frames) */
#define FB0_ADDR 0x10000000U
#define FB1_ADDR 0x11000000U
#define FB2_ADDR 0x12000000U

/* -------------------------------------------------
 * DynClk
 * ------------------------------------------------- */
static int DynClk_Init720p(DDynClk *pDyn, u32 baseaddr)
{
    static DDynClk_Config Cfg;
    Cfg.DeviceId = 0;
    Cfg.BaseAddress = baseaddr;

    if (DDynClk_CfgInitialize(pDyn, &Cfg, baseaddr) != XST_SUCCESS)
        return XST_FAILURE;

    xil_printf("DynClk init OK, Ref=%lu Hz\r\n",
               (unsigned long)pDyn->RefClkFreqHz);

    if (DDynClk_SetRate(pDyn, 74250000) != XST_SUCCESS)
        return XST_FAILURE;

    while (DDynClk_ReadReg(baseaddr, DDYNCLK_STATUS) == 0) {
        xil_printf("Waiting for DynClk LOCK...\r\n");
        usleep(200000);
    }

    xil_printf("DynClk LOCKED\r\n");
    return XST_SUCCESS;
}

/* -------------------------------------------------
 * VTC OUT (720p60 Generator)
 * ------------------------------------------------- */
static int VtcOut_Start720p(u32 baseaddr)
{
    XVtc Vtc;
    XVtc_Config *Cfg = XVtc_LookupConfig(baseaddr);
    if (!Cfg) return XST_FAILURE;

    XVtc_CfgInitialize(&Vtc, Cfg, Cfg->BaseAddress);

    XVtc_Timing T = {
        .HActiveVideo  = 1280,
        .HFrontPorch   = 110,
        .HSyncWidth    = 40,
        .HBackPorch    = 220,
        .HSyncPolarity = 1,

        .VActiveVideo  = 720,
        .V0FrontPorch  = 5,
        .V0SyncWidth   = 5,
        .V0BackPorch   = 20,
        .V1FrontPorch  = 5,
        .V1SyncWidth   = 5,
        .V1BackPorch   = 20,
        .VSyncPolarity = 1,

        .Interlaced = 0
    };

    XVtc_SourceSelect S = {0};
    S.HTotalSrc = S.VTotalSrc = 1;
    S.HActiveSrc = S.VActiveSrc = 1;
    S.HSyncSrc = S.VSyncSrc = 1;
    S.HBackPorchSrc = S.VBackPorchSrc = 1;
    S.HFrontPorchSrc = S.VFrontPorchSrc = 1;

    XVtc_Disable(&Vtc);
    XVtc_SetGeneratorTiming(&Vtc, &T);
    XVtc_SetSource(&Vtc, &S);
    XVtc_EnableGenerator(&Vtc);
    XVtc_Enable(&Vtc);

    xil_printf("VTC OUT 720p started\r\n");
    return XST_SUCCESS;
}

/* -------------------------------------------------
 * VDMA
 * ------------------------------------------------- */
static int Vdma_Start(u32 baseaddr)
{
    XAxiVdma Vdma;
    XAxiVdma_Config *Cfg = XAxiVdma_LookupConfig(baseaddr);
    if (!Cfg) return XST_FAILURE;

    XAxiVdma_CfgInitialize(&Vdma, Cfg, Cfg->BaseAddress);

    XAxiVdma_Reset(&Vdma, XAXIVDMA_WRITE);
    XAxiVdma_Reset(&Vdma, XAXIVDMA_READ);
    while (XAxiVdma_ResetNotDone(&Vdma, XAXIVDMA_WRITE));
    while (XAxiVdma_ResetNotDone(&Vdma, XAXIVDMA_READ));

    XAxiVdma_DmaSetup CfgWr = {
        .VertSizeInput     = VIDEO_H,
        .HoriSizeInput     = HSIZE_BYTES,
        .Stride            = STRIDE,
        .EnableCircularBuf = 1
    };

    XAxiVdma_DmaConfig(&Vdma, XAXIVDMA_WRITE, &CfgWr);
    XAxiVdma_DmaConfig(&Vdma, XAXIVDMA_READ,  &CfgWr);

    UINTPTR Buf[3] = { FB0_ADDR, FB1_ADDR, FB2_ADDR };

    Xil_DCacheFlushRange(FB0_ADDR, STRIDE * VIDEO_H);
    Xil_DCacheFlushRange(FB1_ADDR, STRIDE * VIDEO_H);
    Xil_DCacheFlushRange(FB2_ADDR, STRIDE * VIDEO_H);

    XAxiVdma_DmaSetBufferAddr(&Vdma, XAXIVDMA_WRITE, Buf);
    XAxiVdma_DmaSetBufferAddr(&Vdma, XAXIVDMA_READ,  Buf);

    XAxiVdma_DmaStart(&Vdma, XAXIVDMA_WRITE);
    XAxiVdma_DmaStart(&Vdma, XAXIVDMA_READ);

    xil_printf("VDMA started (720p)\r\n");
    return XST_SUCCESS;
}

/* -------------------------------------------------
 * main
 * ------------------------------------------------- */
int main(void)
{
    xil_printf("=== HDMI Passthrough 720p60 ===\r\n");

    DDynClk DynClk;
    if (DynClk_Init720p(&DynClk, XPAR_AXI_DYNCLK_0_BASEADDR) != XST_SUCCESS)
        while (1);

    if (VtcOut_Start720p(XPAR_V_TC_OUT_BASEADDR) != XST_SUCCESS)
        while (1);

    if (Vdma_Start(XPAR_AXI_VDMA_0_BASEADDR) != XST_SUCCESS)
        while (1);

    xil_printf("720p passthrough ACTIVE\r\n");

    while (1) sleep(1);
}