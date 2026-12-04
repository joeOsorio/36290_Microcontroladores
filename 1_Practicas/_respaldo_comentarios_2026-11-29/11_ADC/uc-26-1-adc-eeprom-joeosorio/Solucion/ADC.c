/* Practica 11 - Convertidor Analogico Digital del ATmega1280/2560
 *
 * Configuracion:
 *   Referencia = AVCC (REFS1:0 = 01), con capacitor externo en AREF.
 *   Resultado justificado a la derecha (ADLAR = 0): ADC = ADCH:ADCL (10 bits).
 *   Prescalador = 128 (ADPS2:0 = 111):
 *     16 MHz / 128 = 125 kHz  -> dentro de 50..200 kHz que pide el datasheet
 *     para tener los 10 bits de resolucion completos.
 *     1 conversion = 13 ciclos de ADC = 13 * 8 us = 104 us (la primera 25 ciclos).
 *   Conversion sencilla (single conversion): se arranca con ADSC y el
 *   hardware lo regresa a 0 cuando termina.
 */

#include <avr/io.h>
#include "ADC.h"

#define ADC_OFFSET_SAMPLES 8 /* lecturas de GND que se promedian para el offset */
#define MUX_NONE 0xFF        /* aun no se ha seleccionado ningun canal */

static uint16_t adc_offset;           /* desplazamiento medido en ADC_Ini() */
static uint8_t adc_last_mux = MUX_NONE; /* ultimo MUX5:0 seleccionado */

/* Convierte el numero de canal (0..15) al valor de 6 bits de MUX5:0.
 * Los canales especiales (0x1E, 0x1F) ya vienen como MUX5:0. */
static uint8_t adc_ch2mux(uint8_t channel)
{
    if (channel < 16)
        return (uint8_t)(((channel & 0x08) << 2) | (channel & 0x07)); /* bit 3 -> MUX5 */
    return (uint8_t)(channel & 0x1F);
}

/* Selecciona el canal y apaga el buffer digital del pin (DIDRn):
 * en un pin analogico el buffer digital solo consume corriente. */
static void adc_select(uint8_t channel, uint8_t mux)
{
    ADMUX = (uint8_t)((1 << REFS0) | (mux & 0x1F)); /* AVCC, ADLAR = 0, MUX4:0 */

    if (mux & 0x20)
        ADCSRB |= (1 << MUX5);
    else
        ADCSRB &= (uint8_t)~(1 << MUX5);

    if (channel < 8)
        DIDR0 |= (uint8_t)(1 << channel);
    else if (channel < 16)
        DIDR2 |= (uint8_t)(1 << (channel - 8));
}

/* Una conversion: arranca con ADSC y espera a que el hardware lo limpie */
static uint16_t adc_convert(void)
{
    ADCSRA |= (1 << ADSC); /* Start conversion */
    while (ADCSRA & (1 << ADSC))
        ;
    return ADC; /* el compilador lee ADCL primero y luego ADCH */
}

/* Lectura cruda (sin compensar). Si se cambio de canal, la primera
 * conversion se descarta: el capacitor de muestreo (S/H) se queda con el
 * voltaje del canal anterior y con fuentes de alta impedancia (el LED)
 * la primera lectura sale "contaminada". */
static uint16_t adc_raw(uint8_t channel)
{
    uint8_t mux = adc_ch2mux(channel);

    if (mux != adc_last_mux)
    {
        adc_select(channel, mux);
        adc_last_mux = mux;
        (void)adc_convert(); /* conversion de descarte */
    }
    return adc_convert();
}

void ADC_Ini(void)
{
    uint16_t sum = 0;
    uint8_t i;

    ADCSRA = 0x00; /* ADC apagado mientras se configura */
    ADCSRB = 0x00; /* MUX5 = 0, ADTS = 000 (sin auto-disparo) */
    ADMUX = (1 << REFS0); /* AVCC como referencia, justificado a la derecha */

    /* Habilitar ADC con prescalador de 128 (125 kHz) */
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);

    /* La primera conversion despues de ADEN tarda 25 ciclos (inicializa la
     * parte analogica): se hace aqui y se descarta. */
    (void)adc_convert();

    /* Offset: promedio de varias lecturas del canal de GND (0 V) */
    adc_last_mux = MUX_NONE;
    for (i = 0; i < ADC_OFFSET_SAMPLES; i++)
        sum = (uint16_t)(sum + adc_raw(ADC_CH_GND));
    adc_offset = (uint16_t)((sum + ADC_OFFSET_SAMPLES / 2) / ADC_OFFSET_SAMPLES); /* redondeado */

    /* Codigo visto en clase (Salon3_ADC), 8 bits con ADLAR en ADC15:
    ADMUX  = (1<< REFS0) | (1 << ADLAR) |(0X7<<MUX0); // AVC
    ADCSRA =  (1<<ADEN) | (7 << ADPS0);
    ADCSRB  = (1 << MUX5);
    adc_offset = ADC_read();   // con MUX = 0x1F (GND)
    */
}

uint16_t ADC_Read(uint8_t channel)
{
    uint16_t value = adc_raw(channel);

    /* Los canales especiales se regresan crudos (el de GND ES el offset) */
    if (channel >= 16)
        return value;

    /* Compensar el desplazamiento sin dar la vuelta por debajo de 0 */
    return (value > adc_offset) ? (uint16_t)(value - adc_offset) : 0;
}

uint16_t ADC_Offset(void)
{
    return adc_offset;
}
