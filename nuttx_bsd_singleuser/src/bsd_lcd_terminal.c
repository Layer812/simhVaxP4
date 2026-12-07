/* SPDX-License-Identifier: MIT
 * R22 optional single-owner framebuffer mirror of VAX serial console.
 * 80x30, 16x24 pixel cells, 1280x720 logical landscape.
 * No second guest, input reader, framebuffer allocation or SD writes.
 */
#include <nuttx/config.h>
#include <nuttx/video/fb.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bsd_lcd_terminal.h"
#include "bsd_lcd_font8x8.h"
#include "bsd_touch_keyboard.h"
#include "bsd_vax_monotonic.h"
#include <nuttx/input/touchscreen.h>
#include <stddef.h>

enum { COLS=80, ROWS=29, CW=16, CH=24 };
static bk_state kb;
static int touch_fd=-1,overlay=0,contact=0;
static int64_t next_touch_us;
static unsigned char cells[ROWS][COLS];
static unsigned row, col, escape;
static int fd = -1;
static struct fb_videoinfo_s v;
static struct fb_planeinfo_s p;
static unsigned rotated;

static void draw_glyph(unsigned r,unsigned c,unsigned char ch,uint16_t fg,uint16_t bg)
{
  const unsigned char *glyph=font8x8_basic[ch&127];
  uint16_t *fb=p.fbmem;
  unsigned stride=p.stride/2;
  for(unsigned dy=0;dy<CH;++dy){
    unsigned y=r*CH+dy;
    unsigned bits=(dy>=4&&dy<20)?glyph[(dy-4)/2]:0;
    for(unsigned dx=0;dx<CW;++dx){
      unsigned x=c*CW+dx;
      unsigned pos=rotated?x*stride+(719-y):y*stride+x;
      fb[pos]=(bits&(1u<<(dx/2)))?fg:bg;
    }
  }
}
static void draw_cell(unsigned r,unsigned c)
{draw_glyph(r,c,cells[r][c],0xbfd7,0x0841);}
static void flush(unsigned r, unsigned c, int full)
{
  if (fd<0) return;
  /* Upstream updatearea flushes whole physical scanlines; use x=0. */
  struct fb_area_s a={.x=0,.y=0,.w=v.xres,.h=v.yres};
  if (!full) { a.y=rotated?c*CW:r*CH; a.h=rotated?CW:CH; }
  if (ioctl(fd,FBIO_UPDATE,(unsigned long)(uintptr_t)&a)<0) {
    close(fd);fd=-1;
    fprintf(stderr,"R22_LCD_UPDATE_FAILED_USB_CONTINUES\n");
  }
}
static void redraw(void)
{
  for(unsigned r=0;r<ROWS;++r)
    for(unsigned c=0;c<COLS;++c) draw_cell(r,c);
  for(unsigned c=0;c<COLS;++c)draw_glyph(29,c,' ',0xffff,0x2104);
  const char *key="KEYBOARD";
  for(unsigned c=0;key[c];++c)draw_glyph(29,70+c,key[c],0xffff,0x03ef);
  flush(0,0,1);
}
static void newline(void)
{
  col=0;
  if(++row<ROWS) return;
  row=ROWS-1;
  memmove(cells[0],cells[1],(ROWS-1)*COLS);
  memset(cells[row],' ',COLS);
  if(!overlay)redraw();
}
void bsd_lcd_terminal_init(void)
{
  if(fd>=0) return;
  fd=open("/dev/fb0",O_RDWR);
  if(fd<0) goto unavailable;
  memset(&v,0,sizeof(v));memset(&p,0,sizeof(p));
  if(ioctl(fd,FBIOGET_VIDEOINFO,(unsigned long)(uintptr_t)&v)<0 ||
     ioctl(fd,FBIOGET_PLANEINFO,(unsigned long)(uintptr_t)&p)<0 ||
     v.fmt!=FB_FMT_RGB16_565 || p.bpp!=16 || !p.fbmem ||
     !((v.xres==720 && v.yres==1280)||(v.xres==1280 && v.yres==720)) ||
     p.stride < v.xres*2u || (p.stride&1u) ||
     p.fblen < (size_t)p.stride*v.yres) goto unavailable;
  rotated=v.xres==720;
  row=col=escape=0;memset(cells,' ',sizeof(cells));
  redraw();
  if(fd>=0) printf("R22_LCD_TERMINAL_READY %ux%u logical=1280x720 cells=80x30\n",
                  (unsigned)v.xres,(unsigned)v.yres);
  if(fd>=0){
    touch_fd=open("/dev/input0",O_RDONLY|O_NONBLOCK);
    memset(&kb,0,sizeof(kb));overlay=contact=0;next_touch_us=0;
    printf("R23_TOUCH_KEYBOARD_%s\n",touch_fd>=0?"READY":"UNAVAILABLE");
  }
  fflush(stdout);return;
unavailable:
  if(fd>=0) close(fd);
  fd=-1;fprintf(stderr,"R22_LCD_UNAVAILABLE_USB_CONTINUES\n");
}
void bsd_lcd_terminal_putc(unsigned char ch)
{
  if(fd<0) return;
  ch &= 127;
  /* Basic console only: swallow ANSI CSI parameters, preserve plain text. */
  if(escape==1) { escape=ch=='['?2:0;return; }
  if(escape==2) { if(ch>=0x40 && ch<=0x7e) escape=0;return; }
  if(ch==27) {escape=1;return;}
  if(ch=='\r') {col=0;return;}
  if(ch=='\n') {newline();return;}
  if(ch==8 || ch==127) {if(col) --col;return;}
  if(ch=='\t') {unsigned n=8-col%8;while(n-- && fd>=0) bsd_lcd_terminal_putc(' ');return;}
  if(ch<32) return;
  if(col>=COLS) newline();
  if(fd<0) return;
  cells[row][col]=ch;
  if(!overlay){draw_cell(row,col);flush(row,col,0);}
  ++col;
}
static void label(unsigned r,unsigned x,unsigned width,const char *s,uint16_t fg,uint16_t bg)
{
  unsigned n=(unsigned)strlen(s);if(n>width)n=width;
  unsigned offset=(width-n)/2;
  for(unsigned c=0;c<width;c++)
    draw_glyph(r,x+c,(c>=offset&&c<offset+n)?(unsigned char)s[c-offset]:' ',fg,bg);
}
static void keyboard_draw(void)
{
  if(fd<0)return;
  for(unsigned r=0;r<30;r++)for(unsigned c=0;c<80;c++)draw_glyph(r,c,' ',0xffff,0x0841);
  label(0,1,78,"SOFTWARE KEYBOARD - Compose then SEND",0xffff,0x2104);
  char status[80];snprintf(status,sizeof(status),"INPUT BUFFER  %u / %u  SHIFT %s  CTRL %s",
      kb.n,BK_CAP,kb.shift?"ON":"OFF",kb.ctrl?"ON":"OFF");
  label(1,1,78,status,0xbdf7,0);
  char preview[2*BK_CAP+1];unsigned n=0;
  for(unsigned i=0;i<kb.n;i++){unsigned c=kb.draft[i];if(c<32||c==127){preview[n++]='^';preview[n++]=(char)(c==127?'?':c+64);}else preview[n++]=(char)c;}
  unsigned start=n>152?n-152:0;
  for(unsigned j=0;j<152;j++)draw_glyph(2+j/76,2+j%76,start+j<n?preview[start+j]:' ',0xffff,0);
  for(unsigned r=0;r<6;r++)for(unsigned k=0;k<bk_rows[r].n;k++){
    const bk_key *key=&bk_rows[r].keys[k];unsigned x,w;bk_rect(r,k,&x,&w);
    unsigned active=(key->kind==BK_SHIFT&&kb.shift)||(key->kind==BK_CTRL&&kb.ctrl);
    uint16_t bg=active||key->kind==BK_SEND||key->kind==BK_ENTER_SEND?0x03ef:0x2104;
    char face[2]={(char)(kb.shift?key->hi:key->lo),0};
    const char *s=key->label?key->label:face;
    for(unsigned dy=0;dy<3;dy++)label(5+r*4+dy,x,w,dy==1?s:"",0xffff,bg);
  }
  flush(0,0,1);
}
static void touch_press(int x,int y)
{
  if(x<0||x>=1280||y<0||y>=720)return;
  unsigned c=(unsigned)x/CW,r=(unsigned)y/CH;
  if(!overlay){
    if(r==29&&c>=68){overlay=1;keyboard_draw();}
    return;
  }
  if(r<5||r>=29||(r-5)%4==3)return;
  unsigned rr=(r-5)/4;
  for(unsigned k=0;k<bk_rows[rr].n;k++){
    unsigned xx,w;bk_rect(rr,k,&xx,&w);
    if(c<xx||c>=xx+w)continue;
    if(bk_press(&kb,&bk_rows[rr].keys[k])){overlay=0;redraw();}
    else keyboard_draw();
    break;
  }
}
int bsd_lcd_terminal_getc(void)
{
  if(fd>=0&&touch_fd>=0){
    int64_t now=bsd_vax_monotonic_us();
    if(now>=next_touch_us){
      next_touch_us=now+30000;
      union {struct touch_sample_s s;unsigned char bytes[SIZEOF_TOUCH_SAMPLE_S(16)];} sample;
      ssize_t got=read(touch_fd,sample.bytes,sizeof(sample.bytes));
      if(got>=(ssize_t)offsetof(struct touch_sample_s,point)&&sample.s.npoints>0&&sample.s.npoints<=16&&
         (size_t)got>=SIZEOF_TOUCH_SAMPLE_S(sample.s.npoints)){
        for(int i=0;i<sample.s.npoints;i++){
          struct touch_point_s *pnt=&sample.s.point[i];
          if(pnt->id!=0)continue; /* one finger, no repeat while held */
          if(pnt->flags&TOUCH_UP){contact=0;continue;}
          if((pnt->flags&(TOUCH_DOWN|TOUCH_POS_VALID))!=(TOUCH_DOWN|TOUCH_POS_VALID)||contact)continue;
          contact=1;
          int x=rotated?pnt->y:pnt->x;
          int y=rotated?719-pnt->x:pnt->y;
          touch_press(x,y);
        }
      }
    }
  }
  return bk_pop(&kb); /* queued bytes survive overlay close and USB fallback */
}
void bsd_lcd_terminal_finish(void)
{
  if(touch_fd>=0){close(touch_fd);touch_fd=-1;}
  if(fd>=0){close(fd);fd=-1;}
  memset(&kb,0,sizeof(kb));overlay=contact=0;
}
