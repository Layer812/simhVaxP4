/* SPDX-License-Identifier: MIT
 * A164 normal-mode matrix, ASCII semantics based on X68KTab5 A164 bridge.
 * 5 rows x 14 columns. Aa/Sym/Ctrl/Alt are held modifiers.
 */
#ifndef BSD_A164_ASCII_H
#define BSD_A164_ASCII_H
#include <stdint.h>
#include <string.h>
enum { A164_UP=128,A164_LEFT,A164_DOWN,A164_RIGHT };
static const uint8_t a164_base[70]={
  27,'1','2','3','4','5','6','7','8','9','0','-','+',127,
  96,'!','@','#','$','%','^','&','*','(',')','[',']',92,
  9,'q','w','e','r','t','y','u','i','o','p',';',39,127,
  0,0,'a','s','d','f','g','h','j','k','l',A164_UP,'_',13,
  0,0,'z','x','c','v','b','n','m','.',A164_LEFT,A164_DOWN,A164_RIGHT,' '
};
static const uint8_t a164_sym[70]={
  27,'1','2','3','4','5','6','7','8','9','0','-','+',127,
  '~','?','@','#','$','%','^','&','/','<','>','{','}','|',
  9,'q','w','e','r','t','y','u','i','o','p',':','"',127,
  0,0,'a','s','d','f','g','h','j','k','l',A164_UP,'=',13,
  0,0,'z','x','c','v','b','n','m',',',A164_LEFT,A164_DOWN,A164_RIGHT,' '
};
typedef struct {uint8_t down[70];} a164_keys;
static inline unsigned a164_event(a164_keys *s,uint8_t raw,uint8_t out[4])
{
  if(raw==255)return 0;
  unsigned r=(raw>>4)&7,c=raw&15;
  if(r>=5||c>=14)return 0;
  unsigned i=r*14+c,pressed=(raw>>7)&1;
  if(s->down[i]==pressed)return 0;
  s->down[i]=pressed;
  if(!pressed||i==42||i==43||i==56||i==57)return 0;
  unsigned ch=s->down[42]?a164_sym[i]:a164_base[i],n=0;
  if(ch>=A164_UP&&ch<=A164_RIGHT){
    if(s->down[57])out[n++]=27;
    out[n++]=27;out[n++]='[';
    out[n++]=(uint8_t)(ch==A164_UP?'A':ch==A164_LEFT?'D':ch==A164_DOWN?'B':'C');
    return n;
  }
  if(s->down[43]&&ch>='a'&&ch<='z')ch-=32;
  if(s->down[56]){
    if(ch>='a'&&ch<='z')ch-=32;
    if(ch>='@'&&ch<='_')ch&=31;
    else if(ch==' ')ch=0;
    else if(ch=='?')ch=127;
  }
  if(s->down[57])out[n++]=27;
  out[n++]=(uint8_t)ch;
  return n;
}
#endif
