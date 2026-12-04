/* Practica 11 - Convertidor Analogico Digital (ADC) del ATmega1280/2560
 * Prototipos e inicializacion.
 */
#ifndef _ADC_H
#define _ADC_H

#include <inttypes.h>

/* Canales especiales (valor de MUX5:0, tabla 26-4 del datasheet).
 * Se pasan a ADC_Read() igual que un canal normal (0..15). */
#define ADC_CH_BANDGAP 0x1E /* 1.1 V (referencia interna de bandgap) */
#define ADC_CH_GND 0x1F     /* 0 V (GND): se usa para medir el offset */

/* Referencia: AVCC (5 V en la placa) y resolucion de 10 bits */
#define ADC_VREF_MV 5000U
#define ADC_MAX 1023U

/* Esta funcion inicializa para 16 bits de resolucion y habilita el ADC del microcontrolador de
   forma generica. Encontrar el desplazamiento (offset) de la medicion y almacenarla.
 * NOTA: el ADC del ATmega es de 10 bits reales (el header original dice 10);
 * el resultado se entrega en un uint16_t (0..1023), justificado a la derecha. */
void ADC_Ini(void);

/* Esta funcion lo que realiza es una lectura del ADC usando el canal correcto y retornando el
   valor de 10 bits acorde a la aplicacion (ver Figura 2), compensando el desplazamiento de la medicion.
 * channel: 0..15 (ADC0..ADC15) o ADC_CH_BANDGAP / ADC_CH_GND. */
uint16_t ADC_Read(uint8_t channel);

/* Regresa el offset que se midio en ADC_Ini() (en cuentas del ADC) */
uint16_t ADC_Offset(void);

#endif /* _ADC_H */
