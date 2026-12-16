/*
 * Copyright(c) 2025, Realtek Semiconductor Corporation. All rights reserved.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "SH8601A_454454_mipi_cmd.h"
#include "rtl_lcdc.h"
#include "rtl_pinmux.h"
#include "rtl_rcc.h"
#include "rtl_lcdc_dsi.h"
#include "rtl_lcdc_dphy.h"
#include "rtl_lcdc_edpi.h"
#include "os_sched.h"
#include "utils.h"

#define FPGA_ENVIRONMENT    1

#define LCDC_DMA_CHANNEL_NUM              0
#define LCDC_DMA_CHANNEL_INDEX            LCDC_DMA_Channel0

__weak void DSI_IO_WriteCmd(uint32_t NbrParams, uint8_t *pParams)
{
    if (NbrParams == 0)
    {
        DSI_ShortWrite(0, DSI_DCS_SHORT_PKT_WRITE_P0, pParams[0], 0);
    }
    else if (NbrParams == 1)
    {
        DSI_ShortWrite(0, DSI_DCS_SHORT_PKT_WRITE_P1, pParams[0], pParams[1]);
    }
    else
    {
        DSI_LongWrite(0, DSI_DCS_LONG_PKT_WRITE, NbrParams, pParams[NbrParams], pParams);
    }
}

uint32_t rtk_lcd_hal_get_width(void)
{
    return SH8601A_LCD_WIDTH;
}
uint32_t rtk_lcd_hal_get_height(void)
{
    return SH8601A_LCD_HEIGHT;
}

uint32_t rtk_lcd_hal_get_pixel_bits(void)
{
    return SH8601A_LCD_BITS_PIXEL;
}

void rtk_lcd_hal_rect_fill(uint16_t xStart, uint16_t yStart, uint16_t w, uint16_t h, uint32_t color)
{

    LCDC_DMA_InitTypeDef LCDC_DMA_InitStruct = {0};
    LCDC_DMA_StructInit(&LCDC_DMA_InitStruct);
    LCDC_DMA_InitStruct.LCDC_DMA_ChannelNum          = LCDC_DMA_CHANNEL_NUM;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceInc           = LCDC_DMA_SourceInc_Fix;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationInc      = LCDC_DMA_DestinationInc_Fix;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceDataSize      = LCDC_DMA_DataSize_Word;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationDataSize = LCDC_DMA_DataSize_Word;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceMsize         = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationMsize    = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceAddr          = (uint32_t)(&color);
    LCDC_DMA_InitStruct.LCDC_DMA_Multi_Block_En     = 0;
    LCDC_DMA_Init(LCDC_DMA_CHANNEL_INDEX, &LCDC_DMA_InitStruct);

    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();

    LCDC_SwitchMode(LCDC_AUTO_MODE);
    LCDC_SwitchDirect(LCDC_TX_MODE);

    LCDC_SetTxPixelLen(w * h);

    LCDC_Cmd(ENABLE);


    LCDC_DMA_SetSourceAddress(LCDC_DMA_CHANNEL_INDEX, (uint32_t)(&color));

    LCDC_DMAChannelCmd(LCDC_DMA_CHANNEL_NUM, ENABLE);
    LCDC_DmaCmd(ENABLE);

    LCDC_HANDLER_TEAR_CTR_TypeDef handler_reg_0x10 = {.d32 = LCDC_HANDLER->TEAR_CTR};
    handler_reg_0x10.b.bypass_t2w_delay = 0;
    handler_reg_0x10.b.t2w_delay = 0xfff;
    LCDC_HANDLER->TEAR_CTR = handler_reg_0x10.d32;
    LCDC_TeCmd(ENABLE);

    uint32_t time_out_ms = 100;
    while (((LCDC_HANDLER->DMA_FIFO_CTRL & LCDC_DMA_ENABLE) != RESET) && (time_out_ms != 0))
    {
        platform_delay_ms(1);
        time_out_ms--;
    }
    if (time_out_ms != 0)
    {
        while (((LCDC_HANDLER->DMA_FIFO_OFFSET & LCDC_DMA_TX_FIFO_OFFSET) != RESET) &&
               (LCDC_HANDLER->TX_CNT == LCDC_HANDLER->TX_LEN));

        LCDC_TeCmd(DISABLE);                            // disable Tear trigger auto_write_start
    }
    else
    {
        LCDC_AutoWriteCmd(ENABLE);
        while ((LCDC_HANDLER->DMA_FIFO_CTRL & LCDC_DMA_ENABLE) != RESET);
        while (((LCDC_HANDLER->DMA_FIFO_OFFSET & LCDC_DMA_TX_FIFO_OFFSET) != RESET) &&
               (LCDC_HANDLER->TX_CNT == LCDC_HANDLER->TX_LEN));
    }

    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();

    LCDC_Cmd(DISABLE);

}

static void bbpro4_dma_window_set(uint32_t start, uint32_t len)
{
    (void)start;
    (void)len;
#if FPGA_ENVIRONMENT
#define LCDC_DMA_WINDOW_START_REG       0x50703300UL
#define LCDC_DMA_WINDOW_END_REG         0x50703304UL
    *(volatile uint32_t *)LCDC_DMA_WINDOW_START_REG = start;
    *(volatile uint32_t *)LCDC_DMA_WINDOW_END_REG   = start + len - 1U;
#endif
}

void rtk_lcd_hal_clear_screen(uint32_t ARGB_color)
{
    uint8_t *RGB_transfer = (uint8_t *)&ARGB_color;
    uint32_t clear_buf[64] __attribute__((aligned(8))) = {0};

#if INPUT_PIXEL_BYTES == 4
    uint32_t rgba8888 = RGB_transfer[3] << 24 | RGB_transfer[0] << 16 | RGB_transfer[1] << 8 |
                        RGB_transfer[2];
    for (int i = 0; i < 64; i++)
    {
        clear_buf[i] = rgba8888;
    }
#elif INPUT_PIXEL_BYTES == 3
    uint8_t *rgb888_buf = (uint8_t *)clear_buf;
    for (int i = 0; i < 64; i++)
    {
        rgb888_buf[i * 3] = RGB_transfer[0];
        rgb888_buf[i * 3 + 1] = RGB_transfer[1];
        rgb888_buf[i * 3 + 2] = RGB_transfer[2];
    }
#elif INPUT_PIXEL_BYTES == 2
    uint16_t color = 0;
    uint16_t *rgb565_buf = (uint16_t *)clear_buf;
    color = (((RGB_transfer[0] & 0xF8) << 8) | ((RGB_transfer[1] & 0xFC) << 3) | ((
            RGB_transfer[2] & 0xF8) >> 3));
    for (int i = 0; i < 64 * 2; i++)
    {
        rgb565_buf[i] = color;
    }
#endif
    LCDC_DMA_InitTypeDef LCDC_DMA_InitStruct = {0};
    LCDC_DMA_StructInit(&LCDC_DMA_InitStruct);
    LCDC_DMA_InitStruct.LCDC_DMA_ChannelNum          = LCDC_DMA_CHANNEL_NUM;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceInc           = LCDC_DMA_SourceInc_Fix;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationInc      = LCDC_DMA_DestinationInc_Fix;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceDataSize      =
        LCDC_DMA_DataSize_Dword; //LCDC_DMA_DataSize_Dword
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationDataSize =
        LCDC_DMA_DataSize_Dword; // LCDC_DMA_DataSize_Word
    LCDC_DMA_InitStruct.LCDC_DMA_SourceMsize         = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationMsize    = LCDC_DMA_Msize_16;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceAddr          = (uint32_t)clear_buf;
    LCDC_DMA_InitStruct.LCDC_DMA_Multi_Block_En     = 0;
    LCDC_DMA_Init(LCDC_DMA_CHANNEL_INDEX, &LCDC_DMA_InitStruct);

    bbpro4_dma_window_set((uint32_t)clear_buf, sizeof(clear_buf));

    LCDC_DMA_Channel0->LCDC_DMA_DARx = 0x0;

    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();

    LCDC_SwitchMode(LCDC_AUTO_MODE);
    LCDC_SwitchDirect(LCDC_TX_MODE);

    LCDC_SetTxPixelLen(rtk_lcd_hal_get_height() * rtk_lcd_hal_get_width());

    LCDC_Cmd(ENABLE);

    LCDC_DMAChannelCmd(LCDC_DMA_CHANNEL_NUM, ENABLE);
    LCDC_DmaCmd(ENABLE);

    LCDC_AutoWriteCmd(ENABLE);

    while ((LCDC_HANDLER->DMA_FIFO_CTRL & LCDC_DMA_ENABLE) != RESET);//wait dma finish


    LCDC_HANDLER_OPERATE_CTR_t handler_reg_0x14;
    do
    {
        handler_reg_0x14.d32 = LCDC_HANDLER->OPERATE_CTR;
    }
    while (handler_reg_0x14.b.auto_write_start != RESET);
    LCDC_Cmd(DISABLE);
    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();
}

void rtk_lcd_hal_clear_screen_by_const(uint32_t ARGB_color)
{
    uint8_t *RGB_transfer = (uint8_t *)&ARGB_color;
    uint32_t pixel = 0;
#if INPUT_PIXEL_BYTES == 4 || INPUT_PIXEL_BYTES == 3
    uint8_t *rgb888_buf = (uint8_t *)&pixel;
    rgb888_buf[0] = RGB_transfer[0];
    rgb888_buf[1] = RGB_transfer[1];
    rgb888_buf[2] = RGB_transfer[2];
#elif INPUT_PIXEL_BYTES == 2
    uint16_t color = 0;
    color = (((RGB_transfer[0] & 0xF8) << 8) | ((RGB_transfer[1] & 0xFC) << 3) | ((
            RGB_transfer[2] & 0xF8) >> 3));
    pixel = color;
#endif
    LCDC_HANDLER_PIXEL_SOURCE_CTRL_TypeDef lcdc_reg_0x70 = {.d32 = LCDC_HANDLER->PIXEL_SOURCE_CTRL};
    lcdc_reg_0x70.b.pixel_source = 1; // 1: const pixel source, 0: dma pixel source
    lcdc_reg_0x70.b.const_pixel = pixel;
    LCDC_HANDLER->PIXEL_SOURCE_CTRL = lcdc_reg_0x70.d32;

    LCDC_DMA_Channel0->LCDC_DMA_DARx = 0x0;

    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();

    LCDC_SwitchMode(LCDC_AUTO_MODE);
    LCDC_SwitchDirect(LCDC_TX_MODE);

    LCDC_SetTxPixelLen(rtk_lcd_hal_get_height() * rtk_lcd_hal_get_width());

    LCDC_Cmd(ENABLE);

    LCDC_DMAChannelCmd(LCDC_DMA_CHANNEL_NUM, ENABLE);
    LCDC_DmaCmd(ENABLE);
    LCDC_AutoWriteCmd(ENABLE);

    LCDC_HANDLER_OPERATE_CTR_t handler_reg_0x14;
    do
    {
        handler_reg_0x14.d32 = LCDC_HANDLER->OPERATE_CTR;
    }
    while (handler_reg_0x14.b.auto_write_start != RESET);
    LCDC_Cmd(DISABLE);
    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();
}

static void driver_ic_init(void)
{
#if !FPGA_ENVIRONMENT
    Pad_Config(P17_7, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_HIGH);
    Pad_Dedicated_Config(P17_7, ENABLE);
    LCDC_LCD_SET_RST(false);
    platform_delay_ms(50);
    LCDC_LCD_SET_RST(true);
    platform_delay_ms(200);
    LCDC_LCD_SET_RST(false);
    platform_delay_ms(50);
    Pad_Config(P17_7, PAD_SW_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_HIGH);
    Pad_Dedicated_Config(P17_7, DISABLE);
#endif

    /* Unlock the SH8601A command pages before sending panel settings. */
    uint8_t pass_word_0[] = {0x5a, 0x5a, 0xC0};
    DSI_IO_WriteCmd(2, (uint8_t *)pass_word_0);
    uint8_t pass_word_1[] = {0x5a, 0x5a, 0xC1};
    DSI_IO_WriteCmd(2, (uint8_t *)pass_word_1);
    platform_delay_ms(5);
    uint8_t ShortRegData36[] = {0x11, 0x00};
    DSI_IO_WriteCmd(1, (uint8_t *)ShortRegData36);
    platform_delay_ms(5);

    // uint8_t bist[] = {0xBA, 0X81};
    // DSI_IO_WriteCmd(1, (uint8_t *)bist);
    // platform_delay_ms(5);

    /* TE is an optional frame-sync output; scan line 0x00C8 is selected. */
    uint8_t lcdRegData_tear_on[] = {0x35, 0x00};
    DSI_IO_WriteCmd(0, (uint8_t *)lcdRegData_tear_on);
    platform_delay_ms(5);

    // uint8_t lcdRegData3A[] = {0x3A, 0x77}; //0x77:RGB888, 0X55:RGB565
    // DSI_IO_WriteCmd(1, (uint8_t *)lcdRegData3A);

    uint8_t lcdRegData_tear_scan_line[] = {0x00, 0x00, 0x44};
    DSI_IO_WriteCmd(2, (uint8_t *)lcdRegData_tear_scan_line);
    platform_delay_ms(5);

    /* Select the frame-rate parameter page and retain the specified 60 Hz value. */
    uint8_t paramter_select[] = {0xB0, 0x16};
    DSI_IO_WriteCmd(1, (uint8_t *)paramter_select);
    platform_delay_ms(5);
    uint8_t frame_rate[] = {0xB1, 0x00}; //0x01=45Hz, 0x00=60Hz
    DSI_IO_WriteCmd(1, (uint8_t *)frame_rate);
    platform_delay_ms(5);

    /* Set the complete 454 x 454 address range (CASET/PASET: 0..453). */
    uint8_t lcdRegData27[] = {0, 0, 0x01, 0xC5, 0x2A};
    DSI_IO_WriteCmd(4, (uint8_t *)lcdRegData27);
    platform_delay_ms(5);

    uint8_t lcdRegData28[] = {0, 0, 0x01, 0xC5, 0x2B};
    DSI_IO_WriteCmd(4, (uint8_t *)lcdRegData28);
    platform_delay_ms(5);

    /* Enable display brightness control; the panel spec uses 0x20 for WRCTRLD. */
    uint8_t ShortRegData41[] = {0x53, 0x20};
    DSI_IO_WriteCmd(1, (uint8_t *)ShortRegData41);

    /* Allow the internal power-on sequence to complete before Display On. */
    platform_delay_ms(60);
    uint8_t ShortRegData44[] = {0x29, 0x00};
    DSI_IO_WriteCmd(0, (uint8_t *)ShortRegData44);

}

void Display_Handler(int vector, void *param);

void rtk_lcd_hal_init(void)
{
#if !FPGA_ENVIRONMENT
    RCC_PeriphClockCmd(APBPeriph_DISP, APBPeriph_DISP_CLOCK_CLOCK, ENABLE);
    RCC_PeriphClockCmd(APBPeriph_MIPI_HOST, APBPeriph_MIPI_HOST_CLOCK, ENABLE);

    Pad_Config(P17_2, PAD_PINMUX_MODE, PAD_IS_PWRON, PAD_PULL_UP, PAD_OUT_DISABLE, PAD_OUT_HIGH);
    Pad_Dedicated_Config(P17_2, ENABLE);
    drv_pin_mode(P13_7, PIN_MODE_OUTPUT);
    drv_pin_write(P13_7, 0); //im0
    drv_pin_mode(P13_6, PIN_MODE_OUTPUT);
    drv_pin_write(P13_6, 1); //im1
#endif

    LCDC_InitTypeDef lcdc_init = {0};
    lcdc_init.LCDC_Interface = LCDC_IF_eDPI;
    lcdc_init.LCDC_PixelInputFormat = LCDC_INPUT_ARGB8888;
    lcdc_init.LCDC_PixelOutputFormat = LCDC_OUTPUT_RGB888;
    lcdc_init.LCDC_PixelBitSwap = LCDC_SWAP_BYPASS; //lcdc_handler_cfg->LCDC_TeEn = DISABLE;

    lcdc_init.LCDC_TeEn = DISABLE;
    lcdc_init.LCDC_TePolarity = LCDC_TE_EDGE_RISING;
    lcdc_init.LCDC_TeInputMux = LCDC_TE_LCD_INPUT;
    // lcdc_init.LCDC_InfiniteModeEn = ENABLE;
    lcdc_init.LCDC_DmaThreshold =
        8;    // MSize + threshold should be no larger than 128
    LCDC_Init(&lcdc_init);

    LCDC_eDPICfgTypeDef eDPICfg = {0};
    eDPICfg.eDPI_ClockDiv = 4;
    eDPICfg.eDPI_HoriSyncWidth = SH8601A_LCD_HSYNC;
    eDPICfg.eDPI_VeriSyncHeight = SH8601A_LCD_VSYNC;
    eDPICfg.eDPI_AccumulatedHBP = SH8601A_LCD_HSYNC + SH8601A_LCD_HBP;
    eDPICfg.eDPI_AccumulatedVBP = SH8601A_LCD_VSYNC + SH8601A_LCD_VBP;
    eDPICfg.eDPI_AccumulatedActiveW = SH8601A_LCD_HSYNC + SH8601A_LCD_HBP + SH8601A_LCD_WIDTH;
    eDPICfg.eDPI_AccumulatedActiveH = SH8601A_LCD_VSYNC + SH8601A_LCD_VBP + SH8601A_LCD_HEIGHT;
    eDPICfg.eDPI_TotalWidth = SH8601A_LCD_WIDTH + SH8601A_LCD_HSYNC + SH8601A_LCD_HBP +
                              SH8601A_LCD_HFP;
    eDPICfg.eDPI_TotalHeight = SH8601A_LCD_HEIGHT + SH8601A_LCD_VSYNC + SH8601A_LCD_VBP +
                               SH8601A_LCD_VFP;
    eDPICfg.eDPI_HoriSyncPolarity = 1;
    eDPICfg.eDPI_VeriSyncPolarity = 1;
    eDPICfg.eDPI_DataEnPolarity = 1;
    eDPICfg.eDPI_LineIntMask = 1;
    //eDPICfg.eDPI_LineIntFlag = 0;
    //eDPICfg.eDPI_LineIntClr = 0;
    eDPICfg.eDPI_ColorMap = 0;//for RGB888
    eDPICfg.eDPI_OperateMode = EDPI_ADAPTED_COMMAND_MODE;//for adpated cmd mode
    eDPICfg.eDPI_LcdArc = 0;
    eDPICfg.eDPI_ShutdnPolarity = 0;
    eDPICfg.eDPI_ColorModePolarity = 0;
    eDPICfg.eDPI_ShutdnEn = 0;
    eDPICfg.eDPI_ColorModeEn = 0;
    eDPICfg.eDPI_UpdateCfgEn = 0;
    eDPICfg.eDPI_TearReq = 0;
    eDPICfg.eDPI_Halt = 0;
    eDPICfg.eDPI_CmdMaxLatency = 0x39d23;//todo
    eDPICfg.eDPI_LineBufferPixelThreshold = eDPICfg.eDPI_TotalWidth / 2;
    EDPI_Init(&eDPICfg);

    DSI_DeInit();

    const DSI_ConfigTypeDef dsi_cfg =
    {
        .LaneCount           = 1U,
        .ColorCoding         = DSI_COLOR_RGB888,
        /* 400MHz HS bit clock / 8 = 50MHz lane byte clock. */
        .LaneByteClkKHz      = 50000U,
        .Polarity            = 0,                   /* all sync and DE active high */
        .Mode                = DSI_MODE_CMD,
        .eDPICommandSize     = DSI_EDPI_DEFAULT_CMD_SIZE,
    };

    DSI_Init(&dsi_cfg);
    /* Command mode only: the panel never takes a video stream here, so a DCS
       long write stays on the generic path rather than LPDT. */
    DSI_ConfigLPM(DSI_LP_CMD_ALL & ~DSI_LP_DCS_LONG_WRITE);
    /* TE is off for now: the panel does not drive tear_request on this link.
       Fill the structure in once it does. */
    const DSI_AdaptedCmdCfgTypeDef adapted_cfg =
    {
        .TEAcknowledgeRequest = DSI_TE_ACKNOWLEDGE_DISABLE,
        .hw_tear_effect_on    = 0,
        .hw_tear_effect_gen   = 0,
        .hw_set_scan_line     = 0,
        .scan_line_parameter  = 0,
    };
    DSI_ConfigAdaptedCommandMode(&adapted_cfg);

    /* CKREF = 40MHz, HS bit clock = 400MHz */
    // DPHY_Init(1U, 40U, 400U);

    DSI_ConfigPhyPins();

    DSI_Start();

    driver_ic_init();

    rtk_lcd_hal_clear_screen_by_const(0xFFFF0000);
}


uint32_t rtk_lcd_hal_power_on(void)
{
    uint8_t ShortRegData44[] = {0x29, 0x00};
    DSI_IO_WriteCmd(0, (uint8_t *)ShortRegData44);
    uint8_t ShortRegData36[] = {0x11, 0x00};
    DSI_IO_WriteCmd(0, (uint8_t *)ShortRegData36);
    return 0;
}

uint32_t rtk_lcd_hal_power_off(void)
{
    uint8_t ShortRegData35[] = {0x10, 0x00};
    DSI_IO_WriteCmd(0, (uint8_t *)ShortRegData35);
    uint8_t ShortRegData43[] = {0x28, 0x00};
    DSI_IO_WriteCmd(0, (uint8_t *)ShortRegData43);
    return 0;
}

uint32_t rtk_lcd_hal_dlps_restore(void)
{
    rtk_lcd_hal_init();
    return 0;
}


void rtk_lcd_hal_set_window(uint16_t xStart, uint16_t yStart, uint16_t w, uint16_t h)
{
    uint16_t xEnd = xStart + w - 1;
    uint16_t yEnd = yStart + h - 1;
    uint8_t lcdRegData27[] = {xStart >> 8, xStart & 0xff, xEnd >> 8, xEnd & 0xff, 0x2A};
    uint8_t lcdRegData28[] = {yStart >> 8, yStart & 0xff, yEnd >> 8, yEnd & 0xff, 0x2B};

    DSI_IO_WriteCmd(4, (uint8_t *)lcdRegData27);
    DSI_IO_WriteCmd(4, (uint8_t *)lcdRegData28);
    //HAL_WRITE32(0x40602000, 0x64, 8);
}
void rtk_lcd_hal_update_framebuffer(uint8_t *buf, uint32_t len)
{
#define DMA_LINKLIST 0
#if (DMA_LINKLIST == 0)
    LCDC_DMA_InitTypeDef LCDC_DMA_InitStruct = {0};
    LCDC_DMA_StructInit(&LCDC_DMA_InitStruct);
    LCDC_DMA_InitStruct.LCDC_DMA_ChannelNum          = LCDC_DMA_CHANNEL_NUM;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceInc           = LCDC_DMA_SourceInc_Inc;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationInc      = LCDC_DMA_DestinationInc_Fix;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceDataSize      = LCDC_DMA_DataSize_Word;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationDataSize = LCDC_DMA_DataSize_Word;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceMsize         = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationMsize    = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceAddr          = (uint32_t)buf;
    LCDC_DMA_InitStruct.LCDC_DMA_Multi_Block_En     = 0;
    LCDC_DMA_Init(LCDC_DMA_CHANNEL_INDEX, &LCDC_DMA_InitStruct);
#else
    LCDC_DMA_InitTypeDef LCDC_DMA_InitStruct = {0};
    LCDC_DMA_StructInit(&LCDC_DMA_InitStruct);
    LCDC_DMA_InitStruct.LCDC_DMA_ChannelNum          = LCDC_DMA_CHANNEL_NUM;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceInc           = LCDC_DMA_SourceInc_Inc;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationInc      = LCDC_DMA_DestinationInc_Fix;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceDataSize      = LCDC_DMA_DataSize_Word;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationDataSize = LCDC_DMA_DataSize_Word;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceMsize         = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationMsize    = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceAddr          = 0;

    LCDC_DMA_InitStruct.LCDC_DMA_Multi_Block_Mode   =
        LLI_TRANSFER;//LLI_TRANSFER or LLI_WITH_CONTIGUOUS_SAR
    LCDC_DMA_InitStruct.LCDC_DMA_Multi_Block_En     = 1;
    LCDC_DMA_InitStruct.LCDC_DMA_Multi_Block_Struct  = LCDC_DMA_LINKLIST_REG_BASE + 0x50;
    LCDC_DMA_Init(LCDC_DMA_CHANNEL_INDEX, &LCDC_DMA_InitStruct);

    LCDC_SET_GROUP1_BLOCKSIZE(SH8601A_LCD_WIDTH * INPUT_PIXEL_BYTES);
    LCDC_SET_GROUP2_BLOCKSIZE(SH8601A_LCD_WIDTH * INPUT_PIXEL_BYTES);

    /*16 pixel aligned for GPU*/
    //uint32_t gpu_width = SH8601A_LCD_WIDTH;
    uint32_t gpu_width = ((SH8601A_LCD_WIDTH + 15) >> 4) << 4;
    /*16 pixel aligned for GPU*/
    LCDC_DMALLI_InitTypeDef LCDC_DMA_LLI_Init = {0};
    LCDC_DMA_LLI_Init.g1_source_addr = (uint32_t)buf;
    LCDC_DMA_LLI_Init.g1_sar_offset = gpu_width * INPUT_PIXEL_BYTES * 2;

    LCDC_DMA_LLI_Init.g2_source_addr = (uint32_t)(buf + gpu_width * INPUT_PIXEL_BYTES);
    LCDC_DMA_LLI_Init.g2_sar_offset = gpu_width * INPUT_PIXEL_BYTES * 2;
    LCDC_DMA_LinkList_Init(&LCDC_DMA_LLI_Init,
                           &LCDC_DMA_InitStruct);//LLI_TRANSFER or LLI_WITH_CONTIGUOUS_SAR
#endif

    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();

    LCDC_SwitchMode(LCDC_AUTO_MODE);
    LCDC_SwitchDirect(LCDC_TX_MODE);

    LCDC_SetTxPixelLen(len);

    LCDC_Cmd(ENABLE);
#if DMA_LINKLIST
    LCDC_DMA_MultiBlockCmd(ENABLE);
#endif

    LCDC_DMA_SetSourceAddress(LCDC_DMA_CHANNEL_INDEX, (uint32_t)buf);

    LCDC_DMAChannelCmd(LCDC_DMA_CHANNEL_NUM, ENABLE);
    LCDC_DmaCmd(ENABLE);

    LCDC_HANDLER_TEAR_CTR_TypeDef handler_reg_0x10 = {.d32 = LCDC_HANDLER->TEAR_CTR};
    handler_reg_0x10.b.bypass_t2w_delay = 0;
    handler_reg_0x10.b.t2w_delay = 0xfff;
    LCDC_HANDLER->TEAR_CTR = handler_reg_0x10.d32;
    LCDC_TeCmd(ENABLE);

    uint32_t time_out_ms = 100;
    while (((LCDC_HANDLER->DMA_FIFO_CTRL & LCDC_DMA_ENABLE) != RESET) && (time_out_ms != 0))
    {
        platform_delay_ms(1);
        time_out_ms--;
    }
    if (time_out_ms != 0)
    {
        while (((LCDC_HANDLER->DMA_FIFO_OFFSET & LCDC_DMA_TX_FIFO_OFFSET) != RESET) &&
               (LCDC_HANDLER->TX_CNT == LCDC_HANDLER->TX_LEN));

        LCDC_TeCmd(DISABLE);                            // disable Tear trigger auto_write_start
    }
    else
    {
        LCDC_AutoWriteCmd(ENABLE);
        while ((LCDC_HANDLER->DMA_FIFO_CTRL & LCDC_DMA_ENABLE) != RESET);
        while (((LCDC_HANDLER->DMA_FIFO_OFFSET & LCDC_DMA_TX_FIFO_OFFSET) != RESET) &&
               (LCDC_HANDLER->TX_CNT == LCDC_HANDLER->TX_LEN));
    }

    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();

    LCDC_Cmd(DISABLE);

}

void rtk_lcd_hal_start_transfer(uint8_t *buf, uint32_t len)
{
    LCDC_DMA_InitTypeDef LCDC_DMA_InitStruct = {0};
    LCDC_DMA_StructInit(&LCDC_DMA_InitStruct);
    LCDC_DMA_InitStruct.LCDC_DMA_ChannelNum          = LCDC_DMA_CHANNEL_NUM;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceInc           = LCDC_DMA_SourceInc_Inc;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationInc      = LCDC_DMA_DestinationInc_Fix;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceDataSize      = LCDC_DMA_DataSize_Word;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationDataSize = LCDC_DMA_DataSize_Word;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceMsize         = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_DestinationMsize    = LCDC_DMA_Msize_8;
    LCDC_DMA_InitStruct.LCDC_DMA_SourceAddr          = (uint32_t)buf;
    LCDC_DMA_InitStruct.LCDC_DMA_Multi_Block_En     = 0;
    LCDC_DMA_Init(LCDC_DMA_CHANNEL_INDEX, &LCDC_DMA_InitStruct);

    bbpro4_dma_window_set((uint32_t)buf, len);

    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();

    LCDC_SwitchMode(LCDC_AUTO_MODE);
    LCDC_SwitchDirect(LCDC_TX_MODE);

    LCDC_SetTxPixelLen(len);

    LCDC_Cmd(ENABLE);


    LCDC_DMA_SetSourceAddress(LCDC_DMA_CHANNEL_INDEX, (uint32_t)buf);

    LCDC_DMAChannelCmd(LCDC_DMA_CHANNEL_NUM, ENABLE);
    LCDC_DmaCmd(ENABLE);

    LCDC_HANDLER_TEAR_CTR_TypeDef handler_reg_0x10 = {.d32 = LCDC_HANDLER->TEAR_CTR};
    handler_reg_0x10.b.bypass_t2w_delay = 0;
    handler_reg_0x10.b.t2w_delay = 0xfff;
    LCDC_HANDLER->TEAR_CTR = handler_reg_0x10.d32;
    LCDC_TeCmd(ENABLE);
}

void rtk_lcd_hal_transfer_done(void)
{
    uint32_t time_out_ms = 100;
    while (((LCDC_HANDLER->DMA_FIFO_CTRL & LCDC_DMA_ENABLE) != RESET) && (time_out_ms != 0))
    {
        platform_delay_ms(1);
        time_out_ms--;
    }
    if (time_out_ms != 0)
    {
        while (((LCDC_HANDLER->DMA_FIFO_OFFSET & LCDC_DMA_TX_FIFO_OFFSET) != RESET) &&
               (LCDC_HANDLER->TX_CNT == LCDC_HANDLER->TX_LEN));

        LCDC_TeCmd(DISABLE);                            // disable Tear trigger auto_write_start
    }
    else
    {
        LCDC_AutoWriteCmd(ENABLE);
        while ((LCDC_HANDLER->DMA_FIFO_CTRL & LCDC_DMA_ENABLE) != RESET);
        while (((LCDC_HANDLER->DMA_FIFO_OFFSET & LCDC_DMA_TX_FIFO_OFFSET) != RESET) &&
               (LCDC_HANDLER->TX_CNT == LCDC_HANDLER->TX_LEN));
    }

    LCDC_ClearDmaFifo();
    LCDC_ClearTxPixelCnt();

    LCDC_Cmd(DISABLE);
}

void Display_Handler(int vector, void *param)
{
    if (LCDC_GetINTStatus(LCDC_STATUS_TX_AUTO_DONE_INT) == SET)
    {
        LCDC_ClearINTPendingBit(LCDC_CLR_TX_AUTO_DONE);
        // rt_kprintf("[INT] TX_AUTO_DONE\n");
    }
}
