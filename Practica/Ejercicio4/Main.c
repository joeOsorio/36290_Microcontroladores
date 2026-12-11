/*
 * Ejercicio 4 (100 pts) - Motor a pasos bipolar manejado directo por puerto
 * Temas: secuencias de paso completo / medio paso, puertos (read-modify-write), Timer0 CTC, ADC, mapeo
 * ATmega2560 @ 16 MHz  -  ver Descripcion.md y Figura4.png
 *
 * Conexiones (en fisico a traves de un puente H, p. ej. L293D):
 *   PC0 -> A+ (D37)   PC1 -> A- (D36)   PC2 -> B+ (D35)   PC3 -> B- (D34)
 *   Potenciometro (velocidad) -> ADC0 = PF0 (A0)
 *   DIR  -> PE4 (D2) a GND        MODO -> PE5 (D3) a GND
 *
 * Funcionamiento:
 *   - El motor gira continuamente. El tiempo entre pasos lo da el potenciometro:
 *       0 V -> 100 ms entre pasos (lento)      5 V -> 2 ms entre pasos (rapido), lineal.
 *   - DIR invierte el sentido de giro; MODO alterna paso completo (2 bobinas) / medio paso.
 *   - Los pasos se dan desde la interrupcion del Timer0 (1 ms); el pot y los botones se leen cada 50 ms.
 *   - PC7..PC4 no deben modificarse.
 *
 * Restricciones: sin _delay_ms(). Usa la tabla 'secuencia' (no se permite un switch de 8 casos).
 */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <avr/interrupt.h>

/* Tabla de MEDIO PASO para PC3..PC0 = B- B+ A- A+  (completa los 8 valores, ver Figura4)
 * idx:   0    1     2    3     4    5     6    7
 *        A+  A+B+   B+  A-B+   A-  A-B-   B-  A+B-          (YA DADO EL ORDEN) (5 pts) */
static const uint8_t secuencia[8] = {
    0, 0, 0, 0, 0, 0, 0, 0
};

volatile uint8_t idx = 1;
volatile uint8_t medio_paso = 0;
volatile int8_t  sentido = 1;
volatile uint8_t periodo_ms = 100;
volatile uint8_t flag_50ms = 0;

/* Bobinas como salida en el estado inicial y botones con pull-up. (10 pts) */
void Stepper_Init(void)
{

}

/* Da UN paso (dir = +1 o -1) segun el modo actual. Solo toca PC3..PC0. (20 pts) */
void Stepper_Step(int8_t dir)
{

}

/* Timer0 CTC con interrupcion cada 1 ms. (10 pts) */
void Timer0_Init(void)
{

}

/* Da un paso cada periodo_ms y genera la bandera de 50 ms. (15 pts) */
ISR(TIMER0_COMPA_vect)
{

}

/* ADC 10 bits, AVCC, prescaler valido para 16 MHz. (5 pts) */
void ADC_Init(void)
{

}

/* Lee el canal ch y regresa 0..1023. (5 pts) */
uint16_t ADC_Read(uint8_t ch)
{

}

/* Mapea la lectura (0..1023) al periodo entre pasos (100..2 ms). Cuidado con el desbordamiento. (10 pts) */
uint8_t Map_Periodo(uint16_t adc)
{

}

/* Invoca las funciones anteriores para lograr el funcionamiento solicitado. (20 pts) */
int main(void)
{

    while (1)
    {

    }
}
