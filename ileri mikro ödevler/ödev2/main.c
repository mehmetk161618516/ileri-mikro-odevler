#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "inc/hw_memmap.h"
#include "inc/hw_ints.h"
#include "driverlib/sysctl.h"
#include "driverlib/gpio.h"
#include "driverlib/uart.h"
#include "driverlib/pin_map.h"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"

// LCD Pin Tanýmlarý (Port B)
#define LCD_PORT GPIO_PORTB_BASE
#define RS GPIO_PIN_0
#define E  GPIO_PIN_1

volatile uint8_t saat = 0, dakika = 0, saniye = 0;
volatile bool ekranGuncelle = true;

char gelenBuffer[32];
uint8_t bufIndex = 0;
char altSatirMesaj[17] = "Veri Bekleniyor ";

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

void LCD_Yaz(char *str) {
    while (*str) LCD_Karakter(*str++);
}

void LCD_Konum(uint8_t satir, uint8_t sutun) {
    LCD_Komut((satir == 0 ? 0x80 : 0xC0) + sutun);
}

void LCD_Baslat(void) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOB);
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOB));
    GPIOPinTypeGPIOOutput(LCD_PORT, 0xFF);
    SysCtlDelay(500000);
    LCD_Komut(0x02); // 4-bit mod
    LCD_Komut(0x28); // 2 satýr, 5x7
    LCD_Komut(0x0C); // Ekran açýk, imleç kapalý
    LCD_Komut(0x01); // Temizle
}

// --- 1 Saniyelik Timer0 Kesmesi ---
void Timer0IntHandler(void) {
    TimerIntClear(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    saniye++;
    if (saniye >= 60) { saniye = 0; dakika++; }
    if (dakika >= 60) { dakika = 0; saat++; }
    if (saat >= 24)   { saat = 0; }
    ekranGuncelle = true;
}

void UART_VeriIsle(char *veri) {
    if (veri[0] == 'S' && strlen(veri) >= 9) {
        // Format: S14:30:05
        saat   = atoi(&veri[1]);
        dakika = atoi(&veri[4]);
        saniye = atoi(&veri[7]);
        ekranGuncelle = true;
    } else if (veri[0] == 'M') {
        // Format: MMerhaba
        snprintf(altSatirMesaj, sizeof(altSatirMesaj), "%-16.16s", &veri[1]);
        ekranGuncelle = true;
    }
}

int main(void) {
    // 40 MHz Sistem Saati
    SysCtlClockSet(SYSCTL_SYSDIV_5 | SYSCTL_USE_PLL | SYSCTL_OSC_MAIN | SYSCTL_XTAL_16MHZ);
    LCD_Baslat();

    // UART0 Kurulumu (9600 Baud)
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UART0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    GPIOPinConfigure(GPIO_PA0_U0RX);
    GPIOPinConfigure(GPIO_PA1_U0TX);
    GPIOPinTypeUART(GPIO_PORTA_BASE, GPIO_PIN_0 | GPIO_PIN_1);
    UARTConfigSetExpClk(UART0_BASE, SysCtlClockGet(), 9600,
                        UART_CONFIG_WLEN_8 | UART_CONFIG_STOP_ONE | UART_CONFIG_PAR_NONE);

    // Timer0 Kurulumu (1 Saniye)
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    TimerConfigure(TIMER0_BASE, TIMER_CFG_PERIODIC);
    TimerLoadSet(TIMER0_BASE, TIMER_A, SysCtlClockGet() - 1);
    IntEnable(INT_TIMER0A);
    TimerIntEnable(TIMER0_BASE, TIMER_TIMA_TIMEOUT);
    IntMasterEnable();
    TimerEnable(TIMER0_BASE, TIMER_A);

    char saatStr[17];

    while (1) {
        // UART'tan gelen karakterleri oku
        while (UARTCharsAvail(UART0_BASE)) {
            char c = UARTCharGetNonBlocking(UART0_BASE);
            if (c == '\n' || c == '\r') {
                gelenBuffer[bufIndex] = '\0';
                if (bufIndex > 0) UART_VeriIsle(gelenBuffer);
                bufIndex = 0;
            } else if (bufIndex < sizeof(gelenBuffer) - 1) {
                gelenBuffer[bufIndex++] = c;
            }
        }

        if (ekranGuncelle) {
            ekranGuncelle = false;
            snprintf(saatStr, sizeof(saatStr), "Saat: %02d:%02d:%02d  ", saat, dakika, saniye);
            LCD_Konum(0, 0);
            LCD_Yaz(saatStr);
            LCD_Konum(1, 0);
            LCD_Yaz(altSatirMesaj);
        }
    }
}
