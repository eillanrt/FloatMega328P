#ifndef SPI_HPP
#define SPI_HPP

#include <stdint.h>

class SPI {
    public:
        static void init();
        static uint8_t send_8_bit(uint8_t data);
        static uint8_t receive_8_bit();
    
    private:
        // Handshaking control (per spec section 6) — private implementation
        static void set_request_valid();      // Assert i_hs_to_fpga (tell FPGA command is ready)
        static void clear_request_valid();    // Deassert i_hs_to_fpga
        static uint8_t is_result_ready();     // Check o_hs_to_mcu (FPGA result is ready)
        static void wait_for_result_ready();  // Poll until result is ready
        
        // Allow the host-side library to access private handshake methods
        friend class FloatMega328P_Host;
};

#endif