/**
 * @file ldl_ads1292r.c
 * @brief Life Data Link - Implementación del driver ADS1292R (ECG AFE)
 *
 * Driver completo para comunicación SPI con el ADS1292R, incluyendo
 * inicialización, configuración de registros, lectura continua de datos
 * de 24 bits y decodificación a voltaje clínico.
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#include "ldl_ads1292r.h"

#include "nrf.h"
#include "nrf_drv_spi.h"
#include "nrf_gpio.h"
#include "nrf_delay.h"
#include "app_error.h"
#include "nrf_log.h"

#include <string.h>

/* ============================================================================
 * Constantes internas
 * ============================================================================ */

/** @brief Voltaje de referencia interna del ADS1292R en voltios */
#define ADS_VREF_V          2.42f

/** @brief Factor de escala LSB para conversión a voltaje:
 *  V = (raw * VREF) / (2^23 * PGA_GAIN)
 *  Para PGA=6: LSB = 2.42 / (8388608 * 6) = 48.1 nV ≈ 0.0000000481 V
 */
#define ADS_LSB_UV_GAIN6    (ADS_VREF_V * 1e6f / (8388608.0f * 6.0f))

/** @brief Timeout en ms para esperar DRDY */
#define ADS_DRDY_TIMEOUT_MS 100

/** @brief Velocidad SPI en Hz (4 MHz máximo para ADS1292R) */
#define ADS_SPI_FREQ_HZ     NRF_DRV_SPI_FREQ_4M

/* ============================================================================
 * Estado interno del módulo
 * ============================================================================ */

static bool m_initialized = false;
static bool m_continuous_mode = false;
static ldl_ads_data_callback_t m_data_callback = NULL;
static ldl_ads_config_t m_current_config;
static ldl_ads_stats_t m_stats;

/** @brief Instancia SPI (SPIM0) */
static const nrf_drv_spi_t m_spi = NRF_DRV_SPI_INSTANCE(0);
static volatile bool m_spi_xfer_done = false;

/** @brief Buffer SPI para transmisión/recepción */
static uint8_t m_tx_buf[16];
static uint8_t m_rx_buf[16];

/* ============================================================================
 * Funciones internas SPI
 * ============================================================================ */

/**
 * @brief Handler de transferencia SPI completada
 */
static void spi_event_handler(nrf_drv_spi_evt_t const *p_event, void *p_context)
{
    (void)p_context;
    m_spi_xfer_done = true;
}

/**
 * @brief Transferencia SPI bloqueante
 */
static uint32_t spi_transfer(const uint8_t *tx, uint8_t *rx, uint8_t len)
{
    m_spi_xfer_done = false;
    
    /* CS bajo */
    nrf_gpio_pin_clear(LDL_ADS_PIN_CS);
    nrf_delay_us(2);  /* tCSSC: CS setup time */
    
    ret_code_t err = nrf_drv_spi_transfer(&m_spi, tx, len, rx, len);
    if (err != NRF_SUCCESS) {
        nrf_gpio_pin_set(LDL_ADS_PIN_CS);
        m_stats.spi_errors++;
        return err;
    }
    
    /* Esperar a que complete */
    while (!m_spi_xfer_done) {
        __WFE();
    }
    
    nrf_delay_us(2);  /* tCSCH: CS hold time */
    nrf_gpio_pin_set(LDL_ADS_PIN_CS);
    
    return NRF_SUCCESS;
}

/**
 * @brief Envía un solo comando al ADS1292R
 */
static uint32_t ads_send_command(uint8_t cmd)
{
    m_tx_buf[0] = cmd;
    return spi_transfer(m_tx_buf, m_rx_buf, 1);
}

/**
 * @brief Convierte dato de 24 bits sin signo a 32 bits con signo
 *
 * El ADS1292R transmite datos en complemento a 2 de 24 bits.
 * Esta función extiende el signo a 32 bits.
 */
static int32_t decode_24bit_signed(uint8_t msb, uint8_t mid, uint8_t lsb)
{
    int32_t value = ((int32_t)msb << 16) | ((int32_t)mid << 8) | (int32_t)lsb;
    
    /* Extensión de signo: si bit 23 es 1, el número es negativo */
    if (value & 0x800000) {
        value |= 0xFF000000;  /* Extender signo a 32 bits */
    }
    
    return value;
}

/**
 * @brief Convierte dato crudo a milivoltios
 *
 * Fórmula: V_mV = (raw_code * VREF * 1000) / (2^23 * PGA_GAIN)
 */
static float raw_to_mv(int32_t raw_code, uint8_t pga_gain)
{
    float gain;
    switch (pga_gain) {
        case ADS_PGA_GAIN_1:  gain = 1.0f;  break;
        case ADS_PGA_GAIN_2:  gain = 2.0f;  break;
        case ADS_PGA_GAIN_3:  gain = 3.0f;  break;
        case ADS_PGA_GAIN_4:  gain = 4.0f;  break;
        case ADS_PGA_GAIN_6:  gain = 6.0f;  break;
        case ADS_PGA_GAIN_8:  gain = 8.0f;  break;
        case ADS_PGA_GAIN_12: gain = 12.0f; break;
        default:              gain = 6.0f;   break;
    }
    
    return (float)raw_code * ADS_VREF_V * 1000.0f / (8388608.0f * gain);
}

/* ============================================================================
 * Implementación de API Pública
 * ============================================================================ */

ldl_ads_config_t ldl_ads_default_config(void)
{
    ldl_ads_config_t cfg = {
        .data_rate    = ADS_DR_500_SPS,
        .pga_gain     = ADS_PGA_GAIN_6,
        .ch1_mux      = ADS_MUX_NORMAL,
        .ch2_mux      = ADS_MUX_NORMAL,
        .rld_enable   = true,
        .loff_enable  = true,
        .resp_enable  = false,
        .internal_ref = true,
        .test_signal  = false
    };
    return cfg;
}

uint32_t ldl_ads_init(const ldl_ads_config_t *config)
{
    ret_code_t err_code;
    
    if (m_initialized) {
        return NRF_SUCCESS;
    }
    
    NRF_LOG_INFO("[ADS1292R] Inicializando driver...");
    
    /* Usar configuración proporcionada o defaults */
    if (config != NULL) {
        m_current_config = *config;
    } else {
        m_current_config = ldl_ads_default_config();
    }
    
    /* Resetear estadísticas */
    memset(&m_stats, 0, sizeof(m_stats));
    
    /* ---- 1. Configurar pines de control como GPIO ---- */
    nrf_gpio_cfg_output(LDL_ADS_PIN_CS);
    nrf_gpio_cfg_output(LDL_ADS_PIN_START);
    nrf_gpio_cfg_output(LDL_ADS_PIN_RESET);
    nrf_gpio_cfg_input(LDL_ADS_PIN_DRDY, NRF_GPIO_PIN_PULLUP);
    
    /* CS alto (inactivo), START bajo, RESET alto */
    nrf_gpio_pin_set(LDL_ADS_PIN_CS);
    nrf_gpio_pin_clear(LDL_ADS_PIN_START);
    nrf_gpio_pin_set(LDL_ADS_PIN_RESET);
    
    /* ---- 2. Inicializar SPI ---- */
    nrf_drv_spi_config_t spi_config = NRF_DRV_SPI_DEFAULT_CONFIG;
    spi_config.ss_pin    = NRF_DRV_SPI_PIN_NOT_USED;  /* CS manual */
    spi_config.miso_pin  = LDL_ADS_PIN_MISO;
    spi_config.mosi_pin  = LDL_ADS_PIN_MOSI;
    spi_config.sck_pin   = LDL_ADS_PIN_SCLK;
    spi_config.frequency = ADS_SPI_FREQ_HZ;
    spi_config.mode      = NRF_DRV_SPI_MODE_1;  /* CPOL=0, CPHA=1 (ADS1292R) */
    spi_config.bit_order = NRF_DRV_SPI_BIT_ORDER_MSB_FIRST;
    
    err_code = nrf_drv_spi_init(&m_spi, &spi_config, spi_event_handler, NULL);
    if (err_code != NRF_SUCCESS) {
        NRF_LOG_ERROR("[ADS1292R] Error inicializando SPI: 0x%08X", err_code);
        return err_code;
    }
    
    /* ---- 3. Reset por hardware ---- */
    err_code = ldl_ads_hardware_reset();
    if (err_code != NRF_SUCCESS) {
        return err_code;
    }
    
    /* ---- 4. Detener lectura continua para poder escribir registros ---- */
    ads_send_command(ADS_CMD_SDATAC);
    nrf_delay_ms(10);
    
    /* ---- 5. Verificar ID del dispositivo ---- */
    uint8_t id_val = 0;
    err_code = ldl_ads_read_register(ADS_REG_ID, &id_val);
    if (err_code != NRF_SUCCESS || id_val != ADS_ID_ADS1292R) {
        NRF_LOG_ERROR("[ADS1292R] ID incorrecto: 0x%02X (esperado 0x%02X)", 
                       id_val, ADS_ID_ADS1292R);
        return NRF_ERROR_NOT_FOUND;
    }
    NRF_LOG_INFO("[ADS1292R] Dispositivo detectado, ID: 0x%02X", id_val);
    
    /* ---- 6. Configurar registros ---- */
    
    /* CONFIG1: Data rate, single-shot/continuous */
    uint8_t config1 = 0x00 | m_current_config.data_rate;
    ldl_ads_write_register(ADS_REG_CONFIG1, config1);
    
    /* CONFIG2: Test signal, referencia interna, lead-off comparator */
    uint8_t config2 = 0xA0;  /* PDB_REFBUF=1 (power-up reference) */
    if (m_current_config.internal_ref) {
        config2 |= 0x80;  /* VREF_4V: use internal reference */
    }
    if (m_current_config.test_signal) {
        config2 |= 0x03;  /* INT_TEST=1, TEST_FREQ=1 (1 Hz square wave) */
    }
    ldl_ads_write_register(ADS_REG_CONFIG2, config2);
    
    /* LOFF: Lead-off detection configuration */
    if (m_current_config.loff_enable) {
        ldl_ads_write_register(ADS_REG_LOFF, 0x13);  /* DC lead-off, 6 nA */
    }
    
    /* CH1SET: Ganancia PGA y selección de entrada MUX */
    uint8_t ch1set = m_current_config.pga_gain | m_current_config.ch1_mux;
    ldl_ads_write_register(ADS_REG_CH1SET, ch1set);
    
    /* CH2SET: Canal 2 */
    uint8_t ch2set = m_current_config.pga_gain | m_current_config.ch2_mux;
    ldl_ads_write_register(ADS_REG_CH2SET, ch2set);
    
    /* RLD_SENS: Right Leg Drive */
    if (m_current_config.rld_enable) {
        ldl_ads_write_register(ADS_REG_RLD_SENS, 0x2F);
    }
    
    /* LOFF_SENS: Lead-off sense channels */
    if (m_current_config.loff_enable) {
        ldl_ads_write_register(ADS_REG_LOFF_SENS, 0x0F);
    }
    
    /* RESP1/RESP2: Respiración (si está habilitada) */
    if (m_current_config.resp_enable) {
        ldl_ads_write_register(ADS_REG_RESP1, 0xEA);
        ldl_ads_write_register(ADS_REG_RESP2, 0x03);
    }
    
    /* ---- 7. Calibración de offset ---- */
    ldl_ads_calibrate_offset();
    
    m_initialized = true;
    NRF_LOG_INFO("[ADS1292R] Inicialización completa");
    NRF_LOG_INFO("[ADS1292R] Config: %d SPS, PGA x%s, Lead-off: %s, RLD: %s",
                  (m_current_config.data_rate == ADS_DR_500_SPS) ? 500 : 250,
                  "6", /* Simplificado */
                  m_current_config.loff_enable ? "ON" : "OFF",
                  m_current_config.rld_enable ? "ON" : "OFF");
    
    return NRF_SUCCESS;
}

uint32_t ldl_ads_start_continuous(ldl_ads_data_callback_t callback)
{
    if (!m_initialized) {
        return NRF_ERROR_INVALID_STATE;
    }
    
    m_data_callback = callback;
    
    /* Habilitar lectura continua */
    ads_send_command(ADS_CMD_RDATAC);
    nrf_delay_us(50);
    
    /* Iniciar conversiones por pin START */
    nrf_gpio_pin_set(LDL_ADS_PIN_START);
    nrf_delay_ms(1);
    
    m_continuous_mode = true;
    NRF_LOG_INFO("[ADS1292R] Conversión continua iniciada");
    
    return NRF_SUCCESS;
}

uint32_t ldl_ads_stop_continuous(void)
{
    if (!m_initialized) {
        return NRF_ERROR_INVALID_STATE;
    }
    
    /* Detener conversiones */
    nrf_gpio_pin_clear(LDL_ADS_PIN_START);
    nrf_delay_ms(1);
    
    /* Detener lectura continua */
    ads_send_command(ADS_CMD_SDATAC);
    nrf_delay_us(50);
    
    m_continuous_mode = false;
    m_data_callback = NULL;
    NRF_LOG_INFO("[ADS1292R] Conversión continua detenida");
    
    return NRF_SUCCESS;
}

uint32_t ldl_ads_read_sample(ldl_ads_sample_t *sample)
{
    if (!m_initialized || sample == NULL) {
        return NRF_ERROR_INVALID_PARAM;
    }
    
    /* Esperar DRDY bajo (dato listo) con timeout */
    uint32_t timeout = ADS_DRDY_TIMEOUT_MS * 1000;  /* convertir a us */
    while (nrf_gpio_pin_read(LDL_ADS_PIN_DRDY) != 0) {
        nrf_delay_us(1);
        if (--timeout == 0) {
            m_stats.drdy_timeouts++;
            NRF_LOG_WARNING("[ADS1292R] Timeout esperando DRDY");
            return NRF_ERROR_TIMEOUT;
        }
    }
    
    /* Leer 9 bytes: 3 status + 3 CH1 + 3 CH2 */
    memset(m_tx_buf, 0x00, 9);
    memset(m_rx_buf, 0x00, 9);
    
    uint32_t err = spi_transfer(m_tx_buf, m_rx_buf, 9);
    if (err != NRF_SUCCESS) {
        return err;
    }
    
    /* Decodificar status (bytes 0-2) */
    sample->status = ((uint32_t)m_rx_buf[0] << 16) | 
                     ((uint32_t)m_rx_buf[1] << 8) | 
                      (uint32_t)m_rx_buf[2];
    
    /* Decodificar Canal 1 (bytes 3-5): 24-bit signed → 32-bit signed */
    sample->ch1_raw = decode_24bit_signed(m_rx_buf[3], m_rx_buf[4], m_rx_buf[5]);
    
    /* Decodificar Canal 2 (bytes 6-8) */
    sample->ch2_raw = decode_24bit_signed(m_rx_buf[6], m_rx_buf[7], m_rx_buf[8]);
    
    /* Convertir a milivoltios */
    sample->ch1_mv = raw_to_mv(sample->ch1_raw, m_current_config.pga_gain);
    sample->ch2_mv = raw_to_mv(sample->ch2_raw, m_current_config.pga_gain);
    
    /* Verificar lead-off desde status */
    sample->lead_off_p = (sample->status >> 12) & 0x01;
    sample->lead_off_n = (sample->status >> 13) & 0x01;
    
    if (sample->lead_off_p || sample->lead_off_n) {
        m_stats.lead_off_events++;
    }
    
    m_stats.samples_read++;
    
    /* Llamar callback si está registrado */
    if (m_data_callback != NULL) {
        m_data_callback(sample);
    }
    
    return NRF_SUCCESS;
}

uint32_t ldl_ads_read_register(uint8_t reg_addr, uint8_t *value)
{
    if (value == NULL) {
        return NRF_ERROR_INVALID_PARAM;
    }
    
    /* Comando: RREG | addr, luego num_regs-1 (0 = leer 1 registro) */
    m_tx_buf[0] = ADS_CMD_RREG | (reg_addr & 0x1F);
    m_tx_buf[1] = 0x00;  /* Leer 1 registro */
    m_tx_buf[2] = 0x00;  /* Dummy byte para recibir dato */
    
    uint32_t err = spi_transfer(m_tx_buf, m_rx_buf, 3);
    if (err == NRF_SUCCESS) {
        *value = m_rx_buf[2];
    }
    
    return err;
}

uint32_t ldl_ads_write_register(uint8_t reg_addr, uint8_t value)
{
    /* Comando: WREG | addr, luego num_regs-1, luego dato */
    m_tx_buf[0] = ADS_CMD_WREG | (reg_addr & 0x1F);
    m_tx_buf[1] = 0x00;  /* Escribir 1 registro */
    m_tx_buf[2] = value;
    
    uint32_t err = spi_transfer(m_tx_buf, m_rx_buf, 3);
    nrf_delay_us(10);  /* Delay post-escritura */
    
    return err;
}

uint32_t ldl_ads_calibrate_offset(void)
{
    NRF_LOG_INFO("[ADS1292R] Ejecutando calibración de offset...");
    
    uint32_t err = ads_send_command(ADS_CMD_OFFSETCAL);
    nrf_delay_ms(200);  /* La calibración toma ~18/fCLK ciclos */
    
    NRF_LOG_INFO("[ADS1292R] Calibración completada");
    return err;
}

uint32_t ldl_ads_set_test_signal(bool enable)
{
    uint8_t config2;
    uint32_t err = ldl_ads_read_register(ADS_REG_CONFIG2, &config2);
    if (err != NRF_SUCCESS) return err;
    
    if (enable) {
        config2 |= 0x03;   /* INT_TEST=1, TEST_FREQ=1 Hz */
        ldl_ads_write_register(ADS_REG_CH1SET, ADS_PGA_GAIN_6 | ADS_MUX_TEST);
        ldl_ads_write_register(ADS_REG_CH2SET, ADS_PGA_GAIN_6 | ADS_MUX_TEST);
    } else {
        config2 &= ~0x03;
        ldl_ads_write_register(ADS_REG_CH1SET, 
                               m_current_config.pga_gain | m_current_config.ch1_mux);
        ldl_ads_write_register(ADS_REG_CH2SET, 
                               m_current_config.pga_gain | m_current_config.ch2_mux);
    }
    
    return ldl_ads_write_register(ADS_REG_CONFIG2, config2);
}

uint32_t ldl_ads_check_lead_off(bool *lead_off_p, bool *lead_off_n)
{
    uint8_t loff_stat;
    uint32_t err = ldl_ads_read_register(ADS_REG_LOFF_STAT, &loff_stat);
    
    if (err == NRF_SUCCESS) {
        if (lead_off_p) *lead_off_p = (loff_stat >> 0) & 0x01;
        if (lead_off_n) *lead_off_n = (loff_stat >> 1) & 0x01;
    }
    
    return err;
}

uint32_t ldl_ads_hardware_reset(void)
{
    NRF_LOG_INFO("[ADS1292R] Ejecutando reset por hardware...");
    
    nrf_gpio_pin_clear(LDL_ADS_PIN_RESET);
    nrf_delay_ms(10);   /* tRST: mínimo 2 tCLK (~1 µs), usamos 10 ms por seguridad */
    nrf_gpio_pin_set(LDL_ADS_PIN_RESET);
    nrf_delay_ms(100);  /* tPOR: power-on reset time */
    
    NRF_LOG_INFO("[ADS1292R] Reset completado");
    return NRF_SUCCESS;
}

void ldl_ads_get_stats(ldl_ads_stats_t *stats)
{
    if (stats != NULL) {
        *stats = m_stats;
    }
}

bool ldl_ads_is_connected(void)
{
    uint8_t id_val = 0;
    uint32_t err = ldl_ads_read_register(ADS_REG_ID, &id_val);
    return (err == NRF_SUCCESS && id_val == ADS_ID_ADS1292R);
}
