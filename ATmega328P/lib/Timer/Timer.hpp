#ifndef TIMER_HPP
#define TIMER_HPP

#include <stdint.h>

namespace Timer {
    void init();
    uint32_t millis();
    uint32_t micros();
}

#endif
