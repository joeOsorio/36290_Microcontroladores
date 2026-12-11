# Ejercicio 5 (100 points) · Posicionador con driver A4988

**Temas:** Timer2 CTC con OC2A en *toggle* como generador de pulsos · conteo de pasos en ISR · conectar/desconectar `COM2A` · ADC 8 bits (ADC8) · Timer0 base de muestreo · variables de 16 bits compartidas con la ISR
**Prácticas relacionadas:** P10 (modular conectando/desconectando `COM2B1` sin parar el timer), P12 (generar frecuencias con timers), P8 (Timer0), P11 (ADC) · E3 ejercicio 2 (pot → actuador, ahora con posición en vez de ancho de pulso)

Se requiere controlar la **posición** de un motor a pasos de 200 pasos/vuelta a través de un driver A4988, como un servo. El potenciómetro en ADC8 indica el ángulo deseado. Los pulsos de STEP los genera el **hardware** del Timer2 en OC2A. La frecuencia del CPU es 16 MHz.

![Figura 5](Figura5.png)

**Funcionamiento**

- Posición deseada: `destino = lectura_8bits · 200 / 256` (0–199 pasos, 0–358.2°).
- Cada 100 ms (base de 1 ms con el Timer0) se lee el potenciómetro. Si el destino difiere de la posición actual en **2 pasos o más** (histéresis) y el motor está quieto, se inicia el movimiento.
- Velocidad: **500 pasos/s**. El Timer2 en CTC con OC2A en *toggle* genera la señal STEP; 1 paso = 2 cambios de OC2A.
- La ISR del Timer2 cuenta los cambios. Al llegar, desconecta OC2A (el pin queda en 0), apaga su interrupción y apaga el LED.
- El LED de PB7 (D13) permanece encendido mientras el motor se mueve.
- A4988 en paso completo (MS1–MS3 = 0). `/ENABLE` en 0 habilita el driver.

Para este fin, implementar las siguientes funciones:

`void Stepper_Init(void);`
. Configura los pines del driver: driver habilitado, STEP = 0, LED apagado. (10 pts)

`void Timer2_Step_Init(void);`
. Configura el Timer2 en CTC para 500 pasos/s, con OC2A **desconectado** y sin interrupción. Deja la cuenta escrita. (15 pts)

`void Stepper_MoveTo(uint8_t destino);`
. Si el motor está quieto, calcula sentido y número de pasos, fija DIR, conecta OC2A en toggle y habilita la interrupción. Debe ser segura respecto a la ISR. (20 pts)

`ISR(TIMER2_COMPA_vect)`
. Cuenta los cambios de OC2A, actualiza `posicion` y se detiene al llegar. (15 pts)

`void ADC_Init(void);` y `uint8_t ADC_Read8(uint8_t ch);`
. ADC a 8 bits. (5 + 5 pts)

`void Timer0_Init(void);` + `ISR(TIMER0_COMPA_vect)`
. Base de 1 ms y bandera de 100 ms. (10 pts)

`int main(void)`
. Invoca las funciones anteriores para lograr el funcionamiento solicitado. (20 pts)

**Restricciones:** sin `_delay_ms()` ni bit-banging del pin STEP.

---

## Teoría rápida del A4988

| Pin | Función |
|---|---|
| STEP | cada **flanco de subida** avanza un (micro)paso |
| DIR | sentido de giro (se fija antes del primer pulso) |
| /ENABLE | 0 = salidas activas |
| MS1–MS3 | 000 completo, 100 ½, 010 ¼, 110 ⅛, 111 1/16 |
| /RESET, /SLEEP | se puentean (SLEEP tiene pull-up) |

Fórmula del CTC con toggle: `f_OC2A = F_CPU / (2 · N · (1 + OCR2A))`. La frecuencia de STEP es igual a `f_OC2A`.

## Puntos que suele revisar el profe

- La salida de un compare solo llega al pin si `DDRB` del pin es salida y `COM2A1:0 ≠ 00`.
- Al terminar con un número **par** de toggles, el latch de OC2A queda en 0. Así, al desconectar `COM2A0`, el pin no se queda en alto.
- `posicion` y `toggles_restantes` son de 16 bits: se leen y escriben en `main` con interrupciones apagadas. Una lectura partida puede dar 0 a la mitad de un movimiento (de 256 pasa a 255…).
- Limpia `OCF2A` escribiendo **1** antes de habilitar `OCIE2A`; si no, puede entrar una interrupción vieja.

## Para simular

Compila a `bin/main.elf` y abre `diagram.json` en Wokwi. Al mover el potenciómetro, el motor debe ir al ángulo correspondiente y detenerse. El LED de la placa queda encendido mientras se mueve.
