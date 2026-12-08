#include "../src/bsd_usb_hid_ascii.h"
#include <assert.h>
#include <stdio.h>
static void test_us_ansi(void)
{
 /* Expected ASCII independently specified per HID usage (USB HID Keyboard/Keypad). */
 static const struct {uint8_t usage,normal,shifted;} cases[]={
  {0x1e,'1','!'},{0x1f,'2','@'},{0x20,'3','#'},{0x21,'4','$'},
  {0x22,'5','%'},{0x23,'6','^'},{0x24,'7','&'},{0x25,'8','*'},
  {0x26,'9','('},{0x27,'0',')'},
  {0x2d,'-','_'},{0x2e,'=','+'},{0x2f,'[','{'},{0x30,']','}'},
  {0x31,'\\','|'},{0x33,';',':'},{0x34,'\'','"'},{0x35,'\x60','~'},
  {0x36,',','<'},{0x37,'.','>'},{0x38,'/','?'}
 };
 for(unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);i++){
  const uint8_t mods[]={0,2,32};
  for(unsigned m=0;m<3;m++){
   usb_kbd_keys state={0};uint8_t out[USB_KBD_MAX_BYTES];
   uint8_t report[8]={mods[m],0,cases[i].usage,0,0,0,0,0};
   assert(usb_kbd_report(&state,report,8,out)==1);
   assert(out[0]==(m?cases[i].shifted:cases[i].normal));
   assert(usb_kbd_report(&state,report,8,out)==0);
   memset(report,0,sizeof(report));
   assert(usb_kbd_report(&state,report,8,out)==0);
  }
 }
 for(unsigned i=0;i<26;i++){
  uint8_t out[4];
  assert(usb_kbd_translate(0,(uint8_t)(4+i),out)==1&&out[0]=='a'+i);
  assert(usb_kbd_translate(2,(uint8_t)(4+i),out)==1&&out[0]=='A'+i);
  assert(usb_kbd_translate(32,(uint8_t)(4+i),out)==1&&out[0]=='A'+i);
 }
}
int main(void){
 test_us_ansi();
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
