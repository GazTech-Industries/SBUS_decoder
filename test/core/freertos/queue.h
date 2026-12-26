/* Stand-in for a one-deep FreeRTOS queue, for the host tests */

#ifndef GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_QUEUE_H_
#define GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_QUEUE_H_

#include <stddef.h>
#include <string.h>
#include <vector>

struct FakeQueue {
  std::vector<unsigned char> item;
  bool full;
};
typedef FakeQueue *QueueHandle_t;
#define pdTRUE 1
#define pdFALSE 0

inline QueueHandle_t xQueueCreate(int, size_t size) {
  FakeQueue *q = new FakeQueue();
  q->item.resize(size);
  return q;
}
inline void xQueueReset(QueueHandle_t q) {q->full = false;}
inline int xQueueOverwrite(QueueHandle_t q, const void *item) {
  memcpy(q->item.data(), item, q->item.size());
  q->full = true;
  return pdTRUE;
}
inline int xQueueReceive(QueueHandle_t q, void *item, int) {
  if (!q->full) return pdFALSE;
  memcpy(item, q->item.data(), q->item.size());
  q->full = false;
  return pdTRUE;
}

#endif  // GAZ_TECH_INDUSTRIES_SBUS_TEST_CORE_QUEUE_H_
