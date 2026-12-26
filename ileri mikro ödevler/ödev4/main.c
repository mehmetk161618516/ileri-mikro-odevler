#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/adc.h"
#include "driverlib/uart.h"
#include "driverlib/pin_map.h"

// LCD Pin Tanýmlarý (4. Ödevle Ayný - Port B)
#define LCD_PORT GPIO_PORTB_BASE
#define RS GPIO_PIN_0
#define E  GPIO_PIN_1

// --- LCD Fonksiyonlarý ---
void LCD_Nibble(uint8_t nibble) {
    GPIOPinWrite(LCD_PORT, 0xF0, (nibble & 0x0F) << 4);
    GPIOPinWrite(LCD_PORT, E, E);
    SysCtlDelay(2000);
    GPIOPinWrite(LCD_PORT, E, 0);
    SysCtlDelay(2000);
}

void LCD_Komut(uint8_t cmd) {
    GPIOPinWrite(LCD_PORT, RS, 0);
    LCD_Nibble(cmd >> 4);
    LCD_Nibble(cmd & 0x0F);
    SysCtlDelay(50000);
}

void LCD_Karakter(char c) {
    GPIOPinWrite(LCD_PORT, RS, RS);
    LCD_Nibble(c >> 4);
    LCD_Nibble(c & 0x0F);
    SysCtlDelay(5000);
}

void LCD_Yaz(const char *str) {
    while (*str) LCD_Karakter(*str++);
}

void LCD_Sayi(uint32_t sayi) {
    char buf[12];
    int i = 0;
    if (sayi == 0) {
        LCD_Karakter('0');
        return;
    }
    while (sayi > 0) {
        buf[i++] = (char)('0' + (sayi % 10));
        sayi /= 10;
    }
    while (i > 0) {
        LCD_Karakter(buf[--i]);
    }
}

void LCD_Konum(uint8_t satir, uint8_t sutun) {
    LCD_Komut((satir == 0 ? 0x80 : 0xC0) + sutun);
}

void LCD_Baslat(void) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB));
    GPIOPinTypeGPIOOutput(LCD_PORT, 0xFF);
    SysCtlDelay(500000);
    LCD_Komut(0x02); // 4-bit mod
    LCD_Komut(0x28); // 2 satýr, 5x7
    LCD_Komut(0x0C); // Ekran açýk, imleç kapalý
    LCD_Komut(0x01); // Temizle
}

// --- UART Fonksiyonlarý ---
void UART_StringGonder(const char *str) {
    while (*str) {
        UARTCharPut(UART0_BASE, *str++);
    }
}

void UART_SayiGonder(uint32_t sayi) {
    char buf[12];
    int i = 0;
    if (sayi == 0) {
        UARTCharPut(UART0_BASE, '0');
        return;
    }
    while (sayi > 0) {
        buf[i++] = (char)('0' + (sayi % 10));
        sayi /= 10;
    }
    while (i > 0) {
        UARTCharPut(UART0_BASE, buf[--i]);
    }
}

int main(void) {
    uint32_t adcDeger[1];
    uint32_t sicaklik10, tam, ondalik;

    // 40 MHz Sistem Saati
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ);
    LCD_Baslat();

    // UART0 Kurulumu (PA0: RX, PA1: TX, 9600 Baud)
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_UART0));
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA));

    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), 9600,
                        UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE);

    // ADC0 ve PE3 (AIN0) Kurulumu
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_ADC0));
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE));

    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_3);

    ADCSequenceDisable(ADC0_BASE, 3);
    ADCSequenceConfigure(ADC0_BASE, 3, ADC_TRIGGER_PROCESSOR, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 3, 0, ADC_CTL_CH0 | ADC_CTL_IE | ADC_CTL_END);
    ADCSequenceEnable(ADC0_BASE, 3);
    ADCIntClear(ADC0_BASE, 3);

    while (1) {
        // ADC Okumasý Baþlat
        ADCProcessorTrigger(ADC0_BASE, 3);
        while (!ADCIntStatus(ADC0_BASE, 3, false));
        ADCIntClear(ADC0_BASE, 3);
        ADCSequenceDataGet(ADC0_BASE, 3, adcDeger);

        // LM35DZ Sýcaklýk Hesabý (Tam sayý ile: 10 mV/°C, 3.3V Referans, 12-bit ADC)
        sicaklik10 = (adcDeger[0] * 3300UL) / 4095UL;
        tam = sicaklik10 / 10;
        ondalik = sicaklik10 % 10;

        // LCD'ye Yazdýr
        LCD_Konum(0, 0);
        LCD_Yaz("ADC: ");
        LCD_Sayi(adcDeger[0]);
        LCD_Yaz("      ");

        LCD_Konum(1, 0);
        LCD_Yaz("Sicaklik:");
        LCD_Sayi(tam);
        LCD_Karakter('.');
        LCD_Sayi(ondalik);
        LCD_Yaz(" C  ");

        // UART ile SharpDevelop'a Gönder
        UART_StringGonder("ADC: ");
        UART_SayiGonder(adcDeger[0]);
        UART_StringGonder(" | Sicaklik: ");
        UART_SayiGonder(tam);
        UARTCharPut(UART0_BASE, '.');
        UART_SayiGonder(ondalik);
        UART_StringGonder(" C\r\n");

        // ~0.5 Saniye Bekle
        SysCtlDelay(SysCtlClockGet() / 6);
    }
}
