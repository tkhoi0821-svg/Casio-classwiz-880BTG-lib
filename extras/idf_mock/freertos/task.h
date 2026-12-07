#pragma once
// Host mock of the FreeRTOS task API used by the library (std::thread underneath).
#include "FreeRTOS.h"
#include <thread>
#include <mutex>
#include <condition_variable>
void vTaskDelay(TickType_t t);
typedef void (*TaskFunction_t)(void*);
struct MockTask { std::mutex m; std::condition_variable cv; uint32_t notes = 0; };
typedef MockTask* TaskHandle_t;
inline thread_local MockTask* g_mockSelf = nullptr;
inline BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char*, uint32_t, void* arg, UBaseType_t, TaskHandle_t* out, BaseType_t) {
  MockTask* t = new MockTask; *out = t;                      // leaked on purpose: the thread may outlive its handle
  std::thread([fn, arg, t] { g_mockSelf = t; fn(arg); }).detach();
  return pdPASS;
}
inline void vTaskDelete(TaskHandle_t) {}                     // the mock thread simply returns
inline BaseType_t xTaskNotifyGive(TaskHandle_t t) { { std::lock_guard<std::mutex> l(t->m); t->notes++; } t->cv.notify_all(); return pdPASS; }
inline uint32_t ulTaskNotifyTake(BaseType_t clear, TickType_t) {
  MockTask* t = g_mockSelf; std::unique_lock<std::mutex> l(t->m);
  t->cv.wait(l, [&] { return t->notes > 0; });
  uint32_t n = t->notes; t->notes = clear ? 0 : n - 1; return n;
}
