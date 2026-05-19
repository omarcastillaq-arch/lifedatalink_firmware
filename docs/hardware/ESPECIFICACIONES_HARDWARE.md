# Especificaciones de Hardware - Life Data Link

## Componentes Principales

### MCU: nRF52840 (Nordic Semiconductor)
| Parámetro | Valor |
|-----------|-------|
| Core | ARM Cortex-M4F @ 64 MHz |
| Flash | 1 MB |
| RAM | 256 KB |
| FPU | Sí (single precision) |
| ADC | 12-bit SAR, 8 canales |
| SPI | 4x SPIM (hasta 32 MHz) |
| I2C | 2x TWIM (hasta 400 kHz) |
| Timers | 5x 32-bit (TIMER0-4) |
| PPI | 20 canales (Programmable Peripheral Interconnect) |
| GPIOTE | 8 canales |
| BLE | 5.0, Long Range, 2 Mbps |
| Alimentación | 1.7 - 5.5 V |

### ECG AFE: ADS1292R (Texas Instruments)
| Parámetro | Valor |
|-----------|-------|
| Canales | 2 (simultáneos) |
| Resolución | 24 bits |
| Data Rate | 125 - 8000 SPS |
| PGA | 1x, 2x, 3x, 4x, 6x, 8x, 12x |
| Ruido | 7 µVpp (150 Hz BW) |
| CMRR | -105 dB |
| Referencia | 2.42 V interna |
| Interfaz | SPI (hasta 4 MHz) |
| Features | Lead-off detection, RLD, respiración |
| Alimentación | 2.7 - 5.25 V |
| Consumo | 335 µA (ambos canales) |

### PPG: MAX30102 (Maxim/Analog Devices)
| Parámetro | Valor |
|-----------|-------|
| LEDs | Red (660 nm) + IR (880 nm) |
| Fotodetector | Integrado |
| ADC | 18 bits |
| Sample Rate | 50 - 3200 SPS |
| LED Current | 0 - 50 mA (paso 0.2 mA) |
| FIFO | 32 muestras |
| Interfaz | I2C (hasta 400 kHz) |
| Dirección I2C | 0x57 (fija) |
| Alimentación | 1.7V (core) + 3.3V (LED) |
| Consumo | 600 µA (SpO2 mode) + LED |

## Conexiones de Hardware

### Pinout nRF52840 → ADS1292R (SPI)
| Pin nRF52840 | Pin ADS1292R | Función |
|-------------|-------------|---------|
| P0.26 | DIN | SPI MOSI |
| P0.27 | DOUT | SPI MISO |
| P0.25 | SCLK | SPI Clock |
| P0.24 | CS | Chip Select (activo bajo) |
| P0.14 | DRDY | Data Ready (activo bajo) |
| P0.28 | START | Start conversión |
| P0.29 | RESET | Reset (activo bajo) |

### Pinout nRF52840 → MAX30102 (I2C)
| Pin nRF52840 | Pin MAX30102 | Función |
|-------------|-------------|---------|
| P0.20 | SDA | I2C Data |
| P0.21 | SCL | I2C Clock |
| P0.15 | INT | Interrupt (activo bajo) |

### Asignación de Recursos nRF52840
| Recurso | Uso |
|---------|-----|
| SPIM0 | ADS1292R (ECG) |
| TWIM1 | MAX30102 (PPG) |
| TIMER2 | Sincronización (1 MHz, 32-bit) |
| GPIOTE CH0 | DRDY del ADS1292R |
| GPIOTE CH1 | INT del MAX30102 |
| PPI CH0 | GPIOTE[0] → TIMER2 CC[0] |
| PPI CH1 | GPIOTE[1] → TIMER2 CC[1] |

## Sensores Centrales: Consideraciones de Diseño

### PPG en Carótida
- **Tipo de sensor**: Reflectancia (LEDs + PD en el mismo lado)
- **Contacto**: Sensor flexible con adhesivo médico hipoalergénico
- **Presión de contacto**: 5-20 mmHg (suficiente para señal, sin ocluir)
- **Humedad**: Encapsulado IP67 mínimo (sudoración cervical)
- **Cable**: Flexible, blindado, longitud < 50 cm
- **Fijación**: Banda adhesiva con ventana óptica transparente

### PPG en Axilar
- **Tipo de sensor**: Reflectancia
- **Desafíos**: Alta humedad, movimiento del brazo
- **Solución mecánica**: Clip con resorte y padding de silicona
- **Humedad**: Coating conformal + sellado perimetral
- **Artefactos**: Mayor susceptibilidad a movimiento que carótida

### Protección contra Humedad
| Nivel | Protección | Aplicación |
|-------|-----------|------------|
| PCB | Conformal coating (acrílico o silicona) | Todas las PCBs |
| Sensor | Encapsulado con ventana óptica sellada | PPG carótida/axilar |
| Conectores | IP67 o superiores | Cables de sensores |
| Electrodos ECG | Gel conductor + adhesivo sellante | Tórax |
