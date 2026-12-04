/* Practica 11 - Memoria EEPROM interna del ATmega1280/2560 (4 KB)
 * Prototipos.
 */
#ifndef _EEPROM_H
#define _EEPROM_H

#include <inttypes.h>

#define EEPROM_SIZE 4096U /* 4 KB: direcciones 0x000..0xFFF */

/* Rutinas del datasheet (seccion 9.4.4) vistas en clase */
void EEPROM_write(uint16_t uiAddress, uint8_t ucData);
uint8_t EEPROM_read(uint16_t uiAddress);

/* Escribe solo si el dato es distinto (cada celda aguanta ~100,000 escrituras
 * y cada escritura tarda ~3.4 ms) */
void EEPROM_update(uint16_t uiAddress, uint8_t ucData);

/* Bloques (para guardar/leer una estructura completa) */
void EEPROM_read_block(uint16_t uiAddress, void *dst, uint16_t n);
void EEPROM_update_block(uint16_t uiAddress, const void *src, uint16_t n);

#endif /* _EEPROM_H */
