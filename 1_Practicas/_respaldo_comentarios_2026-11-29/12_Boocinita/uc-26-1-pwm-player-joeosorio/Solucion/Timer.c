/* Practica 12 - Plantilla Timer.c del profesor
 *
 * Todo lo que pedia esta plantilla (macro TICKS, Timer0_Ini, ISR,
 * Timer1_Freq_Gen, Timer1_Play y Timer1_Volume) quedo implementado en
 * Timer0.c, junto con la base de tiempo de 1 ms de la Practica 8.
 * Se deja este archivo solo como referencia (mi script compila todos los .c
 * de la carpeta, por eso no lleva codigo y no choca con Timer0.c).
 *
 * Plantilla original:
 *
 * #define TICKS(f) ??
 * void Timer0_Ini ( void ){ ... }
 * ISR(_vect_){ ... }
 * void Timer1_Freq_Gen(uint8_t ticks){ ... }
 * void Timer1_Play(const struct note song[],unsigned int len){ ... }
 * void Timer1_Volume(int8_t direction){ ... }
 */
#include "Timer.h"
