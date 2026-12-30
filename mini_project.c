
#include <lpc21xx.h>
#include <string.h>
#include "lpc2129.h"

#define GLED (1<<18)
#define RLED (1<<19)
#define BUZ  (1<<20)

#define CART_BTN (1<<12)

#define NUM_ITEMS 3

void UART0_ISR(void) __irq;
void UART0_config(void);

void EINT_CONFIG(void);
void EINT0_ISR(void) __irq;
void EINT1_ISR(void) __irq;

// Product database
char ids[NUM_ITEMS][13] = {
    "060067A7DD1B",
    "060067E061E0",
    "060067882FC6"
};

char names[NUM_ITEMS][16] = {
    "MILK", "BREAD", "SOAP"
};

int prices[NUM_ITEMS] = {45, 30, 50};

// Cart status
unsigned char in_cart[NUM_ITEMS] = {0, 0, 0};

char rfid[13];

volatile unsigned char flag = 0;
volatile unsigned char i = 0;
volatile unsigned char n = 0;

volatile unsigned char EI0F = 0;
volatile unsigned char EI1F = 0;

volatile unsigned char scan_ready = 0;

int item_count = 0;
int total_bill = 0;

int main()
{
    unsigned char pending_item = 0;
    unsigned char pending_valid = 0;
    unsigned char k;

    PINSEL0 |= (1<<0) | (1<<2) | (1<<29);
    PINSEL1 |= 0x1;

    IODIR0 |= (0xFF<<2) | (1<<10) | (1<<11) |
              BUZ | GLED | RLED;

    // Cart button as input
    IODIR0 &= ~CART_BTN;

    // Initial output states
    IOSET0 = GLED | RLED;
    IOCLR0 = BUZ;

    LCD_INIT();

    LCD_CMD(0x81);
    LCD_STR("SMART SHOPPING");

    LCD_CMD(0xC4);
    LCD_STR("TROLLEY");

    UART0_config();
    EINT_CONFIG();

    while(1)
    {
        // CHECKOUT BUTTON - EINT0
        if(EI0F == 1)
        {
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

        // CANCEL BUTTON - EINT1
        if(EI1F == 1)
        {
            EI1F = 0;

            item_count = 0;
            total_bill = 0;

            for(k = 0; k < NUM_ITEMS; k++)
            {
                in_cart[k] = 0;
            }

            pending_valid = 0;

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

        // RFID SCAN RESULT
        if(scan_ready == 1)
        {
            scan_ready = 0;

            if(flag == 1)
            {
                flag = 0;

                pending_item = n;
                pending_valid = 1;

                LCD_CMD(0x01);

                LCD_CMD(0x80);
                LCD_STR(names[pending_item]);

                LCD_CMD(0xC0);
                LCD_STR("PRESS CART BTN");
            }

            else if(flag == 2)
            {
                flag = 0;
                pending_valid = 0;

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
        }

        // ADD / REMOVE CART BUTTON
        if(pending_valid == 1)
        {
            if((IOPIN0 & CART_BTN) == 0)
            {
                delay_ms(30);

                if((IOPIN0 & CART_BTN) == 0)
                {
                    // ADD ITEM
                    if(in_cart[pending_item] == 0)
                    {
                        in_cart[pending_item] = 1;

                        item_count++;

                        total_bill += prices[pending_item];

                        LCD_CMD(0x01);

                        LCD_CMD(0x80);
                        LCD_STR(names[pending_item]);
                        LCD_STR(" ADDED");

                        LCD_CMD(0xC0);
                        LCD_STR("TOTAL:");
                        LCD_INT(total_bill);

                        IOSET0 = BUZ;
                        IOCLR0 = GLED;

                        delay_ms(200);

                        IOCLR0 = BUZ;
                        IOSET0 = GLED;
                    }

                    // REMOVE ITEM
                    else
                    {
                        in_cart[pending_item] = 0;

                        item_count--;

                        total_bill -= prices[pending_item];

                        LCD_CMD(0x01);

                        LCD_CMD(0x80);
                        LCD_STR(names[pending_item]);
                        LCD_STR(" REMOVED");

                        LCD_CMD(0xC0);
                        LCD_STR("TOTAL:");
                        LCD_INT(total_bill);

                        IOSET0 = BUZ;
                        delay_ms(100);
                        IOCLR0 = BUZ;
                    }

                    pending_valid = 0;

                    delay_ms(1500);

                    LCD_CMD(0x01);
                }

                // Wait for button release
                while((IOPIN0 & CART_BTN) == 0);
            }
        }
    }
}

// UART0 CONFIGURATION
void UART0_config(void)
{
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

// UART0 ISR
void UART0_ISR(void) __irq
{
    unsigned char t;
    unsigned char found = 0;

    rfid[i++] = UART0_RX();

    if(i < 12)
    {
        VICVectAddr = 0;
        return;
    }

    rfid[12] = '\0';
    i = 0;

    for(t = 0; t < NUM_ITEMS; t++)
    {
        if(strcmp(rfid, ids[t]) == 0)
        {
            n = t;
            found = 1;
            break;
        }
    }

    if(found)
    {
        flag = 1;
    }
    else
    {
        flag = 2;
    }

    scan_ready = 1;

    VICVectAddr = 0;
}

// EXTERNAL INTERRUPT CONFIGURATION
void EINT_CONFIG(void)
{
    VICIntSelect = 0;

    VICVectCntl1 = (1<<5) | 14;
    VICVectAddr1 = (unsigned long)EINT0_ISR;

    VICVectCntl2 = (1<<5) | 15;
    VICVectAddr2 = (unsigned long)EINT1_ISR;

    VICIntEnable |= (1<<14) | (1<<15);

    EXTMODE = 0x00;
    EXTPOLAR = 0x00;
}

// EINT0 ISR - CHECKOUT
void EINT0_ISR(void) __irq
{
    EXTINT = (1<<0);

    EI0F = 1;

    VICVectAddr = 0;
}

// EINT1 ISR - CANCEL
void EINT1_ISR(void) __irq
{
    EXTINT = (1<<1);

    EI1F = 1;

    VICVectAddr = 0;
}
