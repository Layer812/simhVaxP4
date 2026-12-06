/* SPDX-License-Identifier: MIT
 * First single-user BSD boot: SIMH host networking is forbidden.
 * This only replaces the host sim_sock.c ABI in an isolated NuttX build.
 * The real VAX CPU, MMU, RQ/MSCP and TTY remain unmodified.
 */
#ifndef CONFIG_SIMHP4_NUTTX_VAX
#error "R8 NuttX-only no-network SIMH socket port"
#endif
#include "sim_sock.h"
#include <stddef.h>
#include <errno.h>
static void disabled(void) { errno = ENETDOWN; }
void sim_init_sock(void) {}
void sim_cleanup_sock(void) {}
int sim_parse_addr(const char *a,char *b,size_t c,const char *d,char *e,size_t f,const char *g,const char *h)
{ (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;disabled();return -1; }
int sim_parse_addr_ex(const char *a,char *b,size_t c,const char *d,char *e,size_t f,char *g,size_t h,const char *i)
{ (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;(void)i;disabled();return -1; }
int sim_addr_acl_check(const char *a,const char *b)
{ (void)a;(void)b;disabled();return -1; }
SOCKET sim_master_sock_ex(const char *a,int *b,int c)
{ (void)a;(void)c;if(b)*b=-1;disabled();return INVALID_SOCKET; }
SOCKET sim_connect_sock_ex(const char *a,const char *b,const char *c,const char *d,int e)
{ (void)a;(void)b;(void)c;(void)d;(void)e;disabled();return INVALID_SOCKET; }
SOCKET sim_accept_conn_ex(SOCKET a,char **b,int c)
{ (void)a;(void)c;if(b)*b=NULL;disabled();return INVALID_SOCKET; }
int sim_check_conn(SOCKET a,int b)
{ (void)a;(void)b;disabled();return -1; }
int sim_read_sock(SOCKET a,char *b,int c)
{ (void)a;(void)b;(void)c;disabled();return -1; }
int sim_write_sock(SOCKET a,const char *b,int c)
{ (void)a;(void)b;(void)c;disabled();return -1; }
void sim_close_sock(SOCKET a) { (void)a; }
const char *sim_get_err_sock(const char *a)
{ (void)a;return "SIMH NuttX first shell: host sockets disabled"; }
SOCKET sim_err_sock(SOCKET a,const char *b)
{ (void)a;(void)b;disabled();return INVALID_SOCKET; }
int sim_getnames_sock(SOCKET a,char **b,char **c)
{ (void)a;if(b)*b=NULL;if(c)*c=NULL;disabled();return -1; }
