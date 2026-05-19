/**
 * @file ldl_cnibp.h
 * @brief Life Data Link - Estimación continua de presión arterial (cNIBP)
 *
 * Módulo de estimación continua y no invasiva de presión arterial basado en
 * Pulse Transit Time (PTT) y Pulse Arrival Time (PAT) medidos desde ECG-PPG.
 *
 * Modelos implementados:
 * 1. Moens-Korteweg: Relación física PWV² ∝ (Eh)/(ρd) donde PTT = L/PWV
 *    BP = a / PTT² + b (requiere calibración con referencia)
 * 2. Modelo logarítmico: BP = a * ln(PTT) + b (mejor ajuste empírico)
 * 3. Modelo lineal calibrado: BP = a * PTT + b + c * HR
 *
 * ADVERTENCIA CLÍNICA:
 * - Este módulo es EXPERIMENTAL y NO está validado clínicamente
 * - Los valores de cNIBP son ESTIMACIONES que requieren calibración
 *   periódica contra un esfigmomanómetro validado
 * - NO usar para decisiones clínicas sin validación
 * - Nivel de confianza siempre < 80% sin calibración reciente
 *
 * Referencia científica:
 * - Mukkamala et al. (2015) "Toward Ubiquitous Blood Pressure Monitoring
 *   via Pulse Transit Time" IEEE TBME
 * - Sitio de medición: Carótida/Axilar (sitios centrales) mejora significativamente
 *   la correlación PTT-BP vs sitios periféricos (dedo)
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#ifndef LDL_CNIBP_H
#define LDL_CNIBP_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Configuración
 * ============================================================================ */

/** @brief Número máximo de puntos de calibración almacenados */
#define LDL_CNIBP_MAX_CAL_POINTS    10

/** @brief Tiempo máximo de calibración válida en segundos (30 minutos) */
#define LDL_CNIBP_CAL_VALIDITY_S    1800

/** @brief Ventana de promedios PTT para reducir variabilidad (latidos) */
#define LDL_CNIBP_PTT_WINDOW        8

/* ============================================================================
 * Tipos y enumeraciones
 * ============================================================================ */

/** @brief Tipo de modelo de estimación */
typedef enum {
    LDL_CNIBP_MODEL_NONE        = 0,  /**< Sin modelo (no calibrado) */
    LDL_CNIBP_MODEL_MOENS_KORT  = 1,  /**< Modelo Moens-Korteweg (1/PTT²) */
    LDL_CNIBP_MODEL_LOGARITHMIC = 2,  /**< Modelo logarítmico: a*ln(PTT)+b */
    LDL_CNIBP_MODEL_LINEAR      = 3,  /**< Modelo lineal: a*PTT+b+c*HR */
} ldl_cnibp_model_t;

/** @brief Estado de calibración */
typedef enum {
    LDL_CAL_NONE      = 0,  /**< Nunca calibrado */
    LDL_CAL_INITIAL   = 1,  /**< Calibración inicial (1 punto) */
    LDL_CAL_GOOD      = 2,  /**< Calibración buena (2+ puntos, < 30 min) */
    LDL_CAL_EXPIRED   = 3,  /**< Calibración expirada (> 30 min) */
    LDL_CAL_RECAL_REQ = 4,  /**< Re-calibración recomendada (drift detectado) */
} ldl_cnibp_cal_status_t;

/* ============================================================================
 * Estructuras
 * ============================================================================ */

/**
 * @brief Punto de calibración (referencia de esfigmomanómetro)
 */
typedef struct {
    uint16_t systolic_mmhg;   /**< Presión sistólica de referencia (mmHg) */
    uint16_t diastolic_mmhg;  /**< Presión diastólica de referencia (mmHg) */
    uint16_t ptt_us;          /**< PTT medido en el momento de calibración (µs) */
    uint16_t hr_bpm;          /**< Frecuencia cardíaca en el momento */
    uint32_t timestamp_s;     /**< Epoch timestamp de la calibración */
} ldl_cnibp_cal_point_t;

/**
 * @brief Coeficientes del modelo de estimación
 */
typedef struct {
    float a;                 /**< Coeficiente principal */
    float b;                 /**< Offset */
    float c;                 /**< Coeficiente de HR (modelo lineal) */
    float r_squared;         /**< R² del ajuste (calidad del modelo) */
} ldl_cnibp_coefficients_t;

/**
 * @brief Resultado de estimación cNIBP
 */
typedef struct {
    float    systolic_mmhg;    /**< Presión sistólica estimada (mmHg) */
    float    diastolic_mmhg;   /**< Presión diastólica estimada (mmHg) */
    float    map_mmhg;         /**< Presión arterial media (mmHg) */
    float    pulse_pressure;   /**< Presión de pulso (sistólica - diastólica) */
    uint16_t ptt_used_us;      /**< PTT usado para el cálculo (µs) */
    uint8_t  confidence;       /**< Confianza 0-100% */
    ldl_cnibp_model_t model;   /**< Modelo usado */
    ldl_cnibp_cal_status_t cal_status;  /**< Estado de calibración */
    bool     valid;            /**< true si la estimación es válida */
} ldl_cnibp_result_t;

/**
 * @brief Estado del estimador cNIBP
 */
typedef struct {
    /* Modelo activo */
    ldl_cnibp_model_t active_model;
    ldl_cnibp_coefficients_t sys_coeff;   /**< Coeficientes para sistólica */
    ldl_cnibp_coefficients_t dia_coeff;   /**< Coeficientes para diastólica */
    
    /* Calibración */
    ldl_cnibp_cal_point_t cal_points[LDL_CNIBP_MAX_CAL_POINTS];
    uint8_t num_cal_points;
    uint32_t last_cal_timestamp_s;
    ldl_cnibp_cal_status_t cal_status;
    
    /* Buffer de PTT para promediado */
    uint32_t ptt_buffer[LDL_CNIBP_PTT_WINDOW];
    uint8_t  ptt_buffer_idx;
    uint8_t  ptt_buffer_count;
    uint32_t ptt_average_us;
    
    /* Último resultado */
    ldl_cnibp_result_t last_result;
    
    /* Estadísticas */
    uint32_t estimates_count;
    uint32_t invalid_ptt_count;
    float    systolic_trend;     /**< Tendencia sistólica (mmHg/min) */
    float    diastolic_trend;    /**< Tendencia diastólica (mmHg/min) */
    
    bool initialized;
} ldl_cnibp_state_t;

/* ============================================================================
 * API Pública
 * ============================================================================ */

/**
 * @brief Inicializa el estimador cNIBP
 *
 * @param[in,out] state  Estado del estimador
 */
void ldl_cnibp_init(ldl_cnibp_state_t *state);

/**
 * @brief Agrega un punto de calibración
 *
 * El usuario debe proporcionar una medición de referencia (esfigmomanómetro)
 * junto con el PTT y HR actuales. Con 2+ puntos se ajusta el modelo.
 *
 * @param[in,out] state          Estado del estimador
 * @param[in]     systolic_ref   Sistólica de referencia (mmHg)
 * @param[in]     diastolic_ref  Diastólica de referencia (mmHg)
 * @param[in]     current_ptt_us PTT actual en microsegundos
 * @param[in]     current_hr_bpm HR actual en bpm
 * @param[in]     timestamp_s    Timestamp actual (epoch seconds)
 * @return true si la calibración fue exitosa
 */
bool ldl_cnibp_calibrate(ldl_cnibp_state_t *state,
                         uint16_t systolic_ref,
                         uint16_t diastolic_ref,
                         uint32_t current_ptt_us,
                         uint16_t current_hr_bpm,
                         uint32_t timestamp_s);

/**
 * @brief Estima presión arterial a partir de PTT y HR actuales
 *
 * @param[in]  state         Estado del estimador (con calibración)
 * @param[in]  ptt_us        PTT actual en microsegundos
 * @param[in]  hr_bpm        HR actual en bpm
 * @param[in]  timestamp_s   Timestamp actual
 * @param[out] result        Resultado de la estimación
 */
void ldl_cnibp_estimate(ldl_cnibp_state_t *state,
                        uint32_t ptt_us,
                        uint16_t hr_bpm,
                        uint32_t timestamp_s,
                        ldl_cnibp_result_t *result);

/**
 * @brief Obtiene el estado de calibración actual
 *
 * @param[in]  state        Estado del estimador
 * @param[in]  timestamp_s  Timestamp actual
 * @return Estado de calibración
 */
ldl_cnibp_cal_status_t ldl_cnibp_get_cal_status(const ldl_cnibp_state_t *state,
                                                  uint32_t timestamp_s);

/**
 * @brief Resetea calibración y estado del estimador
 */
void ldl_cnibp_reset(ldl_cnibp_state_t *state);

/**
 * @brief Obtiene los coeficientes actuales del modelo
 *
 * Útil para debugging y validación del ajuste.
 *
 * @param[in]  state     Estado del estimador
 * @param[out] sys_coeff Coeficientes para sistólica (puede ser NULL)
 * @param[out] dia_coeff Coeficientes para diastólica (puede ser NULL)
 */
void ldl_cnibp_get_coefficients(const ldl_cnibp_state_t *state,
                                ldl_cnibp_coefficients_t *sys_coeff,
                                ldl_cnibp_coefficients_t *dia_coeff);

#ifdef __cplusplus
}
#endif

#endif /* LDL_CNIBP_H */
