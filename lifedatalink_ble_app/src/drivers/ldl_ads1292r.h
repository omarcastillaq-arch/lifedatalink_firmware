/**
 * @file ldl_ads1292r.h
 * @brief Life Data Link - Driver completo del ADS1292R (ECG AFE)
 *
 * Driver para el ADS1292R de Texas Instruments - conversor analógico-digital
 * de 24 bits, 2 canales, diseñado para aplicaciones de ECG.
 *
 * Características implementadas:
 * - Comunicación SPI a 4 MHz (máx para ADS1292R)
 * - Configuración para ECG Lead-I/II con ganancia programable (PGA x6)
 * - Frecuencia de muestreo: 500 SPS (óptimo para morfología ECG clínica)
 * - Modo de conversión continua con DRDY por hardware
 * - Decodificación de datos de 24 bits con signo
 * - Test interno de señal para verificación
 * - Detección de lead-off (electrodo desconectado)
 *
 * Conexión SPI al nRF52840:
 * - MOSI: P0.xx → DIN del ADS1292R
 * - MISO: P0.xx → DOUT del ADS1292R
 * - SCLK: P0.xx → SCLK del ADS1292R
 * - CS:   P0.xx → CS del ADS1292R (activo bajo)
 * - DRDY: P0.14 → DRDY del ADS1292R (dato listo, activo bajo)
 * - START:P0.xx → START del ADS1292R
 * - RESET:P0.xx → RESET del ADS1292R
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 *
 * Referencia: Texas Instruments ADS1292R Datasheet (SBAS502C)
 */

#ifndef LDL_ADS1292R_H
#define LDL_ADS1292R_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Registros del ADS1292R
 * ============================================================================ */

/** @name Direcciones de registros */
/** @{ */
#define ADS_REG_ID          0x00    /**< ID del dispositivo (read-only) */
#define ADS_REG_CONFIG1     0x01    /**< Configuración 1: data rate, CLK */
#define ADS_REG_CONFIG2     0x02    /**< Configuración 2: test signal, ref */
#define ADS_REG_LOFF        0x03    /**< Lead-Off control */
#define ADS_REG_CH1SET      0x04    /**< Canal 1 settings (PGA, MUX) */
#define ADS_REG_CH2SET      0x05    /**< Canal 2 settings (PGA, MUX) */
#define ADS_REG_RLD_SENS    0x06    /**< Right Leg Drive sense selection */
#define ADS_REG_LOFF_SENS   0x07    /**< Lead-Off sense selection */
#define ADS_REG_LOFF_STAT   0x08    /**< Lead-Off status (read-only) */
#define ADS_REG_RESP1       0x09    /**< Respiración control 1 */
#define ADS_REG_RESP2       0x0A    /**< Respiración control 2 */
#define ADS_REG_GPIO        0x0B    /**< GPIO control */
/** @} */

/** @name Comandos SPI del ADS1292R */
/** @{ */
#define ADS_CMD_WAKEUP      0x02    /**< Despertar del modo standby */
#define ADS_CMD_STANDBY     0x04    /**< Entrar en modo standby */
#define ADS_CMD_RESET       0x06    /**< Resetear el dispositivo */
#define ADS_CMD_START       0x08    /**< Iniciar conversiones */
#define ADS_CMD_STOP        0x0A    /**< Detener conversiones */
#define ADS_CMD_OFFSETCAL   0x1A    /**< Calibración de offset */

#define ADS_CMD_RDATAC      0x10    /**< Habilitar lectura continua de datos */
#define ADS_CMD_SDATAC      0x11    /**< Detener lectura continua de datos */
#define ADS_CMD_RDATA       0x12    /**< Lectura de dato individual */

#define ADS_CMD_RREG        0x20    /**< Leer registro (OR con dirección) */
#define ADS_CMD_WREG        0x40    /**< Escribir registro (OR con dirección) */
/** @} */

/** @name Valores de configuración */
/** @{ */
#define ADS_ID_ADS1292R     0x73    /**< ID esperado del ADS1292R */

/** Data rates (CONFIG1 bits [2:0]) */
#define ADS_DR_125_SPS      0x00
#define ADS_DR_250_SPS      0x01
#define ADS_DR_500_SPS      0x02    /**< Óptimo para ECG clínico */
#define ADS_DR_1000_SPS     0x03
#define ADS_DR_2000_SPS     0x04
#define ADS_DR_4000_SPS     0x05
#define ADS_DR_8000_SPS     0x06

/** Ganancias PGA (CHnSET bits [6:4]) */
#define ADS_PGA_GAIN_6      0x00    /**< Ganancia x6 (recomendada para ECG) */
#define ADS_PGA_GAIN_1      0x10
#define ADS_PGA_GAIN_2      0x20
#define ADS_PGA_GAIN_3      0x30
#define ADS_PGA_GAIN_4      0x40
#define ADS_PGA_GAIN_8      0x50
#define ADS_PGA_GAIN_12     0x60

/** Selección de entrada MUX (CHnSET bits [3:0]) */
#define ADS_MUX_NORMAL      0x00    /**< Entrada normal de electrodo */
#define ADS_MUX_SHORTED     0x01    /**< Entradas cortocircuitadas (test) */
#define ADS_MUX_RLD_MEAS    0x02    /**< Medición RLD */
#define ADS_MUX_MVDD        0x03    /**< Medición de alimentación */
#define ADS_MUX_TEMP        0x04    /**< Sensor de temperatura */
#define ADS_MUX_TEST        0x05    /**< Señal de test */
#define ADS_MUX_RLD_DRP     0x06    /**< RLD DRP */
#define ADS_MUX_RLD_DRN     0x07    /**< RLD DRN */
/** @} */

/* ============================================================================
 * Pines SPI (configurables)
 * ============================================================================ */

#ifndef LDL_ADS_PIN_MOSI
#define LDL_ADS_PIN_MOSI   26  /**< P0.26 - SPI MOSI → ADS DIN */
#endif
#ifndef LDL_ADS_PIN_MISO
#define LDL_ADS_PIN_MISO   27  /**< P0.27 - SPI MISO ← ADS DOUT */
#endif
#ifndef LDL_ADS_PIN_SCLK
#define LDL_ADS_PIN_SCLK   25  /**< P0.25 - SPI SCLK */
#endif
#ifndef LDL_ADS_PIN_CS
#define LDL_ADS_PIN_CS      24  /**< P0.24 - SPI CS (activo bajo) */
#endif
#ifndef LDL_ADS_PIN_DRDY
#define LDL_ADS_PIN_DRDY    14  /**< P0.14 - DRDY (dato listo, activo bajo) */
#endif
#ifndef LDL_ADS_PIN_START
#define LDL_ADS_PIN_START   28  /**< P0.28 - START */
#endif
#ifndef LDL_ADS_PIN_RESET
#define LDL_ADS_PIN_RESET   29  /**< P0.29 - RESET (activo bajo) */
#endif

/* ============================================================================
 * Estructuras de datos
 * ============================================================================ */

/**
 * @brief Dato crudo de una conversión del ADS1292R
 *
 * El ADS1292R transmite 72 bits por conversión:
 * - 24 bits de status (LOFF_STAT, GPIO, flags)
 * - 24 bits de Canal 1 (ECG Lead-I o señal primaria)
 * - 24 bits de Canal 2 (ECG Lead-II o señal auxiliar)
 */
typedef struct {
    uint32_t status;       /**< Registro de status (24 bits: lead-off, GPIO) */
    int32_t  ch1_raw;      /**< Canal 1 - dato crudo 24-bit con signo extendido a 32-bit */
    int32_t  ch2_raw;      /**< Canal 2 - dato crudo 24-bit con signo extendido a 32-bit */
    float    ch1_mv;       /**< Canal 1 - voltaje en mV (tras escalar por PGA y Vref) */
    float    ch2_mv;       /**< Canal 2 - voltaje en mV */
    bool     lead_off_p;   /**< Flag: electrodo positivo desconectado */
    bool     lead_off_n;   /**< Flag: electrodo negativo desconectado */
} ldl_ads_sample_t;

/**
 * @brief Configuración del ADS1292R
 */
typedef struct {
    uint8_t data_rate;     /**< Data rate (ADS_DR_xxx) */
    uint8_t pga_gain;      /**< Ganancia PGA (ADS_PGA_GAIN_xxx) */
    uint8_t ch1_mux;       /**< Selección MUX canal 1 */
    uint8_t ch2_mux;       /**< Selección MUX canal 2 */
    bool    rld_enable;    /**< Habilitar Right Leg Drive */
    bool    loff_enable;   /**< Habilitar detección lead-off */
    bool    resp_enable;   /**< Habilitar canal de respiración */
    bool    internal_ref;  /**< Usar referencia interna (2.42V) */
    bool    test_signal;   /**< Habilitar señal de test interna */
} ldl_ads_config_t;

/**
 * @brief Estadísticas del driver ADS1292R
 */
typedef struct {
    uint32_t samples_read;      /**< Total de muestras leídas */
    uint32_t spi_errors;        /**< Errores de comunicación SPI */
    uint32_t lead_off_events;   /**< Eventos de electrodo desconectado */
    uint32_t drdy_timeouts;     /**< Timeouts esperando DRDY */
    float    actual_sps;        /**< Frecuencia de muestreo real medida */
} ldl_ads_stats_t;

/**
 * @brief Callback para dato ECG listo
 */
typedef void (*ldl_ads_data_callback_t)(const ldl_ads_sample_t *sample);

/* ============================================================================
 * API Pública
 * ============================================================================ */

/**
 * @brief Inicializa el driver del ADS1292R
 *
 * Configura SPI, pines de control, verifica ID del dispositivo y
 * aplica configuración clínica por defecto (500 SPS, PGA x6, Lead-I/II).
 *
 * @param[in] config  Configuración deseada (NULL para defaults clínicos)
 * @return 0 en éxito, código de error en fallo
 */
uint32_t ldl_ads_init(const ldl_ads_config_t *config);

/**
 * @brief Configuración clínica por defecto
 *
 * @return Estructura de configuración con valores clínicos recomendados:
 *         - 500 SPS (resolución temporal óptima para QRS)
 *         - PGA x6 (rango ±3.3 mV, resolución ~0.4 µV)
 *         - Lead-off habilitado
 *         - Referencia interna 2.42V
 *         - RLD habilitado para reducción de modo común
 */
ldl_ads_config_t ldl_ads_default_config(void);

/**
 * @brief Inicia la conversión continua de datos
 *
 * Envía comandos RDATAC y START. A partir de aquí, DRDY señalizará
 * cada nueva muestra disponible.
 *
 * @param[in] callback  Función a llamar cuando hay dato nuevo (puede ser NULL)
 * @return 0 en éxito
 */
uint32_t ldl_ads_start_continuous(ldl_ads_data_callback_t callback);

/**
 * @brief Detiene la conversión continua
 *
 * @return 0 en éxito
 */
uint32_t ldl_ads_stop_continuous(void);

/**
 * @brief Lee una muestra del ADS1292R (bloqueante)
 *
 * En modo RDATAC, lee los 9 bytes (72 bits) del frame de datos
 * cuando DRDY está bajo. Decodifica y convierte a voltaje.
 *
 * @param[out] sample  Puntero a estructura donde almacenar la muestra
 * @return 0 en éxito, error si timeout o fallo SPI
 */
uint32_t ldl_ads_read_sample(ldl_ads_sample_t *sample);

/**
 * @brief Lee un registro del ADS1292R
 *
 * @param[in]  reg_addr  Dirección del registro (ADS_REG_xxx)
 * @param[out] value     Valor leído
 * @return 0 en éxito
 */
uint32_t ldl_ads_read_register(uint8_t reg_addr, uint8_t *value);

/**
 * @brief Escribe un registro del ADS1292R
 *
 * @param[in] reg_addr  Dirección del registro
 * @param[in] value     Valor a escribir
 * @return 0 en éxito
 */
uint32_t ldl_ads_write_register(uint8_t reg_addr, uint8_t value);

/**
 * @brief Ejecuta calibración de offset del ADS1292R
 *
 * Realiza una calibración interna de offset. Debe ejecutarse
 * después de cambiar configuración de ganancia o data rate.
 *
 * @return 0 en éxito
 */
uint32_t ldl_ads_calibrate_offset(void);

/**
 * @brief Habilita señal de test interna
 *
 * Genera una señal cuadrada de ±1mV a 1 Hz para verificar
 * que la cadena de adquisición funciona correctamente.
 *
 * @param[in] enable  true para habilitar, false para deshabilitar
 * @return 0 en éxito
 */
uint32_t ldl_ads_set_test_signal(bool enable);

/**
 * @brief Verifica estado de lead-off
 *
 * @param[out] lead_off_p  true si electrodo positivo desconectado
 * @param[out] lead_off_n  true si electrodo negativo desconectado
 * @return 0 en éxito
 */
uint32_t ldl_ads_check_lead_off(bool *lead_off_p, bool *lead_off_n);

/**
 * @brief Ejecuta reset por hardware del ADS1292R
 *
 * @return 0 en éxito
 */
uint32_t ldl_ads_hardware_reset(void);

/**
 * @brief Obtiene estadísticas del driver
 *
 * @param[out] stats  Puntero a estructura de estadísticas
 */
void ldl_ads_get_stats(ldl_ads_stats_t *stats);

/**
 * @brief Verifica comunicación con el ADS1292R
 *
 * Lee el registro de ID y compara con el valor esperado (0x73).
 *
 * @return true si el dispositivo responde correctamente
 */
bool ldl_ads_is_connected(void);

#ifdef __cplusplus
}
#endif

#endif /* LDL_ADS1292R_H */
