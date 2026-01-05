#include <stdio.h>
#include "xil_printf.h"
#include "sleep.h"
#include "xparameters.h"

#include "ddynclk.h"
#include "xvtc.h"
#include "xaxivdma.h"
#include "xil_cache.h"

#ifndef XPAR_AXI_DYNCLK_0_BASEADDR
# error "XPAR_AXI_DYNCLK_0_BASEADDR is not defined in xparameters.h"
#endif
#ifndef XPAR_AXI_VDMA_0_BASEADDR
# error "XPAR_AXI_VDMA_0_BASEADDR is not defined in xparameters.h"
#endif
#ifndef XPAR_V_TC_OUT_BASEADDR
# error "XPAR_V_TC_OUT_BASEADDR is not defined in xparameters.h"
#endif

// -------------------------
// Video format (まずは 1080p60 固定で骨格)
// -------------------------
#define VIDEO_W     (1920)
#define VIDEO_H     (1080)
#define BYTES_PP    (3)
#define STRIDE      (VIDEO_W * BYTES_PP)
#define HSIZE_BYTES (VIDEO_W * BYTES_PP)

// DDR Framebuffers (適当な空き領域に置くこと)
// 3フレーム分確保（VDMAのNUM_FSTORES=3に合わせる）
#define FB0_ADDR    (0x10000000U)
#define FB1_ADDR    (0x11000000U)
#define FB2_ADDR    (0x12000000U)

// -------------------------
// DynClk helper
// -------------------------
static int DynClk_InitAndSetRate(DDynClk *pDyn, u32 baseaddr, u32 freq_hz)
{
    int Status;

    // xparameters.h に DEVICE_ID が無いので、Config を自前で用意する
    static DDynClk_Config Cfg;
    Cfg.DeviceId   = 0;
    Cfg.BaseAddress = baseaddr;

    Status = DDynClk_CfgInitialize(pDyn, &Cfg, baseaddr);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: DDynClk_CfgInitialize failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("DynClk init SUCCESS, RefClk=%lu Hz\r\n", (unsigned long)pDyn->RefClkFreqHz);

    Status = DDynClk_SetRate(pDyn, freq_hz);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: DDynClk_SetRate failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("DynClk set rate called\r\n");

    // LOCK待ち（ddynclk.cの流儀に合わせて STATUS != 0 を待つ）
    // STATUSレジスタの定義は ddynclk.h 内の DDYNCLK_STATUS
    while (1) {
        u32 st = DDynClk_ReadReg(pDyn->Config.BaseAddress, DDYNCLK_STATUS);
        if (st != 0) {
            xil_printf("LOCKED! STATUS=0x%08lx\r\n", (unsigned long)st);
            break;
        }
        xil_printf("Waiting for lock (STATUS != 0)...\r\n");
        usleep(200000);
    }

    return XST_SUCCESS;
}

// -------------------------
// VTC (OUT) helper: 1080p60 generator
// ※ xv_tc の Timing 構造体は V0FrontPorch 等の名前
// -------------------------
static int VtcOut_Start1080p60(u32 vtc_out_baseaddr)
{
    int Status;
    XVtc VtcOut;
    XVtc_Config *Cfg;

    Cfg = XVtc_LookupConfig(vtc_out_baseaddr);   // baseaddr 版がある
    if (Cfg == NULL) {
        xil_printf("ERROR: XVtc_LookupConfig(baseaddr) failed\r\n");
        return XST_FAILURE;
    }

    Status = XVtc_CfgInitialize(&VtcOut, Cfg, Cfg->BaseAddress);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: XVtc_CfgInitialize failed\r\n");
        return XST_FAILURE;
    }

    XVtc_Timing T;
    XVtc_SourceSelect S;

    // 1080p60 (CEA/一般的な 2200x1125, 148.5MHz)
    // Active: 1920x1080
    // H: FP 88, SW 44, BP 148  -> Total 2200
    // V: FP 4,  SW 5,  BP 36   -> Total 1125
    T.HActiveVideo   = 1920;
    T.HFrontPorch    = 88;
    T.HSyncWidth     = 44;
    T.HBackPorch     = 148;
    T.HSyncPolarity  = 1;

    T.VActiveVideo   = 1080;
    T.V0FrontPorch   = 4;
    T.V0SyncWidth    = 5;
    T.V0BackPorch    = 36;
    T.V1FrontPorch   = 4;
    T.V1SyncWidth    = 5;
    T.V1BackPorch    = 36;
    T.VSyncPolarity  = 1;

    T.Interlaced     = 0;

    // Generatorは内部タイミングを使う
    S.VBlankPolSrc    = 1;
    S.VSyncPolSrc     = 1;
    S.HBlankPolSrc    = 1;
    S.HSyncPolSrc     = 1;
    S.ActiveVideoPolSrc = 1;
    S.ActiveChromaPolSrc = 1;
    S.VChromaSrc      = 1;
    S.VActiveSrc      = 1;
    S.VBackPorchSrc   = 1;
    S.VSyncSrc        = 1;
    S.VFrontPorchSrc  = 1;
    S.VTotalSrc       = 1;
    S.HActiveSrc      = 1;
    S.HBackPorchSrc   = 1;
    S.HSyncSrc        = 1;
    S.HFrontPorchSrc  = 1;
    S.HTotalSrc       = 1;

    XVtc_Disable(&VtcOut);
    XVtc_SetGeneratorTiming(&VtcOut, &T);
    XVtc_SetSource(&VtcOut, &S);

    // Generator enable
    XVtc_EnableGenerator(&VtcOut);
    XVtc_Enable(&VtcOut);

    xil_printf("VTC(OUT) generator started (1080p60)\r\n");
    return XST_SUCCESS;
}

// -------------------------
// VDMA helper
// -------------------------
static int Vdma_StartPassthrough(u32 vdma_baseaddr)
{
    int Status;
    XAxiVdma Vdma;
    XAxiVdma_Config *Cfg;

    Cfg = XAxiVdma_LookupConfig(vdma_baseaddr);  // baseaddr 版がある
    if (Cfg == NULL) {
        xil_printf("ERROR: XAxiVdma_LookupConfig(baseaddr) failed\r\n");
        return XST_FAILURE;
    }

    Status = XAxiVdma_CfgInitialize(&Vdma, Cfg, Cfg->BaseAddress);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: XAxiVdma_CfgInitialize failed\r\n");
        return XST_FAILURE;
    }

    // Reset both channels
    XAxiVdma_Reset(&Vdma, XAXIVDMA_WRITE);
    XAxiVdma_Reset(&Vdma, XAXIVDMA_READ);
    while (XAxiVdma_ResetNotDone(&Vdma, XAXIVDMA_WRITE)) {}
    while (XAxiVdma_ResetNotDone(&Vdma, XAXIVDMA_READ))  {}

    XAxiVdma_DmaSetup WrCfg;
    XAxiVdma_DmaSetup RdCfg;

    memset(&WrCfg, 0, sizeof(WrCfg));
    memset(&RdCfg, 0, sizeof(RdCfg));

    // 共通
    WrCfg.VertSizeInput       = VIDEO_H;
    WrCfg.HoriSizeInput       = HSIZE_BYTES;
    WrCfg.Stride              = STRIDE;
    WrCfg.FrameDelay          = 0;
    WrCfg.EnableCircularBuf   = 1;
    WrCfg.EnableSync          = 0;
    WrCfg.PointNum            = 0;
    WrCfg.EnableFrameCounter  = 0;
    WrCfg.FixedFrameStoreAddr = 0;

    RdCfg = WrCfg;

    Status = XAxiVdma_DmaConfig(&Vdma, XAXIVDMA_WRITE, &WrCfg);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: XAxiVdma_DmaConfig WRITE failed\r\n");
        return XST_FAILURE;
    }

    Status = XAxiVdma_DmaConfig(&Vdma, XAXIVDMA_READ, &RdCfg);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: XAxiVdma_DmaConfig READ failed\r\n");
        return XST_FAILURE;
    }

    // Frame buffer address set (APIは UINTPTR* を要求)
    UINTPTR BufAddr[3];
    BufAddr[0] = (UINTPTR)FB0_ADDR;
    BufAddr[1] = (UINTPTR)FB1_ADDR;
    BufAddr[2] = (UINTPTR)FB2_ADDR;

    // キャッシュを使うなら念のためフラッシュ（完全には不要な場合もある）
    Xil_DCacheFlushRange((INTPTR)FB0_ADDR, STRIDE * VIDEO_H);
    Xil_DCacheFlushRange((INTPTR)FB1_ADDR, STRIDE * VIDEO_H);
    Xil_DCacheFlushRange((INTPTR)FB2_ADDR, STRIDE * VIDEO_H);

    Status = XAxiVdma_DmaSetBufferAddr(&Vdma, XAXIVDMA_WRITE, BufAddr);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: XAxiVdma_DmaSetBufferAddr WRITE failed\r\n");
        return XST_FAILURE;
    }

    Status = XAxiVdma_DmaSetBufferAddr(&Vdma, XAXIVDMA_READ, BufAddr);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: XAxiVdma_DmaSetBufferAddr READ failed\r\n");
        return XST_FAILURE;
    }

    Status = XAxiVdma_DmaStart(&Vdma, XAXIVDMA_WRITE);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: XAxiVdma_DmaStart WRITE failed\r\n");
        return XST_FAILURE;
    }

    Status = XAxiVdma_DmaStart(&Vdma, XAXIVDMA_READ);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: XAxiVdma_DmaStart READ failed\r\n");
        return XST_FAILURE;
    }

    xil_printf("VDMA started (S2MM/MM2S)\r\n");
    return XST_SUCCESS;
}

int main(void)
{
    xil_printf("=== HDMI Passthrough test (baremetal) ===\r\n");

    // 1) DynClk 148.5MHz (1080p)
    DDynClk DynClk;
    if (DynClk_InitAndSetRate(&DynClk, XPAR_AXI_DYNCLK_0_BASEADDR, 148500000) != XST_SUCCESS) {
        xil_printf("FATAL: DynClk init failed\r\n");
        while (1) {}
    }

    // 2) VTC OUT start
    if (VtcOut_Start1080p60(XPAR_V_TC_OUT_BASEADDR) != XST_SUCCESS) {
        xil_printf("FATAL: VTC OUT init failed\r\n");
        while (1) {}
    }

    // 3) VDMA start
    if (Vdma_StartPassthrough(XPAR_AXI_VDMA_0_BASEADDR) != XST_SUCCESS) {
        xil_printf("FATAL: VDMA start failed\r\n");
        while (1) {}
    }

    xil_printf("All started. If BD wiring is correct, passthrough should be active.\r\n");

    while (1) {
        sleep(1);
    }
    return 0;
}