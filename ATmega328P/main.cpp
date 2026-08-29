#include <avr/io.h>
#include <util/delay.h>
#include "FloatMega328P/UART/UART.hpp"

int main(void) {
    UART uart;
    uart.init();
    uint32_t x = 0;
    _delay_ms(1000);
    uart.print("HELLO WORLD\r\n");

    while (1) {
        _delay_ms(1000);
        uart.print(x);
        x++;
        uart.print("\n");
    }
    return 0;
}