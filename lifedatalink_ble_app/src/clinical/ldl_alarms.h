/**
 * @file ldl_alarms.h
 * @brief Life Data Link - Sistema de Alarmas Clínicas (Fase 4)
 *
 * Sistema de gestión de alarmas clínicas basado en IEC 60601-1-8 (estándar
 * internacional para alarmas de equipos electromédicos).
 *
 * Niveles de alarma según IEC 60601-1-8:
 * - CRITICAL (Prioridad Alta): Requiere respuesta inmediata del operador
 *   Ej: Asistolia, SpO2 < 85%, HR < 30 o > 180 bpm
 * - WARNING (Prioridad Media): Requiere respuesta pronta
 *   Ej: HR < 50 o > 120, SpO2 < 90%, arritmia
 * - ADVISORY (Prioridad Baja): Información que puede requerir atención
 *   Ej: Lead-off intermitente, batería baja, señal pobre
 * - INFO: Eventos informativos sin acción requerida
 *
 * Características:
 * - Lógica de escalación configurable (delay antes de alarma)
 * - Anti-bouncing para evitar alarmas repetitivas
 * - Silenciamiento temporal (configurable, máx 120s según IEC)
 * - Historial de alarmas con timestamps
 * - Notificación por BLE al dispositivo receptor
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#ifndef LDL_ALARMS_H
#define LDL_ALARMS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Niveles y fuentes de alarma
 * ============================================================================ */

typedef enum {
    LDL_ALARM_INFO      = 0,  /**< Información (sin urgencia) */
    LDL_ALARM_ADVISORY  = 1,  /**< Aviso de baja prioridad */
    LDL_ALARM_WARNING   = 2,  /**< Advertencia de prioridad media */
    LDL_ALARM_CRITICAL  = 3,  /**< Alarma crítica de alta prioridad */
} ldl_alarm_level_t;

typedef enum {
    LDL_ALARM_SRC_HR        = 0,   /**< Frecuencia cardíaca */
    LDL_ALARM_SRC_SPO2      = 1,   /**< Saturación de oxígeno */
    LDL_ALARM_SRC_BP_SYS    = 2,   /**< Presión sistólica */
    LDL_ALARM_SRC_BP_DIA    = 3,   /**< Presión diastólica */
    LDL_ALARM_SRC_RESP      = 4,   /**< Frecuencia respiratoria */
    LDL_ALARM_SRC_LEAD_OFF  = 5,   /**< Electrodo desconectado */
    LDL_ALARM_SRC_SIGNAL    = 6,   /**< Calidad de señal */
    LDL_ALARM_SRC_BATTERY   = 7,   /**< Batería */
    LDL_ALARM_SRC_TECHNICAL = 8,   /**< Error técnico */
    LDL_ALARM_SRC_ARRHYTHMIA = 9,  /**< Arritmia detectada */
} ldl_alarm_source_t;

/** @brief Códigos específicos de alarma */
typedef enum {
    /* HR alarms */
    LDL_CODE_HR_HIGH         = 0x0101,
    LDL_CODE_HR_LOW          = 0x0102,
    LDL_CODE_HR_CRITICAL_HIGH = 0x0103,
    LDL_CODE_HR_CRITICAL_LOW  = 0x0104,
    LDL_CODE_ASYSTOLE        = 0x0105,
    
    /* SpO2 alarms */
    LDL_CODE_SPO2_LOW        = 0x0201,
    LDL_CODE_SPO2_CRITICAL   = 0x0202,
    
    /* BP alarms */
    LDL_CODE_BP_SYS_HIGH     = 0x0301,
    LDL_CODE_BP_SYS_LOW      = 0x0302,
    LDL_CODE_BP_DIA_HIGH     = 0x0303,
    
    /* Technical alarms */
    LDL_CODE_LEAD_OFF        = 0x0501,
    LDL_CODE_SIGNAL_POOR     = 0x0601,
    LDL_CODE_BATTERY_LOW     = 0x0701,
    LDL_CODE_BATTERY_CRITICAL = 0x0702,
    LDL_CODE_SENSOR_FAULT    = 0x0801,
} ldl_alarm_code_t;

/* ============================================================================
 * Umbrales configurables
 * ============================================================================ */

/**
 * @brief Umbrales de alarma para un parámetro vital
 */
typedef struct {
    float critical_high;     /**< Umbral crítico alto (alarma crítica) */
    float warning_high;      /**< Umbral de advertencia alto */
    float warning_low;       /**< Umbral de advertencia bajo */
    float critical_low;      /**< Umbral crítico bajo */
    uint16_t delay_ms;       /**< Delay antes de activar alarma (anti-bouncing) */
    bool enabled;            /**< Alarma habilitada para este parámetro */
} ldl_alarm_thresholds_t;

/**
 * @brief Perfil completo de umbrales de alarma
 *
 * Valores por defecto para adulto:
 * - HR: Critical <30/>180, Warning <50/>120
 * - SpO2: Critical <85%, Warning <90%
 * - BP Sys: Critical <70/>200, Warning <90/>160
 */
typedef struct {
    ldl_alarm_thresholds_t hr;       /**< Umbrales de frecuencia cardíaca */
    ldl_alarm_thresholds_t spo2;     /**< Umbrales de SpO2 */
    ldl_alarm_thresholds_t bp_sys;   /**< Umbrales de sistólica */
    ldl_alarm_thresholds_t bp_dia;   /**< Umbrales de diastólica */
    ldl_alarm_thresholds_t resp;     /**< Umbrales de frecuencia respiratoria */
    uint16_t silence_duration_s;     /**< Duración del silenciamiento (max 120s) */
} ldl_alarm_profile_t;

/* ============================================================================
 * Evento de alarma
 * ============================================================================ */

/**
 * @brief Evento de alarma para historial y notificación
 */
typedef struct {
    ldl_alarm_level_t  level;
    ldl_alarm_source_t source;
    ldl_alarm_code_t   code;
    float              current_value;
    float              threshold_value;
    uint32_t           timestamp_ms;
    bool               active;         /**< true si alarma aún activa */
    bool               silenced;       /**< true si fue silenciada */
    uint8_t            occurrence_count; /**< Veces que ocurrió consecutivamente */
} ldl_alarm_event_t;

/** @brief Máximo de alarmas en historial */
#define LDL_ALARM_HISTORY_SIZE   16

/**
 * @brief Callback para notificación de alarma
 */
typedef void (*ldl_alarm_callback_t)(const ldl_alarm_event_t *alarm);

/* ============================================================================
 * API Pública
 * ============================================================================ */

/**
 * @brief Inicializa el sistema de alarmas con perfil de adulto por defecto
 */
void ldl_alarms_init(void);

/**
 * @brief Configura umbrales personalizados
 */
void ldl_alarms_set_profile(const ldl_alarm_profile_t *profile);

/**
 * @brief Obtiene perfil de alarma para adulto (defaults clínicos estándar)
 */
ldl_alarm_profile_t ldl_alarms_adult_default(void);

/**
 * @brief Evalúa signos vitales contra umbrales y genera alarmas
 *
 * Debe llamarse periódicamente con los vitales actualizados.
 *
 * @param[in] hr_bpm          Frecuencia cardíaca (bpm)
 * @param[in] spo2_pct        SpO2 (%)
 * @param[in] systolic_mmhg   Presión sistólica (mmHg), -1 si no disponible
 * @param[in] diastolic_mmhg  Presión diastólica (mmHg), -1 si no disponible
 * @param[in] resp_rate       Frecuencia respiratoria (rpm), -1 si no disponible
 * @param[in] timestamp_ms    Timestamp actual
 */
void ldl_alarms_evaluate(float hr_bpm, float spo2_pct,
                         float systolic_mmhg, float diastolic_mmhg,
                         float resp_rate, uint32_t timestamp_ms);

/**
 * @brief Silencia la alarma activa de mayor prioridad
 *
 * El silenciamiento es temporal (por defecto 120 segundos según IEC 60601-1-8).
 */
void ldl_alarms_silence(void);

/**
 * @brief Obtiene la alarma activa de mayor prioridad
 *
 * @param[out] alarm  Evento de alarma actual
 * @return true si hay alarma activa
 */
bool ldl_alarms_get_active(ldl_alarm_event_t *alarm);

/**
 * @brief Obtiene el historial de alarmas
 *
 * @param[out] history     Array de eventos (debe tener LDL_ALARM_HISTORY_SIZE)
 * @param[out] count       Número de entradas en el historial
 */
void ldl_alarms_get_history(ldl_alarm_event_t *history, uint8_t *count);

/**
 * @brief Registra callback para notificación de alarmas
 */
void ldl_alarms_set_callback(ldl_alarm_callback_t callback);

/**
 * @brief Reporta evento técnico (lead-off, batería, etc.)
 */
void ldl_alarms_report_technical(ldl_alarm_code_t code, uint32_t timestamp_ms);

#ifdef __cplusplus
}
#endif

#endif /* LDL_ALARMS_H */
