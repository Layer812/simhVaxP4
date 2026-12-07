/* SPDX-License-Identifier: MIT
 * Original ASCII keyboard model inspired by X68KTab5 buffered SEND UX.
 * No X68000 scancodes; never deliver unsent draft to the VAX.
 */
#ifndef BSD_TOUCH_KEYBOARD_H
#define BSD_TOUCH_KEYBOARD_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
enum { BK_CAP=80, BK_CHAR, BK_SHIFT, BK_CTRL, BK_BS, BK_SEND, BK_ENTER_SEND, BK_CLOSE };
typedef struct { const char *label; uint8_t lo,hi,units,kind; } bk_key;
#define BK_C(a,b) {0,a,b,1,BK_CHAR}
#define BK_S(label,c,u) {label,c,c,u,BK_CHAR}
#define BK_A(label,u,kind) {label,0,0,u,kind}
static const bk_key bk_r0[]={BK_S("ESC",27,2),BK_S("TAB",9,2),BK_S("^C",3,2),BK_S("^D",4,2),BK_S("^U",21,2),BK_S("^Z",26,2),BK_A("BS",2,BK_BS),BK_S("DEL",127,2)};
static const bk_key bk_r1[]={BK_C('1','!'),BK_C('2','"'),BK_C('3','#'),BK_C('4','$'),BK_C('5','%'),BK_C('6','&'),BK_C('7',39),BK_C('8','('),BK_C('9',')'),BK_C('0','0'),BK_C('-','='),BK_C('^','~'),BK_C(92,'|'),BK_A("BS",2,BK_BS)};
static const bk_key bk_r2[]={BK_S("TAB",9,2),BK_C('q','Q'),BK_C('w','W'),BK_C('e','E'),BK_C('r','R'),BK_C('t','T'),BK_C('y','Y'),BK_C('u','U'),BK_C('i','I'),BK_C('o','O'),BK_C('p','P'),BK_C('@',96),BK_C('[','{'),BK_S("RET",13,2)};
static const bk_key bk_r3[]={BK_A("CTRL",2,BK_CTRL),BK_C('a','A'),BK_C('s','S'),BK_C('d','D'),BK_C('f','F'),BK_C('g','G'),BK_C('h','H'),BK_C('j','J'),BK_C('k','K'),BK_C('l','L'),BK_C(';','+'),BK_C(':','*'),BK_C(']','}'),BK_A("RET+SEND",3,BK_ENTER_SEND)};
static const bk_key bk_r4[]={BK_A("SHIFT",2,BK_SHIFT),BK_C('z','Z'),BK_C('x','X'),BK_C('c','C'),BK_C('v','V'),BK_C('b','B'),BK_C('n','N'),BK_C('m','M'),BK_C(',','<'),BK_C('.','>'),BK_C('/','?'),BK_C('_','_'),BK_A("SHIFT",2,BK_SHIFT)};
static const bk_key bk_r5[]={BK_A("CLOSE",2,BK_CLOSE),BK_S("SPACE",' ',8),BK_A("SEND",4,BK_SEND),BK_A("RET+SEND",4,BK_ENTER_SEND)};
#undef BK_C
#undef BK_S
#undef BK_A
typedef struct {const bk_key *keys; unsigned n;} bk_row;
#define BK_ROW(a) {a,sizeof(a)/sizeof(a[0])}
static const bk_row bk_rows[]={BK_ROW(bk_r0),BK_ROW(bk_r1),BK_ROW(bk_r2),BK_ROW(bk_r3),BK_ROW(bk_r4),BK_ROW(bk_r5)};
#undef BK_ROW
typedef struct { uint8_t draft[BK_CAP],pending[BK_CAP+1]; unsigned n,head,end,shift,ctrl; } bk_state;
static inline void bk_rect(unsigned r,unsigned k,unsigned *x,unsigned *w)
{
    const bk_row *row=&bk_rows[r]; unsigned total=0,used=0;
    for(unsigned i=0;i<row->n;i++){total+=row->keys[i].units;if(i<k)used+=row->keys[i].units;}
    unsigned usable=78-(row->n-1);
    *x=1+usable*used/total+k;
    *w=usable*(used+row->keys[k].units)/total-usable*used/total;
}
static inline int bk_pop(bk_state *s)
{
    if(s->head==s->end)return -1;
    int c=s->pending[s->head++];
    if(s->head==s->end)s->head=s->end=0;
    return c;
}
/* Return 1 only when overlay should close. Full send queue never drops draft. */
static inline int bk_press(bk_state *s,const bk_key *k)
{
    switch(k->kind){
    case BK_SHIFT:s->shift^=1;return 0;
    case BK_CTRL:s->ctrl^=1;return 0;
    case BK_BS:if(s->n)--s->n;return 0;
    case BK_CLOSE:s->shift=s->ctrl=0;return 1;
    case BK_SEND:case BK_ENTER_SEND:
        if(s->end!=s->head||(!s->n&&k->kind==BK_SEND))return 0;
        memcpy(s->pending,s->draft,s->n);s->head=0;s->end=s->n;
        if(k->kind==BK_ENTER_SEND)s->pending[s->end++]=13;
        s->n=s->shift=s->ctrl=0;return 1;
    default:
        if(s->n<BK_CAP){
            unsigned c=s->shift?k->hi:k->lo;
            if(s->ctrl&&c>='a'&&c<='z')c-=32;
            if(s->ctrl&&c>='@'&&c<='_')c&=31;
            s->draft[s->n++]=(uint8_t)c;
        }
        return 0;
    }
}
#endif
