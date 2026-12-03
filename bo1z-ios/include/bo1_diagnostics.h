#pragma once

#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Advanced Diagnostic Logger & Hardware Telemetry
// Monitoramento em tempo real de FPS, Memória RAM (Jetsam), Térmica e Erros
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LOG_LEVEL_DEBUG = 0,
    LOG_LEVEL_INFO = 1,
    LOG_LEVEL_WARNING = 2,
    LOG_LEVEL_ERROR = 3,
    LOG_LEVEL_FATAL = 4
} LogLevel;

typedef struct {
    uint32_t total_frames;
    float current_fps;
    float min_fps;
    float max_fps;
    float average_fps;
    size_t resident_memory_bytes;
    size_t virtual_memory_bytes;
    size_t hunk_allocated_bytes;
    int thermal_state; // -1 = Indisponivel, 0 = Nominal, 1 = Fair, 2 = Serious, 3 = Critical
    float cpu_usage_percent;
    uint32_t active_errors;
    int ram_available;
    int cpu_available;
    int thermal_available;
} HardwareTelemetry;

// Funções de Diagnóstico e Logging
void Log_Init(const char* log_filepath);
void Log_Write(LogLevel level, const char* tag, const char* fmt, ...);
void Log_Shutdown(void);

// Telemetria real de Hardware (sem metricas inventadas)
void Telemetry_Update(float delta_time);
void Telemetry_SetThermalState(int thermal_state);
HardwareTelemetry Telemetry_GetStats(void);
void Telemetry_DumpReport(void);

#ifdef __cplusplus
}
#endif
