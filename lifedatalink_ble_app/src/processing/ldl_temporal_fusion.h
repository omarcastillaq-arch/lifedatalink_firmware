/**
 * @file ldl_temporal_fusion.h
 * @brief Life Data Link - Fusión temporal ECG-PPG
 *
 * Módulo de fusión temporal que sincroniza los flujos de datos ECG (500 SPS)
 * y PPG (250 SPS) usando timestamps de hardware para correlación precisa.
 *
 * El módulo:
 * 1. Recibe muestras ECG y PPG con sus timestamps de TIMER2
 * 2. Detecta R-peaks en ECG y pies de pulso en PPG
 * 3. Empareja cada R-peak con el pie de pulso PPG subsiguiente
 * 4. Calcula PTT/PAT para cada latido
 * 5. Alimenta el estimador de cNIBP
 * 6. Genera métricas de signos vitales cada segundo
 *
 * Pipeline de procesamiento por latido:
 *   ECG sample → [R-peak detect] → R-peak timestamp
 *                                         ↓
 *   PPG sample → [PPG foot detect] → foot timestamp → PTT = foot_ts - rpeak_ts
 *                                                           ↓
 *                                                    [cNIBP estimate]
 *                                                           ↓
 *                                                    [BLE vitals packet]
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#ifndef LDL_TEMPORAL_FUSION_H
#define LDL_TEMPORAL_FUSION_H

#include <stdint.h>
#include <stdbool.h>
#include "ldl_peak_detect.h"
#include "ldl_cnibp.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Configuración
 * ============================================================================ */

/** @brief Máximo de R-peaks pendientes de emparejamiento */
#define LDL_FUSION_MAX_PENDING_RPEAKS   4

/** @brief Timeout para emparejamiento R-peak ↔ PPG foot (ms) */
#define LDL_FUSION_MATCH_TIMEOUT_MS     800

/** @brief Intervalo de actualización de signos vitales (ms) */
#define LDL_VITALS_UPDATE_INTERVAL_MS   1000

/* ============================================================================
 * Estructuras
 * ============================================================================ */

/**
 * @brief Registro de un R-peak pendiente de emparejamiento
 */
typedef struct {
    uint32_t timestamp_us;      /**< Timestamp hardware del R-peak */
    int32_t  amplitude;         /**< Amplitud del R-peak */
    uint16_t rr_interval_ms;    /**< Intervalo RR */
    uint8_t  confidence;        /**< Confianza de detección */
    bool     matched;           /**< Ya emparejado con PPG foot */
} ldl_pending_rpeak_t;

/**
 * @brief Par ECG-PPG emparejado (un latido completo)
 */
typedef struct {
    /* ECG */
    uint32_t rpeak_timestamp_us;
    int32_t  rpeak_amplitude;
    uint16_t rr_interval_ms;
    
    /* PPG */
    uint32_t ppg_foot_timestamp_us;
    uint32_t ppg_peak_timestamp_us;
    uint32_t ppg_foot_value;
    uint32_t ppg_peak_value;
    
    /* Derivados */
    uint32_t ptt_us;            /**< Pulse Transit Time (R-peak → PPG foot) */
    uint32_t pat_us;            /**< Pulse Arrival Time (R-peak → PPG peak) */
    uint16_t heart_rate_bpm;    /**< HR del intervalo RR */
    uint8_t  match_confidence;  /**< Confianza del emparejamiento */
    bool     valid;             /**< true si el par es válido */
} ldl_beat_pair_t;

/**
 * @brief Signos vitales agregados (actualizado cada segundo)
 */
typedef struct {
    /* HR */
    float    hr_bpm;
    uint8_t  hr_confidence;
    
    /* SpO2 (placeholder - requiere cálculo de ratio R/IR) */
    float    spo2_pct;
    uint8_t  spo2_confidence;
    
    /* PTT */
    float    ptt_ms;
    uint8_t  ptt_confidence;
    
    /* cNIBP */
    float    systolic_mmhg;
    float    diastolic_mmhg;
    float    map_mmhg;
    uint8_t  cnibp_confidence;
    
    /* Calidad */
    uint8_t  ecg_quality;
    uint8_t  ppg_quality;
    
    /* Timing */
    uint32_t timestamp_ms;
    bool     updated;          /**< true si se actualizó desde última lectura */
} ldl_vitals_t;

/**
 * @brief Estado del módulo de fusión temporal
 */
typedef struct {
    /* Detectores */
    ldl_rpeak_state_t     rpeak_detector;
    ldl_ppg_foot_state_t  ppg_foot_detector;
    
    /* cNIBP estimador */
    ldl_cnibp_state_t     cnibp_estimator;
    
    /* R-peaks pendientes de emparejamiento */
    ldl_pending_rpeak_t   pending_rpeaks[LDL_FUSION_MAX_PENDING_RPEAKS];
    uint8_t               pending_count;
    
    /* Últimos pares emparejados (histórico circular) */
    ldl_beat_pair_t       beat_history[8];
    uint8_t               beat_history_idx;
    uint8_t               beat_history_count;
    
    /* Signos vitales actuales */
    ldl_vitals_t          current_vitals;
    uint32_t              last_vitals_update_ms;
    
    /* Estadísticas */
    uint32_t              ecg_samples_processed;
    uint32_t              ppg_samples_processed;
    uint32_t              beats_matched;
    uint32_t              beats_unmatched;
    uint32_t              valid_ptt_count;
    
    bool                  initialized;
} ldl_fusion_state_t;

/**
 * @brief Callback para nuevo latido emparejado
 */
typedef void (*ldl_beat_callback_t)(const ldl_beat_pair_t *beat);

/**
 * @brief Callback para actualización de signos vitales
 */
typedef void (*ldl_vitals_callback_t)(const ldl_vitals_t *vitals);

/* ============================================================================
 * API Pública
 * ============================================================================ */

/**
 * @brief Inicializa el módulo de fusión temporal
 *
 * Inicializa todos los subcomponentes: detectores de picos, estimador cNIBP,
 * buffers de emparejamiento.
 *
 * @param[in,out] state  Estado del módulo
 */
void ldl_fusion_init(ldl_fusion_state_t *state);

/**
 * @brief Procesa una nueva muestra ECG
 *
 * Ejecuta detección de R-peak y almacena picos detectados para
 * emparejamiento con PPG.
 *
 * @param[in,out] state         Estado del módulo
 * @param[in]     ecg_raw       Muestra ECG cruda (24-bit signed)
 * @param[in]     timestamp_us  Timestamp hardware (µs)
 */
void ldl_fusion_process_ecg(ldl_fusion_state_t *state,
                            int32_t ecg_raw,
                            uint32_t timestamp_us);

/**
 * @brief Procesa una nueva muestra PPG
 *
 * Ejecuta detección de pie de pulso y empareja con R-peaks pendientes.
 * Si se empareja exitosamente, calcula PTT y actualiza cNIBP.
 *
 * @param[in,out] state         Estado del módulo
 * @param[in]     ppg_ir        Muestra PPG canal IR (18-bit)
 * @param[in]     ppg_red       Muestra PPG canal Red (18-bit)
 * @param[in]     timestamp_us  Timestamp hardware (µs)
 */
void ldl_fusion_process_ppg(ldl_fusion_state_t *state,
                            uint32_t ppg_ir,
                            uint32_t ppg_red,
                            uint32_t timestamp_us);

/**
 * @brief Obtiene los signos vitales actuales
 *
 * @param[in]  state   Estado del módulo
 * @param[out] vitals  Estructura de signos vitales a rellenar
 * @return true si hay datos válidos disponibles
 */
bool ldl_fusion_get_vitals(ldl_fusion_state_t *state, ldl_vitals_t *vitals);

/**
 * @brief Registra callbacks para eventos
 *
 * @param[in] beat_cb    Callback para nuevo latido emparejado (puede ser NULL)
 * @param[in] vitals_cb  Callback para actualización de vitales (puede ser NULL)
 */
void ldl_fusion_set_callbacks(ldl_beat_callback_t beat_cb,
                              ldl_vitals_callback_t vitals_cb);

/**
 * @brief Calibra el estimador cNIBP con medición de referencia
 *
 * @param[in,out] state          Estado del módulo
 * @param[in]     systolic_ref   Sistólica de referencia (mmHg)
 * @param[in]     diastolic_ref  Diastólica de referencia (mmHg)
 * @return true si la calibración fue exitosa
 */
bool ldl_fusion_calibrate_bp(ldl_fusion_state_t *state,
                             uint16_t systolic_ref,
                             uint16_t diastolic_ref);

/**
 * @brief Obtiene el último par ECG-PPG emparejado
 *
 * @param[in]  state  Estado del módulo
 * @param[out] beat   Par emparejado
 * @return true si hay un par disponible
 */
bool ldl_fusion_get_last_beat(const ldl_fusion_state_t *state,
                              ldl_beat_pair_t *beat);

#ifdef __cplusplus
}
#endif

#endif /* LDL_TEMPORAL_FUSION_H */
