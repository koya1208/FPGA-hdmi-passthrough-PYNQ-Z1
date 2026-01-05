#include <stdio.h>
#include "xil_printf.h"
#include "sleep.h"
#include "xparameters.h"
#include "ddynclk.h"

#ifndef XPAR_AXI_DYNCLK_0_BASEADDR
#error "XPAR_AXI_DYNCLK_0_BASEADDR is not defined in xparameters.h"
#endif

int main(void)
{
    int Status;

    xil_printf("Start DynClk init\r\n");

    // (1) Configを自前で用意（あなたのxparameters.hにはBASEADDRがあるのでそれを使う）
    DDynClk_Config Cfg;
    Cfg.DeviceId    = 0;  // 今回はLookupConfigを使わないので仮でOK
    Cfg.BaseAddress = (UINTPTR)XPAR_AXI_DYNCLK_0_BASEADDR;

    // (2) ドライバ初期化（ddynclk.cに実装があるのはこれ）
    DDynClk DynClk;
    Status = DDynClk_CfgInitialize(&DynClk, &Cfg, Cfg.BaseAddress);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: DDynClk_CfgInitialize failed\r\n");
        while (1) { sleep(1); }
    }

    xil_printf("DynClk init SUCCESS, RefClk=%lu Hz\r\n", (unsigned long)DynClk.RefClkFreqHz);

    // (3) Pixel clock 設定（例：1080p60 = 148.5MHz）
    Status = DDynClk_SetRate(&DynClk, 148500000UL);
    if (Status != XST_SUCCESS) {
        xil_printf("ERROR: DDynClk_SetRate failed\r\n");
        while (1) { sleep(1); }
    }
    xil_printf("DynClk set rate called\r\n");

    // (4) locked相当：STATUSが非0になるまで待つ（ddynclk.c内部の待ち方と同じ）
    xil_printf("Waiting for lock (STATUS != 0)...\r\n");
    while (DDynClk_ReadReg(Cfg.BaseAddress, DDYNCLK_STATUS) == 0) {
        // ずっと回ると見づらいので少し待つ
        usleep(1000);
    }

    xil_printf("LOCKED! STATUS=0x%08lx\r\n",
               (unsigned long)DDynClk_ReadReg(Cfg.BaseAddress, DDYNCLK_STATUS));

    // (5) 以後、止まらないように待機
    while (1) {
        sleep(1);
    }

    return 0;
}