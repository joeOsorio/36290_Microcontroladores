#ifndef _TIMER_H
#define _TIMER_H

#include <inttypes.h>

/* OJO: incluir este archivo DESPUES de los headers del sistema (avr/io.h,
 * pgmspace.h, etc.), porque las notas son macros de una letra (a, b, c...). */

#define c 	261
#define d 	294
#define e 	329
#define f 	349
#define g 	391
#define gS 	415
#define a 	440
#define aS 	466   /* la hoja dice 455, pero La# real = 466 (asi viene en songs.c) */
#define b 	494   /* la hoja dice 466, pero Si real = 494 (asi viene en songs.c) */
#define aa 	493

#define cH 	523
#define cSH 554
#define dH 	587
#define dSH 622
#define eH 	659
#define fH 	698
#define fSH 740
#define gH 	784
#define gSH 830
#define aH 	880
#define hH 	987

/* Notas graves que usan las canciones de songs.c */
#define bL 	247
#define fS 	370
#define cS 	277
#define aL 	220
#define gL 	196
#define dS 	311
#define gSL 208
#define cL 	131
#define eL 	165
#define aSL 233
// More notes can be found at:
// http://www.intmath.com/trigonometric-graphs/music.php

#define TEMPO	500
#define SILENCE 10   /* ms de silencio entre cada nota */

struct note{
	uint16_t freq;
	uint16_t delay;
};

/* Timer1: generador de frecuencia (salida OC1A = PB5 = pin 11 del Mega) */
void Timer1_Freq_Gen(uint16_t ticks);
void Timer1_Play(const struct note song[], uint16_t len);
void Timer1_Stop(void);
uint8_t Timer1_IsPlaying(void);
void Timer1_Volume(int8_t direction);
uint8_t Timer1_GetVolume(void);
/* pos = notas tocadas, freq/delay = ultima nota cargada */
void Timer1_GetStatus(uint16_t *pos, uint16_t *freq, uint16_t *delay);

#endif
