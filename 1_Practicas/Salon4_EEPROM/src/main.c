#include <avr/io.h>
#include <avr/pgmspace.h>
#include "UART.h"

char str0[] PROGMEN = "Bonjour, comment allez-vous ?";
char str1[] PROGMEN = "Buenos días, ¿cómo estás?";
char str2[] PROGMEN = "Good morning, how are you?";
char str3[] PROGMEN = "Günaydın, nasılsınız?";
char str6[] PROGMEN = "Zǎoshang hǎo, nǐ hǎo ma?";
char str4[] PROGMEN = "Ohayōgozaimasu, ogenkidesuka?";
char str5[] PROGMEN = "annyeonghaseyo, jal jinaesinayo?";

char *table[] = {str0, str1, str2, str3, str4, str5, str6};

enum
{
    e_French = 0,
    e_Spanish,
    e_English,
    e_Turkish,
    e_Japaness,
    e_Corean
}
/* Direccion donde quiero que inicie en memoria */
#define EEPROM_ADDR 0
#define EEPROM_PAYLOAD_SIZE 8

typedef struct
{
    char sing[4];
    uint8_t version;
    uint8_t payload[8];
    uint16_t chksum;
} eepromm_data_t;

void eeprom_defaul(void)
{
    eepromm_data_t default;
    default.sing[0] = 'U';
    default.sing[1] = 'A';
    default.sing[2] = 'B';
    default.sing[3] = 'C';
    default.version = 0;
    for (uint8_t idx = 0; idx < EEPROM_PLAYLOAD_SIZE; idx++)
        default.playload[idx] = 0;
    default.chksum = ~(0);
}

void EEPROM_write(unsigned int uiAddress, unsigned char ucData)
{
    /* Wait for completion of previous write */
    while (EECR & (1 << EEPE))
        ;
    /* Set up address and Data Registers */
    EEAR = uiAddress;
    EEDR = ucData;
    /* Write logical one to EEMPE */
    EECR |= (1 << EEMPE);
    /* Start eeprom write by setting EEPE */
    EECR |= (1 << EEPE);
}

unsigned char EEPROM_read(unsigned int uiAddress)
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

int main()
{
    uint8_t idx = 0;
    char tecla;
    uint8_t user_lenguaje;
    char data;

    while (1)
    {
        for (idx = 0; idx < 4096; idx++)
        {
            data = EEPROM_read(idx);
            UART_putchar(data);
        }
        while (data)
            ;

#if 0
        
      do
     {
         data = pgm_ready_byte(table[1] + idx);
         UART_putchar(data);
         idx++;
     } while (data);

#endif
    }
    /*
    UART_puts(table[1]);
    while (1)
        ;
    */
    return 0;
}