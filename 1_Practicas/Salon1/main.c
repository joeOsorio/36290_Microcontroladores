
#include <avr/io.h>

main
{

    DDRB |= 1 << PB7;
    TCCR0A = (2 << COM0A) | (3 << WGM00);
    TCCR0B = 4 << CS00;
    OCR0A = 128;

    while (1)
    {
    }
}