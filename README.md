# Life Data Link - Firmware v2.0

## Monitor Multimodal de Signos Vitales · Arquitectura Clínica

<p align="center">
  <strong>ECG + PPG sincronizados con precisión de microsegundos para estimación de PTT/PAT y presión arterial continua</strong>
</p>

---

### Descripción General

Life Data Link (LDL) es un monitor multimodal de signos vitales diseñado para captura simultánea de **ECG** (ADS1292R, 500 SPS) y **PPG** (MAX30102, 250 SPS) con sincronización temporal por hardware a resolución de **1 microsegundo** usando el timer dedicado TIMER2 del nRF52840.

La sincronización precisa permite el cálculo de **Pulse Transit Time (PTT)** y **Pulse Arrival Time (PAT)** latido a latido, habilitando la estimación continua y no invasiva de presión arterial (**cNIBP**) — especialmente desde **sitios centrales** (carótida, axilar) donde la correlación PTT-BP es significativamente superior a sitios periféricos.

### Características Principales

| Parámetro | Especificación |
|-----------|---------------|
| **MCU** | nRF52840 (ARM Cortex-M4F, 64 MHz) |
| **ECG AFE** | ADS1292R (TI), 24-bit, 2 canales |
| **ECG Sample Rate** | 500 SPS (configurable 125-8000) |
| **PPG Sensor** | MAX30102 (Maxim), Red 660nm + IR 880nm |
| **PPG Sample Rate** | 250 SPS (configurable 50-3200) |
| **PPG Resolución** | 18-bit ADC |
| **Sincronización** | TIMER2 @ 1 MHz, PPI hardware capture |
| **Resolución temporal** | 1 µs (sin jitter de software) |
| **Conectividad** | BLE 5.0, MTU 247 bytes |
| **Potencia** | Optimizado para batería (modo sleep entre muestras) |

---

### Arquitectura del Firmware

```
┌─────────────────────────────────────────────────────────────────┐
│                     CAPA DE APLICACIÓN                          │
│  ┌──────────────┐  ┌──────────────┐  ┌───────────────────────┐ │
│  │   Alarmas    │  │  Fusión      │  │  Servicio BLE LDL     │ │
│  │  Clínicas    │  │  Temporal    │  │  (ECG/PPG/Vitals/     │ │
│  │  (IEC 60601) │  │  ECG-PPG     │  │   Alarms/Config)      │ │
│  └──────┬───────┘  └──────┬───────┘  └───────────┬───────────┘ │
│         │                 │                       │             │
│  ┌──────┴─────────────────┴───────────────────────┴──────────┐  │
│  │              CAPA DE PROCESAMIENTO                        │  │
│  │  ┌─────────────┐  ┌─────────┐  ┌────────────┐           │  │
│  │  │ Pan-Tompkins│  │PTT/PAT  │  │ cNIBP      │           │  │
│  │  │ (R-peak)    │  │Cálculo  │  │ Estimación │           │  │
│  │  └──────┬──────┘  └────┬────┘  └─────┬──────┘           │  │
│  │  ┌──────┴──────┐       │       ┌─────┴──────┐           │  │
│  │  │ PPG Foot    │       │       │ Morfología │           │  │
│  │  │ Detection   │───────┘       │ del Pulso  │           │  │
│  │  └─────────────┘               └────────────┘           │  │
│  └──────────────────────────────────────────────────────────┘  │
│                                                                 │
│  ┌──────────────────────────────────────────────────────────┐  │
│  │              CAPA DE DRIVERS / HAL                        │  │
│  │  ┌──────────┐  ┌───────────┐  ┌────────────┐            │  │
│  │  │ ADS1292R │  │ MAX30102  │  │ Sync Timer │            │  │
│  │  │ (SPI)    │  │ (I2C)     │  │ (TIMER2+   │            │  │
│  │  │ 500 SPS  │  │ 250 SPS   │  │  PPI+GPIOTE)│           │  │
│  │  └────┬─────┘  └─────┬─────┘  └──────┬─────┘            │  │
│  │       │               │               │                   │  │
│  │  ┌────┴───────────────┴───────────────┴────────────────┐ │  │
│  │  │          Ring Buffers Fisiológicos                   │ │  │
│  │  │     ECG: 1024 muestras (~2s)  PPG: 512 (~2s)       │ │  │
│  │  └─────────────────────────────────────────────────────┘ │  │
│  └──────────────────────────────────────────────────────────┘  │
│                                                                 │
│  ┌──────────────────────────────────────────────────────────┐  │
│  │              nRF52840 SoftDevice (BLE Stack)              │  │
│  └──────────────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────────────┘
```

### Estructura del Código

```
lifedatalink_ble_app/
├── src/
│   ├── main.cpp                      # Entry point y loop principal
│   ├── LED.cpp / LED.h               # Control de LEDs de estado
│   │
│   ├── drivers/                      # Capa de abstracción de hardware
│   │   ├── ldl_sync_timer.h/.c       # Timer de sincronización (TIMER2 @ 1MHz)
│   │   ├── ldl_ads1292r.h/.c         # Driver completo ADS1292R (ECG)
│   │   ├── ldl_max30102.h/.c         # Driver completo MAX30102 (PPG)
│   │   └── ldl_ring_buffer.h/.c      # Buffers circulares fisiológicos
│   │
│   ├── processing/                   # Pipeline de procesamiento de señal
│   │   ├── ldl_peak_detect.h/.c      # Detección R-peak (Pan-Tompkins) + PPG foot
│   │   ├── ldl_cnibp.h              # Estimación continua de presión arterial
│   │   └── ldl_temporal_fusion.h     # Fusión temporal ECG-PPG
│   │
│   ├── clinical/                     # Módulos clínicos
│   │   └── ldl_alarms.h             # Sistema de alarmas (IEC 60601-1-8)
│   │
│   └── ble_services/                 # Servicios BLE personalizados
│       └── ldl_ble_packet.h          # Formato de paquetes BLE optimizado
│
├── config/
│   └── sdk_config.h                  # Configuración del nRF5 SDK
│
├── armgcc/
│   ├── Makefile                      # Build system
│   └── lifedatalink_ble_app_gcc_nrf52.ld  # Linker script
│
docs/
├── phases/                           # Documentación por fase
│   ├── FASE_1_ESTABILIDAD.md
│   ├── FASE_2_PIPELINE.md
│   ├── FASE_3_CNIBP.md
│   ├── FASE_3_5_MORFOLOGIA.md
│   ├── FASE_4_ALARMAS.md
│   ├── FASE_5_UI_UX.md
│   ├── FASE_6_SEGURIDAD.md
│   └── FASE_7_IA.md
│
├── algorithms/                       # Documentación de algoritmos
│   └── ALGORITMOS_PROCESAMIENTO.md
│
├── validation/                       # Protocolos de validación
│   └── PROTOCOLO_VALIDACION.md
│
├── hardware/                         # Especificaciones de hardware
│   └── ESPECIFICACIONES_HARDWARE.md
│
└── paper/                            # Outline para paper científico
    └── PAPER_OUTLINE_PTT_CENTRAL.md
```

---

### Fases del Desarrollo

| Fase | Nombre | Estado | Descripción |
|------|--------|--------|-------------|
| 1 | Estabilidad de Adquisición | ✅ Implementado | ECG 500 SPS + PPG 250 SPS + Sync Timer + BLE |
| 2 | Pipeline Fisiológico | ✅ Implementado | Pan-Tompkins R-peak + PPG foot + PTT/PAT |
| 3 | cNIBP Experimental | ✅ Implementado | Estimación de PA por PTT (Moens-Korteweg) |
| 3.5 | Características Morfológicas | ✅ Diseñado | Análisis de onda de pulso PPG |
| 4 | Alarmas Clínicas | ✅ Diseñado | Sistema IEC 60601-1-8 |
| 5 | UI/UX Clínico | 📋 Especificado | Diseño de interfaz clínica |
| 6 | Seguridad Biomédica | 📋 Especificado | Validación y seguridad |
| 7 | IA Fisiológica | 📋 Especificado | Machine learning para pronóstico |

### Concepto Innovador: PTT desde Sitios Centrales

La innovación principal de Life Data Link es la medición de PTT desde **sitios centrales** (carótida y axilar) en lugar de sitios periféricos (dedo). Las arterias centrales:

1. **Menor distensibilidad**: Responden de forma más directa a cambios de presión
2. **Menor efecto de vasoconstricción periférica**: Menos interferencia simpática
3. **Correlación PTT-BP superior**: R² > 0.7 vs < 0.5 en sitios periféricos
4. **Relevancia clínica UCI**: Monitorización hemodinámica en pacientes críticos

```
Posición de sensores:

         ┌─── ECG Electrodo (tórax)
         │
    ┌────┤
    │    │    ┌─── PPG Carótida (sensor en cuello)
    │    └────┤
    │         │
    ○ Corazón │   PTT = t_PPG_foot - t_R_peak
    │         │
    │    ┌────┤
    │    │    └─── PPG Axilar (sensor en axila)
    └────┤
         │
         └─── Distancia corta = PTT central
              (50-150 ms típico)
```

### Compilación

#### Requisitos
- [nRF5 SDK 17.1.0](https://www.nordicsemi.com/Products/Development-software/nRF5-SDK)
- [ARM GCC Toolchain](https://developer.arm.com/tools-and-software/open-source-software/developer-tools/gnu-toolchain)
- [nRF Command Line Tools](https://www.nordicsemi.com/Products/Development-tools/nRF-Command-Line-Tools)

#### Compilar
```bash
cd lifedatalink_ble_app/armgcc
make
```

#### Flash
```bash
# Flash SoftDevice (solo primera vez)
nrfjprog --program s140_nrf52_7.2.0_softdevice.hex --chiperase
# Flash aplicación
make flash
```

### Licencia

MIT License - Copyright (c) 2020-2026 Life Data Link / Horizon Medical

### Repositorios Relacionados

- [LDL1A](https://github.com/jgrana2/LDL1A) - Hardware PCB revision A
- [LDL1B](https://github.com/jgrana2/LDL1B) - Hardware PCB revision B
- [LDL1A-DevKit](https://github.com/jgrana2/LDL1A-DevKit) - Kit de desarrollo y validación

---

*Proyecto desarrollado por un equipo de ingeniería biomédica y medicina intensiva para investigación en monitorización hemodinámica continua.*
