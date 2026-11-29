/* Keep bit manipulation in one place so storage and trace use the same layout. */
#include "status.h"
#include "../hw01/bits.h"

/* Begin with zero to guarantee bits 5-31 remain clear. */
uint32_t status_pack(fsm_state_t state, uint32_t leds, uint32_t switches)
{
    uint32_t word = set_field(0, 0, 2, (uint32_t)state);
    word = set_field(word, 2, 1, get_field(leds, 0, 1));
    word = set_field(word, 3, 1, get_field(leds, 1, 1));
    return set_field(word, 4, 1, get_field(switches, 0, 1));
}

/* Return decoded values rather than exposing bit arithmetic to callers. */
status_fields_t status_unpack(uint32_t word)
{
    status_fields_t fields = {
        (fsm_state_t)get_field(word, 0, 2),
        get_field(word, 2, 1),
        get_field(word, 3, 1),
        get_field(word, 4, 1)
    };
    return fields;
}
