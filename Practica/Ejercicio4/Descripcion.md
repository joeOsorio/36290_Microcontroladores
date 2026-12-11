# Ejercicio 4 (100 points) · Motor a pasos bipolar manejado por puerto

**Temas:** motores a pasos (paso completo y medio paso) · puertos con read-modify-write · tablas · Timer0 CTC · ADC 10 bits · mapeo con enteros
**Prácticas relacionadas:** P4 (puertos, botones), P8 (Timer0 1 ms), P11 (ADC), P12 (tablas y temporización con Timer0) · E3 (mapear el pot a otro rango)

Se requiere controlar un motor a pasos bipolar de 200 pasos/vuelta conectado a PC0–PC3 a través de un puente H. La velocidad se ajusta con un potenciómetro en ADC0 y dos botones controlan el sentido y el modo de paso. La frecuencia del CPU es 16 MHz.

![Figura 4](Figura4.png)

![Secuencia](Figura4b_secuencia.png)

**Funcionamiento**

- El motor gira continuamente. El tiempo entre pasos depende del potenciómetro, de forma lineal: 0 V → 100 ms (lento) y 5 V → 2 ms (rápido).
- DIR invierte el sentido de giro.
- MODO alterna entre **paso completo** (dos bobinas, renglones impares de la tabla, avanza de 2 en 2) y **medio paso** (los 8 renglones).
- Los pasos se dan desde la interrupción del Timer0 (1 ms). El potenciómetro y los botones se leen cada 50 ms.
- PC7–PC4 no deben modificarse.

Para este fin, implementar las siguientes funciones:

`static const uint8_t secuencia[8];`
. Completar la tabla de medio paso según la Figura 4b. (5 pts)

`void Stepper_Init(void);`
. Pone las bobinas como salida en el estado inicial y los botones con pull-up. (10 pts)

`void Stepper_Step(int8_t dir);`
. Da **un** paso (+1 / −1) según el modo actual, modificando solo PC3–PC0. (20 pts)

`void Timer0_Init(void);`
. Configura el Timer0 en CTC con interrupción cada 1 ms. (10 pts)

`ISR(TIMER0_COMPA_vect)`
. Da un paso cada `periodo_ms` y genera la bandera de 50 ms. (15 pts)

`void ADC_Init(void);` y `uint16_t ADC_Read(uint8_t ch);`
. Configuran y leen el ADC a 10 bits. (5 + 5 pts)

`uint8_t Map_Periodo(uint16_t adc);`
. Mapea 0–1023 a 100–2 ms. Cuidado con el desbordamiento de 16 bits. (10 pts)

`int main(void)`
. Invoca las funciones anteriores para lograr el funcionamiento solicitado. (20 pts)

---

## Teoría rápida de motores a pasos

| Concepto | Valor |
|---|---|
| Ángulo por paso (paso completo) | 360° / 200 = **1.8°** |
| Medio paso | 0.9° → 400 medios pasos por vuelta |
| RPM | `RPM = 60 / (pasos_por_vuelta · T_paso)` → 200 pasos a 2 ms = 150 RPM |
| Paso completo, 1 bobina (*wave*) | menos par, menos consumo |
| Paso completo, 2 bobinas | más par (es la que se usa aquí) |
| Bipolar vs unipolar | bipolar: 4 cables, necesita puente H (L293D, L298N, DRV8833). Unipolar (28BYJ-48): 5 cables, basta un ULN2003. |

El micro **nunca** alimenta las bobinas directamente: un pin da unos 20–40 mA y una bobina pide cientos de mA. Además hacen falta diodos de rueda libre, que el L293D ya trae. En Wokwi el motor se puede conectar directo porque el simulador no considera la corriente.

## Puntos que suele revisar el profe

- `idx = (idx + inc) & 0x07` da la vuelta de la tabla incluso con resta. No hace falta `if`.
- Al cambiar a paso completo hay que forzar un índice impar (`idx |= 1`) y hacerlo con interrupciones apagadas, porque `idx` también lo usa la ISR.
- `adc * 98` llega a 100 254 y no cabe en 16 bits: hay que hacer un cast a `uint32_t`.
- Muy rápido (< 2 ms) un motor real pierde pasos. Para eso se usan rampas de aceleración.

## Para simular

Compila a `bin/main.elf` y abre `diagram.json` en Wokwi. El motor de Wokwi muestra el ángulo en grados. En medio paso cada paso avanza 0.9°.
