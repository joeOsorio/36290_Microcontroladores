# Ejercicio 3 (100 points) · Cronómetro 0.0 – 9.9 s con Timer2

**Temas:** Timer2 CTC (prescalers propios del Timer2) · arrancar/detener con CS22:0 · puertos completos · display de 7 segmentos · botones
**Prácticas relacionadas:** P4 (display de 7 segmentos y `Display7Seg`), P8 (Timer0), P9 (Timer2) · E3 ejercicio 1 (cronómetro con Timer2, `TIC`/`TOC`)

Se requiere implementar un cronómetro que cuente décimas de segundo de 0.0 a 9.9 s en dos displays de 7 segmentos de cátodo común. La base de tiempo del cronómetro debe salir del Timer2 con **error de 0 %**. La frecuencia del CPU es 16 MHz.

![Figura 3](Figura3.png)

**Funcionamiento**

- Al encender muestra `0.0` detenido. El punto del display de segundos siempre está encendido.
- START/STOP alterna entre contar y detener **sin perder la cuenta**.
- RESET regresa a `0.0`, pero **solo** si el cronómetro está detenido.
- Después de 9.9 vuelve a 0.0 y sigue contando.
- Los botones se muestrean cada 20 ms con el Timer0 (ya está resuelto en la plantilla): una acción por pulsación.

Para este fin, implementar las siguientes funciones y macros:

`#define TIC()` / `#define TOC()`
. Arrancan y detienen el conteo del Timer2 sin modificar `TCNT2` ni el modo. (10 pts)

`void InitPorts(void);`
. Configura los puertos de los displays (apagados) y los botones con pull-up. (10 pts)

`void Display7Seg(volatile uint8_t *puerto, uint8_t digito, uint8_t dp);`
. Escribe el dígito (0–9) en el puerto recibido; `dp = 1` enciende el punto. (15 pts)

`void Timer2_Stopwatch_Init(void);`
. Configura el Timer2 en CTC con interrupción, con una base de tiempo exacta. **No** inicia el conteo. Justifica el prescaler y `OCR2A`. (15 pts)

`ISR(TIMER2_COMPA_vect)`
. Lleva la cuenta de décimas. (15 pts)

`void Stopwatch_Reset(void);`
. Regresa la cuenta a 0.0 solo si está detenido. (5 pts)

`int main(void)`
. Lee los botones cada 20 ms y actualiza los displays. (20 pts)

Además se califica la **justificación escrita** del prescaler y del valor de OCR2A (10 pts).

---

## Puntos que suele revisar el profe

- Primero las cuentas. 10 ms no sale exacto con 8 bits: con N = 1024 son 156.25 ticks, y con N = 256 son 625 ticks, que ya no caben. Busca una base que sí sea entera y ≤ 256 ticks, y luego cuenta interrupciones.
- Prescalers del Timer2: 1, 8, **32**, 64, **128**, 256, 1024. Sus bits CS22:0 no son los mismos que en el Timer0.
- Pasarle un puerto a una función se hace con `volatile uint8_t *` (`&PORTC`). Es el mismo truco de `SetBitPort` del E2.
- `PORTL` y `DDRL` están en el espacio extendido; no sirven `SBI`/`CBI`, pero en C funcionan igual.

## Para simular

Compila a `bin/main.elf` y abre `diagram.json` en Wokwi. START/STOP es el botón verde y RESET el rojo.
