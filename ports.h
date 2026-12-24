/* WAND - what the Brick can see plugged in, in words that fit on a photo */
#ifndef PORTS_H
#define PORTS_H
#define PORT_LINES 12
typedef struct { char text[PORT_LINES][76]; int loud[PORT_LINES]; int n, usb; } Ports;   /* usb: things on the USB port */
void ports_look(Ports *p);
#endif
