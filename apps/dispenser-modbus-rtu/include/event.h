#ifndef DISPENSER_MODBUS_RTU_EVENT_H
#define DISPENSER_MODBUS_RTU_EVENT_H

#include <stdint.h>

typedef enum {
  EV_MODBUS_RX = 0,
  EV_PULSE_POLL,
  EV_PULSE_SAMPLE,
  EV_COUNT
} event_id_t;

#define EVENT_MAX_HANDLERS 4U

typedef void (*event_handler_t)(event_id_t ev);

void event_init(void);
void event_subscribe(event_id_t ev, event_handler_t handler);
void event_post(event_id_t ev);
void event_dispatch(void);
int event_any_pending(void);
void event_sched_every(event_id_t ev, uint32_t period_ms);
void event_sched_run(void);

#endif
