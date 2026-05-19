# Fase 6: Seguridad Biomédica

## Estándares Aplicables
- **IEC 62304**: Software de dispositivo médico - Procesos del ciclo de vida
- **IEC 60601-1**: Equipos electromédicos - Requisitos generales de seguridad
- **IEC 60601-1-8**: Alarmas
- **IEC 62366**: Ingeniería de usabilidad
- **ISO 14971**: Gestión de riesgos de dispositivos médicos

## Clasificación de Riesgo
- **Clase**: IIa (UE MDR) / Class II (FDA)
- **Justificación**: Dispositivo de monitoreo no invasivo con función de alarma
- **Software safety class**: B (IEC 62304) - Posible lesión grave

## Validación de Software

### Pruebas Unitarias Requeridas
1. Sincronización de timer: Verificar resolución de 1 µs
2. Comunicación SPI con ADS1292R: ID check, lectura/escritura de registros
3. Comunicación I2C con MAX30102: Part ID, configuración FIFO
4. Ring buffer: Overflow, underflow, lectura/escritura concurrente
5. Pan-Tompkins: Sensibilidad/especificidad con bases de datos estándar
6. PTT: Rango fisiológico, manejo de overflow de timer

### Bases de Datos de Validación
- **MIT-BIH Arrhythmia Database**: Para validar detección QRS
- **PhysioNet PPG Dataset**: Para validar detección de pulso
- **CapnoBase**: ECG + PPG sincronizados

### Protocolo de Validación cNIBP
1. Comparar con esfigmomanómetro validado (mínimo 30 sujetos)
2. Criterio: IEEE 1708-2014 (MAE < 5 mmHg, SD < 8 mmHg)
3. Evaluar en reposo y durante cambios hemodinámicos
4. Documentar limitaciones y condiciones de uso

## Gestión de Riesgos (ISO 14971)

### Riesgos Identificados
| Riesgo | Severidad | Probabilidad | Mitigación |
|--------|-----------|-------------|------------|
| Lectura errónea de PA | Seria | Moderada | Indicador de confianza, alarma de recalibración |
| Alarma tardía | Grave | Baja | Timer de watchdog, verificación periódica |
| Lead-off no detectado | Moderada | Baja | Detección DC + umbral adaptativo |
| Interferencia EMI | Moderada | Moderada | Filtrado de señal, blindaje PCB |
| Pérdida de datos BLE | Moderada | Moderada | Ring buffer, retransmisión |
