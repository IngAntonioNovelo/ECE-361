/* Thermostat status-word layout shared by replay and decoding tests. */
#ifndef PROJECT_STATUS_H
#define PROJECT_STATUS_H

#include "fsm.h"
#include <stdint.h>

/* Bits 0-1 state, 2 furnace, 3 compressor, 4 enable; all higher bits unused. */
#define STATUS_USED_MASK UINT32_C(0x1F)
typedef struct {
    fsm_state_t state;
    unsigned furnace;
    unsigned compressor;
    unsigned system_on;
} status_fields_t;

/* Pack a valid FSM state and the low actuator/switch bits using HW1 helpers.
   Higher input bits are ignored; all unused output bits are zero. */
uint32_t status_pack(fsm_state_t state, uint32_t leds, uint32_t switches);
/* Extract every defined field using HW1 get_field; unused bits are ignored. */
status_fields_t status_unpack(uint32_t word);

#endif
