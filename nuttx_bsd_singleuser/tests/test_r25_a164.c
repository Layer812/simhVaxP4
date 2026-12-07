#include "../src/bsd_a164_ascii.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
  a164_keys s={0};uint8_t b[4];
  assert(a164_event(&s,0xff,b)==0);
  assert(a164_event(&s,0xf0,b)==0);
  assert(a164_event(&s,0xb2,b)==1&&b[0]=='a');
  assert(a164_event(&s,0xb2,b)==0);
  assert(a164_event(&s,0x32,b)==0);
  assert(a164_event(&s,0xb1,b)==0);
  assert(a164_event(&s,0xb2,b)==1&&b[0]=='A');
  a164_event(&s,0x32,b);a164_event(&s,0x31,b);
  a164_event(&s,0xc0,b);
  assert(a164_event(&s,0xb2,b)==1&&b[0]==1);
  a164_event(&s,0x32,b);a164_event(&s,0x40,b);
  assert(a164_event(&s,0xad,b)==1&&b[0]==127);
  assert(a164_event(&s,0x8d,b)==1&&b[0]==127);
  assert(a164_event(&s,0xbd,b)==1&&b[0]==13);
  assert(a164_event(&s,0xbb,b)==3&&b[0]==27&&b[1]=='['&&b[2]=='A');
  a164_event(&s,0xb0,b);
  assert(a164_event(&s,0x90,b)==1&&b[0]=='~');
  puts("R25_A164_ASCII_HOST_PASS");
  return 0;
}
