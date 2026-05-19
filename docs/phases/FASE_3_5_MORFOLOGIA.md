# Fase 3.5: Características Morfológicas del Pulso

## Objetivo
Extraer características morfológicas de las ondas ECG y PPG para proporcionar contexto hemodinámico adicional más allá del PTT.

## Características Extraídas

### Del ECG
- **Amplitud R-peak**: Indicador de volumen conductor y posición de electrodos
- **Duración QRS**: Normal 80-120 ms; prolongado sugiere conducción anormal
- **Intervalo RR y variabilidad**: HRV como proxy de tono autonómico
- **Segmento ST**: Desviación respecto a línea base (isquemia)

### Del PPG (Onda de Pulso)
```
    Pico Sistólico
         ╱╲
        ╱  ╲
       ╱    ╲ ← Dicrotic Notch
      ╱      ╲╱╲
     ╱            ╲
    ╱              ╲
───╱                ╲───
  ↑                    ↑
  Pie del              Siguiente
  Pulso                pie
  
  |←--- Systolic ──→|←─ Diastolic ─→|
  |←── Upstroke ──→|
```

- **Pico sistólico**: Amplitud máxima → volumen sistólico relativo
- **Dicrotic notch**: Cierre de válvula aórtica → resistencia vascular
- **Índice de aumentación (AI)**: `(P2-P1)/PP × 100` → rigidez arterial
- **Tiempo de ascenso sistólico**: Pendiente → contractilidad ventricular
- **Área bajo la curva**: Proporcional a perfusión tisular
- **Ratio sistólica/diastólica**: Balance hemodinámico

## Relevancia Clínica UCI
| Característica | Interpretación Clínica |
|---------------|----------------------|
| AI elevado | Aumento de rigidez arterial, postcarga |
| Notch ausente | Vasodilatación severa, bajo tono vascular |
| Upstroke lento | Disfunción sistólica, estenosis aórtica |
| Área reducida | Hipoperfusión, bajo gasto cardíaco |
| HRV reducida | Tono simpático elevado, predictor de eventos |

## Archivos
- `ble_services/ldl_ble_packet.h` - `ldl_pkt_morphology_t`
