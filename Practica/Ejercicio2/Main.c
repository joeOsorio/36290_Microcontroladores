/*
 * Ejercicio 2 (100 pts) - Atenuador con modo "respiracion"
 * Temas: Timer2 Fast PWM (OC2B), Timer0 CTC + millis(), ADC 8 bits (ADC8), anti-rebote no bloqueante
 * ATmega2560 @ 16 MHz  -  ver Descripcion.md y Figura2.png
 *
 * Conexiones:
 *   LED (con 220 ohm) -> OC2B = PH6 (D9)
 *   Potenciometro     -> ADC8 = PK0 (A8)
 *   Boton MODO        -> PE5 (D3) a GND
 *
 * Funcionamiento:
 *   - Modo MANUAL (al encender): el brillo del LED sigue al potenciometro (lectura cada 20 ms).
 *     Pot en 0 = LED totalmente APAGADO (ni un pulso).
 *   - Modo RESPIRACION: el brillo sube de 0 a 255 y baja a 0 continuamente, un paso cada 4 ms
 *     (ciclo completo de ~2 s). El potenciometro se ignora.
 *   - Cada pulsacion valida del boton cambia de modo. Anti-rebote de 20 ms SIN bloquear.
 *   - PWM a ~976 Hz.
 *
 * Restricciones: sin _delay_ms() en el programa. Deja las cuentas en comentarios.
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

volatile uint32_t ms_ticks = 0;

/* Enciende y configura el ADC para operar con resolucion de 8 bits. (10 pts) */
void ADC_Init(void)
{

}

/* Lee el canal recibido (0..15) y devuelve el resultado de 8 bits. (10 pts) */
uint8_t ADC_Read8(uint8_t ch)
{

}

/* Configura el Timer2 en Fast PWM no invertido en OC2B a ~976 Hz con ciclo de trabajo 0. (15 pts) */
void Timer2_PWM_Init(void)
{

}

/* Cambia el ciclo de trabajo (0..255). Con duty = 0 el pin debe quedar en 0 sin pulsos. (10 pts) */
void Timer2_SetDuty(uint8_t duty)
{

}

/* Configura el Timer0 para interrumpir cada 1 ms. (10 pts) */
void Timer0_Init(void)
{

}

ISR(TIMER0_COMPA_vect)
{
    ms_ticks++;
}

/* Regresa los milisegundos desde el arranque (lectura atomica). (5 pts) */
uint32_t millis(void)
{

}

/* Anti-rebote de 20 ms sin bloquear: regresa 1 UNA sola vez por cada pulsacion del boton. (15 pts) */
uint8_t checkButton(void)
{

}

/* Invoca las funciones anteriores para lograr el funcionamiento solicitado. (25 pts) */
int main(void)
{

    while (1)
    {

    }
}
