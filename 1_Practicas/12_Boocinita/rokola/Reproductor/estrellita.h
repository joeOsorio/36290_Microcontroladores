/* estrellita.h - generado por Main.py (14 notas, 6.4 s) */
#ifndef ESTRELLITA_H
#define ESTRELLITA_H

#include <avr/pgmspace.h>
#include "Nota.h"

const sNota_t cancion_estrellita[] PROGMEM = {
  {  262,   418 },  /* Do4 */
  {  262,   383 },  /* Do4 */
  {  392,   418 },  /* Sol4 */
  {  392,   360 },  /* Sol4 */
  {  440,   441 },  /* La4 */
  {  440,   372 },  /* La4 */
  {  392,   766 },  /* Sol4 */
  {  349,   453 },  /* Fa4 */
  {  349,   372 },  /* Fa4 */
  {  330,   430 },  /* Mi4 */
  {  330,   383 },  /* Mi4 */
  {  294,   418 },  /* Re4 */
  {  294,   372 },  /* Re4 */
  {  262,   824 },  /* Do4 */
};
#define CANCION_ESTRELLITA_LEN (sizeof(cancion_estrellita) / sizeof(sNota_t))

#endif /* ESTRELLITA_H */
