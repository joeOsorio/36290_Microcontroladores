// ADC15, 8 bits
#include <avr/io.h>
#include "UART.h"




static uint8_t adc_offset=0;
/* ADC = 1.1V * 1023 / 2.56V = 439;
 * ADC_real = 451 * x = 439
 * x = 0.9733924611973392 */

void ADC15_Ini(void){

    ADMUX  = (1<< REFS0) |(0X1F<<MUX0); // AVC
    ADCSRA =  (1<<ADEN) | (7 << ADPS0);
    
    adc_offset = ADC_read();

    ADMUX  = (3<< REFS0) |(0x1E<<MUX0); // AVC , 1.1 v
}


uint8_t ADC_read(void){
    ADCSRA |= 1 << ADSC; /* Start conversion */
    while(ADCSRA & (1 << ADSC))
        ;
    return ADCH;
}

int main(void){
    
    uint16_t data = 0;
    uint16_t temp = 0;

    char str[16];
    ADC15_Ini();

    while(1){
        data = ADC_read();
        itoa(data, str);

        
        /* 48 -> V? = (48 * 5V)/ 255 = 0.94V */
        UART_puts(str);
        UART_puts(". ");
        temp = (uint32_t )11253 * 10 / (ADC * 10) =;
        itoa(temp, str);
        UART_puts(str);
        UART_puts(".");
        temp = ((uint32_t)(data) * 500 / 255) - (temp)
        itoa(temp, str);
        UART_puts(str);
        UART_puts("\n\r");
    }
}