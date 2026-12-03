#include "bo1_diagnostics.h"
#include "bo1_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <sys/sysctl.h>
#else
#include <unistd.h>
#endif

static FILE* s_logFile = nullptr;
static HardwareTelemetry s_telemetry;
static int s_logInitialized = 0;
static int s_thermalOverride = -1; // -1 = Indisponivel ate informado pelo SO (NSProcessInfo no iOS)

#if !defined(__APPLE__)
static int s_hasPrevCpuSample = 0;
static struct timespec s_prevWallTs = { 0, 0 };
static struct timespec s_prevCpuTs = { 0, 0 };
#endif

static const char* ThermalStateLabel(int state) {
    switch (state) {
        case 0:  return "NOMINAL";
        case 1:  return "MODERADO (Fair)";
        case 2:  return "ELEVADO (Serious)";
        case 3:  return "CRITICO";
        default: return "INDISPONIVEL";
    }
}

void Log_Init(const char* log_filepath) {
    if (s_logInitialized) return;

    if (log_filepath && log_filepath[0]) {
        s_logFile = fopen(log_filepath, "w");
    }
    if (!s_logFile) {
        s_logFile = stdout;
    }

    memset(&s_telemetry, 0, sizeof(s_telemetry));
    s_telemetry.min_fps = 999.0f;
    s_telemetry.thermal_state = s_thermalOverride;
    s_telemetry.thermal_available = (s_thermalOverride >= 0) ? 1 : 0;
    s_telemetry.cpu_usage_percent = -1.0f;
#if !defined(__APPLE__)
    s_hasPrevCpuSample = 0;
#endif
    s_logInitialized = 1;

    Log_Write(LOG_LEVEL_INFO, "DIAG", "=== BO1 ZOMBIES iOS: SISTEMA DE DIAGNOSTICO INICIALIZADO ===");
}

void Log_Write(LogLevel level, const char* tag, const char* fmt, ...) {
    if (!s_logInitialized) return;

    const char* level_strs[] = { "DEBUG", "INFO", "WARN", "ERROR", "FATAL" };
    const char* lvl_str = (level >= 0 && level <= 4) ? level_strs[level] : "INFO";

    time_t now = time(nullptr);
    struct tm* t = localtime(&now);
    char time_buf[32];
    if (t) strftime(time_buf, sizeof(time_buf), "%H:%M:%S", t);
    else snprintf(time_buf, sizeof(time_buf), "00:00:00");

    fprintf(s_logFile, "[%s] [%s] [%s] ", time_buf, lvl_str, tag ? tag : "BO1");

    va_list args;
    va_start(args, fmt);
    vfprintf(s_logFile, fmt, args);
    va_end(args);

    fprintf(s_logFile, "\n");
    fflush(s_logFile);

    if (level == LOG_LEVEL_ERROR || level == LOG_LEVEL_FATAL) {
        s_telemetry.active_errors++;
    }
}

void Log_Shutdown(void) {
    if (!s_logInitialized) return;
    Log_Write(LOG_LEVEL_INFO, "DIAG", "Encerrando sistema de diagnostico.");
    if (s_logFile && s_logFile != stdout) {
        fclose(s_logFile);
    }
    s_logFile = nullptr;
    s_logInitialized = 0;
}

void Telemetry_SetThermalState(int thermal_state) {
    if (thermal_state >= 0 && thermal_state <= 3) {
        s_thermalOverride = thermal_state;
        s_telemetry.thermal_state = thermal_state;
        s_telemetry.thermal_available = 1;
    } else {
        s_thermalOverride = -1;
        s_telemetry.thermal_state = -1;
        s_telemetry.thermal_available = 0;
    }
}

void Telemetry_Update(float delta_time) {
    if (!s_logInitialized) return;

    s_telemetry.total_frames++;
    if (delta_time > 0.0001f) {
        s_telemetry.current_fps = 1.0f / delta_time;
        if (s_telemetry.current_fps < s_telemetry.min_fps) s_telemetry.min_fps = s_telemetry.current_fps;
        if (s_telemetry.current_fps > s_telemetry.max_fps) s_telemetry.max_fps = s_telemetry.current_fps;

        // Média ponderada de FPS
        if (s_telemetry.average_fps == 0.0f) {
            s_telemetry.average_fps = s_telemetry.current_fps;
        } else {
            s_telemetry.average_fps = s_telemetry.average_fps * 0.95f + s_telemetry.current_fps * 0.05f;
        }
    }

#if defined(__APPLE__)
    struct mach_task_basic_info info;
    mach_msg_type_number_t size = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &size) == KERN_SUCCESS) {
        s_telemetry.resident_memory_bytes = info.resident_size;
        s_telemetry.virtual_memory_bytes = info.virtual_size;
        s_telemetry.ram_available = 1;
    } else {
        s_telemetry.ram_available = 0;
    }

    thread_array_t thread_list = nullptr;
    mach_msg_type_number_t thread_count = 0;
    if (task_threads(mach_task_self(), &thread_list, &thread_count) == KERN_SUCCESS) {
        float total_cpu = 0.0f;
        for (mach_msg_type_number_t i = 0; i < thread_count; i++) {
            thread_basic_info_data_t tinfo;
            mach_msg_type_number_t tcount = THREAD_BASIC_INFO_COUNT;
            if (thread_info(thread_list[i], THREAD_BASIC_INFO, (thread_info_t)&tinfo, &tcount) == KERN_SUCCESS) {
                if (!(tinfo.flags & TH_FLAGS_IDLE)) {
                    total_cpu += ((float)tinfo.cpu_usage / (float)TH_USAGE_SCALE) * 100.0f;
                }
            }
        }
        vm_deallocate(mach_task_self(), (vm_address_t)thread_list, (vm_size_t)(thread_count * sizeof(thread_t)));
        s_telemetry.cpu_usage_percent = total_cpu;
        s_telemetry.cpu_available = 1;
    } else {
        s_telemetry.cpu_available = 0;
        s_telemetry.cpu_usage_percent = -1.0f;
    }
#else
    s_telemetry.ram_available = 0;
    s_telemetry.resident_memory_bytes = 0;
    s_telemetry.virtual_memory_bytes = 0;
    FILE* statm = fopen("/proc/self/statm", "r");
    if (statm) {
        unsigned long vm_pages = 0;
        unsigned long rss_pages = 0;
        if (fscanf(statm, "%lu %lu", &vm_pages, &rss_pages) == 2) {
            long page_sz = sysconf(_SC_PAGESIZE);
            if (page_sz > 0) {
                s_telemetry.virtual_memory_bytes = (size_t)vm_pages * (size_t)page_sz;
                s_telemetry.resident_memory_bytes = (size_t)rss_pages * (size_t)page_sz;
                s_telemetry.ram_available = 1;
            }
        }
        fclose(statm);
    }

    struct timespec wall_now, cpu_now;
    if (clock_gettime(CLOCK_MONOTONIC, &wall_now) == 0 &&
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu_now) == 0) {
        if (s_hasPrevCpuSample) {
            double wall_dt = (double)(wall_now.tv_sec - s_prevWallTs.tv_sec) +
                             (double)(wall_now.tv_nsec - s_prevWallTs.tv_nsec) * 1e-9;
            double cpu_dt = (double)(cpu_now.tv_sec - s_prevCpuTs.tv_sec) +
                            (double)(cpu_now.tv_nsec - s_prevCpuTs.tv_nsec) * 1e-9;
            if (wall_dt > 1e-5) {
                s_telemetry.cpu_usage_percent = (float)((cpu_dt / wall_dt) * 100.0);
                s_telemetry.cpu_available = 1;
            }
        }
        s_prevWallTs = wall_now;
        s_prevCpuTs = cpu_now;
        if (!s_hasPrevCpuSample) {
            s_hasPrevCpuSample = 1;
            s_telemetry.cpu_available = 0;
            s_telemetry.cpu_usage_percent = -1.0f;
        }
    } else {
        s_telemetry.cpu_available = 0;
        s_telemetry.cpu_usage_percent = -1.0f;
    }
#endif

    hunkUsed_t hunk;
    size_t total_hunk;
    Hunk_GetStats(&hunk, &total_hunk);
    s_telemetry.hunk_allocated_bytes = (size_t)hunk.permanent;
    s_telemetry.thermal_state = s_thermalOverride;
    s_telemetry.thermal_available = (s_thermalOverride >= 0) ? 1 : 0;
}

HardwareTelemetry Telemetry_GetStats(void) {
    return s_telemetry;
}

void Telemetry_DumpReport(void) {
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "================================================================");
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  RELATORIO DE TELEMETRIA E DESEMPENHO REAL");
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "================================================================");
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Quadros Totais Renderizados : %u", s_telemetry.total_frames);
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * FPS Atual / Medio / Min / Max: %.1f / %.1f / %.1f / %.1f",
              s_telemetry.current_fps, s_telemetry.average_fps,
              s_telemetry.min_fps > 900.0f ? 0.0f : s_telemetry.min_fps, s_telemetry.max_fps);
    if (s_telemetry.ram_available) {
        Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Memoria Residente (RAM)     : %zu KB (%zu MB)",
                  s_telemetry.resident_memory_bytes / 1024, s_telemetry.resident_memory_bytes / (1024 * 1024));
        Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Memoria Virtual             : %zu MB",
                  s_telemetry.virtual_memory_bytes / (1024 * 1024));
    } else {
        Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Memoria Residente (RAM)     : Indisponivel neste ambiente");
    }
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Arena Hunk Alocada          : %zu KB", s_telemetry.hunk_allocated_bytes / 1024);
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Estado Termico do SO        : %s (%d)",
              ThermalStateLabel(s_telemetry.thermal_state), s_telemetry.thermal_state);
    if (s_telemetry.cpu_available) {
        Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Uso Medido de CPU (Processo): %.1f%%", s_telemetry.cpu_usage_percent);
    } else {
        Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Uso Medido de CPU           : Indisponivel (sem janela de amostragem)");
    }
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "  * Erros Ativos Registrados    : %u", s_telemetry.active_errors);
    Log_Write(LOG_LEVEL_INFO, "TELEMETRY", "================================================================");
}
