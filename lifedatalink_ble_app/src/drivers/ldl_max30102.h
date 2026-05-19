/**
 * @file ldl_max30102.h
 * @brief Life Data Link - Driver completo del MAX30102 (Pulsioxímetro PPG)
 *
 * Driver para el MAX30102 de Maxim/Analog Devices - sensor integrado de
 * pulsioximetría y frecuencia cardíaca con LEDs rojo (660nm) e infrarrojo
 * (880nm) y fotodetector integrado.
 *
 * Características implementadas:
 * - Comunicación I2C a 400 kHz (Fast mode)
 * - Modo SpO2: LEDs Rojo + IR alternados para cálculo de SpO2
 * - Modo HR: Solo LED IR para frecuencia cardíaca
 * - Frecuencia de muestreo configurable: 50-3200 SPS (default: 250 SPS)
 * - FIFO interno de 32 muestras con umbral de interrupción
 * - Resolución ADC: 18 bits
 * - Corrientes de LED programables (0-50 mA en pasos de 0.2 mA)
 * - Interrupción por dato listo (FIFO almost full)
 * - Detección de proximidad para ahorro de energía
 * - Sensor de temperatura interna (die temperature)
 *
 * Uso clínico en LDL:
 * - PPG pletismográfico para detección de pulso arterial
 * - Base para cálculo de PTT/PAT junto con ECG (R-peak → PPG foot)
 * - Estimación de SpO2 por ratio de absorción Red/IR
 * - Análisis morfológico del pulso (dicrotic notch, área bajo curva)
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#ifndef LDL_MAX30102_H
#define LDL_MAX30102_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Dirección I2C y Registros del MAX30102
 * ============================================================================ */

/** @brief Dirección I2C del MAX30102 (fija, no configurable) */
#define MAX30102_I2C_ADDR       0x57

/** @name Registros de interrupción */
/** @{ */
#define MAX_REG_INT_STATUS1     0x00  /**< Interrupt Status 1 */
#define MAX_REG_INT_STATUS2     0x01  /**< Interrupt Status 2 */
#define MAX_REG_INT_ENABLE1     0x02  /**< Interrupt Enable 1 */
#define MAX_REG_INT_ENABLE2     0x03  /**< Interrupt Enable 2 */
/** @} */

/** @name Registros FIFO */
/** @{ */
#define MAX_REG_FIFO_WR_PTR    0x04  /**< FIFO Write Pointer */
#define MAX_REG_OVF_COUNTER    0x05  /**< FIFO Overflow Counter */
#define MAX_REG_FIFO_RD_PTR    0x06  /**< FIFO Read Pointer */
#define MAX_REG_FIFO_DATA      0x07  /**< FIFO Data Register */
/** @} */

/** @name Registros de configuración */
/** @{ */
#define MAX_REG_FIFO_CONFIG    0x08  /**< FIFO Configuration */
#define MAX_REG_MODE_CONFIG    0x09  /**< Mode Configuration */
#define MAX_REG_SPO2_CONFIG    0x0A  /**< SpO2 Configuration */
#define MAX_REG_LED1_PA        0x0C  /**< LED1 (Red) Pulse Amplitude */
#define MAX_REG_LED2_PA        0x0D  /**< LED2 (IR) Pulse Amplitude */
#define MAX_REG_PROX_THRESHOLD 0x10  /**< Proximity Mode Threshold */
#define MAX_REG_MULTI_LED1     0x11  /**< Multi-LED Mode Control 1 */
#define MAX_REG_MULTI_LED2     0x12  /**< Multi-LED Mode Control 2 */
/** @} */

/** @name Registros de temperatura */
/** @{ */
#define MAX_REG_TEMP_INT       0x1F  /**< Die Temperature Integer */
#define MAX_REG_TEMP_FRAC      0x20  /**< Die Temperature Fraction */
#define MAX_REG_TEMP_CONFIG    0x21  /**< Die Temperature Config */
/** @} */

/** @name Registros de identificación */
/** @{ */
#define MAX_REG_REV_ID         0xFE  /**< Revision ID */
#define MAX_REG_PART_ID        0xFF  /**< Part ID (expected: 0x15) */
/** @} */

/** @brief Part ID esperado del MAX30102 */
#define MAX30102_PART_ID       0x15

/* ============================================================================
 * Valores de configuración
 * ============================================================================ */

/** @name Modos de operación (MODE_CONFIG bits [2:0]) */
/** @{ */
#define MAX_MODE_HR            0x02  /**< Solo LED IR (frecuencia cardíaca) */
#define MAX_MODE_SPO2          0x03  /**< Red + IR alternados (SpO2) */
#define MAX_MODE_MULTI_LED     0x07  /**< Control multi-LED flexible */
/** @} */

/** @name Frecuencias de muestreo SpO2 (SPO2_CONFIG bits [4:2]) */
/** @{ */
#define MAX_SR_50              0x00  /**< 50 SPS */
#define MAX_SR_100             0x04  /**< 100 SPS */
#define MAX_SR_200             0x08  /**< 200 SPS */
#define MAX_SR_250             0x0C  /**< 250 SPS (recomendado para PTT) */
#define MAX_SR_400             0x10  /**< 400 SPS */
#define MAX_SR_800             0x14  /**< 800 SPS */
#define MAX_SR_1000            0x18  /**< 1000 SPS */
#define MAX_SR_1600            0x1C  /**< 1600 SPS */
#define MAX_SR_3200            0x20  /**< 3200 SPS */
/** @} */

/** @name Resolución ADC (SPO2_CONFIG bits [6:5]) */
/** @{ */
#define MAX_ADC_15BIT          0x00  /**< 15 bits, 7.81 pA LSB */
#define MAX_ADC_16BIT          0x20  /**< 16 bits, 15.63 pA LSB */
#define MAX_ADC_17BIT          0x40  /**< 17 bits, 31.25 pA LSB */
#define MAX_ADC_18BIT          0x60  /**< 18 bits, 62.5 pA LSB (máxima resolución) */
/** @} */

/** @name Ancho de pulso LED (SPO2_CONFIG bits [1:0]) */
/** @{ */
#define MAX_PW_69US            0x00  /**< 69 µs (15-bit ADC) */
#define MAX_PW_118US           0x01  /**< 118 µs (16-bit ADC) */
#define MAX_PW_215US           0x02  /**< 215 µs (17-bit ADC) */
#define MAX_PW_411US           0x03  /**< 411 µs (18-bit ADC, máxima resolución) */
/** @} */

/** @name Número de muestras para promediar (FIFO_CONFIG bits [7:5]) */
/** @{ */
#define MAX_AVG_1              0x00  /**< Sin promedio (1 muestra) */
#define MAX_AVG_2              0x20  /**< Promedio de 2 muestras */
#define MAX_AVG_4              0x40  /**< Promedio de 4 muestras */
#define MAX_AVG_8              0x60  /**< Promedio de 8 muestras */
#define MAX_AVG_16             0x80  /**< Promedio de 16 muestras */
#define MAX_AVG_32             0xA0  /**< Promedio de 32 muestras */
/** @} */

/* ============================================================================
 * Pines I2C (configurables)
 * ============================================================================ */

#ifndef LDL_MAX_PIN_SDA
#define LDL_MAX_PIN_SDA        20  /**< P0.20 - I2C SDA */
#endif
#ifndef LDL_MAX_PIN_SCL
#define LDL_MAX_PIN_SCL        21  /**< P0.21 - I2C SCL */
#endif
#ifndef LDL_MAX_PIN_INT
#define LDL_MAX_PIN_INT        15  /**< P0.15 - Interrupt (activo bajo) */
#endif

/* ============================================================================
 * Estructuras de datos
 * ============================================================================ */

/**
 * @brief Muestra PPG del MAX30102
 *
 * Contiene datos crudos y procesados de los canales Red e IR.
 */
typedef struct {
    uint32_t red_raw;     /**< Canal Red (660nm) - dato crudo 18-bit */
    uint32_t ir_raw;      /**< Canal IR (880nm) - dato crudo 18-bit */
    float    red_ac;      /**< Componente AC del canal Red */
    float    ir_ac;       /**< Componente AC del canal IR */
    float    red_dc;      /**< Componente DC del canal Red */
    float    ir_dc;       /**< Componente DC del canal IR */
    bool     finger_on;   /**< Detección de dedo/contacto en sensor */
} ldl_ppg_sample_t;

/**
 * @brief Configuración del MAX30102
 */
typedef struct {
    uint8_t mode;           /**< Modo: MAX_MODE_HR o MAX_MODE_SPO2 */
    uint8_t sample_rate;    /**< Frecuencia: MAX_SR_xxx */
    uint8_t adc_range;      /**< Resolución: MAX_ADC_xxxBIT */
    uint8_t pulse_width;    /**< Ancho pulso LED: MAX_PW_xxxUS */
    uint8_t sample_avg;     /**< Promedio: MAX_AVG_x */
    uint8_t led_red_pa;     /**< Corriente LED rojo (0-255 → 0-50 mA, paso 0.2 mA) */
    uint8_t led_ir_pa;      /**< Corriente LED IR (0-255 → 0-50 mA) */
    uint8_t fifo_a_full;    /**< Nivel FIFO almost-full (0-15, dispara INT) */
    bool    fifo_rollover;  /**< Habilitar rollover FIFO (overwrite oldest) */
} ldl_ppg_config_t;

/**
 * @brief Estadísticas del driver MAX30102
 */
typedef struct {
    uint32_t samples_read;     /**< Total de muestras leídas */
    uint32_t fifo_overflows;   /**< Overflows del FIFO */
    uint32_t i2c_errors;       /**< Errores de comunicación I2C */
    uint32_t finger_off_cnt;   /**< Eventos de dedo retirado */
    float    die_temperature;  /**< Última temperatura del die (°C) */
    float    actual_sps;       /**< Frecuencia de muestreo real medida */
} ldl_ppg_stats_t;

/**
 * @brief Callback para dato PPG listo
 */
typedef void (*ldl_ppg_data_callback_t)(const ldl_ppg_sample_t *sample);

/* ============================================================================
 * API Pública
 * ============================================================================ */

/**
 * @brief Inicializa el driver del MAX30102
 *
 * Configura I2C, verifica Part ID, aplica configuración y resetea FIFO.
 *
 * @param[in] config  Configuración deseada (NULL para defaults clínicos PPG)
 * @return 0 en éxito, código de error en fallo
 */
uint32_t ldl_ppg_init(const ldl_ppg_config_t *config);

/**
 * @brief Configuración clínica por defecto para PPG/SpO2
 *
 * @return Configuración optimizada:
 *         - Modo SpO2 (Red + IR)
 *         - 250 SPS (matching para PTT con ECG @ 500 SPS)
 *         - ADC 18-bit (máxima resolución)
 *         - Pulse width 411 µs
 *         - LED Red: 7.0 mA (35), LED IR: 7.0 mA (35)
 *         - FIFO almost-full: 17 muestras (interrupt a 15 libres)
 *         - Sin promedio (1 muestra)
 */
ldl_ppg_config_t ldl_ppg_default_config(void);

/**
 * @brief Inicia la adquisición continua de datos PPG
 *
 * @param[in] callback  Función a llamar cuando hay dato nuevo (puede ser NULL)
 * @return 0 en éxito
 */
uint32_t ldl_ppg_start(ldl_ppg_data_callback_t callback);

/**
 * @brief Detiene la adquisición de datos PPG
 *
 * @return 0 en éxito
 */
uint32_t ldl_ppg_stop(void);

/**
 * @brief Lee todas las muestras disponibles del FIFO
 *
 * Lee el FIFO interno del MAX30102 y retorna las muestras disponibles.
 * En modo SpO2, cada muestra contiene pares Red/IR intercalados.
 *
 * @param[out] samples     Array de muestras a llenar
 * @param[in]  max_samples Tamaño máximo del array
 * @param[out] num_read    Número de muestras realmente leídas
 * @return 0 en éxito
 */
uint32_t ldl_ppg_read_fifo(ldl_ppg_sample_t *samples, uint8_t max_samples, 
                           uint8_t *num_read);

/**
 * @brief Lee una sola muestra del FIFO
 *
 * @param[out] sample  Puntero a muestra
 * @return 0 en éxito, NRF_ERROR_NOT_FOUND si FIFO vacío
 */
uint32_t ldl_ppg_read_sample(ldl_ppg_sample_t *sample);

/**
 * @brief Lee la temperatura interna del die
 *
 * La temperatura del die del MAX30102 puede usarse como referencia
 * o para compensación de deriva térmica.
 *
 * @param[out] temp_celsius  Temperatura en grados Celsius (resolución 0.0625°C)
 * @return 0 en éxito
 */
uint32_t ldl_ppg_read_temperature(float *temp_celsius);

/**
 * @brief Ajusta corrientes de los LEDs
 *
 * Permite ajuste dinámico de la corriente de los LEDs para
 * optimizar relación señal-ruido según contacto del sensor.
 *
 * @param[in] red_pa  Corriente LED rojo (0-255, paso 0.2 mA, max 50 mA)
 * @param[in] ir_pa   Corriente LED IR (0-255)
 * @return 0 en éxito
 */
uint32_t ldl_ppg_set_led_current(uint8_t red_pa, uint8_t ir_pa);

/**
 * @brief Resetea el FIFO (write pointer, read pointer, overflow counter)
 *
 * @return 0 en éxito
 */
uint32_t ldl_ppg_reset_fifo(void);

/**
 * @brief Verifica comunicación con el MAX30102
 *
 * @return true si el dispositivo responde con Part ID correcto (0x15)
 */
bool ldl_ppg_is_connected(void);

/**
 * @brief Obtiene estadísticas del driver
 *
 * @param[out] stats  Puntero a estructura de estadísticas
 */
void ldl_ppg_get_stats(ldl_ppg_stats_t *stats);

/**
 * @brief Detecta si hay un dedo/tejido en contacto con el sensor
 *
 * Evalúa la señal DC del canal IR para determinar si hay contacto.
 *
 * @return true si se detecta contacto
 */
bool ldl_ppg_finger_detected(void);

/**
 * @brief Ejecuta soft-reset del MAX30102
 *
 * @return 0 en éxito
 */
uint32_t ldl_ppg_soft_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* LDL_MAX30102_H */
