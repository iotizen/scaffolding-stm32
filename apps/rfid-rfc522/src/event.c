#include "event.h"

#include <stddef.h>

#include "delay.h"
#include "stm32f1xx.h"

#define EVENT_MAX_TASKS 8U

typedef struct {
  event_handler_t handlers[EVENT_MAX_HANDLERS];
  uint8_t count;
} event_slot_t;

typedef struct {
  event_id_t ev;
  uint32_t period_ms;
  uint32_t next_ms;
  uint8_t used;
} event_task_t;

static event_slot_t s_slots[EV_COUNT];
static event_task_t s_tasks[EVENT_MAX_TASKS];
static volatile uint32_t s_pending;

void event_init(void)
{
  for (uint32_t ev = 0U; ev < (uint32_t)EV_COUNT; ev++) {
    s_slots[ev].count = 0U;
    for (uint32_t i = 0U; i < EVENT_MAX_HANDLERS; i++) {
      s_slots[ev].handlers[i] = NULL;
    }
  }
  for (uint32_t i = 0U; i < EVENT_MAX_TASKS; i++) {
    s_tasks[i].used = 0U;
    s_tasks[i].ev = EV_COUNT;
    s_tasks[i].period_ms = 0U;
    s_tasks[i].next_ms = 0U;
  }
  s_pending = 0U;
}

void event_subscribe(event_id_t ev, event_handler_t handler)
{
  if ((uint32_t)ev >= (uint32_t)EV_COUNT || handler == NULL) {
    return;
  }
  event_slot_t *slot = &s_slots[ev];
  if (slot->count >= EVENT_MAX_HANDLERS) {
    return;
  }
  slot->handlers[slot->count++] = handler;
}

void event_post(event_id_t ev)
{
  if ((uint32_t)ev >= (uint32_t)EV_COUNT) {
    return;
  }
  /* Simpan PRIMASK supaya aman dipanggil dari ISR maupun main loop. */
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  s_pending |= (1UL << (uint32_t)ev);
  __set_PRIMASK(primask);
}

int event_any_pending(void)
{
  return s_pending != 0U;
}

void event_dispatch(void)
{
  /* Ambil snapshot lalu bersihkan bit yang diambil; bit baru yang masuk
   * selama handler berjalan tetap pending untuk iterasi berikutnya. */
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  uint32_t pending = s_pending;
  s_pending &= ~pending;
  __set_PRIMASK(primask);

  for (uint32_t ev = 0U; ev < (uint32_t)EV_COUNT && pending != 0U; ev++) {
    uint32_t bit = 1UL << ev;
    if ((pending & bit) == 0U) {
      continue;
    }
    pending &= ~bit;
    event_slot_t *slot = &s_slots[ev];
    for (uint8_t i = 0U; i < slot->count; i++) {
      slot->handlers[i]((event_id_t)ev);
    }
  }
}

void event_sched_every(event_id_t ev, uint32_t period_ms)
{
  if ((uint32_t)ev >= (uint32_t)EV_COUNT) {
    return;
  }
  if (period_ms == 0U) {
    period_ms = 1U;
  }
  for (uint32_t i = 0U; i < EVENT_MAX_TASKS; i++) {
    if (s_tasks[i].used != 0U) {
      continue;
    }
    s_tasks[i].ev = ev;
    s_tasks[i].period_ms = period_ms;
    s_tasks[i].next_ms = delay_millis() + period_ms;
    s_tasks[i].used = 1U;
    return;
  }
}

void event_sched_run(void)
{
  uint32_t now = delay_millis();
  for (uint32_t i = 0U; i < EVENT_MAX_TASKS; i++) {
    event_task_t *task = &s_tasks[i];
    if (task->used == 0U) {
      continue;
    }
    if ((int32_t)(now - task->next_ms) < 0) {
      continue;
    }
    event_post(task->ev);
    task->next_ms += task->period_ms;
    /* Bila tertinggal lebih dari satu periode (mis. handler blocking lama),
     * lompati periode yang terlewat daripada membanjiri antrean. */
    if ((int32_t)(now - task->next_ms) >= 0) {
      task->next_ms = now + task->period_ms;
    }
  }
}
