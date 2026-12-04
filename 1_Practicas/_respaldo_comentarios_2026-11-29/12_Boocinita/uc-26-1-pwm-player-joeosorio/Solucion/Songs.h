/* Practica 12 - Canciones en memoria de programa (Songs.c) */
#ifndef _SONGS_H
#define _SONGS_H

#include <inttypes.h>
#include "Timer.h"

struct song_t {
  const struct note *notes; /* apunta a la FLASH (PROGMEM) */
  uint16_t len;             /* numero de notas */
};

extern const struct song_t songs[];
extern const char *const song_names[];
extern const uint8_t NUM_SONGS;

#endif /* _SONGS_H */
