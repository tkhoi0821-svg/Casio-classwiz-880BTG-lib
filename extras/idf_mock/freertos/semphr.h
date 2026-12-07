#pragma once
// Host mock of binary semaphores (mutex + condition variable).
#include "FreeRTOS.h"
#include <mutex>
#include <condition_variable>
struct MockSem { std::mutex m; std::condition_variable cv; bool v = false; };
typedef MockSem* SemaphoreHandle_t;
inline SemaphoreHandle_t xSemaphoreCreateBinary() { return new MockSem; }
inline void vSemaphoreDelete(SemaphoreHandle_t s) { delete s; }
inline BaseType_t xSemaphoreGive(SemaphoreHandle_t s) { { std::lock_guard<std::mutex> l(s->m); s->v = true; } s->cv.notify_all(); return pdTRUE; }
inline BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t) { std::unique_lock<std::mutex> l(s->m); s->cv.wait(l, [&] { return s->v; }); s->v = false; return pdTRUE; }
