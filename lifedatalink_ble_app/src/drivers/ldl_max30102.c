/**
 * @file ldl_max30102.c
 * @brief Life Data Link - Implementación del driver MAX30102 (PPG/SpO2)
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#include "ldl_max30102.h"

#include "nrf.h"
#include "nrf_drv_twi.h"
#include "nrf_gpio.h"
#include "nrf_delay.h"
#include "app_error.h"
#include "nrf_log.h"

#include <string.h>

/* ============================================================================
 * Estado interno
 * ============================================================================ */

static bool m_initialized = false;
static bool m_running = false;
static ldl_ppg_config_t m_current_config;
static ldl_ppg_stats_t m_stats;
static ldl_ppg_data_callback_t m_data_callback = NULL;

/** @brief Instancia TWI (I2C) - TWIM1 */
static const nrf_drv_twi_t m_twi = NRF_DRV_TWI_INSTANCE(1);
static volatile bool m_twi_xfer_done = false;

/** @brief Último valor DC para detección de contacto */
static uint32_t m_last_ir_dc = 0;

/** @brief Umbral de detección de contacto (típico >50000 con dedo) */
#define FINGER_THRESHOLD    50000

/* ============================================================================
 * Funciones internas I2C
 * ============================================================================ */

static void twi_event_handler(nrf_drv_twi_evt_t const *p_event, void *p_context)
{
    (void)p_context;
    
    switch (p_event->type) {
        case NRF_DRV_TWI_EVT_DONE:
            m_twi_xfer_done = true;
            break;
        case NRF_DRV_TWI_EVT_ADDRESS_NACK:
        case NRF_DRV_TWI_EVT_DATA_NACK:
            m_twi_xfer_done = true;
            m_stats.i2c_errors++;
            break;
        default:
            break;
    }
}

/**
 * @brief Escribe un byte a un registro del MAX30102
 */
static uint32_t max_write_reg(uint8_t reg_addr, uint8_t value)
{
    uint8_t buf[2] = {reg_addr, value};
    m_twi_xfer_done = false;
    
    ret_code_t err = nrf_drv_twi_tx(&m_twi, MAX30102_I2C_ADDR, buf, 2, false);
    if (err != NRF_SUCCESS) {
        m_stats.i2c_errors++;
        return err;
    }
    
    while (!m_twi_xfer_done) {
        __WFE();
    }
    
    return NRF_SUCCESS;
}

/**
 * @brief Lee uno o más bytes desde un registro del MAX30102
 */
static uint32_t max_read_reg(uint8_t reg_addr, uint8_t *data, uint8_t len)
{
    m_twi_xfer_done = false;
    
    /* Escribir dirección del registro */
    ret_code_t err = nrf_drv_twi_tx(&m_twi, MAX30102_I2C_ADDR, &reg_addr, 1, true);
    if (err != NRF_SUCCESS) {
        m_stats.i2c_errors++;
        return err;
    }
    while (!m_twi_xfer_done) { __WFE(); }
    
    /* Leer datos */
    m_twi_xfer_done = false;
    err = nrf_drv_twi_rx(&m_twi, MAX30102_I2C_ADDR, data, len);
    if (err != NRF_SUCCESS) {
        m_stats.i2c_errors++;
        return err;
    }
    while (!m_twi_xfer_done) { __WFE(); }
    
    return NRF_SUCCESS;
}

/**
 * @brief Decodifica muestra de 18 bits del FIFO (3 bytes, MSB primero)
 */
static uint32_t decode_fifo_sample(uint8_t b0, uint8_t b1, uint8_t b2)
{
    return ((uint32_t)(b0 & 0x03) << 16) | ((uint32_t)b1 << 8) | (uint32_t)b2;
}

/* ============================================================================
 * Implementación de API Pública
 * ============================================================================ */

ldl_ppg_config_t ldl_ppg_default_config(void)
{
    ldl_ppg_config_t cfg = {
        .mode          = MAX_MODE_SPO2,
        .sample_rate   = MAX_SR_250,
        .adc_range     = MAX_ADC_18BIT,
        .pulse_width   = MAX_PW_411US,
        .sample_avg    = MAX_AVG_1,
        .led_red_pa    = 35,    /* 7.0 mA (35 * 0.2 mA) */
        .led_ir_pa     = 35,    /* 7.0 mA */
        .fifo_a_full   = 17,    /* Interrupt cuando quedan 15 slots libres */
        .fifo_rollover = true
    };
    return cfg;
}

uint32_t ldl_ppg_init(const ldl_ppg_config_t *config)
{
    ret_code_t err_code;
    
    if (m_initialized) {
        return NRF_SUCCESS;
    }
    
    NRF_LOG_INFO("[MAX30102] Inicializando driver...");
    
    /* Configuración */
    if (config != NULL) {
        m_current_config = *config;
    } else {
        m_current_config = ldl_ppg_default_config();
    }
    
    memset(&m_stats, 0, sizeof(m_stats));
    
    /* ---- 1. Inicializar I2C (TWI) ---- */
    nrf_drv_twi_config_t twi_config = NRF_DRV_TWI_DEFAULT_CONFIG;
    twi_config.scl = LDL_MAX_PIN_SCL;
    twi_config.sda = LDL_MAX_PIN_SDA;
    twi_config.frequency = NRF_DRV_TWI_FREQ_400K;
    
    err_code = nrf_drv_twi_init(&m_twi, &twi_config, twi_event_handler, NULL);
    if (err_code != NRF_SUCCESS) {
        NRF_LOG_ERROR("[MAX30102] Error inicializando I2C: 0x%08X", err_code);
        return err_code;
    }
    nrf_drv_twi_enable(&m_twi);
    
    /* ---- 2. Configurar pin de interrupción ---- */
    nrf_gpio_cfg_input(LDL_MAX_PIN_INT, NRF_GPIO_PIN_PULLUP);
    
    /* ---- 3. Soft reset ---- */
    err_code = ldl_ppg_soft_reset();
    if (err_code != NRF_SUCCESS) return err_code;
    
    /* ---- 4. Verificar Part ID ---- */
    uint8_t part_id = 0;
    err_code = max_read_reg(MAX_REG_PART_ID, &part_id, 1);
    if (err_code != NRF_SUCCESS || part_id != MAX30102_PART_ID) {
        NRF_LOG_ERROR("[MAX30102] Part ID incorrecto: 0x%02X (esperado 0x%02X)",
                       part_id, MAX30102_PART_ID);
        return NRF_ERROR_NOT_FOUND;
    }
    
    uint8_t rev_id = 0;
    max_read_reg(MAX_REG_REV_ID, &rev_id, 1);
    NRF_LOG_INFO("[MAX30102] Detectado, Part ID: 0x%02X, Rev: 0x%02X", part_id, rev_id);
    
    /* ---- 5. Configurar FIFO ---- */
    uint8_t fifo_cfg = m_current_config.sample_avg;
    if (m_current_config.fifo_rollover) {
        fifo_cfg |= 0x10;  /* FIFO_ROLLOVER_EN */
    }
    fifo_cfg |= (m_current_config.fifo_a_full & 0x0F);
    max_write_reg(MAX_REG_FIFO_CONFIG, fifo_cfg);
    
    /* ---- 6. Configurar modo ---- */
    max_write_reg(MAX_REG_MODE_CONFIG, m_current_config.mode);
    
    /* ---- 7. Configurar SpO2 (sample rate, ADC range, pulse width) ---- */
    uint8_t spo2_cfg = m_current_config.adc_range | 
                       m_current_config.sample_rate | 
                       m_current_config.pulse_width;
    max_write_reg(MAX_REG_SPO2_CONFIG, spo2_cfg);
    
    /* ---- 8. Configurar corrientes de LEDs ---- */
    max_write_reg(MAX_REG_LED1_PA, m_current_config.led_red_pa);
    max_write_reg(MAX_REG_LED2_PA, m_current_config.led_ir_pa);
    
    /* ---- 9. Configurar interrupciones: A_FULL + PPG_RDY ---- */
    max_write_reg(MAX_REG_INT_ENABLE1, 0xC0);  /* A_FULL_EN + PPG_RDY_EN */
    max_write_reg(MAX_REG_INT_ENABLE2, 0x00);
    
    /* ---- 10. Resetear FIFO ---- */
    ldl_ppg_reset_fifo();
    
    /* Leer status para limpiar interrupciones pendientes */
    uint8_t dummy;
    max_read_reg(MAX_REG_INT_STATUS1, &dummy, 1);
    max_read_reg(MAX_REG_INT_STATUS2, &dummy, 1);
    
    m_initialized = true;
    NRF_LOG_INFO("[MAX30102] Inicialización completa");
    NRF_LOG_INFO("[MAX30102] Modo: %s, SR: 250 SPS, ADC: 18-bit, PW: 411us",
                  (m_current_config.mode == MAX_MODE_SPO2) ? "SpO2" : "HR");
    NRF_LOG_INFO("[MAX30102] LED Red: %.1f mA, LED IR: %.1f mA",
                  m_current_config.led_red_pa * 0.2f,
                  m_current_config.led_ir_pa * 0.2f);
    
    return NRF_SUCCESS;
}

uint32_t ldl_ppg_start(ldl_ppg_data_callback_t callback)
{
    if (!m_initialized) return NRF_ERROR_INVALID_STATE;
    
    m_data_callback = callback;
    
    /* Resetear FIFO antes de iniciar */
    ldl_ppg_reset_fifo();
    
    /* Escribir modo de operación (inicia adquisición automáticamente) */
    max_write_reg(MAX_REG_MODE_CONFIG, m_current_config.mode);
    
    m_running = true;
    NRF_LOG_INFO("[MAX30102] Adquisición iniciada");
    
    return NRF_SUCCESS;
}

uint32_t ldl_ppg_stop(void)
{
    if (!m_initialized) return NRF_ERROR_INVALID_STATE;
    
    /* Modo shutdown */
    max_write_reg(MAX_REG_MODE_CONFIG, 0x80);  /* SHDN bit */
    
    m_running = false;
    m_data_callback = NULL;
    NRF_LOG_INFO("[MAX30102] Adquisición detenida");
    
    return NRF_SUCCESS;
}

uint32_t ldl_ppg_read_fifo(ldl_ppg_sample_t *samples, uint8_t max_samples,
                           uint8_t *num_read)
{
    if (!m_initialized || samples == NULL || num_read == NULL) {
        return NRF_ERROR_INVALID_PARAM;
    }
    
    *num_read = 0;
    
    /* Leer punteros del FIFO */
    uint8_t wr_ptr = 0, rd_ptr = 0, ovf_cnt = 0;
    max_read_reg(MAX_REG_FIFO_WR_PTR, &wr_ptr, 1);
    max_read_reg(MAX_REG_FIFO_RD_PTR, &rd_ptr, 1);
    max_read_reg(MAX_REG_OVF_COUNTER, &ovf_cnt, 1);
    
    if (ovf_cnt > 0) {
        m_stats.fifo_overflows += ovf_cnt;
        NRF_LOG_WARNING("[MAX30102] FIFO overflow: %d muestras perdidas", ovf_cnt);
    }
    
    /* Calcular muestras disponibles */
    int16_t num_available = (int16_t)wr_ptr - (int16_t)rd_ptr;
    if (num_available < 0) {
        num_available += 32;  /* FIFO circular de 32 posiciones */
    }
    
    if (num_available == 0) {
        return NRF_SUCCESS;
    }
    
    uint8_t to_read = (num_available > max_samples) ? max_samples : (uint8_t)num_available;
    
    /* Leer muestras del FIFO */
    bool is_spo2_mode = (m_current_config.mode == MAX_MODE_SPO2);
    uint8_t bytes_per_sample = is_spo2_mode ? 6 : 3;  /* Red+IR=6, solo IR=3 */
    
    for (uint8_t i = 0; i < to_read; i++) {
        uint8_t fifo_data[6] = {0};
        uint32_t err = max_read_reg(MAX_REG_FIFO_DATA, fifo_data, bytes_per_sample);
        if (err != NRF_SUCCESS) {
            return err;
        }
        
        if (is_spo2_mode) {
            samples[i].red_raw = decode_fifo_sample(fifo_data[0], fifo_data[1], fifo_data[2]);
            samples[i].ir_raw  = decode_fifo_sample(fifo_data[3], fifo_data[4], fifo_data[5]);
        } else {
            samples[i].red_raw = 0;
            samples[i].ir_raw  = decode_fifo_sample(fifo_data[0], fifo_data[1], fifo_data[2]);
        }
        
        /* Componentes DC (filtro paso bajo simple de primer orden) */
        samples[i].ir_dc  = (float)samples[i].ir_raw;
        samples[i].red_dc = (float)samples[i].red_raw;
        
        /* Detección de contacto */
        m_last_ir_dc = samples[i].ir_raw;
        samples[i].finger_on = (samples[i].ir_raw > FINGER_THRESHOLD);
        
        if (!samples[i].finger_on) {
            m_stats.finger_off_cnt++;
        }
        
        m_stats.samples_read++;
        
        /* Callback */
        if (m_data_callback != NULL) {
            m_data_callback(&samples[i]);
        }
    }
    
    *num_read = to_read;
    return NRF_SUCCESS;
}

uint32_t ldl_ppg_read_sample(ldl_ppg_sample_t *sample)
{
    uint8_t num_read = 0;
    uint32_t err = ldl_ppg_read_fifo(sample, 1, &num_read);
    
    if (err == NRF_SUCCESS && num_read == 0) {
        return NRF_ERROR_NOT_FOUND;
    }
    
    return err;
}

uint32_t ldl_ppg_read_temperature(float *temp_celsius)
{
    if (temp_celsius == NULL) return NRF_ERROR_INVALID_PARAM;
    
    /* Disparar medición de temperatura */
    max_write_reg(MAX_REG_TEMP_CONFIG, 0x01);
    nrf_delay_ms(30);  /* Esperar conversión (~29 ms) */
    
    uint8_t temp_int = 0, temp_frac = 0;
    max_read_reg(MAX_REG_TEMP_INT, &temp_int, 1);
    max_read_reg(MAX_REG_TEMP_FRAC, &temp_frac, 1);
    
    /* Temperatura = integer + (fraction * 0.0625) */
    *temp_celsius = (float)(int8_t)temp_int + (float)(temp_frac & 0x0F) * 0.0625f;
    
    m_stats.die_temperature = *temp_celsius;
    
    return NRF_SUCCESS;
}

uint32_t ldl_ppg_set_led_current(uint8_t red_pa, uint8_t ir_pa)
{
    uint32_t err;
    
    err = max_write_reg(MAX_REG_LED1_PA, red_pa);
    if (err != NRF_SUCCESS) return err;
    
    err = max_write_reg(MAX_REG_LED2_PA, ir_pa);
    if (err != NRF_SUCCESS) return err;
    
    m_current_config.led_red_pa = red_pa;
    m_current_config.led_ir_pa  = ir_pa;
    
    NRF_LOG_INFO("[MAX30102] LED currents: Red=%.1f mA, IR=%.1f mA",
                  red_pa * 0.2f, ir_pa * 0.2f);
    
    return NRF_SUCCESS;
}

uint32_t ldl_ppg_reset_fifo(void)
{
    max_write_reg(MAX_REG_FIFO_WR_PTR, 0x00);
    max_write_reg(MAX_REG_OVF_COUNTER, 0x00);
    max_write_reg(MAX_REG_FIFO_RD_PTR, 0x00);
    return NRF_SUCCESS;
}

bool ldl_ppg_is_connected(void)
{
    uint8_t part_id = 0;
    uint32_t err = max_read_reg(MAX_REG_PART_ID, &part_id, 1);
    return (err == NRF_SUCCESS && part_id == MAX30102_PART_ID);
}

void ldl_ppg_get_stats(ldl_ppg_stats_t *stats)
{
    if (stats != NULL) {
        *stats = m_stats;
    }
}

bool ldl_ppg_finger_detected(void)
{
    return (m_last_ir_dc > FINGER_THRESHOLD);
}

uint32_t ldl_ppg_soft_reset(void)
{
    NRF_LOG_INFO("[MAX30102] Ejecutando soft reset...");
    
    max_write_reg(MAX_REG_MODE_CONFIG, 0x40);  /* RESET bit */
    nrf_delay_ms(100);
    
    /* Verificar que reset completó (RESET bit se limpia solo) */
    uint8_t mode_cfg = 0;
    max_read_reg(MAX_REG_MODE_CONFIG, &mode_cfg, 1);
    if (mode_cfg & 0x40) {
        NRF_LOG_ERROR("[MAX30102] Reset no completó");
        return NRF_ERROR_TIMEOUT;
    }
    
    NRF_LOG_INFO("[MAX30102] Soft reset completado");
    return NRF_SUCCESS;
}
