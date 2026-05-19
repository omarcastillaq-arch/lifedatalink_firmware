# Algoritmos de Procesamiento de Señal - Life Data Link

## 1. Pan-Tompkins para Detección de R-peaks

### Referencia
Pan, J., & Tompkins, W.J. (1985). "A Real-Time QRS Detection Algorithm." IEEE Transactions on Biomedical Engineering, BME-32(3), 230-236.

### Pipeline (implementado en `ldl_peak_detect.c`)

```
Señal ECG cruda (500 SPS)
         │
         ▼
┌──────────────────┐
│ Filtro Paso-Bajo │  fc ≈ 11 Hz
│ H(z) = (1-z⁻⁶)²/│  Elimina ruido HF, EMG
│       (1-z⁻¹)²  │
└────────┬─────────┘
         │
         ▼
┌──────────────────┐
│ Filtro Paso-Alto │  fc ≈ 5 Hz
│ All-pass - LP    │  Elimina baseline wander
└────────┬─────────┘
         │
         ▼
┌──────────────────┐
│ Derivativa 5pt   │  y[n] = (2x[n]+x[n-1]-x[n-3]-2x[n-4])/8
│                  │  Resalta pendientes rápidas (QRS)
└────────┬─────────┘
         │
         ▼
┌──────────────────┐
│ Cuadrado         │  y[n] = x[n]² / 1024
│                  │  Positivo + amplifica picos
└────────┬─────────┘
         │
         ▼
┌──────────────────┐
│ MWI (150 ms)     │  Integración por ventana móvil
│ 75 muestras      │  Suaviza envolvente del QRS
└────────┬─────────┘
         │
         ▼
┌──────────────────┐
│ Umbral Adaptativo│  THRESHOLD = NPKI + 0.25*(SPKI-NPKI)
│ + Período refr.  │  Refractario: 200 ms
└────────┬─────────┘
         │
         ▼
    R-peak detectado
    (timestamp µs)
```

### Actualización de Umbrales
```
Si pico es señal (QRS):
  SPKI = 0.875 × SPKI + 0.125 × peak_value

Si pico es ruido:
  NPKI = 0.875 × NPKI + 0.125 × peak_value

THRESHOLD_I1 = NPKI + 0.25 × (SPKI - NPKI)
THRESHOLD_I2 = 0.5 × THRESHOLD_I1
```

## 2. Detección de Pie del Pulso PPG

### Método: Transición Valle-Pico con Umbral Adaptativo

```
PPG IR (250 SPS) → [MA filter 8pt] → [Track min/max] → [Detect ↓→↑] → Foot
```

1. Media móvil de 8 puntos para suavizar
2. Seguimiento continuo de mínimo y máximo locales
3. Detección de transición descendente → ascendente
4. Validación: amplitud del pulso > umbral adaptativo/2
5. Umbral se actualiza: `threshold = (peak_avg - valley_avg) / 4`

## 3. Cálculo de PTT/PAT

```
PTT = timestamp_PPG_foot - timestamp_R_peak  [µs]
PAT = timestamp_PPG_peak - timestamp_R_peak  [µs]

Validación fisiológica:
  PTT central (carótida): 50,000 - 200,000 µs (50-200 ms)
  PTT periférico (dedo):  150,000 - 500,000 µs (150-500 ms)
  PAT:                    80,000 - 900,000 µs (80-900 ms)
```

## 4. Estimación cNIBP

### Modelo Moens-Korteweg
```
BP_sys = a_sys / PTT² + b_sys
BP_dia = a_dia / PTT² + b_dia

Calibración (mínimo 2 puntos):
  Resolver sistema de ecuaciones para (a, b)
```

### Modelo Logarítmico
```
BP_sys = a_sys × ln(PTT) + b_sys
BP_dia = a_dia × ln(PTT) + b_dia
```

### Confianza de Estimación
La confianza se calcula como:
```
confidence = base_confidence × age_factor × ptt_quality

base_confidence = f(num_cal_points, model_R²)
age_factor = max(0.3, 1.0 - (tiempo_desde_calibración / validity_period))
ptt_quality = f(varianza_PTT_últimos_8_latidos)
```

## 5. Fusión Temporal ECG-PPG

### Emparejamiento R-peak ↔ PPG Foot
```
Para cada R-peak detectado:
  1. Almacenar en cola de pendientes (max 4)
  2. Al detectar PPG foot:
     a. Buscar R-peak más reciente en cola
     b. Calcular PTT = foot_ts - rpeak_ts
     c. Validar rango fisiológico
     d. Si válido: alimentar estimador cNIBP
  3. Timeout: descartar R-peaks no emparejados > 800 ms
```
