#ifndef _TIMER0_H
#define _TIMER0_H

#include <avr/interrupt.h>
#include <avr/io.h>
#include <inttypes.h>

/* Funcion para inicializar el Timer0 en modo CTC y generar una interrupcion
 * cada 1 ms (base de tiempo de milis). */
void Timer0_Ini(void);

/* Funcion para verificar bandera del segundo
 * (regresa 1 una vez por cada segundo transcurrido) */
uint8_t Timer0_SecFlag(void);

/* Regresar el conteo actual de milisegundos en 64 bits */
uint64_t milis(void);
/* Función para inicializar el Timer0en modo CTC y generar
 * la temporización de 1 Sec. */

/* Función para verificar bandera del segundo */

#endif /* _TIMER0_H */