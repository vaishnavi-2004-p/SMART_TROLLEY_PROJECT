#include <lpc21xx.h>
#include <string.h>
#include "lpc2129.h"

#define GLED (1<<18)
#define RLED (1<<19)
#define BUZ  (1<<20)

#define NUM_ITEMS 3

void UART0_ISR(void) __irq;
void UART0_config(void);

void EINT_CONFIG(void);
void EINT0_ISR(void) __irq;
void EINT1_ISR(void) __irq;

// Product database (same RFID tags from your original code)
char ids[NUM_ITEMS][13]   = {"060067A7DD1B", "060067E061E0", "060067882FC6"};
char names[NUM_ITEMS][16] = {"MILK", "BREAD", "SOAP"};
int  prices[NUM_ITEMS]    = {45, 30, 50};

// Track which items are currently in the trolley (0 = not in cart, 1 = in cart)
unsigned char in_cart[NUM_ITEMS] = {0, 0, 0};

char rfid[13];
volatile unsigned char flag = 0, i = 0, n = 0;
volatile unsigned char EI0F = 0, EI1F = 0;
int item_count = 0;
int total_bill = 0;

int main() {
    PINSEL0 |= (1<<0) | (1<<2) | (1<<29);
    PINSEL1 |= 0x1;
    IODIR0  |= (0xFF<<2) | (1<<10) | (1<<11) | BUZ | GLED | RLED;

    // Turn LEDs and Buzzer OFF initially (assuming active-low LEDs as in original code)
    IOSET0 = GLED | RLED;
    IOCLR0 = BUZ;

    LCD_INIT();
    LCD_CMD(0x81);
    LCD_STR("SMART SHOPPING");
    LCD_CMD(0xC4);
    LCD_STR("TROLLEY");

    UART0_config();
    EINT_CONFIG();

    while(1) {
        // External Interrupt 0: Checkout button
        if(EI0F == 1) {
            EI0F = 0;
            LCD_CMD(0x01);
            LCD_CMD(0x80);
            LCD_STR("ITEMS:");
            LCD_INT(item_count);
            LCD_CMD(0xC0);
            LCD_STR("TOTAL BILL:Rs");
            LCD_INT(total_bill);

            IOSET0 = BUZ;
            delay_ms(150);
            IOCLR0 = BUZ;
            delay_ms(3000);
            LCD_CMD(0x01);
        }

        // External Interrupt 1: Cancel bill / Clear all items
        if(EI1F == 1) {
            unsigned char k;
            EI1F = 0;
            item_count = 0;
            total_bill = 0;
            for(k = 0; k < NUM_ITEMS; k++) {
                in_cart[k] = 0;
            }

            LCD_CMD(0x01);
            LCD_CMD(0x81);
            LCD_STR("BILL CANCELLED");
            LCD_CMD(0xC2);
            LCD_STR("CART CLEARED");

            IOSET0 = BUZ;
            delay_ms(150);
            IOCLR0 = BUZ;
            delay_ms(2500);
            LCD_CMD(0x01);
        }

        // Flag 1: Valid item ADDED to trolley
        if(flag == 1) {
            flag = 0;
            in_cart[n] = 1;
            item_count++;
            total_bill += prices[n];

            LCD_CMD(0x01);
            LCD_CMD(0x80);
            LCD_STR(names[n]);
            LCD_STR(" Rs:");
            LCD_INT(prices[n]);

            LCD_CMD(0xC0);
            LCD_STR("QTY:");
            LCD_INT(item_count);
            LCD_STR(" TOT:");
            LCD_INT(total_bill);

            IOSET0 = BUZ;
            IOCLR0 = GLED;
            delay_ms(200);
            IOCLR0 = BUZ;
            IOSET0 = GLED;

            delay_ms(2000);
            LCD_CMD(0x01);
        }

        // Flag 2: INVALID TAG scanned
        else if(flag == 2) {
            flag = 0;
            LCD_CMD(0x01);
            LCD_CMD(0x82);
            LCD_STR("INVALID TAG");

            IOSET0 = BUZ;
            IOCLR0 = RLED;
            delay_ms(2000);
            IOCLR0 = BUZ;
            IOSET0 = RLED;

            LCD_CMD(0x01);
        }

        // Flag 3: Same tag scanned again -> ITEM REMOVED
        else if(flag == 3) {
            flag = 0;
            in_cart[n] = 0;
            item_count--;
            total_bill -= prices[n];

            LCD_CMD(0x01);
            LCD_CMD(0x80);
            LCD_STR(names[n]);
            LCD_CMD(0xC0);
            LCD_STR("ITEM REMOVED");

            IOSET0 = BUZ;
            delay_ms(100);
            IOCLR0 = BUZ;

            delay_ms(2000);
            LCD_CMD(0x01);
        }
    }
}

// UART0 CONFIGURATION
void UART0_config(void) {
    U0LCR = 0x83;
    U0DLL = 97;
    U0DLM = 0;
    U0LCR = 0x03;

    VICIntSelect = 0;
    VICVectCntl0 = (1<<5) | 6;
    VICVectAddr0 = (unsigned long)UART0_ISR;
    VICIntEnable |= (1<<6);
    U0IER = (1<<0);
}

// UART0 ISR CODE
void UART0_ISR(void) __irq {
    unsigned char t, found = 0;

    rfid[i++] = UART0_RX();

    if(i < 12) {
        VICVectAddr = 0;
        return;
    }

    rfid[12] = '\0';
    i = 0;

    for(t = 0; t < NUM_ITEMS; t++) {
        if(strcmp(rfid, ids[t]) == 0) {
            n = t;
            found = 1;
            break;
        }
    }

    if(found) {
        if(in_cart[n] == 0) {
            flag = 1; // Add item
        } else {
            flag = 3; // Remove item
        }
    } else {
        flag = 2; // Invalid tag
    }

    VICVectAddr = 0;
}

// EXTERNAL INTERRUPT CONFIGURATION
void EINT_CONFIG(void) {
    VICIntSelect = 0;

    VICVectCntl1 = (1<<5) | 14;
    VICVectAddr1 = (unsigned long)EINT0_ISR;

    VICVectCntl2 = (1<<5) | 15;
    VICVectAddr2 = (unsigned long)EINT1_ISR;

    VICIntEnable |= (1<<14) | (1<<15);
    EXTMODE  = 0x00;
    EXTPOLAR = 0x00;
}

// EINT0 ISR (Checkout Button)
void EINT0_ISR(void) __irq {
    delay_ms1(250);
    EXTINT = (1<<0);
    EI0F = 1;
    VICVectAddr = 0;
}

// EINT1 ISR (Cancel / Reset Button)
void EINT1_ISR(void) __irq {
    delay_ms1(250);
    EXTINT = (1<<1);
    EI1F = 1;
    VICVectAddr = 0;
}
