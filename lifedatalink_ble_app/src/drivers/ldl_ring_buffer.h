/**
 * @file ldl_ring_buffer.h
 * @brief Life Data Link - Buffer circular fisiológico con timestamps
 *
 * Buffer circular (ring buffer) optimizado para datos fisiológicos de
 * ECG y PPG con timestamps de hardware. Diseñado para:
 *
 * - Almacenamiento temporal de muestras antes de transmisión BLE
 * - Ventana deslizante para procesamiento en tiempo real
 * - Tolerancia a jitter de BLE (si la transmisión se retrasa, no se pierden datos)
 * - Soporte de múltiples consumidores (BLE TX, procesamiento, logging)
 *
 * Características:
 * - Lock-free para productor único / consumidor único (ISR → main loop)
 * - Tamaño configurable por tipo de dato (ECG vs PPG)
 * - Metadatos de overflow y watermark para diagnóstico
 * - Operaciones atómicas ARM Cortex-M4 (DMB barriers)
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#ifndef LDL_RING_BUFFER_H
#define LDL_RING_BUFFER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Configuración de tamaños
 * ============================================================================ */

/**
 * @brief Tamaño del ring buffer de ECG en número de muestras.
 *
 * A 500 SPS, 1024 muestras = ~2 segundos de buffering.
 * Debe ser potencia de 2 para optimización con máscara de bits.
 */
#ifndef LDL_ECG_RING_SIZE
#define LDL_ECG_RING_SIZE   1024
#endif

/**
 * @brief Tamaño del ring buffer de PPG en número de muestras.
 *
 * A 250 SPS, 512 muestras = ~2 segundos de buffering.
 */
#ifndef LDL_PPG_RING_SIZE
#define LDL_PPG_RING_SIZE   512
#endif

/** @brief Máscara para módulo eficiente (requiere potencia de 2) */
#define LDL_ECG_RING_MASK   (LDL_ECG_RING_SIZE - 1)
#define LDL_PPG_RING_MASK   (LDL_PPG_RING_SIZE - 1)

/* ============================================================================
 * Estructuras de datos para el ring buffer
 * ============================================================================ */

/**
 * @brief Elemento del ring buffer de ECG
 *
 * Cada entrada contiene el dato crudo + timestamp de hardware
 * capturado por PPI desde TIMER2.
 */
typedef struct {
    int32_t  ch1_raw;        /**< Canal 1 ECG crudo (24-bit extendido) */
    int32_t  ch2_raw;        /**< Canal 2 ECG crudo */
    uint32_t timestamp_us;   /**< Timestamp de TIMER2 en µs */
    uint8_t  sequence;       /**< Número de secuencia (0-255) */
    uint8_t  flags;          /**< Flags: bit0=lead_off_p, bit1=lead_off_n */
} ldl_ecg_entry_t;

/**
 * @brief Elemento del ring buffer de PPG
 */
typedef struct {
    uint32_t red_raw;        /**< Canal Red crudo (18-bit) */
    uint32_t ir_raw;         /**< Canal IR crudo (18-bit) */
    uint32_t timestamp_us;   /**< Timestamp de TIMER2 en µs */
    uint8_t  sequence;       /**< Número de secuencia */
    uint8_t  flags;          /**< Flags: bit0=finger_off */
} ldl_ppg_entry_t;

/**
 * @brief Estructura genérica del ring buffer
 *
 * Implementación lock-free para un solo productor (ISR) y un
 * solo consumidor (main loop / BLE task).
 */
typedef struct {
    void     *buffer;        /**< Puntero al array de datos */
    uint32_t  size;          /**< Tamaño total del buffer (potencia de 2) */
    uint32_t  mask;          /**< Máscara para módulo rápido */
    uint32_t  entry_size;    /**< Tamaño de cada entrada en bytes */
    
    volatile uint32_t head;  /**< Índice de escritura (productor) */
    volatile uint32_t tail;  /**< Índice de lectura (consumidor) */
    
    /* Estadísticas */
    volatile uint32_t overflow_count;  /**< Muestras descartadas por overflow */
    volatile uint32_t total_written;   /**< Total de muestras escritas */
    volatile uint32_t total_read;      /**< Total de muestras leídas */
    volatile uint32_t max_fill_level;  /**< Máximo nivel de llenado observado */
} ldl_ring_t;

/* ============================================================================
 * API Pública
 * ============================================================================ */

/**
 * @brief Inicializa un ring buffer
 *
 * @param[in,out] ring       Estructura del ring buffer
 * @param[in]     buffer     Array pre-allocado para los datos
 * @param[in]     size       Número de elementos (debe ser potencia de 2)
 * @param[in]     entry_size Tamaño de cada elemento en bytes
 * @return 0 en éxito, error si size no es potencia de 2
 */
uint32_t ldl_ring_init(ldl_ring_t *ring, void *buffer, 
                       uint32_t size, uint32_t entry_size);

/**
 * @brief Escribe una entrada al ring buffer (lado productor / ISR)
 *
 * Operación lock-free. Si el buffer está lleno, la entrada más antigua
 * se sobreescribe y se incrementa overflow_count.
 *
 * @param[in] ring  Puntero al ring buffer
 * @param[in] data  Puntero a los datos a escribir
 * @return true si se escribió exitosamente, false si hubo overflow
 */
bool ldl_ring_write(ldl_ring_t *ring, const void *data);

/**
 * @brief Lee una entrada del ring buffer (lado consumidor)
 *
 * @param[in]  ring  Puntero al ring buffer
 * @param[out] data  Puntero donde almacenar los datos leídos
 * @return true si se leyó una entrada, false si el buffer está vacío
 */
bool ldl_ring_read(ldl_ring_t *ring, void *data);

/**
 * @brief Lee múltiples entradas del ring buffer sin avanzar el puntero
 *
 * Permite inspección de datos sin consumirlos. Útil para procesamiento
 * con ventana deslizante (ej: detección de picos).
 *
 * @param[in]  ring       Puntero al ring buffer
 * @param[out] data       Array de destino
 * @param[in]  max_count  Máximo de entradas a leer
 * @param[in]  offset     Offset desde tail (0 = más antiguo disponible)
 * @return Número de entradas realmente leídas
 */
uint32_t ldl_ring_peek(const ldl_ring_t *ring, void *data, 
                       uint32_t max_count, uint32_t offset);

/**
 * @brief Retorna el número de entradas disponibles para leer
 *
 * @param[in] ring  Puntero al ring buffer
 * @return Número de entradas disponibles
 */
uint32_t ldl_ring_count(const ldl_ring_t *ring);

/**
 * @brief Retorna el espacio libre en el ring buffer
 *
 * @param[in] ring  Puntero al ring buffer
 * @return Número de slots libres
 */
uint32_t ldl_ring_free(const ldl_ring_t *ring);

/**
 * @brief Verifica si el ring buffer está vacío
 */
bool ldl_ring_is_empty(const ldl_ring_t *ring);

/**
 * @brief Verifica si el ring buffer está lleno
 */
bool ldl_ring_is_full(const ldl_ring_t *ring);

/**
 * @brief Resetea el ring buffer (vacía sin liberar memoria)
 */
void ldl_ring_flush(ldl_ring_t *ring);

/**
 * @brief Avanza el tail (descarta N entradas más antiguas)
 *
 * @param[in] ring   Puntero al ring buffer
 * @param[in] count  Número de entradas a descartar
 */
void ldl_ring_discard(ldl_ring_t *ring, uint32_t count);

/* ============================================================================
 * Instancias globales pre-configuradas
 * ============================================================================ */

/** @brief Ring buffer global para datos ECG */
extern ldl_ring_t g_ecg_ring;

/** @brief Ring buffer global para datos PPG */
extern ldl_ring_t g_ppg_ring;

/**
 * @brief Inicializa las instancias globales de ring buffers ECG y PPG
 * @return 0 en éxito
 */
uint32_t ldl_ring_buffers_init(void);

#ifdef __cplusplus
}
#endif

#endif /* LDL_RING_BUFFER_H */
