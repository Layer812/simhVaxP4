#ifndef BSD_LCD_TERMINAL_H
#define BSD_LCD_TERMINAL_H
void bsd_lcd_terminal_init(void);
void bsd_lcd_terminal_putc(unsigned char c);
int bsd_lcd_terminal_getc(void);
void bsd_lcd_terminal_finish(void);
#endif
