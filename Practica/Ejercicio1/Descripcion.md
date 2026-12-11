# Ejercicio 1 (100 points) · Vúmetro charlieplexeado

**Temas:** charlieplexing · puertos (DDR/PORT/PIN, alta impedancia) · Timer0 CTC · ADC 10 bits
**Prácticas relacionadas:** P5 (gato con charlieplexing), P8 (Timer0 base de 1 ms), P11 (ADC), P4 (botón) · E2 ejercicio 2 (6 LEDs con 3 bits) · E3 (ADC)

Se requiere implementar un indicador de nivel (vúmetro) de 6 LEDs usando solo 3 bits del puerto A mediante la técnica de charlieplexing, como se muestra en el diagrama. El nivel se controla con un potenciómetro conectado al ADC0. La frecuencia del CPU es 16 MHz.

![Figura 1](Figura1.png)

| LED  | Ánodo | Cátodo |
| ---- | ----- | ------ |
| LED1 | PA0   | PA1    |
| LED2 | PA1   | PA0    |
| LED3 | PA1   | PA2    |
| LED4 | PA2   | PA1    |
| LED5 | PA0   | PA2    |
| LED6 | PA2   | PA0    |

**Funcionamiento**

- 0 V en el potenciómetro = ningún LED; 5 V = los 6 LEDs. `nivel = lectura · 7 / 1024` (0…6).
- Con charlieplexing solo se puede encender **un LED a la vez**, así que la barra se refresca por multiplexeo: cada 1 ms la ISR del Timer0 enciende el siguiente LED (barrido de 6 ms).
- El ADC se lee cada 50 ms, con una bandera que genera la misma ISR.
- Cada pulsación de SW alterna entre modo **BARRA** (LED1…LEDn encendidos) y modo **PUNTO** (solo LEDn).

Para este fin, implementar las siguientes funciones:

`void InitPorts(void);`
. Configura PA0–PA2 en alta impedancia (LEDs apagados) y SW como entrada con pull-up. (10 pts)

`void SetLed(uint8_t NumLED);`
. Enciende únicamente el LED indicado (1–6) según la Figura 1; con 0 apaga todos. La línea que no participa queda en alta impedancia. (20 pts)

`uint8_t ScanSw(void);`
. Lee el botón SW y retorna 1 si está presionado. (5 pts)

`void Timer0_Init(void);`
. Configura el Timer0 para generar una interrupción cada 1 ms. (15 pts)

`ISR(TIMER0_COMPA_vect)`
. Hace el multiplexeo de la barra y genera la bandera de 50 ms. (15 pts)

`void ADC_Init(void);`
. Enciende y configura el ADC a 10 bits, referencia AVCC, reloj del ADC entre 50 y 200 kHz. (10 pts)

`uint16_t ADC_Read(uint8_t ch);`
. Convierte el canal recibido (0–15) y devuelve el resultado de 10 bits. (10 pts)

`int main(void)`
. Invoca las funciones anteriores para lograr el funcionamiento solicitado. (15 pts)

**Restricciones:** no usar `_delay_ms()` en el lazo principal; dejar escritas en comentarios las cuentas del Timer0 y del prescaler del ADC.

---

## Puntos que suele revisar el profe

- Las líneas que no se usan van como **entrada sin pull-up**. Con pull-up se forma un camino y otros LEDs prenden tenues.
- Primero se pasa todo a Hi-Z y después se configura el LED nuevo; si se hace al revés, prende por un instante otro LED.
- Si se habilita `OCIE0A`, el vector tiene que ser `TIMER0_COMPA_vect`. Fue un error del ordinario pasado.
- `nivel` y las banderas que comparten `main` y la ISR deben ser `volatile`.

## Para simular

1. Compila `Main.c` con tu tarea de VS Code (`compilar.sh`, salida en `bin/main.elf`).
2. Abre `diagram.json` con la extensión de Wokwi (usa `wokwi.toml`).
3. Mueve el potenciómetro: la barra debe crecer de 0 a 6 LEDs. Con SW cambia a modo punto.
