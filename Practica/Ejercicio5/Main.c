/*
 * Ejercicio 5 (100 pts) - Posicionador de motor a pasos con driver A4988
 * Temas: Timer2 CTC con toggle en OC2A (generador de pulsos STEP), conteo de pasos en ISR,
 *        ADC 8 bits en ADC8, Timer0 como base de muestreo, variables de 16 bits compartidas
 * ATmega2560 @ 16 MHz  -  ver Descripcion.md y Figura5.png
 *
 * Conexiones:
 *   A4988 STEP    -> OC2A = PB4 (D10)
 *   A4988 DIR     -> PB5 (D11)
 *   A4988 /ENABLE -> PB6 (D12)   (activo en bajo)
 *   LED "moviendo"-> PB7 (D13, LED de la placa)
 *   Potenciometro -> ADC8 = PK0 (A8)
 *   Motor de 200 pasos/vuelta, A4988 en paso completo (MS1..MS3 = 0)
 *
 * Funcionamiento:
 *   - El potenciometro indica la POSICION deseada del eje: 0 V = 0 pasos, 5 V = 199 pasos (~358 grados).
 *     destino = lectura_8bits * 200 / 256
 *   - Cada 100 ms se lee el pot. Si el destino difiere 2 pasos o mas de la posicion actual
 *     (histeresis) y el motor esta quieto, se inicia el movimiento hacia el destino.
 *   - Los pulsos STEP los genera el HARDWARE: Timer2 en CTC con OC2A en modo toggle, a 500 pasos/s.
 *   - La ISR del Timer2 cuenta los pasos; al llegar desconecta OC2A (el pin queda en 0) y apaga el LED.
 *   - El LED de PB7 permanece encendido mientras el motor se mueve.
 *
 * Restricciones: sin _delay_ms() ni bit-banging del pin STEP.
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

volatile int16_t  posicion = 0;          /* pasos absolutos (0..199) */
volatile uint16_t toggles_restantes = 0; /* 0 = motor detenido       */
volatile int8_t   dir_actual = 1;
volatile uint8_t  flag_100ms = 0;

/* Configura los pines del driver: driver habilitado, STEP = 0, LED apagado. (10 pts) */
void Stepper_Init(void)
{

}

/* Configura el Timer2 en CTC para 500 pasos/s (OC2A cambia cada 1 ms), con OC2A DESCONECTADO
 * y sin interrupcion. Deja la cuenta en comentarios. (15 pts) */
void Timer2_Step_Init(void)
{

}

/* Si el motor esta quieto, calcula sentido y numero de pasos hacia 'destino', fija DIR,
 * conecta OC2A en toggle y habilita la interrupcion. Debe ser segura respecto a la ISR. (20 pts) */
void Stepper_MoveTo(uint8_t destino)
{

}

/* Cuenta los cambios de OC2A (2 cambios = 1 paso), actualiza posicion y detiene al llegar. (15 pts) */
ISR(TIMER2_COMPA_vect)
{

}

/* ADC a 8 bits, AVCC. (5 pts) */
void ADC_Init(void)
{

}

/* Lee el canal ch (0..15) y regresa 8 bits. (5 pts) */
uint8_t ADC_Read8(uint8_t ch)
{

}

/* Timer0 CTC 1 ms -> flag_100ms cada 100 ms. (10 pts, incluye la ISR) */
void Timer0_Init(void)
{

}

ISR(TIMER0_COMPA_vect)
{

}

/* Invoca las funciones anteriores para lograr el funcionamiento solicitado. (20 pts) */
int main(void)
{

    while (1)
    {

    }
}
