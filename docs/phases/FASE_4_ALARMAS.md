# Fase 4: Sistema de Alarmas Clínicas

## Estándar de Referencia
IEC 60601-1-8: Requisitos generales para alarmas de equipos electromédicos.

## Niveles de Alarma

| Nivel | Prioridad | Ejemplo | Respuesta |
|-------|-----------|---------|-----------|
| CRITICAL | Alta | Asistolia, SpO2 < 85% | Inmediata |
| WARNING | Media | HR < 50, SpO2 < 90% | Pronta |
| ADVISORY | Baja | Lead-off intermitente | Cuando sea posible |
| INFO | — | Calibración vencida | Informativa |

## Umbrales por Defecto (Adulto)

| Parámetro | Critical Low | Warning Low | Warning High | Critical High |
|-----------|-------------|-------------|-------------|--------------|
| HR (bpm) | < 30 | < 50 | > 120 | > 180 |
| SpO2 (%) | < 85 | < 90 | — | — |
| Sistólica (mmHg) | < 70 | < 90 | > 160 | > 200 |
| Diastólica (mmHg) | — | < 50 | > 100 | > 120 |
| Resp (rpm) | < 6 | < 10 | > 30 | > 40 |

## Lógica de Alarmas
1. **Delay configurable**: Antes de activar (anti-bouncing, típico 5-10s)
2. **Silenciamiento temporal**: Máximo 120 segundos (IEC 60601-1-8)
3. **Escalación**: Advisory → Warning → Critical si empeora
4. **Auto-resolución**: Se desactiva cuando el parámetro vuelve a rango normal
5. **Historial**: Últimas 16 alarmas con timestamps

## Archivos
- `clinical/ldl_alarms.h` - Sistema de alarmas completo
- `ble_services/ldl_ble_packet.h` - `ldl_pkt_alarm_t`
