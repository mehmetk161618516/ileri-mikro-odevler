#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "inc/hw_types.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"

void delay_ms(uint32_t ms) {
    SysCtlDelay((SysCtlClockGet() / 3000) * ms);
}

void LCD_Yarim(unsigned char veri) {
    GPIOPinWrite(GPIO_PORTB_BASE, 0xF0, veri & 0xF0);
    GPIOPinWrite(GPIO_PORTB_BASE, GPIO_PIN_1, GPIO_PIN_1); // E = 1
    SysCtlDelay(1000);
    GPIOPinWrite(GPIO_PORTB_BASE, GPIO_PIN_1, 0);          // E = 0
}

void LCD_Komut(unsigned char komut) {
    GPIOPinWrite(GPIO_PORTB_BASE, GPIO_PIN_0, 0);          // RS = 0
    LCD_Yarim(komut);
    LCD_Yarim(komut << 4);
    delay_ms(2);
}

void LCD_Karakter(unsigned char karakter) {
    GPIOPinWrite(GPIO_PORTB_BASE, GPIO_PIN_0, GPIO_PIN_0); // RS = 1
    LCD_Yarim(karakter);
    LCD_Yarim(karakter << 4);
    delay_ms(1);
}

void LCD_Yaz(char *metin) {
    while (*metin) {
        LCD_Karakter(*metin++);
    }
}

void LCD_Git(unsigned char satir, unsigned char sutun) {
    unsigned char adres = (satir == 1) ? (0x80 + sutun) : (0xC0 + sutun);
    LCD_Komut(adres);
}

void LCD_Baslat(void) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB)) {}
    GPIOPinTypeGPIOOutput(GPIO_PORTB_BASE, 0xFF);

    delay_ms(20);
    LCD_Yarim(0x30); delay_ms(5);
    LCD_Yarim(0x30); delay_ms(1);
    LCD_Yarim(0x30); delay_ms(1);
    LCD_Yarim(0x20); delay_ms(1); // 4-bit mod

    LCD_Komut(0x28); // 2 satýr, 5x8 font
    LCD_Komut(0x0C); // Ekran açýk, imleç kapalý
    LCD_Komut(0x06); // Ýmleç saða kayar
    LCD_Komut(0x01); // Ekraný temizle
    delay_ms(2);
}

int main(void) {
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ); // 40 MHz
    LCD_Baslat();

    LCD_Git(1, 0);
    LCD_Yaz("Mehmet Korkmaz");

    LCD_Git(2, 0);
    LCD_Yaz("G220100012");

    while (1) {
        LCD_Komut(0x18); // Tüm ekraný 1 karakter sola kaydýr (saða için 0x1C)
        delay_ms(350);
    }
}


