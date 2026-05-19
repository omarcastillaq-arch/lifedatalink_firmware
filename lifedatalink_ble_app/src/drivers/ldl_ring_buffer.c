/**
 * @file ldl_ring_buffer.c
 * @brief Life Data Link - Implementación del buffer circular fisiológico
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#include "ldl_ring_buffer.h"
#include "nrf_log.h"
#include <string.h>

/* ============================================================================
 * Instancias globales de ring buffers
 * ============================================================================ */

/** @brief Almacenamiento estático para ring buffer ECG */
static ldl_ecg_entry_t m_ecg_buffer[LDL_ECG_RING_SIZE];

/** @brief Almacenamiento estático para ring buffer PPG */
static ldl_ppg_entry_t m_ppg_buffer[LDL_PPG_RING_SIZE];

/** @brief Instancias globales */
ldl_ring_t g_ecg_ring;
ldl_ring_t g_ppg_ring;

/* ============================================================================
 * Utilidades internas
 * ============================================================================ */

/**
 * @brief Verifica que un número es potencia de 2
 */
static bool is_power_of_2(uint32_t n)
{
    return (n != 0) && ((n & (n - 1)) == 0);
}

/**
 * @brief Memory barrier para garantizar ordenamiento en ARM Cortex-M4
 */
static inline void memory_barrier(void)
{
    __DMB();
}

/* ============================================================================
 * Implementación
 * ============================================================================ */

uint32_t ldl_ring_init(ldl_ring_t *ring, void *buffer,
                       uint32_t size, uint32_t entry_size)
{
    if (ring == NULL || buffer == NULL || !is_power_of_2(size) || entry_size == 0) {
        return 0xFFFFFFFF;  /* NRF_ERROR_INVALID_PARAM */
    }
    
    ring->buffer     = buffer;
    ring->size       = size;
    ring->mask       = size - 1;
    ring->entry_size = entry_size;
    ring->head       = 0;
    ring->tail       = 0;
    
    ring->overflow_count = 0;
    ring->total_written  = 0;
    ring->total_read     = 0;
    ring->max_fill_level = 0;
    
    memset(buffer, 0, size * entry_size);
    
    return 0;
}

bool ldl_ring_write(ldl_ring_t *ring, const void *data)
{
    if (ring == NULL || data == NULL) {
        return false;
    }
    
    uint32_t next_head = (ring->head + 1) & ring->mask;
    bool overflow = false;
    
    /* Si el buffer está lleno, avanzar tail (sobreescribir más antiguo) */
    if (next_head == ring->tail) {
        ring->tail = (ring->tail + 1) & ring->mask;
        ring->overflow_count++;
        overflow = true;
    }
    
    /* Copiar datos al slot actual del head */
    uint8_t *dst = (uint8_t *)ring->buffer + (ring->head * ring->entry_size);
    memcpy(dst, data, ring->entry_size);
    
    /* Memory barrier antes de publicar el nuevo head */
    memory_barrier();
    
    ring->head = next_head;
    ring->total_written++;
    
    /* Actualizar nivel máximo de llenado */
    uint32_t current_fill = ldl_ring_count(ring);
    if (current_fill > ring->max_fill_level) {
        ring->max_fill_level = current_fill;
    }
    
    return !overflow;
}

bool ldl_ring_read(ldl_ring_t *ring, void *data)
{
    if (ring == NULL || data == NULL) {
        return false;
    }
    
    /* Buffer vacío? */
    if (ring->head == ring->tail) {
        return false;
    }
    
    /* Copiar datos del slot actual del tail */
    const uint8_t *src = (const uint8_t *)ring->buffer + (ring->tail * ring->entry_size);
    memcpy(data, src, ring->entry_size);
    
    /* Memory barrier antes de publicar el nuevo tail */
    memory_barrier();
    
    ring->tail = (ring->tail + 1) & ring->mask;
    ring->total_read++;
    
    return true;
}

uint32_t ldl_ring_peek(const ldl_ring_t *ring, void *data,
                       uint32_t max_count, uint32_t offset)
{
    if (ring == NULL || data == NULL || max_count == 0) {
        return 0;
    }
    
    uint32_t available = ldl_ring_count(ring);
    
    if (offset >= available) {
        return 0;
    }
    
    uint32_t can_read = available - offset;
    if (can_read > max_count) {
        can_read = max_count;
    }
    
    uint32_t start_idx = (ring->tail + offset) & ring->mask;
    
    for (uint32_t i = 0; i < can_read; i++) {
        uint32_t idx = (start_idx + i) & ring->mask;
        const uint8_t *src = (const uint8_t *)ring->buffer + (idx * ring->entry_size);
        uint8_t *dst = (uint8_t *)data + (i * ring->entry_size);
        memcpy(dst, src, ring->entry_size);
    }
    
    return can_read;
}

uint32_t ldl_ring_count(const ldl_ring_t *ring)
{
    if (ring == NULL) return 0;
    return (ring->head - ring->tail) & ring->mask;
}

uint32_t ldl_ring_free(const ldl_ring_t *ring)
{
    if (ring == NULL) return 0;
    return ring->size - 1 - ldl_ring_count(ring);
}

bool ldl_ring_is_empty(const ldl_ring_t *ring)
{
    return (ring != NULL) && (ring->head == ring->tail);
}

bool ldl_ring_is_full(const ldl_ring_t *ring)
{
    if (ring == NULL) return true;
    return ((ring->head + 1) & ring->mask) == ring->tail;
}

void ldl_ring_flush(ldl_ring_t *ring)
{
    if (ring == NULL) return;
    
    ring->head = 0;
    ring->tail = 0;
    memory_barrier();
}

void ldl_ring_discard(ldl_ring_t *ring, uint32_t count)
{
    if (ring == NULL) return;
    
    uint32_t available = ldl_ring_count(ring);
    if (count > available) {
        count = available;
    }
    
    ring->tail = (ring->tail + count) & ring->mask;
    ring->total_read += count;
    memory_barrier();
}

uint32_t ldl_ring_buffers_init(void)
{
    uint32_t err;
    
    err = ldl_ring_init(&g_ecg_ring, m_ecg_buffer,
                        LDL_ECG_RING_SIZE, sizeof(ldl_ecg_entry_t));
    if (err != 0) {
        NRF_LOG_ERROR("[RING] Error inicializando ring ECG");
        return err;
    }
    
    err = ldl_ring_init(&g_ppg_ring, m_ppg_buffer,
                        LDL_PPG_RING_SIZE, sizeof(ldl_ppg_entry_t));
    if (err != 0) {
        NRF_LOG_ERROR("[RING] Error inicializando ring PPG");
        return err;
    }
    
    NRF_LOG_INFO("[RING] Buffers inicializados: ECG=%d, PPG=%d muestras",
                  LDL_ECG_RING_SIZE, LDL_PPG_RING_SIZE);
    
    return 0;
}
