# Fase 5: UI/UX Clínico

## Principios de Diseño
1. **Legibilidad a distancia**: Valores grandes, contrastes altos
2. **Priorización visual**: Lo más urgente más visible
3. **Consistencia con monitores clínicos**: Colores estándar
4. **Mínima interacción**: Automatización de configuración

## Colores Estándar (ISO 60601)
- **Verde**: ECG / Frecuencia cardíaca
- **Cian/Azul**: SpO2 / Pletismografía
- **Rojo**: Presión arterial / Alarmas
- **Amarillo**: Advertencias
- **Blanco**: Texto general

## Layout Propuesto (App Companion)
```
┌─────────────────────────────────────────┐
│  [≡]  LIFE DATA LINK    🔋 85%  📶 BLE │
├─────────────────────────────────────────┤
│                                         │
│  ╔══════════════════════════════════╗   │
│  ║  ECG ──────────────────────────  ║   │
│  ║  ~~~~~~╱╲~~~~~~╱╲~~~~~~╱╲~~~~~  ║   │
│  ╚══════════════════════════════════╝   │
│                                         │
│  ┌──────────┐  ┌──────────┐            │
│  │ ♥ HR     │  │ SpO2     │            │
│  │  72 bpm  │  │  98 %    │            │
│  └──────────┘  └──────────┘            │
│                                         │
│  ┌──────────┐  ┌──────────┐            │
│  │ PA est.  │  │ PTT      │            │
│  │ 120/80   │  │ 185 ms   │            │
│  │ (exp.)   │  │          │            │
│  └──────────┘  └──────────┘            │
│                                         │
│  PPG ═══════════════════════════════   │
│  ~~~~~~~~~~╱~╲~~~~╱~╲~~~~╱~╲~~~~~~~   │
└─────────────────────────────────────────┘
```

## Indicadores de Confianza
- **Verde**: Confianza > 80% (fiable)
- **Amarillo**: Confianza 50-80% (usar con precaución)
- **Rojo**: Confianza < 50% (no fiable, verificar sensores)
