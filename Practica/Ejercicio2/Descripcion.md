# Ejercicio 2 (100 points) · Atenuador con modo "respiración"

**Temas:** Timer2 Fast PWM (OC2B) · Timer0 CTC + `millis()` · ADC 8 bits en ADC8 (MUX5) · anti-rebote sin bloquear
**Prácticas relacionadas:** P10 (Timer2 Fast PWM en OC2B), P8 (Timer0, millis atómico), P11 (ADC), P4/P5 (`checkButton`) · Salón 2 y 3 · E3 ejercicio 2 (pot → PWM)

Implementar un programa que controle el brillo de un LED conectado a OC2B con PWM de ~976 Hz. El brillo se ajusta con un potenciómetro conectado al ADC8, y un botón en PE5 cambia al modo "respiración". La frecuencia del CPU es 16 MHz.

![Figura 2](Figura2.png)

**Funcionamiento**

- **Modo MANUAL** (al encender): el ciclo de trabajo sigue al potenciómetro (lectura de 8 bits cada 20 ms). Con el potenciómetro en 0, el LED debe quedar **totalmente apagado**, sin ningún pulso.
- **Modo RESPIRACIÓN:** el ciclo de trabajo sube de 0 a 255 y baja a 0 continuamente, un paso cada 4 ms (≈ 2 s por ciclo). El potenciómetro se ignora.
- Cada pulsación válida del botón cambia de modo. El anti-rebote es de 20 ms y no puede bloquear el programa.

Para este fin, implementar las siguientes funciones:

`void ADC_Init(void);`
. Enciende y configura el ADC para operar con resolución de 8 bits. (10 pts)

`uint8_t ADC_Read8(uint8_t ch);`
. Lee el ADC en el canal recibido (0–15) y devuelve el resultado de 8 bits. (10 pts)

`void Timer2_PWM_Init(void);`
. Configura el Timer2 en Fast PWM no invertido en OC2B, a ~976 Hz, con ciclo de trabajo inicial 0. (15 pts)

`void Timer2_SetDuty(uint8_t duty);`
. Cambia el ciclo de trabajo. Con `duty = 0` el pin queda en 0 sin pulsos. (10 pts)

`void Timer0_Init(void);`
. Configura el Timer0 para interrumpir cada 1 ms. (10 pts)

`uint32_t millis(void);`
. Devuelve los milisegundos desde el arranque, con lectura atómica. (5 pts)

`uint8_t checkButton(void);`
. Anti-rebote de 20 ms sin bloquear: regresa 1 **una sola vez** por cada pulsación. (15 pts)

`int main(void)`
. Invoca las funciones anteriores para lograr el funcionamiento solicitado. (25 pts)

---

## Puntos que suele revisar el profe

- Prescaler 64 en el Timer2 es `CS22` (100). En el Timer2 la tabla de prescalers es distinta a la del Timer0 (tiene 32 y 128).
- Frecuencia en Fast PWM con TOP = 0xFF: `f = F_CPU / (N · 256)`.
- En Fast PWM, `OCR2B = 0` **no** apaga el LED: todavía deja un pulso de 1 tick. Para apagarlo hay que desconectar `COM2B1`.
- ADC8 está en el puerto K: hace falta `MUX5` en `ADCSRB` y `ADLAR` para leer solo `ADCH`.
- Una variable de 32 bits que cambia la ISR se lee con interrupciones apagadas (`cli`/restaurar SREG).

## Para simular

Compila a `bin/main.elf` y abre `diagram.json` en Wokwi. Gira el potenciómetro para cambiar el brillo y presiona MODO para ver la respiración.
