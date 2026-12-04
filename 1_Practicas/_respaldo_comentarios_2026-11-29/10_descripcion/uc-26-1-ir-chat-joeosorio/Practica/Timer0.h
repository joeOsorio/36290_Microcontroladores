#ifndef _TIMER0_H
#define _TIMER0_H

#include <avr/interrupt.h>
#include <avr/io.h>
#include <inttypes.h>

/* Función para inicializar el Timer0 en modo CTC y generar
 * una interrupción cada 1 ms (base de tiempo de millis). */
void Timer0_Ini(void);

/* Función para verificar bandera del segundo
 * (regresa 1 una vez por cada segundo transcurrido) */
uint8_t Timer0_SecFlag(void);

/* Regresa el conteo actual de milisegundos en 64 bits*/
uint64_t millis(void);

#endif /* _TIMER0_H */
