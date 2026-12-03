/*
 * Bare-Metal Automated Beverage Dispenser (ESP32-C3 / RISC-V)
 * UADE — Digital Systems II
 *
 * Register-level C implementation without OS, RTOS, or frameworks (no ESP-IDF / Arduino).
 * Directly programs memory-mapped registers for:
 *   - Watchdog timers (TIMG0, TIMG1, RTC WDT, Super WDT)
 *   - GPIO (output set/clear, direction enable, digital input)
 *   - 12-bit SAR ADC (APB_SARADC one-time sampling)
 *   - UART0 (baud rate, 8N1 framing, TX FIFO telemetry)
 *
 * Hardware Pinout (ESP32-C3):
 *   GPIO0  : LDR cup sensor (ADC1 Channel 0)
 *   GPIO1  : Drink selector potentiometer (ADC1 Channel 1)
 *   GPIO4  : Solenoid valve Relay A (Digital Output)
 *   GPIO5  : Solenoid valve Relay B (Digital Output)
 *   GPIO9  : Capacitive tank-level sensor (Digital Input)
 *   GPIO10 : Drink selection indicator LED (Digital Output)
 *   GPIO19 : Dispense confirmation button (Digital Input, active-low)
 */

#include <stdint.h>

#define REG32(addr) (*(volatile uint32_t *)(addr))

/* ============================================================================
 * 1. WATCHDOG REGISTERS (ESP32-C3 Technical Reference Manual)
 * ============================================================================ */
#define TIMG0_BASE                  0x6001F000UL
#define TIMG1_BASE                  0x60020000UL

#define TIMG_WDTCONFIG0_OFFSET      0x0048UL
#define TIMG_WDTCONFIG1_OFFSET      0x004CUL
#define TIMG_WDTCONFIG2_OFFSET      0x0050UL
#define TIMG_WDTCONFIG3_OFFSET      0x0054UL
#define TIMG_WDTCONFIG4_OFFSET      0x0058UL
#define TIMG_WDTCONFIG5_OFFSET      0x005CUL
#define TIMG_WDTFEED_OFFSET         0x0060UL
#define TIMG_WDTWPROTECT_OFFSET     0x0064UL
#define TIMG_WDT_UNLOCK_KEY         0x50D83AA1UL

#define RTC_CNTL_BASE               0x60008000UL
#define RTC_CNTL_WDTCONFIG0_REG     (RTC_CNTL_BASE + 0x0090UL)
#define RTC_CNTL_WDTFEED_REG        (RTC_CNTL_BASE + 0x00A4UL)
#define RTC_CNTL_WDTWPROTECT_REG    (RTC_CNTL_BASE + 0x00A8UL)
#define RTC_CNTL_SWD_CONF_REG       (RTC_CNTL_BASE + 0x00ACUL)
#define RTC_CNTL_SWD_WPROTECT_REG   (RTC_CNTL_BASE + 0x00B0UL)
#define RTC_CNTL_SWD_UNLOCK_KEY     0x8F1D312AUL

/* ============================================================================
 * 2. GPIO REGISTERS
 * ============================================================================ */
#define GPIO_BASE                   0x60004000UL
#define GPIO_OUT_W1TS_REG           (GPIO_BASE + 0x0008UL)
#define GPIO_OUT_W1TC_REG           (GPIO_BASE + 0x000CUL)
#define GPIO_ENABLE_W1TS_REG        (GPIO_BASE + 0x0024UL)
#define GPIO_ENABLE_W1TC_REG        (GPIO_BASE + 0x0028UL)
#define GPIO_IN_REG                 (GPIO_BASE + 0x003CUL)

/* ============================================================================
 * 3. APB SARADC (12-BIT ADC1) REGISTERS
 * ============================================================================ */
#define APB_SARADC_BASE             0x60040000UL
#define APB_SARADC_ONETIME_SAMPLE   (APB_SARADC_BASE + 0x0020UL)
#define APB_SARADC_1_DATA_STATUS    (APB_SARADC_BASE + 0x002CUL)

/* ============================================================================
 * 4. UART0 REGISTERS
 * ============================================================================ */
#define UART0_BASE                  0x60000000UL
#define UART0_FIFO_REG              (UART0_BASE + 0x0000UL)
#define UART0_CLKDIV_REG            (UART0_BASE + 0x0014UL)
#define UART0_STATUS_REG            (UART0_BASE + 0x001CUL)
#define UART0_CONF0_REG             (UART0_BASE + 0x0020UL)

/* ============================================================================
 * 5. HARDWARE PINOUT & THRESHOLDS
 * ============================================================================ */
#define PIN_LDR                     0U   /* ADC1_CH0: Cup presence LDR */
#define PIN_POT                     1U   /* ADC1_CH1: Drink selector potentiometer */
#define PIN_RELAY_A                 4U   /* Solenoid valve A */
#define PIN_RELAY_B                 5U   /* Solenoid valve B */
#define PIN_TANK_SENSOR             9U   /* Capacitive tank-level sensor */
#define PIN_LED                     10U  /* Drink selection LED */
#define PIN_BUTTON                  19U  /* Dispense confirmation button (active-low) */

#define LDR_CUP_THRESHOLD           2000U
#define POT_MIDPOINT                2048U /* 12-bit ADC midpoint (0..4095) */

typedef enum {
    STATE_WAIT_CUP = 0U,
    STATE_SELECT_DRINK = 1U,
    STATE_DISPENSE = 2U
} dispenser_state_t;

/* ============================================================================
 * LOW-LEVEL UTILITIES & PERIPHERAL DRIVERS
 * ============================================================================ */
static void delay_cycles(uint32_t count)
{
    while (count--) {
        __asm__ volatile ("nop");
    }
}

static void disable_timg_wdt(uint32_t timer_base)
{
    REG32(timer_base + TIMG_WDTWPROTECT_OFFSET) = TIMG_WDT_UNLOCK_KEY;
    REG32(timer_base + TIMG_WDTFEED_OFFSET)     = 1U;
    REG32(timer_base + TIMG_WDTCONFIG1_OFFSET)  = 0U;
    REG32(timer_base + TIMG_WDTCONFIG2_OFFSET)  = 0U;
    REG32(timer_base + TIMG_WDTCONFIG3_OFFSET)  = 0U;
    REG32(timer_base + TIMG_WDTCONFIG4_OFFSET)  = 0U;
    REG32(timer_base + TIMG_WDTCONFIG5_OFFSET)  = 0U;
    REG32(timer_base + TIMG_WDTCONFIG0_OFFSET)  = (1U << 22); /* CONF_UPDATE_EN, WDT_EN=0 */
    REG32(timer_base + TIMG_WDTWPROTECT_OFFSET) = 0U;
}

static void disable_rtc_wdts(void)
{
    /* Disable RTC Watchdog */
    REG32(RTC_CNTL_WDTWPROTECT_REG) = TIMG_WDT_UNLOCK_KEY;
    REG32(RTC_CNTL_WDTFEED_REG)     = (1U << 31);
    REG32(RTC_CNTL_WDTCONFIG0_REG)  = 0U;
    REG32(RTC_CNTL_WDTWPROTECT_REG) = 0U;

    /* Enable Super Watchdog auto-feed */
    REG32(RTC_CNTL_SWD_WPROTECT_REG) = RTC_CNTL_SWD_UNLOCK_KEY;
    REG32(RTC_CNTL_SWD_CONF_REG)    |= (1U << 31); /* SWD_AUTO_FEED_EN */
    REG32(RTC_CNTL_SWD_WPROTECT_REG) = 0U;
}

static void gpio_set_output(uint32_t pin)
{
    REG32(GPIO_ENABLE_W1TS_REG) = (1U << pin);
}

static void gpio_set_input(uint32_t pin)
{
    REG32(GPIO_ENABLE_W1TC_REG) = (1U << pin);
}

static void gpio_write(uint32_t pin, uint32_t value)
{
    if (value) {
        REG32(GPIO_OUT_W1TS_REG) = (1U << pin);
    } else {
        REG32(GPIO_OUT_W1TC_REG) = (1U << pin);
    }
}

static uint32_t gpio_read(uint32_t pin)
{
    return (REG32(GPIO_IN_REG) & (1U << pin)) ? 1U : 0U;
}

/* Configure UART0 for 115200 baud, 8N1 (assuming 80 MHz APB clock) */
static void uart_init(void)
{
    /* Reset TX and RX FIFOs (bits 18 and 17 of UART_CONF0) */
    REG32(UART0_CONF0_REG) |= (1U << 18) | (1U << 17);
    REG32(UART0_CONF0_REG) &= ~((1U << 18) | (1U << 17));

    /* 80,000,000 / 115,200 ~= 694 */
    REG32(UART0_CLKDIV_REG) = 694U;

    /* 8-bit data (bits [3:2] = 3), no parity (bit 1 = 0), 1 stop bit (bits [5:4] = 1) */
    uint32_t conf0 = REG32(UART0_CONF0_REG);
    conf0 &= ~((0x3U << 2) | (0x3U << 4) | (1U << 1) | (1U << 0));
    conf0 |= (0x3U << 2) | (0x1U << 4);
    REG32(UART0_CONF0_REG) = conf0;
}

static void uart_putc(char c)
{
    /* Wait while TX FIFO count (bits [23:16]) >= 120 bytes */
    while (((REG32(UART0_STATUS_REG) >> 16) & 0xFFU) >= 120U) {}
    REG32(UART0_FIFO_REG) = (uint32_t)(uint8_t)c;
}

static void uart_puts(const char *str)
{
    while (*str) {
        uart_putc(*str++);
    }
}

/* Single-shot 12-bit SAR ADC conversion on ADC1 channel (0..4) */
static uint16_t adc_read(uint32_t channel)
{
    uint32_t reg = REG32(APB_SARADC_ONETIME_SAMPLE);
    reg &= ~((0xFU << 25) | (0x3U << 23));
    reg |= ((channel & 0xFU) << 25); /* Channel select */
    reg |= (0U << 23);               /* 0 dB attenuation */
    reg |= (1U << 30);               /* ADC1 one-time enable */
    REG32(APB_SARADC_ONETIME_SAMPLE) = reg;

    /* Trigger conversion */
    REG32(APB_SARADC_ONETIME_SAMPLE) |= (1U << 29);
    delay_cycles(1000U);

    return (uint16_t)(REG32(APB_SARADC_1_DATA_STATUS) & 0x0FFFU);
}

/* ============================================================================
 * MAIN APPLICATION — 3-STATE FINITE STATE MACHINE
 * ============================================================================ */
int main(void)
{
    disable_timg_wdt(TIMG0_BASE);
    disable_timg_wdt(TIMG1_BASE);
    disable_rtc_wdts();
    uart_init();

    /* Initialize outputs to safe OFF state before enabling drivers */
    gpio_write(PIN_RELAY_A, 0U);
    gpio_write(PIN_RELAY_B, 0U);
    gpio_write(PIN_LED, 0U);

    gpio_set_output(PIN_RELAY_A);
    gpio_set_output(PIN_RELAY_B);
    gpio_set_output(PIN_LED);

    gpio_set_input(PIN_LDR);
    gpio_set_input(PIN_POT);
    gpio_set_input(PIN_TANK_SENSOR);
    gpio_set_input(PIN_BUTTON);

    uart_puts("[ESP32-C3 Bare-Metal Dispenser] Boot OK\r\n");

    dispenser_state_t state = STATE_WAIT_CUP;
    dispenser_state_t prev_state = STATE_DISPENSE;
    uint32_t drink = 0U; /* 0 = Drink A, 1 = Drink B */

    while (1) {
        uint16_t ldr_val     = adc_read(PIN_LDR);
        uint16_t pot_val     = adc_read(PIN_POT);
        uint32_t cup_present = (ldr_val < LDR_CUP_THRESHOLD) ? 1U : 0U;
        uint32_t btn_pressed = !gpio_read(PIN_BUTTON); /* Active-low pull-up */
        uint32_t tank_ok     = gpio_read(PIN_TANK_SENSOR);

        switch (state) {
            case STATE_WAIT_CUP:
                gpio_write(PIN_RELAY_A, 0U);
                gpio_write(PIN_RELAY_B, 0U);
                if (cup_present) {
                    state = STATE_SELECT_DRINK;
                }
                break;

            case STATE_SELECT_DRINK:
                if (pot_val < POT_MIDPOINT) {
                    drink = 0U;
                    gpio_write(PIN_LED, 0U);
                } else {
                    drink = 1U;
                    gpio_write(PIN_LED, 1U);
                }

                if (!cup_present) {
                    state = STATE_WAIT_CUP;
                } else if (btn_pressed && tank_ok) {
                    state = STATE_DISPENSE;
                } else if (btn_pressed && !tank_ok) {
                    uart_puts("[WARN] Tank level low - refill required\r\n");
                }
                break;

            case STATE_DISPENSE:
                if (!cup_present) {
                    gpio_write(PIN_RELAY_A, 0U);
                    gpio_write(PIN_RELAY_B, 0U);
                    state = STATE_WAIT_CUP;
                } else if (!btn_pressed || !tank_ok) {
                    gpio_write(PIN_RELAY_A, 0U);
                    gpio_write(PIN_RELAY_B, 0U);
                    state = STATE_SELECT_DRINK;
                } else {
                    gpio_write(PIN_RELAY_A, (drink == 0U) ? 1U : 0U);
                    gpio_write(PIN_RELAY_B, (drink == 1U) ? 1U : 0U);
                }
                break;
        }

        if (state != prev_state) {
            if (state == STATE_WAIT_CUP) {
                uart_puts("[STATE] WAIT_CUP\r\n");
            } else if (state == STATE_SELECT_DRINK) {
                uart_puts("[STATE] SELECT_DRINK\r\n");
            } else {
                uart_puts((drink == 0U) ? "[STATE] DISPENSE (Drink A)\r\n"
                                        : "[STATE] DISPENSE (Drink B)\r\n");
            }
            prev_state = state;
        }

        delay_cycles(10000U);
    }

    return 0;
}
