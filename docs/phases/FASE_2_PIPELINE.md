# Fase 2: Pipeline Fisiológico

## Objetivo
Implementar algoritmos de detección de puntos fiduciales en tiempo real para ECG (R-peaks) y PPG (pie del pulso, pico sistólico, dicrotic notch).

## Algoritmos Implementados

### 2.1 Detección de R-peaks: Pan-Tompkins Modificado

El algoritmo Pan-Tompkins (1985) es el estándar de oro para detección de QRS en tiempo real. La implementación para embedded incluye:

#### Pipeline de procesamiento:
```
ECG crudo → [Paso-Bajo] → [Paso-Alto] → [Derivativa] → [Cuadrado] → [MWI] → [Umbral adaptativo]
  500 SPS     fc≈11 Hz      fc≈5 Hz      5 puntos      |x|²          150 ms    SPKI/NPKI
                                                                                    ↓
                                                                              R-peak detectado
```

1. **Filtro Paso-Bajo** (fc ≈ 11 Hz): Elimina ruido de alta frecuencia y EMG
2. **Filtro Paso-Alto** (fc ≈ 5 Hz): Elimina baseline wander y componente DC
3. **Derivativa de 5 puntos**: Resalta pendientes rápidas (complejo QRS)
4. **Cuadrado**: Hace todos los valores positivos y amplifica picos
5. **Moving Window Integration (MWI)**: Ventana de 150 ms, suaviza la envolvente
6. **Umbrales adaptativos**: SPKI (picos de señal) y NPKI (picos de ruido) se actualizan con cada detección

#### Validaciones de robustez:
- **Período refractario**: 200 ms post-R-peak (evita doble detección en T-wave)
- **Historial RR**: Últimos 8 intervalos para validar regularidad
- **Confianza**: Basada en amplitud relativa al umbral adaptativo

### 2.2 Detección de Pie del Pulso PPG

Método basado en detección de transiciones valle-pico:

```
PPG IR crudo → [Media Móvil 8pt] → [Detección min/max] → [Transición ↓→↑] → Pie del pulso
  250 SPS        Suavizado            Local tracking        Valley detect      timestamp
```

1. **Suavizado**: Media móvil de 8 puntos para reducir ruido
2. **Tracking de extremos**: Seguimiento continuo de mínimos y máximos locales
3. **Detección de transición**: Cuando la señal pasa de descendente a ascendente
4. **Umbral adaptativo**: Se ajusta según amplitud promedio del pulso
5. **Validación**: Amplitud mínima del pulso para rechazar artefactos

### 2.3 Cálculo de PTT y PAT

```
PTT = timestamp_PPG_foot - timestamp_R_peak
PAT = timestamp_PPG_peak - timestamp_R_peak

Validación de rango fisiológico:
- PTT: 50-800 ms (central: 50-200 ms típico)
- PAT: 80-900 ms
```

La fusión temporal empareja cada R-peak con el siguiente pie de pulso PPG:

```
ECG:  ──┤R├──────────────┤R├──────────────┤R├──
         │                │                │
PPG:  ───────┤foot├──peak────┤foot├──peak────┤foot├──
         │       │        │       │        │
         └─PTT───┘        └─PTT───┘        └─PTT───┘
              └──PAT──┘        └──PAT──┘
```

## Métricas de Rendimiento
| Métrica | Objetivo |
|---------|----------|
| Sensibilidad R-peak | > 99.5% |
| Especificidad R-peak | > 99.0% |
| Detección PPG foot | > 95% |
| Latencia de procesamiento | < 2 ms por muestra |
| Rango PTT válido | 50-800 ms |

## Archivos de Código
- `processing/ldl_peak_detect.h/.c` - Detección de picos R y PPG
- `processing/ldl_temporal_fusion.h` - Fusión temporal ECG-PPG
