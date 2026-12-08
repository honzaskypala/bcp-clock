// FreeRTOS recursive mutex for the TC002 daemon, on std::recursive_mutex
// (c) 2025 Honza Skýpala
// WTFPL license applies

#pragma once

#include <mutex>

typedef std::recursive_mutex* SemaphoreHandle_t;
typedef unsigned long TickType_t;
#define portMAX_DELAY ((TickType_t) -1)
#define pdTRUE 1

inline SemaphoreHandle_t xSemaphoreCreateRecursiveMutex() { return new std::recursive_mutex(); }
inline int xSemaphoreTakeRecursive(SemaphoreHandle_t mutex, TickType_t) { mutex->lock(); return pdTRUE; }  // no timeout
inline int xSemaphoreGiveRecursive(SemaphoreHandle_t mutex) { mutex->unlock(); return pdTRUE; }
