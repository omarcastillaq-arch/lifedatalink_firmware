# Fase 3: cNIBP Experimental - Estimación Continua de Presión Arterial

## ⚠️ Advertencia Clínica
**Este módulo es EXPERIMENTAL y NO está validado clínicamente. Los valores de cNIBP son estimaciones que requieren calibración periódica contra un esfigmomanómetro validado. NO usar para decisiones clínicas sin validación independiente.**

## Fundamento Fisiológico

### Relación PTT-Presión Arterial
La velocidad de onda de pulso (PWV) en una arteria depende de la rigidez de la pared arterial, que a su vez depende de la presión transmural (ley de Moens-Korteweg):

```
PWV = √(E·h / ρ·d)

Donde:
  E = Módulo elástico incremental de la pared arterial
  h = Espesor de la pared
  ρ = Densidad de la sangre (~1060 kg/m³)
  d = Diámetro interno del vaso
```

Como `PTT = L / PWV` (L = distancia entre sitios de medición):

```
PTT ∝ 1/√BP → BP ∝ 1/PTT²
```

### Modelos de Estimación Implementados

#### Modelo 1: Moens-Korteweg (físico)
```
BP = a / PTT² + b
```
Requiere 2+ puntos de calibración para ajustar `a` y `b`.

#### Modelo 2: Logarítmico (empírico)
```
BP = a × ln(PTT) + b
```
Mejor ajuste empírico reportado en la literatura.

#### Modelo 3: Lineal con HR (multiparamétrico)
```
BP = a × PTT + b + c × HR
```
Incluye frecuencia cardíaca como co-variable para mejorar la estimación.

### Ventaja de Sitios Centrales
La innovación de LDL es medir PTT en **arterias centrales** (carótida/axilar):

| Sitio | Distancia típica | PTT típico | R² reportado |
|-------|------------------|------------|-------------|
| Dedo (periférico) | 100-130 cm | 200-400 ms | 0.3-0.5 |
| Carótida (central) | 15-25 cm | 50-120 ms | 0.6-0.8 |
| Axilar (central) | 25-40 cm | 80-150 ms | 0.5-0.7 |

## Proceso de Calibración

1. Medir PA con esfigmomanómetro de referencia
2. Registrar PTT y HR simultáneos (promedio de 8 latidos)
3. Almacenar punto de calibración con timestamp
4. Con 2+ puntos: ajustar coeficientes del modelo
5. Re-calibrar cada 30 minutos o ante cambios hemodinámicos

## Archivos de Código
- `processing/ldl_cnibp.h` - Estimador cNIBP completo
- `processing/ldl_temporal_fusion.h` - Integración con pipeline
