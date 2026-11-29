/* Exhaustively round-trip the 32 combinations of the five assigned bits. */
#include "status.h"
#include <assert.h>
#include <stdio.h>

/* Include otherwise impossible actuator combinations to test each field alone. */
int main(void)
{
    for (unsigned state = 0; state < FSM_STATE_COUNT; state++) {
        for (unsigned leds = 0; leds < 4; leds++) {
            for (unsigned on = 0; on < 2; on++) {
                uint32_t word = status_pack((fsm_state_t)state, leds, on);
                status_fields_t fields = status_unpack(word);
                assert(fields.state == (fsm_state_t)state);
                assert(fields.furnace == (leds & 1u));
                assert(fields.compressor == ((leds >> 1) & 1u));
                assert(fields.system_on == on);
                assert((word & ~STATUS_USED_MASK) == 0);
                /* High input bits and high stored bits never affect fields. */
                assert(status_pack((fsm_state_t)state, leds | ~3u, on | ~1u) == word);
                assert(status_unpack(word | ~STATUS_USED_MASK).system_on == on);
            }
        }
    }
    /* Hand-derived example matches the heating trace: 1 + 4 + 16 = 21. */
    assert(status_pack(FSM_HEATING, FSM_LED_FURNACE, 1) == 0x15u);
    puts("PASS: all status fields round-trip and unused bits remain zero");
    return 0;
}
