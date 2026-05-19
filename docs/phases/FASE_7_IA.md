# Fase 7: IA Fisiológica

## Visión
Aplicar técnicas de inteligencia artificial para mejorar la interpretación de señales fisiológicas y habilitar pronóstico temprano de deterioro clínico.

## Aplicaciones Planificadas

### 7.1 Mejora de Estimación de PA con ML
- **Modelo**: Red neuronal (MLP o LSTM pequeña) ejecutable en edge (nRF52840)
- **Inputs**: PTT, PAT, HR, morfología PPG (6-10 features)
- **Output**: Sistólica/Diastólica estimada
- **Ventaja sobre modelo físico**: Captura no-linealidades individuales
- **Limitación edge**: Modelo debe ser < 50 KB (flash) y < 10 ms inferencia

### 7.2 Detección de Arritmias
- **Clasificación**: Normal, AFib, Bradicardia, Taquicardia, Extrasístoles
- **Modelo**: CNN 1D sobre ventana de 10 segundos de ECG
- **Implementación**: TensorFlow Lite Micro en nRF52840

### 7.3 Predicción de Deterioro (Early Warning Score)
- **Concepto**: Combinar tendencias de HR, SpO2, PA, HRV para score de riesgo
- **Modelo**: Gradient boosting o regresión logística (ejecutable en edge)
- **Horizonte de predicción**: 30-60 minutos antes del evento

### 7.4 Calidad de Señal Automática (SQI)
- **ECG SQI**: Detectar artefactos de movimiento, EMG, baseline wander
- **PPG SQI**: Detectar artefactos de movimiento, luz ambiental, mal contacto
- **Acción**: Ajustar confianza de métricas derivadas según SQI

## Consideraciones de Edge AI
| Constraint | nRF52840 |
|-----------|----------|
| Flash disponible | ~512 KB (tras SoftDevice) |
| RAM disponible | ~128 KB |
| FPU | Sí (Cortex-M4F) |
| Inferencia target | < 10 ms |
| Framework | TFLite Micro / CMSIS-NN |

## Datos de Entrenamiento
- MIMIC-III Waveform Database (PhysioNet)
- MIT-BIH Arrhythmia Database
- Datos propios del proyecto LDL (tras validación ética)
