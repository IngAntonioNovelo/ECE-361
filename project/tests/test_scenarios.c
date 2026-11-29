/* Replay the every-state oracle through the FSM and statistics modules.
   CLI byte comparisons separately verify main's parser and complete output. */
#include "aux.h"
#include "status.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

/* Record totals and visits from the actual statistics chains. */
struct summary {
    size_t ticks;
    unsigned seen;
};

/* Compare against hand-counted intervals, including OFF/LOCKOUT collisions. */
static void check_statistics(const aux_entry_t *entry, void *data)
{
    static const size_t ticks[] = {5, 3, 2, 236};
    static const float minima[] = {21.0f, 19.0f, 23.5f, 21.5f};
    static const float maxima[] = {21.5f, 19.5f, 24.0f, 24.0f};
    struct summary *summary = data;
    unsigned index = (unsigned)entry->state;
    assert(index < FSM_STATE_COUNT);
    assert(entry->ticks == ticks[index]);
    assert(entry->min_temp_c == minima[index]);
    assert(entry->max_temp_c == maxima[index]);
    assert((summary->seen & (1u << index)) == 0);
    summary->seen |= 1u << index;
    summary->ticks += entry->ticks;
}

/* Convert a trace state name without relying on enum bit packing. */
static fsm_state_t named_state(const char *name)
{
    static const char *const names[] = {"OFF", "HEATING", "COOLING", "LOCKOUT"};
    for (unsigned i = 0; i < FSM_STATE_COUNT; i++) {
        if (strcmp(name, names[i]) == 0) {
            return (fsm_state_t)i;
        }
    }
    assert(!"unknown state in expected trace");
    return FSM_OFF;
}

/* Apply one input from the independent trace and verify its state/output word. */
static fsm_state_t check_tick(const char *line, size_t tick,
                             fsm_controller_t *controller, aux_t *table)
{
    char name[16];
    float temp, humidity;
    uint32_t leds, word;
    assert(sscanf(line, "%*s %*s state=%15s temp=%f rh=%f leds=0x%" SCNx32
                  " status=0x%" SCNx32, name, &temp, &humidity, &leds, &word) == 5);
    status_fields_t fields = status_unpack(word);
    /* Relative seconds preserve the same deadline differences as Unix time. */
    fsm_event_t event = fsm_determine_event(controller->state, temp,
        (int)fields.system_on, (time_t)tick, controller->lockout_until);
    fsm_transition_t transition = fsm_get_transition(controller->state, event);
    assert(fsm_apply_transition(controller, transition, (time_t)tick) == 0);
    assert(controller->state == named_state(name));
    assert(controller->leds == leds && leds != 3u);
    assert(status_pack(controller->state, leds, fields.system_on) == word);
    assert(aux_update(table, controller->state, temp) == 0);
    return controller->state;
}

/* Count distinct entries into each state, not just consecutive ticks in it. */
int main(void)
{
    FILE *input = fopen("scenarios/every_state.expected.txt", "r");
    aux_t *table = aux_create();
    fsm_controller_t controller;
    assert(input != NULL && table != NULL);
    assert(fsm_controller_init(&controller) == 0);
    size_t episodes[FSM_STATE_COUNT] = {0};
    fsm_state_t previous = FSM_STATE_COUNT;
    char line[256];
    size_t tick = 0;
    while (fgets(line, sizeof line, input) != NULL) {
        fsm_state_t state = check_tick(line, tick, &controller, table);
        if (state != previous) {
            episodes[state]++;
        }
        previous = state;
        tick++;
    }
    assert(!ferror(input) && tick == 246);
    assert(fclose(input) == 0);
    for (unsigned state = 0; state < FSM_STATE_COUNT; state++) {
        assert(episodes[state] >= 2);
    }
    struct summary summary = {0, 0};
    aux_visit(table, check_statistics, &summary);
    assert(summary.seen == 15u && summary.ticks == tick);
    aux_destroy(table);
    puts("PASS: every state reentered; statistics total 246 ticks across all chains");
    return 0;
}
