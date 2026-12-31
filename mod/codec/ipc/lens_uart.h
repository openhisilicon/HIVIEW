#ifndef __lens_uart_h__
#define __lens_uart_h__

enum {
  LENS_UART_T0 = 4,
  LENS_UART_T1 = 5,
};

enum {
  LENS_UART_CMD_CAL  = 0,     //args = -1;
  LENS_UART_CMD_ZPOS_GET = 1, //args = int; 倍数格式Q8.8: 3.9倍 = 3*10 + 9;
  LENS_UART_CMD_ZPOS_SET = 2, //args = int; 倍数格式Q8.8: 3.9倍 = 3*10 + 9;
};

int lens_uart_start(int ch, int type, char *ttyAMA, int (*cb)(int ch, int cmd, void* args));
int lens_uart_ctl(int ch, int cmd, void* args);

int lens_uart_zoom(int ch,  int dir, int speed);
int lens_uart_focus(int ch,  int dir, int speed);
int lens_uart_stop(int ch);


#endif //__lens_uart_h__
