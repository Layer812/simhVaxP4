#include "../src/bsd_touch_keyboard.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
  bk_state s={0};bk_key a={0,'a','A',1,BK_CHAR},bs={"BS",0,0,2,BK_BS},
  shift={"SHIFT",0,0,2,BK_SHIFT},ctrl={"CTRL",0,0,2,BK_CTRL},
  send={"SEND",0,0,2,BK_SEND},ret={"RET+SEND",0,0,2,BK_ENTER_SEND};
  assert(bk_press(&s,&a)==0&&s.n==1&&bk_pop(&s)==-1);
  bk_press(&s,&bs);assert(s.n==0);
  bk_press(&s,&shift);bk_press(&s,&a);
  bk_press(&s,&ctrl);bk_press(&s,&a);
  assert(bk_press(&s,&ret)==1);
  bk_press(&s,&a);assert(bk_press(&s,&send)==0&&s.n==1);
  assert(bk_pop(&s)=='A'&&bk_pop(&s)==1&&bk_pop(&s)==13&&bk_pop(&s)==-1);
  assert(bk_press(&s,&send)==1&&bk_pop(&s)=='a');
  for(unsigned i=0;i<BK_CAP+1;i++)bk_press(&s,&a);
  assert(s.n==BK_CAP&&bk_press(&s,&ret)==1);
  for(unsigned i=0;i<BK_CAP;i++)assert(bk_pop(&s)=='a');
  assert(bk_pop(&s)==13&&bk_pop(&s)==-1);
  for(unsigned r=0;r<6;r++){unsigned last=0;
    for(unsigned k=0;k<bk_rows[r].n;k++){unsigned x,w;bk_rect(r,k,&x,&w);assert(w>=3&&x>=last&&x+w<=79);last=x+w;}}
  puts("R23_BUFFERED_ASCII_KEYBOARD_HOST_PASS");
  return 0;
}
