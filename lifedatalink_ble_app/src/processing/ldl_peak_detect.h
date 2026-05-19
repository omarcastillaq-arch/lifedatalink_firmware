/**
 * @file ldl_peak_detect.h
 * @brief Life Data Link - Detección de picos en tiempo real (R-peak ECG + PPG foot)
 *
 * Implementa algoritmos de detección de picos para:
 * 1. R-peak del ECG: Basado en Pan-Tompkins modificado para embedded
 * 2. PPG foot (pie del pulso): Detección del punto de inicio del pulso arterial
 * 3. Dicrotic notch del PPG: Para análisis morfológico
 *
 * La detección precisa de estos puntos fiduciales es esencial para:
 * - Cálculo de PTT (R-peak → PPG foot)
 * - Cálculo de PAT (R-peak → PPG systolic peak)
 * - Intervalos RR para variabilidad cardíaca
 * - Análisis morfológico del pulso PPG
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 *
 * Referencia: Pan, J., & Tompkins, W. J. (1985). "A real-time QRS detection algorithm"
 */

#ifndef LDL_PEAK_DETECT_H
#define LDL_PEAK_DETECT_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Configuración
 * ============================================================================ */

/** @brief Frecuencia de muestreo ECG esperada */
#define LDL_ECG_FS          500

/** @brief Frecuencia de muestreo PPG esperada */
#define LDL_PPG_FS          250

/** @brief Período refractario del QRS en muestras (200 ms @ 500 SPS) */
#define LDL_QRS_REFRACTORY  100

/** @brief Ventana de integración Pan-Tompkins (150 ms @ 500 SPS) */
#define LDL_PT_WINDOW       75

/** @brief Tamaño del filtro de media móvil para detección PPG */
#define LDL_PPG_MA_SIZE     8

/* ============================================================================
 * Estructuras
 * ============================================================================ */

/**
 * @brief Resultado de detección de R-peak
 */
typedef struct {
    bool     detected;           /**< true si se detectó un R-peak */
    uint32_t r_peak_index;       /**< Índice de la muestra del R-peak */
    uint32_t r_peak_timestamp;   /**< Timestamp hardware del R-peak (µs) */
    int32_t  r_peak_amplitude;   /**< Amplitud del R-peak (raw) */
    uint16_t rr_interval_ms;     /**< Intervalo RR en ms (0 si es primer beat) */
    uint16_t heart_rate_bpm;     /**< HR instantánea en bpm */
    uint16_t qrs_duration_us;    /**< Duración estimada del QRS en µs */
    uint8_t  confidence;         /**< Confianza de detección 0-100% */
} ldl_rpeak_result_t;

/**
 * @brief Resultado de detección de pie del pulso PPG
 */
typedef struct {
    bool     detected;           /**< true si se detectó el pie del pulso */
    uint32_t foot_index;         /**< Índice de la muestra */
    uint32_t foot_timestamp;     /**< Timestamp hardware (µs) */
    uint32_t foot_value;         /**< Valor en el punto del pie */
    uint32_t peak_index;         /**< Índice del pico sistólico */
    uint32_t peak_timestamp;     /**< Timestamp del pico sistólico */
    uint32_t peak_value;         /**< Valor del pico sistólico */
    uint32_t notch_index;        /**< Índice del dicrotic notch */
    uint32_t notch_value;        /**< Valor del dicrotic notch */
    uint16_t pulse_rate_bpm;     /**< Frecuencia de pulso en bpm */
    uint8_t  confidence;         /**< Confianza de detección 0-100% */
} ldl_ppg_foot_result_t;

/**
 * @brief Estado interno del detector de R-peaks (Pan-Tompkins)
 */
typedef struct {
    /* Filtro paso-banda (cascada paso-alto + paso-bajo) */
    int32_t  lp_buffer[13];      /**< Buffer del filtro paso-bajo */
    int32_t  hp_buffer[33];      /**< Buffer del filtro paso-alto */
    uint16_t lp_idx;
    uint16_t hp_idx;
    
    /* Derivativa */
    int32_t  deriv_buffer[5];
    uint16_t deriv_idx;
    
    /* Cuadrado + integración por ventana móvil */
    int32_t  mwi_buffer[LDL_PT_WINDOW];
    uint16_t mwi_idx;
    int64_t  mwi_sum;
    
    /* Umbrales adaptativos */
    int32_t  threshold_i1;       /**< Umbral primario (señal filtrada) */
    int32_t  threshold_i2;       /**< Umbral secundario (búsqueda hacia atrás) */
    int32_t  spki;               /**< Promedio corriente de picos de señal */
    int32_t  npki;               /**< Promedio corriente de picos de ruido */
    
    /* Estado de detección */
    uint32_t last_rpeak_index;   /**< Índice del último R-peak detectado */
    uint32_t last_rpeak_ts;      /**< Timestamp del último R-peak */
    uint32_t sample_count;       /**< Contador total de muestras procesadas */
    uint16_t refractory_count;   /**< Contador del período refractario */
    
    /* RR interval history para validación */
    uint16_t rr_history[8];      /**< Últimos 8 intervalos RR (ms) */
    uint8_t  rr_history_idx;
    uint16_t rr_average;         /**< Promedio RR (ms) */
    
    bool     initialized;
} ldl_rpeak_state_t;

/**
 * @brief Estado interno del detector de pie de pulso PPG
 */
typedef struct {
    /* Filtro y diferencial */
    uint32_t ma_buffer[LDL_PPG_MA_SIZE];
    uint16_t ma_idx;
    uint32_t ma_sum;
    
    /* Detector de mínimos/máximos */
    uint32_t local_min;
    uint32_t local_min_index;
    uint32_t local_min_ts;
    uint32_t local_max;
    uint32_t local_max_index;
    uint32_t local_max_ts;
    
    /* Estado */
    uint32_t last_foot_index;
    uint32_t last_foot_ts;
    uint32_t sample_count;
    bool     ascending;          /**< true si señal está subiendo */
    
    /* Umbrales adaptativos */
    uint32_t adaptive_threshold;
    uint32_t peak_average;
    uint32_t valley_average;
    
    bool     initialized;
} ldl_ppg_foot_state_t;

/* ============================================================================
 * API Pública
 * ============================================================================ */

/**
 * @brief Inicializa el detector de R-peaks (Pan-Tompkins)
 */
void ldl_rpeak_init(ldl_rpeak_state_t *state);

/**
 * @brief Procesa una muestra ECG para detección de R-peak
 *
 * Alimentar con cada nueva muestra ECG (a 500 SPS). El algoritmo
 * internamente filtra, deriva, cuadra e integra la señal, aplicando
 * umbrales adaptativos según Pan-Tompkins.
 *
 * @param[in]  state        Estado del detector
 * @param[in]  ecg_sample   Muestra ECG cruda (24-bit signed)
 * @param[in]  timestamp_us Timestamp hardware de la muestra (µs)
 * @param[out] result       Resultado de detección
 */
void ldl_rpeak_process(ldl_rpeak_state_t *state,
                       int32_t ecg_sample,
                       uint32_t timestamp_us,
                       ldl_rpeak_result_t *result);

/**
 * @brief Inicializa el detector de pie de pulso PPG
 */
void ldl_ppg_foot_init(ldl_ppg_foot_state_t *state);

/**
 * @brief Procesa una muestra PPG para detección de pie del pulso
 *
 * Detecta el punto de inicio del pulso arterial (minimum antes del
 * ascenso sistólico) usando método de intersección de tangentes.
 *
 * @param[in]  state        Estado del detector
 * @param[in]  ppg_ir       Muestra PPG canal IR (18-bit unsigned)
 * @param[in]  timestamp_us Timestamp hardware (µs)
 * @param[out] result       Resultado de detección
 */
void ldl_ppg_foot_process(ldl_ppg_foot_state_t *state,
                          uint32_t ppg_ir,
                          uint32_t timestamp_us,
                          ldl_ppg_foot_result_t *result);

/**
 * @brief Calcula PTT entre un R-peak ECG y un pie de pulso PPG
 *
 * @param[in]  rpeak_ts    Timestamp del R-peak en µs
 * @param[in]  ppg_foot_ts Timestamp del pie de pulso PPG en µs
 * @return PTT en microsegundos (debe ser positivo, típico 100-400 ms)
 */
uint32_t ldl_calc_ptt(uint32_t rpeak_ts, uint32_t ppg_foot_ts);

/**
 * @brief Calcula PAT entre un R-peak ECG y un pico sistólico PPG
 *
 * @param[in]  rpeak_ts  Timestamp del R-peak en µs
 * @param[in]  peak_ts   Timestamp del pico sistólico PPG en µs
 * @return PAT en microsegundos
 */
uint32_t ldl_calc_pat(uint32_t rpeak_ts, uint32_t peak_ts);

#ifdef __cplusplus
}
#endif

#endif /* LDL_PEAK_DETECT_H */
