#include "../src/bsd_usb_hid_ascii.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 usb_kbd_keys s={0};uint8_t out[USB_KBD_MAX_BYTES],r[8]={0,0,4,5};
 assert(usb_kbd_report(&s,r,8,out)==2&&out[0]=='a'&&out[1]=='b');
 assert(usb_kbd_report(&s,r,8,out)==0);
 r[2]=1;assert(usb_kbd_report(&s,r,8,out)==0);r[2]=4;assert(usb_kbd_report(&s,r,8,out)==0);
 memset(r,0,8);usb_kbd_report(&s,r,8,out);
 r[0]=2;r[2]=4;assert(usb_kbd_report(&s,r,8,out)==1&&out[0]=='A');
 r[2]=42;assert(usb_kbd_report(&s,r,8,out)==1&&out[0]==127);
 r[0]=1;r[2]=6;assert(usb_kbd_report(&s,r,8,out)==1&&out[0]==3);
 r[0]=4;r[2]=82;assert(usb_kbd_report(&s,r,8,out)==4&&out[0]==27&&out[1]==27&&out[2]=='['&&out[3]=='A');
 memset(r,0,8);usb_kbd_report(&s,r,8,out);
 r[0]=4;r[2]=79;r[3]=80;r[4]=81;r[5]=82;r[6]=74;r[7]=77;
 assert(usb_kbd_report(&s,r,8,out)==24);
 puts("R26_USB_BOOT_HID_ASCII_HOST_PASS");return 0;
}
