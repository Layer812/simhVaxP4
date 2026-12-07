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

enum { COLS=80, ROWS=30, CW=16, CH=24 };
static unsigned char cells[ROWS][COLS];
static unsigned row, col, escape, csi_arg;
static int fd = -1;
static struct fb_videoinfo_s v;
static struct fb_planeinfo_s p;
static unsigned rotated;

static void draw_cell(unsigned r, unsigned c)
{
  const unsigned char *glyph = font8x8_basic[cells[r][c]&127];
  uint16_t *fb = p.fbmem;
  unsigned stride = p.stride / 2;
  for (unsigned dy=0; dy<CH; ++dy) {
    unsigned y=r*CH+dy;
    unsigned bits= (dy>=4 && dy<20) ? glyph[(dy-4)/2] : 0;
    for (unsigned dx=0; dx<CW; ++dx) {
      unsigned x=c*CW+dx;
      unsigned pos=rotated ? x*stride+(719-y) : y*stride+x;
      fb[pos]=(bits & (1u<<(dx/2))) ? 0xbfd7 : 0x0841;
    }
  }
}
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
  flush(0,0,1);
}
static void newline(void)
{
  col=0;
  if(++row<ROWS) return;
  row=ROWS-1;
  memmove(cells[0],cells[1],(ROWS-1)*COLS);
  memset(cells[row],' ',COLS);
  redraw();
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
  row=col=escape=csi_arg=0;memset(cells,' ',sizeof(cells));
  redraw();
  if(fd>=0) printf("R22_LCD_TERMINAL_READY %ux%u logical=1280x720 cells=80x30\n",
                  (unsigned)v.xres,(unsigned)v.yres);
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
  if(escape==1) { escape=ch=='['?2:0;csi_arg=0;return; }
  if(escape==2) {
    if(ch>='0' && ch<='9'){if(csi_arg<100)csi_arg=csi_arg*10+ch-'0';return;}
    if(ch>=0x40 && ch<=0x7e){
      escape=0;
      if(ch=='K' && csi_arg<=2){
        unsigned first=csi_arg==0?col:0;
        unsigned end=csi_arg==1?(col<COLS?col+1:COLS):COLS;
        for(unsigned c=first;c<end;++c){cells[row][c]=' ';draw_cell(row,c);}
        flush(0,0,1);
      }
    }
    return;
  }
  if(ch==27) {escape=1;return;}
  if(ch=='\r') {col=0;return;}
  if(ch=='\n') {newline();return;}
  /* R25: destructive erase for the plain BSD console.
   * Only consume guest OUTPUT. Never erase on host key press alone.
   * BS SPACE BS also works: the same cell is blanked twice.
   */
  if(ch==8 || ch==127) {
    if(col){--col;cells[row][col]=' ';draw_cell(row,col);flush(row,col,0);}
    return;
  }
  if(ch=='\t') {unsigned n=8-col%8;while(n-- && fd>=0) bsd_lcd_terminal_putc(' ');return;}
  if(ch<32) return;
  if(col>=COLS) newline();
  if(fd<0) return;
  cells[row][col]=ch;draw_cell(row,col);flush(row,col,0);++col;
}
void bsd_lcd_terminal_finish(void)
{
  if(fd>=0){close(fd);fd=-1;}
}
