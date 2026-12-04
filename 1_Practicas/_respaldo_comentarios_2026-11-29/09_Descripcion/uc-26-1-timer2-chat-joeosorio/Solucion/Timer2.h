#ifndef _TIMER2_H
#define _TIMER2_H

#include <inttypes.h>

/* Funcion para inicializar el Timer2 para generar una IRQ cada baseT seg.
 * Valores validos: 1..8 (fuera de rango se ajusta al limite).
 * Tarda ~0.5 s porque mide si el cristal de 32 kHz esta oscilando.   */
void Timer2_Ini(uint8_t baseT);

/* Funcion para verificar bandera del Timer2
 * (regresa 1 una vez por cada periodo de baseT segundos)             */
uint8_t Timer2_Flag(void);

/* 1 = usando el cristal de 32.768 kHz, 0 = usando el reloj interno   */
uint8_t Timer2_UsaCristal(void);

#endif /* _TIMER2_H */
