#pragma once
// ESP diagnostic adapters only; expose synchronized history, never writer state.
#include "pose_history_writer.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
namespace ase {
struct EspHistoryLock {
    portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
    void lock(){portENTER_CRITICAL(&mux);}
    void unlock(){portEXIT_CRITICAL(&mux);}
};
using EspHistoryWriter=PoseHistoryWriter<128,EspHistoryLock>;
}
ase::EspHistoryWriter::History& asePoseHistory();
