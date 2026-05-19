/**
 * @file ldl_sync_timer.h
 * @brief Life Data Link - Timer de sincronización de alta resolución (TIMER2 @ 1MHz)
 *
 * Módulo de temporización precisa para sincronización temporal entre ECG (ADS1292R)
 * y PPG (MAX30102). Utiliza TIMER2 del nRF52840 configurado a 1 MHz (resolución 1 µs)
 * para timestamping de hardware de cada muestra fisiológica.
 *
 * Arquitectura de sincronización:
 * - TIMER2: Counter libre a 1 MHz (32-bit), overflow cada ~4295 segundos
 * - PPI Channel 0: GPIOTE (DRDY del ADS1292R) → TIMER2 CC[0] capture
 * - PPI Channel 1: GPIOTE (INT del MAX30102) → TIMER2 CC[1] capture
 *
 * Esto permite calcular PTT (Pulse Transit Time) con resolución de microsegundos
 * sin dependencia del jitter del software.
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 *
 * Copyright (c) 2020-2026 Life Data Link / Horizon Medical
 * SPDX-License-Identifier: MIT
 */

#ifndef LDL_SYNC_TIMER_H
#define LDL_SYNC_TIMER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Configuración del Timer de Sincronización
 * ============================================================================ */

/** @brief Instancia de TIMER usada para sincronización (TIMER2) */
#define LDL_SYNC_TIMER_INSTANCE     NRF_TIMER2

/** @brief Frecuencia del timer en Hz (1 MHz = resolución 1 µs) */
#define LDL_SYNC_TIMER_FREQ_HZ     1000000UL

/** @brief Prescaler para 1 MHz: 16 MHz / 2^4 = 1 MHz */
#define LDL_SYNC_TIMER_PRESCALER    4

/** @brief Modo del timer: 32-bit para máximo rango (~4295 s antes de overflow) */
#define LDL_SYNC_TIMER_BIT_WIDTH    NRF_TIMER_BIT_WIDTH_32

/** @brief Canal de captura para ECG (ADS1292R DRDY) */
#define LDL_SYNC_CC_ECG             0

/** @brief Canal de captura para PPG (MAX30102 INT) */
#define LDL_SYNC_CC_PPG             1

/** @brief Canal de captura para uso general / debug */
#define LDL_SYNC_CC_AUX             2

/** @brief Canal de captura para referencia de overflow */
#define LDL_SYNC_CC_OVERFLOW        3

/* ============================================================================
 * Pines de hardware (configurables por plataforma)
 * ============================================================================ */

/** @brief Pin GPIO conectado a DRDY del ADS1292R */
#ifndef LDL_PIN_ECG_DRDY
#define LDL_PIN_ECG_DRDY           14  /* P0.14 - Configurable en sdk_config.h */
#endif

/** @brief Pin GPIO conectado a INT del MAX30102 */
#ifndef LDL_PIN_PPG_INT
#define LDL_PIN_PPG_INT            15  /* P0.15 - Configurable en sdk_config.h */
#endif

/* ============================================================================
 * Canales PPI para captura por hardware
 * ============================================================================ */

/** @brief Canal PPI para captura de timestamp ECG */
#define LDL_PPI_CH_ECG              0

/** @brief Canal PPI para captura de timestamp PPG */
#define LDL_PPI_CH_PPG              1

/* ============================================================================
 * Canales GPIOTE para detección de flancos
 * ============================================================================ */

/** @brief Canal GPIOTE para flanco de bajada DRDY (ADS1292R) */
#define LDL_GPIOTE_CH_ECG          0

/** @brief Canal GPIOTE para flanco de bajada INT (MAX30102) */
#define LDL_GPIOTE_CH_PPG          1

/* ============================================================================
 * Estructura de timestamp sincronizado
 * ============================================================================ */

/**
 * @brief Timestamp sincronizado con metadatos
 *
 * Cada muestra fisiológica lleva asociado un timestamp capturado por hardware
 * que permite reconstrucción temporal precisa y cálculo de PTT.
 */
typedef struct {
    uint32_t timer_ticks;       /**< Valor del TIMER2 en ticks (1 tick = 1 µs) */
    uint32_t overflow_count;    /**< Contador de overflows del timer */
    uint8_t  source;            /**< Fuente: 0=ECG, 1=PPG, 2=AUX */
    uint8_t  sequence_num;      /**< Número de secuencia (rollover 255) */
} ldl_sync_timestamp_t;

/* ============================================================================
 * Estadísticas de sincronización
 * ============================================================================ */

/**
 * @brief Estadísticas del módulo de sincronización para diagnóstico
 */
typedef struct {
    uint32_t ecg_captures;      /**< Total de capturas ECG realizadas */
    uint32_t ppg_captures;      /**< Total de capturas PPG realizadas */
    uint32_t timer_overflows;   /**< Total de overflows del timer */
    uint32_t last_ecg_ts;       /**< Último timestamp ECG (ticks) */
    uint32_t last_ppg_ts;       /**< Último timestamp PPG (ticks) */
    int32_t  last_delta_us;     /**< Último delta ECG-PPG en microsegundos */
    uint32_t max_isr_latency;   /**< Máxima latencia ISR observada (ticks) */
} ldl_sync_stats_t;

/* ============================================================================
 * API Pública
 * ============================================================================ */

/**
 * @brief Inicializa el timer de sincronización y configura PPI/GPIOTE
 *
 * Configura TIMER2 a 1 MHz en modo 32-bit, establece canales GPIOTE para
 * detección de flancos de bajada en DRDY y INT, y conecta PPI para captura
 * automática de timestamps por hardware.
 *
 * @return 0 en éxito, código de error en fallo
 */
uint32_t ldl_sync_timer_init(void);

/**
 * @brief Inicia el timer de sincronización
 *
 * El timer comienza a contar desde 0. Debe llamarse después de init()
 * y antes de iniciar la adquisición de sensores.
 */
void ldl_sync_timer_start(void);

/**
 * @brief Detiene el timer de sincronización
 */
void ldl_sync_timer_stop(void);

/**
 * @brief Lee el timestamp actual del timer (snapshot por software)
 *
 * Dispara una captura en CC[AUX] y retorna el valor. Útil para
 * timestamps de software cuando no hay captura PPI disponible.
 *
 * @return Valor actual del timer en ticks (1 tick = 1 µs)
 */
uint32_t ldl_sync_timer_now(void);

/**
 * @brief Obtiene el último timestamp capturado por hardware para ECG
 *
 * @param[out] ts  Puntero a estructura de timestamp a rellenar
 * @return true si hay un timestamp nuevo disponible, false si ya fue leído
 */
bool ldl_sync_get_ecg_timestamp(ldl_sync_timestamp_t *ts);

/**
 * @brief Obtiene el último timestamp capturado por hardware para PPG
 *
 * @param[out] ts  Puntero a estructura de timestamp a rellenar
 * @return true si hay un timestamp nuevo disponible, false si ya fue leído
 */
bool ldl_sync_get_ppg_timestamp(ldl_sync_timestamp_t *ts);

/**
 * @brief Calcula la diferencia temporal entre dos timestamps en microsegundos
 *
 * Maneja correctamente overflows del timer de 32 bits.
 *
 * @param[in] ts_earlier  Timestamp anterior (ej: pico R del ECG)
 * @param[in] ts_later    Timestamp posterior (ej: pie del pulso PPG)
 * @return Diferencia en microsegundos (siempre positivo)
 */
uint64_t ldl_sync_delta_us(const ldl_sync_timestamp_t *ts_earlier,
                           const ldl_sync_timestamp_t *ts_later);

/**
 * @brief Obtiene estadísticas de sincronización para diagnóstico
 *
 * @param[out] stats  Puntero a estructura de estadísticas a rellenar
 */
void ldl_sync_get_stats(ldl_sync_stats_t *stats);

/**
 * @brief Resetea contadores y estadísticas de sincronización
 */
void ldl_sync_reset_stats(void);

/**
 * @brief Handler de overflow del timer (llamado desde ISR)
 *
 * @note Se registra automáticamente durante init(). No llamar directamente.
 */
void ldl_sync_overflow_handler(void);

#ifdef __cplusplus
}
#endif

#endif /* LDL_SYNC_TIMER_H */
