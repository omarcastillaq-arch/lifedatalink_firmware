# Fase 1: Estabilidad de Adquisición

## Objetivo
Establecer una base sólida de adquisición de datos fisiológicos con sincronización temporal de hardware precisa entre ECG y PPG.

## Componentes Implementados

### 1.1 ECG - ADS1292R (500 SPS)
- **Interfaz**: SPI a 4 MHz (SPIM0 del nRF52840)
- **Configuración clínica**:
  - Data rate: 500 SPS (óptimo para morfología QRS)
  - PGA: Ganancia x6 (rango ±3.3 mV, resolución ~0.4 µV/LSB)
  - Referencia interna: 2.42V
  - Lead-off detection: DC, 6 nA
  - Right Leg Drive: Habilitado (reducción de modo común)
- **Decodificación**: 3 bytes por canal (24-bit, complemento a 2) → int32_t con extensión de signo
- **Conversión a voltaje**: `V_mV = (raw × 2.42 × 1000) / (2²³ × 6)`

### 1.2 PPG - MAX30102 (250 SPS)
- **Interfaz**: I2C a 400 kHz (Fast Mode, TWIM1)
- **Modo**: SpO2 (LEDs Red 660nm + IR 880nm alternados)
- **Configuración**:
  - Sample rate: 250 SPS
  - ADC: 18-bit (máxima resolución)
  - Pulse width: 411 µs
  - LED currents: 7.0 mA (Red e IR, ajustable dinámicamente)
  - FIFO: Rollover habilitado, interrupt a 17 muestras

### 1.3 Sincronización por Hardware (TIMER2 + PPI)
La sincronización es el componente más crítico para PTT. Se implementa enteramente en hardware:

```
         DRDY (ADS1292R)              INT (MAX30102)
              │                            │
              ▼                            ▼
    ┌─────────────────┐          ┌─────────────────┐
    │  GPIOTE CH0     │          │  GPIOTE CH1     │
    │  (flanco bajada)│          │  (flanco bajada) │
    └────────┬────────┘          └────────┬────────┘
             │ PPI CH0                     │ PPI CH1
             ▼                             ▼
    ┌─────────────────────────────────────────────┐
    │           TIMER2 @ 1 MHz (32-bit)           │
    │                                             │
    │    CC[0] ← capture ECG    CC[1] ← capture PPG    │
    │                                             │
    │    Resolución: 1 µs                         │
    │    Overflow: ~4295 segundos                  │
    └─────────────────────────────────────────────┘
```

**Ventaja**: El timestamp se captura por hardware (PPI) en el exacto momento del flanco, sin depender del tiempo de ejecución de la ISR. Esto elimina el jitter de software (~10-50 µs) que degradaría la medición de PTT.

### 1.4 Ring Buffers Fisiológicos
- **ECG**: 1024 entradas × 14 bytes = ~14 KB (~2 segundos a 500 SPS)
- **PPG**: 512 entradas × 14 bytes = ~7 KB (~2 segundos a 250 SPS)
- **Implementación**: Lock-free (single producer ISR → single consumer main loop)
- **Overflow**: Sobreescritura del más antiguo con contador de overflows

### 1.5 Paquetes BLE Optimizados
- **MTU**: 247 bytes (BLE 4.2+)
- **Compresión de timestamps**: Primer timestamp absoluto (32-bit), resto como deltas de 8-bit
- **Paquete ECG**: Header(4) + base_ts(4) + meta(2) + 20×(3+1) = 90 bytes → ~25 paquetes/s
- **Paquete PPG**: Header(4) + base_ts(4) + meta(2) + 10×(5+1) = 70 bytes → ~25 paquetes/s
- **Paquete Vitals**: 32 bytes, 1/segundo

## Métricas de Rendimiento Esperadas
| Métrica | Objetivo | Notas |
|---------|----------|-------|
| Jitter de timestamp ECG | < 2 µs | Captura PPI por hardware |
| Jitter de timestamp PPG | < 2 µs | Captura PPI por hardware |
| Throughput BLE ECG | 30 KB/s | 20 muestras × 4 bytes × 25 pkt/s |
| Pérdida de muestras | < 0.01% | Ring buffer de 2s |
| Latencia ISR → Ring buffer | < 5 µs | Copia directa en ISR |

## Archivos de Código
- `drivers/ldl_sync_timer.h/.c` - Timer de sincronización
- `drivers/ldl_ads1292r.h/.c` - Driver ADS1292R
- `drivers/ldl_max30102.h/.c` - Driver MAX30102
- `drivers/ldl_ring_buffer.h/.c` - Buffers circulares
- `ble_services/ldl_ble_packet.h` - Formato de paquetes BLE
