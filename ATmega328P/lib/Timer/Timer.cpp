#include "Timer.hpp"
#include <avr/interrupt.h>
#include <avr/io.h>

static volatile uint32_t ms_ticks = 0;

ISR(TIMER0_COMPA_vect) {
    ++ms_ticks;
}

void Timer::init() {
    TCCR0A = (1 << WGM01);              // CTC mode (Clear Timer on Compare Match)
    TCCR0B = (1 << CS01) | (1 << CS00); // Prescaler 64 (16 MHz / 64 = 250 kHz -> 4 us per tick)
    TCNT0 = 0;
    OCR0A = 249;                        // 250 ticks = 1,000 us = 1 ms
    TIFR0 = (1 << OCF0A);               // Clear any pending interrupt flags
    TIMSK0 |= (1 << OCIE0A);            // Enable Timer0 Compare Match A interrupt
    sei();                              // Enable global interrupts
}

uint32_t Timer::millis() {
    uint32_t current_ms;
    uint8_t saved_sreg = SREG;

    cli();
    current_ms = ms_ticks;
    SREG = saved_sreg;

    return current_ms;
}

uint32_t Timer::micros() {
    uint32_t m;
    uint8_t t;
    uint8_t saved_sreg = SREG;

    cli();
    m = ms_ticks;
    t = TCNT0;

    // If Compare Match A flag is set AND TCNT0 has rolled over to 0..248,
    // the timer hardware hit 1 ms and reset TCNT0, but the ISR has not 
    // executed yet. Account for the pending millisecond locally.
    if ((TIFR0 & (1 << OCF0A)) && (t < 249)) {
        m++;
    }

    SREG = saved_sreg;

    return (m * 1000UL) + ((uint32_t)t * 4UL);
}