/* SPDX-License-Identifier: MIT
 * USB boot keyboard report -> BSD ASCII. US ANSI layout.
 * Only new keys generate bytes; rollover reports do not destroy key state.
 */
#ifndef BSD_USB_HID_ASCII_H
#define BSD_USB_HID_ASCII_H
#include <stdint.h>
#include <string.h>
enum { USB_KBD_MAX_BYTES=24 };
typedef struct {uint8_t down[6];} usb_kbd_keys;
static inline unsigned usb_kbd_translate(uint8_t mod,uint8_t key,uint8_t out[4])
{
  unsigned shift=(mod&0x22)!=0,ctrl=(mod&0x11)!=0,alt=(mod&0x44)!=0,n=0,ch=0;
  if(key>=4&&key<=29) ch=(shift?'A':'a')+key-4;
  else if(key>=30&&key<=39) ch=(unsigned char)(shift?"!@#$%^&*()":"1234567890")[key-30];
  else if(key>=45&&key<=56) {
    static const unsigned char plain[]={45,61,91,93,92,35,59,39,96,44,46,47};
    static const unsigned char upper[]={95,43,123,125,124,126,58,34,126,60,62,63};
    ch=(shift?upper:plain)[key-45];
  } else switch(key){
    case 40:case 88:ch=13;break;
    case 41:ch=27;break;
    case 42:case 76:ch=127;break;
    case 43:ch=9;break;
    case 44:ch=' ';break;
    case 79:case 80:case 81:case 82:case 74:case 77:
      if(alt)out[n++]=27;
      out[n++]=27;out[n++]='[';
      out[n++]=(uint8_t)(key==79?'C':key==80?'D':key==81?'B':key==82?'A':key==74?'H':'F');
      return n;
    case 84:ch='/';break; case 85:ch='*';break;
    case 86:ch='-';break; case 87:ch='+';break;
    case 89:case 90:case 91:case 92:case 93:case 94:case 95:case 96:case 97:ch='1'+key-89;break;
    case 98:ch='0';break;case 99:ch='.';break;
    default:return 0;
  }
  if(ctrl){
    if(ch>='a'&&ch<='z')ch-=32;
    if(ch>='@'&&ch<='_')ch&=31;
    else if(ch==' ')ch=0;
    else if(ch=='?')ch=127;
  }
  if(alt)out[n++]=27;
  out[n++]=(uint8_t)ch;
  return n;
}
static inline unsigned usb_kbd_report(usb_kbd_keys *state,const uint8_t *r,unsigned len,uint8_t out[USB_KBD_MAX_BYTES])
{
  if(len!=8)return 0;
  for(unsigned i=2;i<8;i++)if(r[i]>=1&&r[i]<=3)return 0;
  unsigned n=0;
  for(unsigned i=2;i<8;i++){
    uint8_t key=r[i];
    if(!key)continue;
    unsigned seen=0;
    for(unsigned j=0;j<6;j++)if(state->down[j]==key)seen=1;
    for(unsigned j=2;j<i;j++)if(r[j]==key)seen=1;
    if(!seen)n+=usb_kbd_translate(r[0],key,out+n);
  }
  memcpy(state->down,r+2,6);
  return n;
}
#endif
