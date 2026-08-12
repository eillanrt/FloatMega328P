#include "test.h"
#include <avr/io.h>
#include <util/delay.h>

// On the Uno: 
// Pin 7 is Port D, Bit 7 (PD7)
// Pin 8 is Port B, Bit 0 (PB0)
constexpr uint8_t GREEN_LED = PD7; 
constexpr uint8_t RED_LED   = PB0;

void test(void) {
    // --- Setup ---
    // Set GREEN_LED (PD7) as output in Data Direction Register D
    DDRD |= (1 << GREEN_LED);
    
    // Set RED_LED (PB0) as output in Data Direction Register B
    DDRB |= (1 << RED_LED);

    while (1) {
        // --- Loop ---
        
        // Red HIGH (Set PB0), Green LOW (Clear PD7)
        PORTB |= (1 << RED_LED);
        PORTD &= ~(1 << GREEN_LED);
        _delay_ms(1000);

        // Red LOW (Clear PB0), Green HIGH (Set PD7)
        PORTB &= ~(1 << RED_LED);
        PORTD |= (1 << GREEN_LED);
        _delay_ms(1000);
    }
}