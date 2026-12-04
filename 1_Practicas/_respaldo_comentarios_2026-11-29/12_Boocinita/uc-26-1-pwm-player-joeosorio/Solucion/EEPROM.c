/* Practica 11 - Memoria EEPROM interna del ATmega1280/2560
 *
 * Registros:
 *   EEARH:EEARL (EEAR) -> direccion (0..4095)
 *   EEDR               -> dato a escribir / dato leido
 *   EECR               -> control: EERE (leer), EEPE (escribir),
 *                         EEMPE (habilitacion maestra de escritura)
 */

#include <avr/io.h>
#include <avr/interrupt.h>
#include "EEPROM.h"

void EEPROM_write(uint16_t uiAddress, uint8_t ucData)
{
    uint8_t sreg;

    /* Wait for completion of previous write */
    while (EECR & (1 << EEPE))
        ;
    /* Set up address and Data Registers */
    EEAR = uiAddress;
    EEDR = ucData;

    sreg = SREG; /* guardo el estado del bit I */
    cli();
    /* Write logical one to EEMPE */
    EECR |= (1 << EEMPE);
    /* Start eeprom write by setting EEPE */
    EECR |= (1 << EEPE);
    SREG = sreg; /* restauro interrupciones */
}

uint8_t EEPROM_read(uint16_t uiAddress)
{
    /* Wait for completion of previous write */
    while (EECR & (1 << EEPE))
        ;
    /* Set up address register */
    EEAR = uiAddress;
    /* Start eeprom read by writing EERE */
    EECR |= (1 << EERE);
    /* Return data from Data Register */
    return EEDR;
}

void EEPROM_update(uint16_t uiAddress, uint8_t ucData)
{
    if (EEPROM_read(uiAddress) != ucData)
        EEPROM_write(uiAddress, ucData);
}

void EEPROM_read_block(uint16_t uiAddress, void *dst, uint16_t n)
{
    uint8_t *p = (uint8_t *)dst;

    while (n--)
        *p++ = EEPROM_read(uiAddress++);
}

void EEPROM_update_block(uint16_t uiAddress, const void *src, uint16_t n)
{
    const uint8_t *p = (const uint8_t *)src;

    while (n--)
        EEPROM_update(uiAddress++, *p++);
}
