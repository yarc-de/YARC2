/**
 * @file    event_queue.cpp
 * @brief   Ereignis-Queue des Ablauf-Tasks, siehe event_queue.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "event_queue.hpp"

#include "esp_log.h"
#include "esp_timer.h"

namespace yarc {

namespace {
constexpr const char *TAG = "events";
}

uint32_t nowMs()
{
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

EventQueue::EventQueue(unsigned depth) : queue_(xQueueCreate(depth, sizeof(Event)))
{
    configASSERT(queue_); // ohne Queue ist die Firmware nicht lauffähig
}

EventQueue::~EventQueue()
{
    vQueueDelete(queue_);
}

bool EventQueue::post(EventType type)
{
    const Event ev{type, nowMs()};
    if (xQueueSend(queue_, &ev, 0) == pdTRUE) return true;
    // Ticks dürfen verloren gehen (der nächste kommt in 100 ms), alles andere nicht.
    if (type != EventType::Tick) ESP_LOGW(TAG, "Queue voll, Event %d verworfen", static_cast<int>(type));
    return false;
}

bool EventQueue::wait(Event &out, uint32_t timeoutMs)
{
    const TickType_t ticks = timeoutMs == UINT32_MAX ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return xQueueReceive(queue_, &out, ticks) == pdTRUE;
}

} // namespace yarc
