#include<lpc21xx.h>

#define LCD_PINS (0xff<<2)
#define RS (1<<10)
#define E (1<<11)


/*LCD HEADERS
void LCD_FLOAT(float );
void LCD_INT(int );
void LCD_STR(unsigned char *);
void LCD_RSTR(unsigned char *);
void LCD_INIT();
void LCD_CMD(unsigned char );
void LCD_DATA(unsigned char );
void CGRAM(unsigned char, unsigned char[]);
void delay_ms(unsigned int );

unsigned char UART0_RX(void);
*/


void delay_ms(unsigned int ms){
	T0PR = 14999;
	T0TCR = 0X01;
	while(T0TC<ms);
	T0TCR = 0X03;
	T0TCR = 0X00;
}

void delay_ms1(unsigned int ms){
	T1PR = 14999;
	T1TCR = 0X01;
	while(T1TC<ms);
	T1TCR = 0X03;
	T1TCR = 0X00;
}

void LCD_CMD(unsigned char cmd){
	IOCLR0 = (0xff<<2);//LCD_PINS;//
	IOSET0 = cmd<<2;
	IOCLR0 = RS;
	IOSET0 = E;
	delay_ms(2);
	IOCLR0 = E;
}	

void LCD_DATA(unsigned char d){
	IOCLR0 = (0xff<<2);//LCD_PINS;//
	IOSET0 = d<<2;
	IOSET0 = RS;
	IOSET0 = E;
	delay_ms(2);
	IOCLR0 = E;
}

void LCD_INIT(){
	IODIR0 |= (0xff<<2)|(1<<10)|(1<<11); //LCD_PINS|RS|E;//
	LCD_CMD(0X01);
	LCD_CMD(0X02);
	LCD_CMD(0X0C);
	LCD_CMD(0X38);
}

void  LCD_STR(char *s){
	while(*s)
		LCD_DATA(*s++);
}

void LCD_RSTR(char *p){
	unsigned char n=0,i, j;
	char *t = p;
	while(n++, *t++);
	for(i=0; i<n-1; i++){
		for(j=i; p[j]; j++){
			LCD_DATA(p[j]);
		}
		delay_ms(50);
		LCD_CMD(0x01);
		LCD_CMD(0xC0);
	}
	
}
void LCD_INT(int n){
	unsigned char a[5];
	int i=0;
	if(n==0)
		LCD_DATA('0');
	
	else {
		if(n<0){
			LCD_DATA('-');
			n=-n;
		}
		while(n>0){
		  a[i++]=n%10;
		  n=n/10;
		}
		for(i=i-1; i>=0;i--){
		  LCD_DATA(a[i]+48);
		}
	}//ELSE CLOSE
}//FUNCTION CLOSE


void LCD_FLOAT(float f){
	int n;
	n=f;
	LCD_INT(n);
	LCD_DATA('.');
	n=(f-n)*100000;
	LCD_INT(n);
}

void CGRAM(unsigned char n, unsigned char a[]){	
	unsigned char i;
	LCD_CMD(0X40);
	for(i=0; i<(n*8);i++)
		LCD_DATA(a[i]);
}


unsigned char UART0_RX(void){
	unsigned char temp;
	while((U0LSR&1)==0);
	temp = U0RBR;
	return temp;
	
}
