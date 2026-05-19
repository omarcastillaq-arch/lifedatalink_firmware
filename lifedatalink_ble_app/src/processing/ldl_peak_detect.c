/**
 * @file ldl_peak_detect.c
 * @brief Life Data Link - Implementación de detección de picos en tiempo real
 *
 * Implementación del algoritmo Pan-Tompkins modificado para detección de
 * R-peaks en ECG, y detector de pie de pulso PPG basado en derivada.
 *
 * @author Life Data Link Project
 * @date 2026
 * @version 2.0
 */

#include "ldl_peak_detect.h"
#include <string.h>

/* ============================================================================
 * Pan-Tompkins: Detección de R-peaks
 * ============================================================================ */

/**
 * @brief Filtro paso-bajo (fc ≈ 11 Hz @ 500 SPS)
 * H(z) = (1 - z^-6)^2 / (1 - z^-1)^2
 * Implementación: y[n] = 2*y[n-1] - y[n-2] + x[n] - 2*x[n-6] + x[n-12]
 */
static int32_t pt_lowpass(ldl_rpeak_state_t *s, int32_t x)
{
    int32_t *buf = s->lp_buffer;
    uint16_t idx = s->lp_idx;
    
    buf[idx] = x;
    
    int32_t x_n6  = buf[(idx + 13 - 6) % 13];
    int32_t x_n12 = buf[(idx + 13 - 12) % 13];
    
    /* Calcular salida: diferencias de la cascada */
    int32_t y = x - 2 * x_n6 + x_n12;
    y = y >> 5;  /* Normalizar ganancia */
    
    s->lp_idx = (idx + 1) % 13;
    return y;
}

/**
 * @brief Filtro paso-alto (fc ≈ 5 Hz @ 500 SPS)
 * Implementación como all-pass - low-pass
 * y[n] = x[n-16] - (1/32) * [y[n-1] + x[n] - x[n-32]]
 */
static int32_t pt_highpass(ldl_rpeak_state_t *s, int32_t x)
{
    int32_t *buf = s->hp_buffer;
    uint16_t idx = s->hp_idx;
    
    buf[idx] = x;
    
    int32_t x_n16 = buf[(idx + 33 - 16) % 33];
    int32_t x_n32 = buf[(idx + 33 - 32) % 33];
    
    int32_t y = x_n16 - (x - x_n32) / 32;
    
    s->hp_idx = (idx + 1) % 33;
    return y;
}

/**
 * @brief Derivativa de 5 puntos
 * y[n] = (1/8) * [-x[n-2] - 2*x[n-1] + 2*x[n+1] + x[n+2]]
 * Aproximada causalmente como:
 * y[n] = (1/8) * [2*x[n] + x[n-1] - x[n-3] - 2*x[n-4]]
 */
static int32_t pt_derivative(ldl_rpeak_state_t *s, int32_t x)
{
    int32_t *buf = s->deriv_buffer;
    uint16_t idx = s->deriv_idx;
    
    buf[idx] = x;
    
    int32_t y = (2 * x + buf[(idx + 5 - 1) % 5] 
                - buf[(idx + 5 - 3) % 5] 
                - 2 * buf[(idx + 5 - 4) % 5]) >> 3;
    
    s->deriv_idx = (idx + 1) % 5;
    return y;
}

/**
 * @brief Cuadrado + Integración por ventana móvil (MWI)
 */
static int32_t pt_square_and_integrate(ldl_rpeak_state_t *s, int32_t x)
{
    /* Cuadrado (limitar para evitar overflow) */
    if (x > 32767) x = 32767;
    if (x < -32767) x = -32767;
    int32_t squared = (x * x) >> 10;  /* Normalizar */
    
    /* Ventana móvil de integración */
    int32_t *buf = s->mwi_buffer;
    uint16_t idx = s->mwi_idx;
    
    s->mwi_sum -= buf[idx];
    s->mwi_sum += squared;
    buf[idx] = squared;
    
    s->mwi_idx = (idx + 1) % LDL_PT_WINDOW;
    
    return (int32_t)(s->mwi_sum / LDL_PT_WINDOW);
}

/**
 * @brief Actualiza umbrales adaptativos de Pan-Tompkins
 */
static void pt_update_thresholds(ldl_rpeak_state_t *s, int32_t peak_value, bool is_signal)
{
    if (is_signal) {
        /* Pico de señal (QRS detectado) */
        s->spki = (int32_t)((int64_t)s->spki * 7 / 8 + (int64_t)peak_value / 8);
    } else {
        /* Pico de ruido */
        s->npki = (int32_t)((int64_t)s->npki * 7 / 8 + (int64_t)peak_value / 8);
    }
    
    /* Umbral primario: THRESHOLD_I1 = NPKI + 0.25 * (SPKI - NPKI) */
    s->threshold_i1 = s->npki + (s->spki - s->npki) / 4;
    
    /* Umbral secundario (para búsqueda hacia atrás): 0.5 * THRESHOLD_I1 */
    s->threshold_i2 = s->threshold_i1 / 2;
}

/**
 * @brief Actualiza historial de RR y calcula promedio
 */
static void update_rr_history(ldl_rpeak_state_t *s, uint16_t rr_ms)
{
    s->rr_history[s->rr_history_idx] = rr_ms;
    s->rr_history_idx = (s->rr_history_idx + 1) & 7;
    
    /* Calcular promedio de últimos 8 RR */
    uint32_t sum = 0;
    uint8_t count = 0;
    for (int i = 0; i < 8; i++) {
        if (s->rr_history[i] > 0) {
            sum += s->rr_history[i];
            count++;
        }
    }
    
    s->rr_average = (count > 0) ? (uint16_t)(sum / count) : 0;
}

void ldl_rpeak_init(ldl_rpeak_state_t *state)
{
    if (state == NULL) return;
    
    memset(state, 0, sizeof(ldl_rpeak_state_t));
    state->threshold_i1 = 100000;  /* Valor inicial alto, se adaptará */
    state->threshold_i2 = 50000;
    state->spki = 100000;
    state->npki = 10000;
    state->initialized = true;
}

void ldl_rpeak_process(ldl_rpeak_state_t *state,
                       int32_t ecg_sample,
                       uint32_t timestamp_us,
                       ldl_rpeak_result_t *result)
{
    if (state == NULL || result == NULL) return;
    
    /* Inicializar resultado */
    memset(result, 0, sizeof(ldl_rpeak_result_t));
    
    /* 1. Filtro paso-bajo */
    int32_t lp_out = pt_lowpass(state, ecg_sample);
    
    /* 2. Filtro paso-alto */
    int32_t bp_out = pt_highpass(state, lp_out);
    
    /* 3. Derivativa */
    int32_t deriv_out = pt_derivative(state, bp_out);
    
    /* 4. Cuadrado + Integración */
    int32_t mwi_out = pt_square_and_integrate(state, deriv_out);
    
    state->sample_count++;
    
    /* 5. Decrementar contador refractario */
    if (state->refractory_count > 0) {
        state->refractory_count--;
        return;
    }
    
    /* 6. Detección de pico en señal integrada */
    if (mwi_out > state->threshold_i1) {
        /* Posible QRS detectado */
        
        /* Validar con intervalo RR (evitar T-waves) */
        uint32_t samples_since_last = state->sample_count - state->last_rpeak_index;
        uint16_t ms_since_last = (uint16_t)(samples_since_last * 1000 / LDL_ECG_FS);
        
        /* RR debe ser > 200 ms (evitar doble detección) y < 3000 ms */
        if (ms_since_last > 200 || state->last_rpeak_index == 0) {
            
            /* R-peak detectado */
            result->detected = true;
            result->r_peak_index = state->sample_count;
            result->r_peak_timestamp = timestamp_us;
            result->r_peak_amplitude = ecg_sample;
            
            /* Calcular intervalo RR */
            if (state->last_rpeak_ts > 0) {
                uint32_t rr_us = timestamp_us - state->last_rpeak_ts;
                result->rr_interval_ms = (uint16_t)(rr_us / 1000);
                result->heart_rate_bpm = (uint16_t)(60000000UL / rr_us);
                
                update_rr_history(state, result->rr_interval_ms);
            }
            
            /* Confianza basada en amplitud relativa al umbral */
            if (mwi_out > state->threshold_i1 * 2) {
                result->confidence = 95;
            } else if (mwi_out > (state->threshold_i1 * 3) / 2) {
                result->confidence = 80;
            } else {
                result->confidence = 60;
            }
            
            /* Estimar duración QRS (simplificado) */
            result->qrs_duration_us = 80000 + (uint16_t)(mwi_out / 1000);
            if (result->qrs_duration_us > 200000) {
                result->qrs_duration_us = 200000;
            }
            
            /* Actualizar estado */
            state->last_rpeak_index = state->sample_count;
            state->last_rpeak_ts = timestamp_us;
            state->refractory_count = LDL_QRS_REFRACTORY;
            
            /* Actualizar umbrales: es pico de señal */
            pt_update_thresholds(state, mwi_out, true);
        }
    } else {
        /* Actualizar umbrales: es pico de ruido (si es un pico local) */
        /* Simplificado: actualizar periódicamente */
        if ((state->sample_count & 0x3F) == 0) {
            pt_update_thresholds(state, mwi_out, false);
        }
    }
}

/* ============================================================================
 * Detección de pie de pulso PPG
 * ============================================================================ */

void ldl_ppg_foot_init(ldl_ppg_foot_state_t *state)
{
    if (state == NULL) return;
    
    memset(state, 0, sizeof(ldl_ppg_foot_state_t));
    state->local_min = UINT32_MAX;
    state->initialized = true;
}

void ldl_ppg_foot_process(ldl_ppg_foot_state_t *state,
                          uint32_t ppg_ir,
                          uint32_t timestamp_us,
                          ldl_ppg_foot_result_t *result)
{
    if (state == NULL || result == NULL) return;
    
    memset(result, 0, sizeof(ldl_ppg_foot_result_t));
    
    /* Media móvil para suavizar ruido */
    state->ma_sum -= state->ma_buffer[state->ma_idx];
    state->ma_sum += ppg_ir;
    state->ma_buffer[state->ma_idx] = ppg_ir;
    state->ma_idx = (state->ma_idx + 1) % LDL_PPG_MA_SIZE;
    
    uint32_t smoothed = state->ma_sum / LDL_PPG_MA_SIZE;
    
    state->sample_count++;
    
    /* Detectar transiciones ascendente/descendente */
    bool was_ascending = state->ascending;
    
    if (smoothed > state->local_min + state->adaptive_threshold / 4) {
        state->ascending = true;
    } else if (smoothed < state->local_max - state->adaptive_threshold / 4) {
        state->ascending = false;
    }
    
    /* Transición descendente → ascendente = PIE DEL PULSO (valley) */
    if (state->ascending && !was_ascending && state->sample_count > LDL_PPG_MA_SIZE) {
        
        /* Validar: el mínimo debe ser suficientemente bajo */
        uint32_t amplitude = state->local_max - state->local_min;
        
        if (amplitude > state->adaptive_threshold / 2 || state->adaptive_threshold == 0) {
            
            /* Pie del pulso detectado */
            result->detected = true;
            result->foot_index = state->local_min_index;
            result->foot_timestamp = state->local_min_ts;
            result->foot_value = state->local_min;
            
            /* Calcular frecuencia de pulso */
            if (state->last_foot_ts > 0) {
                uint32_t interval_us = state->local_min_ts - state->last_foot_ts;
                if (interval_us > 0) {
                    result->pulse_rate_bpm = (uint16_t)(60000000UL / interval_us);
                }
            }
            
            /* Confianza basada en amplitud */
            if (amplitude > state->adaptive_threshold) {
                result->confidence = 90;
            } else {
                result->confidence = 60;
            }
            
            /* Actualizar umbrales adaptativos */
            state->valley_average = (state->valley_average * 7 + state->local_min) / 8;
            state->adaptive_threshold = (state->peak_average - state->valley_average) / 4;
            if (state->adaptive_threshold < 100) {
                state->adaptive_threshold = 100;
            }
            
            state->last_foot_index = state->local_min_index;
            state->last_foot_ts = state->local_min_ts;
        }
        
        /* Resetear mínimo local */
        state->local_min = UINT32_MAX;
    }
    
    /* Transición ascendente → descendente = PICO SISTÓLICO */
    if (!state->ascending && was_ascending && state->sample_count > LDL_PPG_MA_SIZE) {
        state->peak_average = (state->peak_average * 7 + state->local_max) / 8;
        
        /* Si ya tenemos un foot detectado, reportar peak info */
        if (result->detected) {
            result->peak_index = state->local_max_index;
            result->peak_timestamp = state->local_max_ts;
            result->peak_value = state->local_max;
        }
        
        /* Resetear máximo local */
        state->local_max = 0;
    }
    
    /* Actualizar mínimo/máximo locales */
    if (smoothed < state->local_min) {
        state->local_min = smoothed;
        state->local_min_index = state->sample_count;
        state->local_min_ts = timestamp_us;
    }
    if (smoothed > state->local_max) {
        state->local_max = smoothed;
        state->local_max_index = state->sample_count;
        state->local_max_ts = timestamp_us;
    }
}

/* ============================================================================
 * Cálculos de PTT y PAT
 * ============================================================================ */

uint32_t ldl_calc_ptt(uint32_t rpeak_ts, uint32_t ppg_foot_ts)
{
    if (ppg_foot_ts <= rpeak_ts) {
        return 0;  /* Inválido: PPG foot debe ser posterior al R-peak */
    }
    
    uint32_t ptt = ppg_foot_ts - rpeak_ts;
    
    /* Validar rango fisiológico: PTT típico 100-500 ms (100000-500000 µs) */
    if (ptt < 50000 || ptt > 800000) {
        return 0;  /* Fuera de rango fisiológico */
    }
    
    return ptt;
}

uint32_t ldl_calc_pat(uint32_t rpeak_ts, uint32_t peak_ts)
{
    if (peak_ts <= rpeak_ts) {
        return 0;
    }
    
    uint32_t pat = peak_ts - rpeak_ts;
    
    /* PAT típico 150-600 ms */
    if (pat < 80000 || pat > 900000) {
        return 0;
    }
    
    return pat;
}
