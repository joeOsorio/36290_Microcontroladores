#include <avr/io.h>

/* PWM OC2B %50  @ 37.9 KHz */
/* ticks = 1/37.9 KHz * (16M/8) = 52.77 - 1 = 52 // se redondea al mas cercano y luego hacer la resta. */

void dalay110(void)
{
    volatile uint32_t cnt = oxFFFF;
    while (cnt--)
        ;
}

void SendByte(uint8_t data){
    //staar bit
    SendBit(0);
    delay110();

    
    for(uint8_t idx = 0; idx < 8; idx++){
        SendBit((data >> idx) & 1);
        delay110();
        
    }
}



void Timer2B_PWM(uint8_t state)
{
    /* PH6 - OC */

    if (state)
    {

        DDRH |= 1 << PH6;
        TCCR2A = (2 << COM2B0) | (3 << WGM20);
        TCCR2B = (1 << WGM22) | (2 << CS20);
        OCR2A = 52;
        OCR2B = 52 / 2; // Importante colocarlo para ver el cambio.
    }
    else
    {
        TCCR2A &= 1 << FOC
                      TCCR2 = 0; /* stop timer */
    }
}

int main(void)
{
    Timer2B_PWM();
    while (1)
        ;
}