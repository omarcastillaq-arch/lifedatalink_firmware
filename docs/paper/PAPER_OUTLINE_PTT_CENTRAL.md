# Outline para Paper Científico

## Título Propuesto
**"Continuous Non-Invasive Blood Pressure Estimation from Pulse Transit Time Measured at Central Arterial Sites: A Hardware-Synchronized ECG-PPG Approach Using the Life Data Link Monitor"**

### Título alternativo (español)
*"Estimación Continua No Invasiva de Presión Arterial Mediante Tiempo de Tránsito del Pulso Medido en Sitios Arteriales Centrales: Un Enfoque de ECG-PPG Sincronizado por Hardware con el Monitor Life Data Link"*

---

## Autores
- [Autor principal - Médico Intensivista / Investigador]
- [Co-autores - Ingeniería Biomédica]
- Afiliación: [Universidad / Hospital]

## Revista Target
- **Primaria**: IEEE Transactions on Biomedical Engineering (IEEE TBME)
- **Alternativas**: Physiological Measurement (IOP), Journal of Clinical Monitoring and Computing, Sensors (MDPI)
- **Conferencia**: IEEE EMBC (Engineering in Medicine and Biology Conference)

---

## Abstract (Estructura)
**Background**: La monitorización continua de presión arterial es crítica en UCI pero requiere cateterismo arterial invasivo. El PTT ofrece una alternativa no invasiva, pero la mayoría de estudios usan sitios periféricos (dedo) con correlación limitada.

**Objective**: Evaluar la viabilidad de estimar PA continuamente desde PTT medido en sitios arteriales centrales (carótida/axilar) usando sincronización ECG-PPG por hardware con resolución de microsegundos.

**Methods**: Presentamos el monitor Life Data Link con sincronización PPI del nRF52840 (TIMER2 @ 1 MHz), ADS1292R (ECG 500 SPS) y MAX30102 (PPG 250 SPS). Evaluamos en N sujetos comparando con esfigmomanómetro de referencia.

**Results**: [Pendientes de estudio clínico]

**Conclusion**: La medición de PTT en sitios centrales con sincronización por hardware ofrece una correlación superior con PA comparada con sitios periféricos, sugiriendo viabilidad para monitorización hemodinámica continua en cuidados intensivos.

---

## 1. Introduction

### 1.1 Problema clínico
- Necesidad de monitorización continua de PA en UCI
- Limitaciones del cateterismo arterial (invasivo, riesgos)
- Gap: métodos no invasivos continuos son imprecisos

### 1.2 Estado del arte - PTT para estimación de PA
- Relación fisiológica PTT-PA (Moens-Korteweg)
- Revisión de estudios previos:
  - Chen et al. (2019) - PTT dedo, R²=0.42
  - Mukkamala et al. (2015) - Review IEEE TBME
  - Ding et al. (2016) - PTT vs PAT
  - Payne et al. (2006) - PTT carotídeo
- Limitación común: sitios periféricos, sincronización por software

### 1.3 Hipótesis y contribución
- **Hipótesis**: PTT medido en arteria carótida/axilar correlaciona mejor con PA que PTT periférico, gracias a menor distensibilidad arterial y menor efecto de vasoconstricción
- **Contribución técnica**: Sistema de sincronización PPI por hardware (jitter < 2 µs) vs software (jitter 10-50 µs)
- **Contribución clínica**: Primer sistema integrado ECG-PPG para PTT central con potencial de uso en UCI

## 2. Materials and Methods

### 2.1 System Architecture
- Descripción del hardware Life Data Link
- nRF52840 + ADS1292R + MAX30102
- Diagrama de bloques del sistema

### 2.2 Hardware Synchronization
- TIMER2 @ 1 MHz con PPI capture
- Análisis de jitter y resolución temporal
- Comparación con métodos de sincronización por software

### 2.3 Signal Processing Pipeline
- Pan-Tompkins para R-peak detection
- Algoritmo de detección de pie del pulso PPG
- Cálculo de PTT y PAT
- Ventana de promediado (8 latidos)

### 2.4 Blood Pressure Estimation Models
- Modelo 1: Moens-Korteweg (BP = a/PTT² + b)
- Modelo 2: Logarítmico (BP = a×ln(PTT) + b)
- Modelo 3: Lineal con HR (BP = a×PTT + b + c×HR)
- Procedimiento de calibración individual

### 2.5 Sensor Placement
- Descripción de sitios centrales:
  - Carótida: sensor PPG reflectivo lateral al músculo ECM
  - Axilar: sensor PPG reflectivo en hueco axilar
- ECG: Lead-I estándar (RA-LA)
- Fotografías/diagramas de colocación

### 2.6 Study Protocol
- Criterios de inclusión/exclusión
- Protocolo de medición:
  1. Reposo basal (5 min)
  2. Calibración inicial con referencia
  3. Maniobra de Valsalva
  4. Cambio postural (supino → sentado)
  5. Cold pressor test (inmersión mano en agua fría)
  6. Ejercicio isométrico (handgrip)
- Referencia: Esfigmomanómetro automático validado (cada 2 min)

### 2.7 Statistical Analysis
- Bland-Altman analysis (agreement)
- Correlación de Pearson (r) y R²
- Error medio (ME) y desviación estándar (SD)
- Criterio: IEEE 1708-2014 (ME < ±5 mmHg, SD < 8 mmHg)
- Comparación entre sitios (carótida vs axilar vs dedo)

## 3. Results

### 3.1 System Performance
- Tabla: Jitter de sincronización medido
- Throughput de datos BLE
- Tasa de detección exitosa de R-peaks y PPG feet

### 3.2 PTT Characteristics by Site
- PTT medio por sitio (carótida, axilar, dedo)
- Variabilidad intra-sujeto (CV%)
- Distribución de PTT por rango de PA

### 3.3 BP Estimation Accuracy
- Bland-Altman plots (carótida, axilar, dedo)
- Tabla: ME ± SD para cada sitio y modelo
- R² para cada sitio
- Ejemplo de tracking continuo de PA vs referencia

### 3.4 Comparison of Central vs Peripheral Sites
- Gráfico de R² por sitio de medición
- Análisis estadístico de superioridad
- Subgrupo: sujetos hipertensos vs normotensos

## 4. Discussion

### 4.1 Principal Findings
- Confirmación (o no) de superioridad de sitios centrales
- Importancia de sincronización por hardware
- Modelo de estimación óptimo

### 4.2 Comparison with Literature
- Comparación con estudios previos de PTT periférico
- Comparación con otros sistemas de monitorización continua

### 4.3 Clinical Implications
- Potencial para monitorización hemodinámica en UCI
- Complemento a cateterismo arterial invasivo
- Screening de hipertensión
- Monitorización perioperatoria

### 4.4 Limitations
- Necesidad de recalibración periódica
- Sensibilidad a movimiento
- No validado en arritmias severas
- Tamaño de muestra (si es limitado)
- Sesgo de selección de sujetos

### 4.5 Future Work
- Validación en UCI con cateterismo arterial como referencia
- Implementación de modelo ML en edge (nRF52840)
- Integración con otros parámetros (impedancia, balístico)
- Estudio multicéntrico

## 5. Conclusion
Resumen de hallazgos principales y perspectiva traslacional.

## Figures (Propuestas)
1. Diagrama de bloques del sistema Life Data Link
2. Fotografía del dispositivo con sensores colocados
3. Diagrama de sincronización temporal (TIMER2 + PPI)
4. Ejemplo de señales ECG + PPG sincronizadas con PTT marcado
5. Pipeline de procesamiento de señal
6. Bland-Altman plots (carótida, axilar, dedo)
7. Tracking continuo de PA estimada vs referencia
8. Comparación de R² por sitio de medición

## Tables (Propuestas)
1. Especificaciones técnicas del sistema
2. Demografía de participantes
3. PTT medio por sitio de medición
4. Precisión de estimación (ME ± SD) por sitio y modelo
5. Comparación con estudios previos

## Referencias Clave
1. Pan & Tompkins (1985) - QRS detection
2. Mukkamala et al. (2015) - PTT BP estimation review (IEEE TBME)
3. Ding et al. (2016) - PTT vs PAT comparison
4. Payne et al. (2006) - Carotid PTT
5. Chen et al. (2019) - Wearable PTT BP
6. Moens (1878) / Korteweg (1878) - Pulse wave velocity theory
7. Poon & Zhang (2005) - PTT cuff-less BP
8. IEEE 1708-2014 - Wearable BP monitoring standard
9. Gesche et al. (2012) - PTT continuous BP
10. Kachuee et al. (2017) - ML for BP from PPG
