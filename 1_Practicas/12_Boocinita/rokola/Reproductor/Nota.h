/* Nota.h - tipo comun para todas las canciones generadas por Main.py */
#ifndef NOTA_H
#define NOTA_H

#include <stdint.h>

typedef struct {
  uint16_t freq;   /* Hz, 0 = silencio */
  uint16_t dur;    /* milisegundos */
} sNota_t;

#endif /* NOTA_H */
