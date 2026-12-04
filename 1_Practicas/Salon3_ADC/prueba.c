// ADC15, 8 bits

void ADC15_Ini(void){
    ADMUX  = (1<< REFS0) | (1 << ADLAR) |(0X7<<MUX0); // AVC
    ADCSRA =  (1<<ADEN) | (7 << ADPS0);
    ADCRB  = (1 << MUX5);
}

/* 
uint8_t ADC_read(void){
    uint8_t data;
    ADCSRA  |= (1<<ADCS);
    while(ADCSRA & (1<<ADSC))
        ;
    data = (ADCH >> 6) | (ADCL >> 2);
    return data;
} */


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
        temp = data * 5 / 255;
        itoa(temp, str);
        UART_puts(str);
        UART_puts(".");
        temp = ((uint32_t)(data) * 500 / 255) - (temp)
        itoa(temp, str);
        UART_puts(str);
        UART_puts("\n\r");
    }
}