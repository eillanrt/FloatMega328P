#include "Timer.hpp"
#include <avr/interrupt.h>
#include <avr/io.h>

static volatile uint32_t ms_ticks = 0;

ISR(TIMER0_COMPA_vect) {
    ++ms_ticks;
}

void Timer::init() {
    TCCR0A = (1 << WGM01);
    TCCR0B = (1 << CS01) | (1 << CS00);
    TCNT0 = 0;
    OCR0A = 249;
    TIFR0 = (1 << OCF0A);
    TIMSK0 |= (1 << OCIE0A);
    sei();
}

uint32_t Timer::millis() {
    uint32_t current_ticks;
    uint8_t saved_sreg = SREG;

    cli();
    current_ticks = ms_ticks;
    SREG = saved_sreg;

    return current_ticks;
}

uint32_t Timer::micros() {
    uint32_t current_ms;
    uint8_t timer_ticks;
    uint8_t saved_sreg = SREG;

    cli();
    current_ms = ms_ticks;
    timer_ticks = TCNT0;
    if (TIFR0 & (1 << OCF0A)) {
        ++current_ms;
        timer_ticks = TCNT0;
    }
    SREG = saved_sreg;

    // Timer0 runs at 16 MHz / 64, so each counter tick is 4 microseconds.
    return (current_ms * 1000UL) + ((uint32_t)timer_ticks * 4UL);
}
