/**
 * @file ldl_ble_packet.h
 * @brief Life Data Link - Formato de paquete BLE optimizado para datos fisiológicos
 *
 * Define la estructura de paquetes BLE para transmisión eficiente de datos
 * ECG, PPG y métricas derivadas (PTT, SpO2, HR, cNIBP) al dispositivo receptor.
 *
 * Optimización para MTU de 247 bytes (BLE 4.2+):
 * - Paquete ECG: Hasta 20 muestras ECG + timestamps en un solo paquete
 * - Paquete PPG: Hasta 16 muestras PPG Red/IR + timestamps
 * - Paquete de métricas: HR, SpO2, PTT, cNIBP, alarmas
 * - Compresión delta de timestamps (primer ts absoluto, resto como deltas de 8 bits)
 *
 * UUIDs de servicio BLE:
 * - Servicio LDL: 0x1820 (Health Thermometer base, custom)
 * - Característica ECG Stream: UUID custom
 * - Característica PPG Stream: UUID custom
 * - Característica Vitals: UUID custom
 * - Característica Config: UUID custom (write)
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#ifndef LDL_BLE_PACKET_H
#define LDL_BLE_PACKET_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * UUIDs de Servicio BLE Personalizados
 * ============================================================================ */

/** @brief UUID base de 128 bits para servicios Life Data Link
 *  Formato: xxxxxxxx-LDL0-4D4C-B000-4C444C303030
 */
#define LDL_BLE_UUID_BASE { 0x30, 0x30, 0x30, 0x4C, 0x44, 0x4C, 0x00, 0xB0, \
                            0x4C, 0x4D, 0x30, 0x4C, 0x44, 0x4C, 0x00, 0x00 }

/** @brief UUID del servicio principal LDL (16-bit offset) */
#define LDL_BLE_UUID_SERVICE            0x1820

/** @brief UUID de característica: Stream ECG */
#define LDL_BLE_UUID_ECG_STREAM         0x1821

/** @brief UUID de característica: Stream PPG */
#define LDL_BLE_UUID_PPG_STREAM         0x1822

/** @brief UUID de característica: Signos vitales derivados */
#define LDL_BLE_UUID_VITALS             0x1823

/** @brief UUID de característica: Configuración (writable) */
#define LDL_BLE_UUID_CONFIG             0x1824

/** @brief UUID de característica: Alarmas clínicas */
#define LDL_BLE_UUID_ALARMS             0x1825

/* ============================================================================
 * Tipos de paquete
 * ============================================================================ */

/** @brief Identificadores de tipo de paquete (primer byte) */
typedef enum {
    LDL_PKT_TYPE_ECG_RAW       = 0x01,  /**< Datos crudos ECG con timestamps */
    LDL_PKT_TYPE_PPG_RAW       = 0x02,  /**< Datos crudos PPG (Red+IR) con timestamps */
    LDL_PKT_TYPE_VITALS        = 0x03,  /**< Signos vitales derivados */
    LDL_PKT_TYPE_ALARM         = 0x04,  /**< Alarma clínica */
    LDL_PKT_TYPE_STATUS        = 0x05,  /**< Estado del dispositivo */
    LDL_PKT_TYPE_CONFIG_ACK    = 0x06,  /**< Confirmación de configuración */
    LDL_PKT_TYPE_MORPHOLOGY    = 0x07,  /**< Características morfológicas */
    LDL_PKT_TYPE_CNIBP         = 0x08,  /**< Estimación cNIBP */
    LDL_PKT_TYPE_SYNC_MARKER   = 0xFE,  /**< Marcador de sincronización */
    LDL_PKT_TYPE_HEARTBEAT     = 0xFF,  /**< Keep-alive / heartbeat */
} ldl_pkt_type_t;

/* ============================================================================
 * Estructuras de paquete BLE
 * ============================================================================ */

/**
 * @brief Header común a todos los paquetes LDL
 *
 * 4 bytes de overhead por paquete para identificación y secuencia.
 */
typedef struct __attribute__((packed)) {
    uint8_t  pkt_type;       /**< Tipo de paquete (ldl_pkt_type_t) */
    uint8_t  sequence;       /**< Número de secuencia (0-255, rollover) */
    uint16_t timestamp_ms;   /**< Timestamp del paquete en ms (mod 65536) */
} ldl_pkt_header_t;

/**
 * @brief Paquete de datos ECG crudos
 *
 * Empaqueta hasta 20 muestras ECG de 24 bits con timestamps comprimidos.
 * Tamaño máximo: 4 (header) + 4 (base_ts) + 20*(3+1) = 88 bytes
 *
 * Estrategia de compresión de timestamps:
 * - base_timestamp_us: timestamp absoluto de la primera muestra (32 bits)
 * - delta_ts[i]: diferencia en µs respecto a muestra anterior (8 bits, 0-255 µs)
 *   Para 500 SPS, el intervalo nominal es 2000 µs → se almacena como delta/8
 */
typedef struct __attribute__((packed)) {
    ldl_pkt_header_t header;
    uint32_t base_timestamp_us;   /**< Timestamp absoluto primera muestra */
    uint8_t  num_samples;         /**< Número de muestras en este paquete (1-20) */
    uint8_t  lead_off_flags;      /**< Flags de lead-off para el paquete */
    /* Datos variables: */
    /* int24_t  ch1_data[num_samples]  - 3 bytes cada uno, big-endian */
    /* uint8_t  delta_ts[num_samples]  - Delta timestamp / 8 */
    uint8_t  payload[];           /**< Datos variables (flexible array member) */
} ldl_pkt_ecg_t;

/** @brief Tamaño máximo del payload ECG (para 20 muestras) */
#define LDL_PKT_ECG_MAX_SAMPLES    20
#define LDL_PKT_ECG_MAX_SIZE       (sizeof(ldl_pkt_ecg_t) + \
                                    LDL_PKT_ECG_MAX_SAMPLES * 3 + \
                                    LDL_PKT_ECG_MAX_SAMPLES)

/**
 * @brief Paquete de datos PPG crudos (Red + IR)
 *
 * Empaqueta hasta 10 pares Red/IR de 18 bits + timestamps.
 * En modo SpO2: cada muestra = Red(18bit) + IR(18bit) = 5 bytes empaquetados
 * Tamaño máximo: 4 + 4 + 1 + 10*(5+1) = 69 bytes
 */
typedef struct __attribute__((packed)) {
    ldl_pkt_header_t header;
    uint32_t base_timestamp_us;
    uint8_t  num_samples;
    uint8_t  finger_status;       /**< 0=no contact, 1=good contact */
    uint8_t  payload[];           /**< Red(18b) + IR(18b) + delta_ts(8b) */
} ldl_pkt_ppg_t;

#define LDL_PKT_PPG_MAX_SAMPLES    10
#define LDL_PKT_PPG_MAX_SIZE       (sizeof(ldl_pkt_ppg_t) + \
                                    LDL_PKT_PPG_MAX_SAMPLES * 6)

/**
 * @brief Paquete de signos vitales derivados
 *
 * Enviado cada ~1 segundo con todas las métricas calculadas.
 * Tamaño fijo: 4 + 28 = 32 bytes
 */
typedef struct __attribute__((packed)) {
    ldl_pkt_header_t header;
    
    /* Frecuencia cardíaca */
    uint16_t heart_rate_x10;      /**< HR en 0.1 bpm (ej: 720 = 72.0 bpm) */
    uint8_t  hr_confidence;       /**< Confianza HR 0-100% */
    
    /* SpO2 */
    uint16_t spo2_x10;            /**< SpO2 en 0.1% (ej: 980 = 98.0%) */
    uint8_t  spo2_confidence;     /**< Confianza SpO2 0-100% */
    
    /* PTT / PAT */
    uint16_t ptt_us;              /**< Pulse Transit Time en µs */
    uint16_t pat_us;              /**< Pulse Arrival Time en µs */
    uint8_t  ptt_confidence;      /**< Confianza PTT 0-100% */
    
    /* cNIBP (Estimación continua de presión arterial) */
    uint16_t systolic_x10;        /**< Sistólica estimada en 0.1 mmHg */
    uint16_t diastolic_x10;       /**< Diastólica estimada en 0.1 mmHg */
    uint16_t map_x10;             /**< Presión arterial media en 0.1 mmHg */
    uint8_t  cnibp_confidence;    /**< Confianza cNIBP 0-100% */
    
    /* Respiración */
    uint16_t resp_rate_x10;       /**< Frecuencia respiratoria en 0.1 rpm */
    
    /* Calidad de señal */
    uint8_t  ecg_quality;         /**< Calidad ECG 0-100% */
    uint8_t  ppg_quality;         /**< Calidad PPG 0-100% */
    
    /* Estado */
    uint8_t  alarm_flags;         /**< Flags de alarma activa (bitfield) */
    uint8_t  battery_pct;         /**< Nivel de batería 0-100% */
} ldl_pkt_vitals_t;

/**
 * @brief Paquete de alarma clínica
 */
typedef struct __attribute__((packed)) {
    ldl_pkt_header_t header;
    uint8_t  alarm_level;         /**< 0=info, 1=advisory, 2=warning, 3=critical */
    uint8_t  alarm_source;        /**< Fuente: 0=HR, 1=SpO2, 2=BP, 3=lead-off, 4=technical */
    uint16_t alarm_code;          /**< Código de alarma específico */
    int16_t  current_value_x10;   /**< Valor actual que disparó la alarma */
    int16_t  threshold_x10;       /**< Umbral configurado */
    uint32_t alarm_timestamp;     /**< Timestamp del evento */
} ldl_pkt_alarm_t;

/**
 * @brief Paquete de características morfológicas del pulso
 *
 * Enviado con cada latido detectado para contexto hemodinámico.
 */
typedef struct __attribute__((packed)) {
    ldl_pkt_header_t header;
    
    /* Morfología ECG */
    int16_t  r_peak_amplitude;    /**< Amplitud del pico R (µV) */
    uint16_t qrs_duration_us;     /**< Duración QRS en µs */
    uint16_t rr_interval_ms;      /**< Intervalo RR en ms */
    int16_t  st_segment_uv;       /**< Desviación ST en µV */
    
    /* Morfología PPG */
    uint16_t ppg_systolic_peak;   /**< Pico sistólico PPG (raw) */
    uint16_t ppg_diastolic_min;   /**< Mínimo diastólico PPG (raw) */
    uint16_t ppg_dicrotic_notch;  /**< Posición dicrotic notch (raw) */
    uint16_t ppg_pulse_area;      /**< Área bajo la curva del pulso */
    uint8_t  ppg_augmentation_idx; /**< Índice de aumentación (0-100) */
    
    /* Timing */
    uint16_t systolic_upstroke_ms; /**< Tiempo de ascenso sistólico (ms) */
    uint16_t diastolic_time_ms;    /**< Tiempo diastólico (ms) */
} ldl_pkt_morphology_t;

/**
 * @brief Paquete de estimación cNIBP
 */
typedef struct __attribute__((packed)) {
    ldl_pkt_header_t header;
    uint16_t systolic_mmhg_x10;    /**< Sistólica en 0.1 mmHg */
    uint16_t diastolic_mmhg_x10;   /**< Diastólica en 0.1 mmHg */
    uint16_t map_mmhg_x10;         /**< MAP en 0.1 mmHg */
    uint16_t ptt_us;               /**< PTT usado para el cálculo */
    uint8_t  model_type;           /**< Modelo: 0=Moens-Korteweg, 1=calibrado, 2=AI */
    uint8_t  confidence;           /**< Confianza 0-100% */
    uint8_t  calibration_status;   /**< 0=no calibrado, 1=calibrado, 2=recalibrar */
    uint32_t calibration_age_s;    /**< Edad de la calibración en segundos */
} ldl_pkt_cnibp_t;

/* ============================================================================
 * Funciones de empaquetado
 * ============================================================================ */

/**
 * @brief Construye un paquete ECG desde el ring buffer
 *
 * @param[out] pkt_buf   Buffer de destino (debe ser >= LDL_PKT_ECG_MAX_SIZE)
 * @param[in]  samples   Array de muestras ECG con timestamps
 * @param[in]  count     Número de muestras a empaquetar (1-20)
 * @param[in]  seq       Número de secuencia del paquete
 * @return Tamaño del paquete construido en bytes
 */
uint16_t ldl_pkt_build_ecg(uint8_t *pkt_buf, const void *samples,
                           uint8_t count, uint8_t seq);

/**
 * @brief Construye un paquete PPG desde el ring buffer
 *
 * @param[out] pkt_buf   Buffer de destino
 * @param[in]  samples   Array de muestras PPG
 * @param[in]  count     Número de muestras (1-10)
 * @param[in]  seq       Número de secuencia
 * @return Tamaño del paquete en bytes
 */
uint16_t ldl_pkt_build_ppg(uint8_t *pkt_buf, const void *samples,
                           uint8_t count, uint8_t seq);

/**
 * @brief Construye un paquete de signos vitales
 *
 * @param[out] pkt_buf  Buffer de destino
 * @param[in]  vitals   Estructura de vitales calculados
 * @return Tamaño del paquete en bytes
 */
uint16_t ldl_pkt_build_vitals(uint8_t *pkt_buf, const ldl_pkt_vitals_t *vitals);

/**
 * @brief Construye un paquete de alarma
 */
uint16_t ldl_pkt_build_alarm(uint8_t *pkt_buf, const ldl_pkt_alarm_t *alarm);

#ifdef __cplusplus
}
#endif

#endif /* LDL_BLE_PACKET_H */
