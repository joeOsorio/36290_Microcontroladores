/*
 * Ejercicio 3 (100 pts) - Cronometro 0.0 a 9.9 s
 * Temas: Timer2 CTC (prescaler propio del Timer2), arrancar/detener con CS2x, puertos,
 *        display de 7 segmentos, Timer0 como base para los botones
 * ATmega2560 @ 16 MHz  -  ver Descripcion.md y Figura3.png
 *
 * Conexiones (displays de CATODO comun, COM a GND):
 *   Display SEGUNDOS (izq): PC0..PC6 = a..g, PC7 = dp   (D37..D30)
 *   Display DECIMAS  (der): PL0..PL6 = a..g, PL7 = dp   (D49..D42)
 *   START/STOP -> PE4 (D2) a GND      RESET -> PE5 (D3) a GND
 *
 * Funcionamiento:
 *   - Al encender muestra 0.0 detenido (el punto del display izquierdo siempre encendido).
 *   - START/STOP alterna entre contar y detener SIN perder la cuenta.
 *   - RESET regresa a 0.0, pero SOLO si el cronometro esta detenido.
 *   - Despues de 9.9 regresa a 0.0 y sigue contando.
 *   - La base de tiempo del cronometro debe ser EXACTA (error 0 %) con el Timer2.
 *
 * Restricciones: sin _delay_ms(). Para detener/arrancar el Timer2 solo se permite tocar CS22:0.
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

/* Arranca y detiene el conteo del Timer2 sin modificar TCNT2 ni el modo. (10 pts) */
#define TIC()
#define TOC()

volatile uint8_t decimas = 0;     /* 0..99 -> s.d */
volatile uint8_t corriendo = 0;
volatile uint8_t flag_20ms = 0;

/* Codigos gfedcba de 0..9 para catodo comun (ya calculados) */
static const uint8_t seg_tabla[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

/* Configura los puertos de los displays (apagados) y los botones con pull-up. (10 pts) */
void InitPorts(void)
{

}

/* Escribe 'digito' (0..9) en el puerto del display; dp = 1 enciende el punto decimal. (15 pts) */
void Display7Seg(volatile uint8_t *puerto, uint8_t digito, uint8_t dp)
{

}

/* Configura el Timer2 en CTC para una base de tiempo exacta con interrupcion. NO inicia el conteo.
 * Justifica en comentarios el prescaler y OCR2A elegidos. (15 pts) */
void Timer2_Stopwatch_Init(void)
{

}

/* Lleva la cuenta de decimas. (15 pts) */
ISR(TIMER2_COMPA_vect)
{

}

/* Timer0 CTC 1 ms para generar la bandera de 20 ms de los botones (YA RESUELTO). */
void Timer0_Init(void)
{
    TCCR0A = (1 << WGM01);                /* CTC                  */
    TCCR0B = (1 << CS01) | (1 << CS00);   /* N = 64               */
    OCR0A  = 249;                         /* 16e6*1e-3/64 - 1     */
    TIMSK0 = (1 << OCIE0A);
}

ISR(TIMER0_COMPA_vect)
{
    static uint8_t ms = 0;
    if (++ms >= 20) { ms = 0; flag_20ms = 1; }
}

/* Regresa la cuenta a 0.0 solo si el cronometro esta detenido. (5 pts) */
void Stopwatch_Reset(void)
{

}

/* Lee los botones cada 20 ms (una accion por pulsacion) y actualiza los displays. (20 pts) */
int main(void)
{

    while (1)
    {

    }
}
