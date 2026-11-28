#ifndef TIMER_HPP
#define TIMER_HPP

#include <stdint.h>

namespace Timer {
    void init();
    uint32_t millis();
    uint32_t micros();

    static inline uint32_t elapsed_micros(uint32_t start, uint32_t end) {
        return (uint32_t)(end - start);
    }
}

#endif
