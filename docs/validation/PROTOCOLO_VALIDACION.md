# Protocolo de Validación - Life Data Link

## 1. Validación de Hardware

### 1.1 Timer de Sincronización
| Test | Procedimiento | Criterio |
|------|--------------|----------|
| Resolución | Generar pulsos de 1 µs, verificar captura | Error < 1 µs |
| Precisión | Comparar con osciloscopio calibrado | Error < 0.1% |
| Overflow | Ejecutar > 4295 s, verificar continuidad | Sin pérdida |
| PPI latency | Medir delay entre GPIO event y capture | < 62.5 ns (1 tick @ 16MHz) |

### 1.2 ADS1292R
| Test | Procedimiento | Criterio |
|------|--------------|----------|
| Señal test | Habilitar test signal interno (1 Hz, ±1 mV) | Amplitud ±5% |
| Ruido | Entrada cortocircuitada, medir RMS | < 5 µV RMS |
| CMRR | Señal común de 50 Hz, medir rechazo | > 100 dB |
| Lead-off | Desconectar electrodo, verificar detección | < 1 s |

### 1.3 MAX30102
| Test | Procedimiento | Criterio |
|------|--------------|----------|
| FIFO | Llenar y leer FIFO, verificar integridad | 0% pérdida |
| LED current | Medir corriente con multímetro | ±10% de configurado |
| Contacto | Colocar/retirar dedo, verificar detección | < 500 ms |

## 2. Validación de Algoritmos

### 2.1 Detección QRS (Pan-Tompkins)
- **Base de datos**: MIT-BIH Arrhythmia Database (48 registros, 30 min cada uno)
- **Métrica**: Sensibilidad y Valor Predictivo Positivo
- **Criterio**: Se > 99.5%, PPV > 99.5% (comparar con anotaciones de experto)
- **Condiciones**: Normal sinus rhythm, AFib, PVCs, ruido moderado

### 2.2 Detección PPG Foot
- **Base de datos**: CapnoBase (42 registros con ECG + PPG sincronizados)
- **Métrica**: Sensibilidad, error de timing vs anotación manual
- **Criterio**: Se > 95%, error de timing < 10 ms

### 2.3 PTT
- **Validación cruzada**: Comparar PTT medido vs referencia de osciloscopio
- **Reproducibilidad**: CV intra-sujeto < 5% en reposo
- **Rango**: Verificar detección correcta en rango 50-500 ms

## 3. Validación Clínica de cNIBP

### Protocolo (basado en IEEE 1708-2014)
1. **Sujetos**: Mínimo 30, rango de PA: 80-180 / 50-110 mmHg
2. **Referencia**: Esfigmomanómetro auscultatorio o automático validado
3. **Procedimiento**:
   - Calibrar con primera medición de referencia
   - Registrar 5 minutos en reposo
   - Provocar cambios de PA (cambio postura, Valsalva, cold pressor)
   - Tomar referencia cada 2 minutos
4. **Criterio de aceptación**:
   - Error medio (ME): < ±5 mmHg
   - Desviación estándar (SD): < 8 mmHg
   - Límites de acuerdo de Bland-Altman

### Limitaciones Conocidas
- Requiere recalibración cada 30 minutos
- Sensible a movimiento del sensor
- No validado en:
  - Arritmias severas (AFib)
  - Shock circulatorio
  - Vasoconstricción extrema
  - Niños y neonatos

## 4. Validación de Alarmas (IEC 60601-1-8)
| Test | Procedimiento | Criterio |
|------|--------------|----------|
| Latencia | Simular condición de alarma, medir delay | < 10 s (critical), < 15 s (warning) |
| False positive | 1 hora sin condiciones de alarma | 0 falsas alarmas |
| Silenciamiento | Verificar re-activación tras timeout | Re-activa en ≤ 120 s |
| Escalación | Verificar progresión Advisory→Warning→Critical | Automática si empeora |
