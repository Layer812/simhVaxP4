"""Run actual LCD terminal TU with fake framebuffer/ioctl (no hardware)."""
from pathlib import Path
import tempfile, subprocess
src=Path(__file__).resolve().parents[1]/"src"
with tempfile.TemporaryDirectory() as td:
    d=Path(td)
    (d/"nuttx/video").mkdir(parents=True)
    (d/"nuttx/config.h").write_text("")
    (d/"nuttx/video/fb.h").write_text("""#include <stddef.h>
#define FB_FMT_RGB16_565 11
#define FBIO_UPDATE 3
#define FBIOGET_VIDEOINFO 1
#define FBIOGET_PLANEINFO 2
struct fb_videoinfo_s {unsigned fmt,xres,yres;};
struct fb_planeinfo_s {void *fbmem; size_t fblen; unsigned stride,bpp;};
struct fb_area_s {unsigned x,y,w,h;};
""")
    (d/"main.c").write_text("""#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include "bsd_lcd_terminal.c"
static uint16_t pixels[1280*720];
static unsigned updates;
int ioctl(int f,unsigned long req,...) {
    (void)f;
    assert(req==FBIO_UPDATE);updates++;return 0;
}
static void check(unsigned rot) {
    fd=42;rotated=rot;v.xres=rot?720:1280;v.yres=rot?1280:720;
    p.fbmem=pixels;p.stride=v.xres*2;row=col=escape=csi_arg=0;
    memset(cells,' ',sizeof(cells));memset(pixels,0,sizeof(pixels));updates=0;
    bsd_lcd_terminal_putc('a');bsd_lcd_terminal_putc('b');
    assert(col==2&&cells[0][1]=='b');
    bsd_lcd_terminal_putc(8);
    assert(col==1&&cells[0][1]==' '&&updates==3);
    for(unsigned y=0;y<24;y++)for(unsigned x=16;x<32;x++)
      assert(pixels[rot?x*720+719-y:y*1280+x]==0x0841);
    bsd_lcd_terminal_putc('c');bsd_lcd_terminal_putc(127);
    assert(col==1&&cells[0][1]==' ');
    bsd_lcd_terminal_putc('d');bsd_lcd_terminal_putc(8);
    bsd_lcd_terminal_putc(' ');bsd_lcd_terminal_putc(8);
    assert(col==1&&cells[0][1]==' ');
    bsd_lcd_terminal_putc('e');bsd_lcd_terminal_putc('f');
    bsd_lcd_terminal_putc('\\r');bsd_lcd_terminal_putc(27);
    bsd_lcd_terminal_putc('[');bsd_lcd_terminal_putc('K');
    assert(cells[0][0]==' '&&cells[0][1]==' '&&cells[0][2]==' ');
    bsd_lcd_terminal_putc(8);assert(col==0);
}
int main(void){check(0);check(1);return 0;}
""")
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-I",str(d),"-I",str(src),str(d/"main.c"),"-o",str(d/"test")],check=True)
    subprocess.run([str(d/"test")],check=True)
print("R25_LCD_ERASE_RGB565_BOTH_ORIENTATIONS_HOST_PASS")
