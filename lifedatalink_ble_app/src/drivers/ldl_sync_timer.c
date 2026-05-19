/**
 * @file ldl_sync_timer.c
 * @brief Life Data Link - Implementación del timer de sincronización (TIMER2 @ 1MHz)
 *
 * Implementación completa del módulo de temporización precisa para sincronización
 * temporal ECG-PPG usando hardware del nRF52840 (TIMER2 + PPI + GPIOTE).
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#include "ldl_sync_timer.h"

#include "nrf.h"
#include "nrf_timer.h"
#include "nrf_gpiote.h"
#include "nrf_ppi.h"
#include "nrf_drv_timer.h"
#include "nrf_drv_gpiote.h"
#include "nrf_drv_ppi.h"
#include "app_error.h"
#include "nrf_log.h"

/* ============================================================================
 * Estado interno del módulo
 * ============================================================================ */

/** @brief Flag de inicialización */
static bool m_initialized = false;

/** @brief Flag de timer corriendo */
static bool m_running = false;

/** @brief Contador de overflows (extensión a 64 bits efectivos) */
static volatile uint32_t m_overflow_count = 0;

/** @brief Último timestamp ECG capturado por hardware */
static volatile uint32_t m_last_ecg_capture = 0;

/** @brief Último timestamp PPG capturado por hardware */
static volatile uint32_t m_last_ppg_capture = 0;

/** @brief Flags de "nuevo dato disponible" */
static volatile bool m_ecg_ts_ready = false;
static volatile bool m_ppg_ts_ready = false;

/** @brief Números de secuencia */
static volatile uint8_t m_ecg_seq = 0;
static volatile uint8_t m_ppg_seq = 0;

/** @brief Estadísticas acumuladas */
static volatile ldl_sync_stats_t m_stats = {0};

/** @brief Instancia del driver de timer nRF */
static const nrf_drv_timer_t m_sync_timer = NRF_DRV_TIMER_INSTANCE(2);

/** @brief Canales PPI asignados dinámicamente */
static nrf_ppi_channel_t m_ppi_ch_ecg;
static nrf_ppi_channel_t m_ppi_ch_ppg;

/* ============================================================================
 * ISR Handlers
 * ============================================================================ */

/**
 * @brief ISR del GPIOTE para DRDY del ADS1292R (ECG)
 *
 * Cuando el ADS1292R indica dato listo (flanco de bajada en DRDY),
 * el PPI ya capturó el timestamp en CC[0]. Esta ISR solo actualiza
 * los flags y contadores de software.
 */
static void ecg_drdy_handler(nrf_drv_gpiote_pin_t pin, nrf_gpiote_polarity_t action)
{
    /* El timestamp ya fue capturado por hardware via PPI → CC[0] */
    m_last_ecg_capture = nrf_timer_cc_read(LDL_SYNC_TIMER_INSTANCE, 
                                            (nrf_timer_cc_channel_t)LDL_SYNC_CC_ECG);
    m_ecg_ts_ready = true;
    m_ecg_seq++;
    
    /* Actualizar estadísticas */
    m_stats.ecg_captures++;
    m_stats.last_ecg_ts = m_last_ecg_capture;
}

/**
 * @brief ISR del GPIOTE para INT del MAX30102 (PPG)
 *
 * Cuando el MAX30102 indica dato disponible (flanco de bajada en INT),
 * el PPI ya capturó el timestamp en CC[1]. La ISR actualiza flags.
 */
static void ppg_int_handler(nrf_drv_gpiote_pin_t pin, nrf_gpiote_polarity_t action)
{
    /* El timestamp ya fue capturado por hardware via PPI → CC[1] */
    m_last_ppg_capture = nrf_timer_cc_read(LDL_SYNC_TIMER_INSTANCE,
                                            (nrf_timer_cc_channel_t)LDL_SYNC_CC_PPG);
    m_ppg_ts_ready = true;
    m_ppg_seq++;
    
    /* Actualizar estadísticas */
    m_stats.ppg_captures++;
    m_stats.last_ppg_ts = m_last_ppg_capture;
    
    /* Calcular delta si hay ECG reciente */
    if (m_stats.last_ecg_ts != 0) {
        m_stats.last_delta_us = (int32_t)(m_last_ppg_capture - m_stats.last_ecg_ts);
    }
}

/**
 * @brief Handler de eventos del timer (overflow)
 *
 * Se ejecuta cuando el timer de 32 bits hace overflow (~4295 segundos a 1 MHz).
 * Incrementa el contador de extensión para mantener tiempo absoluto.
 */
static void sync_timer_event_handler(nrf_timer_event_t event_type, void *p_context)
{
    (void)p_context;
    
    if (event_type == NRF_TIMER_EVENT_COMPARE3) {
        /* Overflow: CC[3] configurado al máximo valor */
        m_overflow_count++;
        m_stats.timer_overflows++;
    }
}

/* ============================================================================
 * Implementación de API Pública
 * ============================================================================ */

uint32_t ldl_sync_timer_init(void)
{
    ret_code_t err_code;
    
    if (m_initialized) {
        return NRF_SUCCESS;
    }
    
    NRF_LOG_INFO("[LDL_SYNC] Inicializando timer de sincronización...");
    NRF_LOG_INFO("[LDL_SYNC] TIMER2 @ 1MHz, 32-bit, PPI capture");
    
    /* ---- 1. Configurar TIMER2 a 1 MHz, 32-bit ---- */
    nrf_drv_timer_config_t timer_cfg = {
        .frequency          = (nrf_timer_frequency_t)LDL_SYNC_TIMER_PRESCALER,
        .mode               = NRF_TIMER_MODE_TIMER,
        .bit_width          = LDL_SYNC_TIMER_BIT_WIDTH,
        .interrupt_priority = NRFX_TIMER_DEFAULT_CONFIG_IRQ_PRIORITY,
        .p_context          = NULL
    };
    
    err_code = nrf_drv_timer_init(&m_sync_timer, &timer_cfg, sync_timer_event_handler);
    if (err_code != NRF_SUCCESS) {
        NRF_LOG_ERROR("[LDL_SYNC] Error inicializando TIMER2: 0x%08X", err_code);
        return err_code;
    }
    
    /* Configurar CC[3] para detección de overflow (valor máximo 32-bit) */
    nrf_drv_timer_extended_compare(&m_sync_timer,
                                   NRF_TIMER_CC_CHANNEL3,
                                   0xFFFFFFFF,
                                   NRF_TIMER_SHORT_COMPARE3_CLEAR_MASK,
                                   true);  /* Habilitar interrupción */
    
    /* ---- 2. Inicializar GPIOTE si no está inicializado ---- */
    if (!nrf_drv_gpiote_is_init()) {
        err_code = nrf_drv_gpiote_init();
        if (err_code != NRF_SUCCESS) {
            NRF_LOG_ERROR("[LDL_SYNC] Error inicializando GPIOTE: 0x%08X", err_code);
            return err_code;
        }
    }
    
    /* ---- 3. Configurar GPIOTE para DRDY del ADS1292R (flanco de bajada) ---- */
    nrf_drv_gpiote_in_config_t ecg_pin_cfg = GPIOTE_CONFIG_IN_SENSE_HITOLO(true);
    ecg_pin_cfg.pull = NRF_GPIO_PIN_PULLUP;
    
    err_code = nrf_drv_gpiote_in_init(LDL_PIN_ECG_DRDY, &ecg_pin_cfg, ecg_drdy_handler);
    if (err_code != NRF_SUCCESS) {
        NRF_LOG_ERROR("[LDL_SYNC] Error configurando GPIOTE ECG (pin %d): 0x%08X", 
                       LDL_PIN_ECG_DRDY, err_code);
        return err_code;
    }
    
    /* ---- 4. Configurar GPIOTE para INT del MAX30102 (flanco de bajada) ---- */
    nrf_drv_gpiote_in_config_t ppg_pin_cfg = GPIOTE_CONFIG_IN_SENSE_HITOLO(true);
    ppg_pin_cfg.pull = NRF_GPIO_PIN_PULLUP;
    
    err_code = nrf_drv_gpiote_in_init(LDL_PIN_PPG_INT, &ppg_pin_cfg, ppg_int_handler);
    if (err_code != NRF_SUCCESS) {
        NRF_LOG_ERROR("[LDL_SYNC] Error configurando GPIOTE PPG (pin %d): 0x%08X",
                       LDL_PIN_PPG_INT, err_code);
        return err_code;
    }
    
    /* ---- 5. Configurar PPI: GPIOTE events → TIMER2 capture tasks ---- */
    err_code = nrf_drv_ppi_init();
    if (err_code != NRF_SUCCESS && err_code != NRF_ERROR_MODULE_ALREADY_INITIALIZED) {
        NRF_LOG_ERROR("[LDL_SYNC] Error inicializando PPI: 0x%08X", err_code);
        return err_code;
    }
    
    /* PPI Channel para ECG: GPIOTE IN[0] event → TIMER2 CAPTURE[0] task */
    err_code = nrf_drv_ppi_channel_alloc(&m_ppi_ch_ecg);
    APP_ERROR_CHECK(err_code);
    
    uint32_t gpiote_ecg_event = nrf_drv_gpiote_in_event_addr_get(LDL_PIN_ECG_DRDY);
    uint32_t timer_ecg_task   = nrf_drv_timer_capture_task_address_get(&m_sync_timer, 
                                                                       LDL_SYNC_CC_ECG);
    
    err_code = nrf_drv_ppi_channel_assign(m_ppi_ch_ecg, gpiote_ecg_event, timer_ecg_task);
    APP_ERROR_CHECK(err_code);
    
    /* PPI Channel para PPG: GPIOTE IN[1] event → TIMER2 CAPTURE[1] task */
    err_code = nrf_drv_ppi_channel_alloc(&m_ppi_ch_ppg);
    APP_ERROR_CHECK(err_code);
    
    uint32_t gpiote_ppg_event = nrf_drv_gpiote_in_event_addr_get(LDL_PIN_PPG_INT);
    uint32_t timer_ppg_task   = nrf_drv_timer_capture_task_address_get(&m_sync_timer,
                                                                       LDL_SYNC_CC_PPG);
    
    err_code = nrf_drv_ppi_channel_assign(m_ppi_ch_ppg, gpiote_ppg_event, timer_ppg_task);
    APP_ERROR_CHECK(err_code);
    
    /* Habilitar canales PPI */
    err_code = nrf_drv_ppi_channel_enable(m_ppi_ch_ecg);
    APP_ERROR_CHECK(err_code);
    
    err_code = nrf_drv_ppi_channel_enable(m_ppi_ch_ppg);
    APP_ERROR_CHECK(err_code);
    
    /* Habilitar eventos GPIOTE */
    nrf_drv_gpiote_in_event_enable(LDL_PIN_ECG_DRDY, true);
    nrf_drv_gpiote_in_event_enable(LDL_PIN_PPG_INT, true);
    
    /* Resetear estadísticas */
    memset((void *)&m_stats, 0, sizeof(m_stats));
    m_overflow_count = 0;
    
    m_initialized = true;
    NRF_LOG_INFO("[LDL_SYNC] Timer de sincronización inicializado correctamente");
    NRF_LOG_INFO("[LDL_SYNC] ECG DRDY pin: P0.%d, PPG INT pin: P0.%d", 
                  LDL_PIN_ECG_DRDY, LDL_PIN_PPG_INT);
    
    return NRF_SUCCESS;
}

void ldl_sync_timer_start(void)
{
    if (!m_initialized || m_running) {
        return;
    }
    
    /* Limpiar timer y comenzar desde cero */
    nrf_drv_timer_clear(&m_sync_timer);
    m_overflow_count = 0;
    m_ecg_ts_ready = false;
    m_ppg_ts_ready = false;
    
    nrf_drv_timer_enable(&m_sync_timer);
    m_running = true;
    
    NRF_LOG_INFO("[LDL_SYNC] Timer de sincronización iniciado");
}

void ldl_sync_timer_stop(void)
{
    if (!m_running) {
        return;
    }
    
    nrf_drv_timer_disable(&m_sync_timer);
    m_running = false;
    
    NRF_LOG_INFO("[LDL_SYNC] Timer de sincronización detenido");
}

uint32_t ldl_sync_timer_now(void)
{
    if (!m_running) {
        return 0;
    }
    
    /* Disparar captura por software en CC[AUX] y leer */
    return nrf_drv_timer_capture(&m_sync_timer, 
                                  (nrf_timer_cc_channel_t)LDL_SYNC_CC_AUX);
}

bool ldl_sync_get_ecg_timestamp(ldl_sync_timestamp_t *ts)
{
    if (!m_ecg_ts_ready || ts == NULL) {
        return false;
    }
    
    ts->timer_ticks    = m_last_ecg_capture;
    ts->overflow_count = m_overflow_count;
    ts->source         = 0;  /* ECG */
    ts->sequence_num   = m_ecg_seq;
    
    m_ecg_ts_ready = false;
    return true;
}

bool ldl_sync_get_ppg_timestamp(ldl_sync_timestamp_t *ts)
{
    if (!m_ppg_ts_ready || ts == NULL) {
        return false;
    }
    
    ts->timer_ticks    = m_last_ppg_capture;
    ts->overflow_count = m_overflow_count;
    ts->source         = 1;  /* PPG */
    ts->sequence_num   = m_ppg_seq;
    
    m_ppg_ts_ready = false;
    return true;
}

uint64_t ldl_sync_delta_us(const ldl_sync_timestamp_t *ts_earlier,
                           const ldl_sync_timestamp_t *ts_later)
{
    if (ts_earlier == NULL || ts_later == NULL) {
        return 0;
    }
    
    uint64_t ticks_earlier = ((uint64_t)ts_earlier->overflow_count << 32) | 
                              ts_earlier->timer_ticks;
    uint64_t ticks_later   = ((uint64_t)ts_later->overflow_count << 32) | 
                              ts_later->timer_ticks;
    
    /* A 1 MHz, cada tick = 1 µs, así que delta en ticks = delta en µs */
    if (ticks_later >= ticks_earlier) {
        return ticks_later - ticks_earlier;
    } else {
        /* Caso de wrap-around improbable pero manejado */
        return (UINT64_MAX - ticks_earlier) + ticks_later + 1;
    }
}

void ldl_sync_get_stats(ldl_sync_stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    
    /* Copia atómica (deshabilitar interrupciones brevemente) */
    __disable_irq();
    *stats = *(const ldl_sync_stats_t *)&m_stats;
    __enable_irq();
}

void ldl_sync_reset_stats(void)
{
    __disable_irq();
    memset((void *)&m_stats, 0, sizeof(m_stats));
    __enable_irq();
}

void ldl_sync_overflow_handler(void)
{
    m_overflow_count++;
    m_stats.timer_overflows++;
}
