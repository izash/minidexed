#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"

#define DA_BASE    0u           /* GP0..GP7 -> DA0..DA7 */
#define DA_MASK    (0xFFu << DA_BASE)
#define PIN_BC1    10u
#define PIN_BDIR   11u
#define PIN_RST    15u
#define PIN_CLK    21u

#define AY_CLK_HZ  2000000u     /* target; actual ~1.984 MHz with 125 MHz sys */

static inline void bus_inactive(void) {
    gpio_put(PIN_BC1, 0);
    gpio_put(PIN_BDIR, 0);
}

static inline void bus_put_data(uint8_t v) {
    gpio_put_masked(DA_MASK, ((uint32_t)v) << DA_BASE);
}

static void ay_write(uint8_t reg, uint8_t val) {
    /* Phase 1: latch address (BC1=1, BDIR=1). */
    bus_put_data(reg);
    gpio_put(PIN_BC1, 1);
    gpio_put(PIN_BDIR, 1);
    sleep_us(2);
    bus_inactive();
    sleep_us(2);

    /* Phase 2: write data (BC1=0, BDIR=1). */
    bus_put_data(val);
    gpio_put(PIN_BC1, 0);
    gpio_put(PIN_BDIR, 1);
    sleep_us(2);
    bus_inactive();
    sleep_us(2);
}

static void ay_clock_start(void) {
    gpio_set_function(PIN_CLK, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(PIN_CLK);
    uint chan  = pwm_gpio_to_channel(PIN_CLK);
    uint32_t f_sys = clock_get_hz(clk_sys);
    uint32_t wrap  = (f_sys / AY_CLK_HZ) - 1u;
    pwm_set_wrap(slice, wrap);
    pwm_set_chan_level(slice, chan, (wrap + 1u) / 2u);
    pwm_set_enabled(slice, true);
}

int main(void) {
    for (uint i = 0; i < 8; ++i) {
        gpio_init(DA_BASE + i);
        gpio_set_dir(DA_BASE + i, GPIO_OUT);
    }
    gpio_init(PIN_BC1);  gpio_set_dir(PIN_BC1,  GPIO_OUT);
    gpio_init(PIN_BDIR); gpio_set_dir(PIN_BDIR, GPIO_OUT);
    gpio_init(PIN_RST);  gpio_set_dir(PIN_RST,  GPIO_OUT);
    bus_inactive();
    gpio_put(PIN_RST, 1);

    ay_clock_start();
    sleep_ms(1);

    gpio_put(PIN_RST, 0);
    sleep_us(10);
    gpio_put(PIN_RST, 1);
    sleep_ms(1);

    /* Tone period for channel A: f = clk / (16 * TP).
     * TP = 0x011C (284) -> ~437 Hz at ~1.984 MHz. */
    ay_write(0x00, 0x1C);   /* R0: tone A fine   */
    ay_write(0x01, 0x01);   /* R1: tone A coarse */

    /* R7 mixer: active-LOW enables.
     * bit 0 = /tone A (enabled), bits 1..5 = disabled (1),
     * bits 6,7 = 0 -> I/O ports remain inputs. -> 0x3E */
    ay_write(0x07, 0x3E);

    /* R8 channel A amplitude: 0x0F = max fixed volume. */
    ay_write(0x08, 0x0F);

    while (true) {
        tight_loop_contents();
    }
}
