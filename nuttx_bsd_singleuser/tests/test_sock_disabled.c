#include "sim_sock.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
int main(void)
{
  int status=1;char *a=(char*)1,*b=(char*)1;
  sim_init_sock();
  assert(sim_master_sock_ex("127.0.0.1:23",&status,0)==INVALID_SOCKET);
  assert(status==-1 && errno==ENETDOWN);
  assert(sim_connect_sock_ex(NULL,"127.0.0.1:23",NULL,NULL,0)==INVALID_SOCKET);
  assert(sim_accept_conn_ex(-1,&a,0)==INVALID_SOCKET && a==NULL);
  assert(sim_check_conn(-1,0)==-1);
  assert(sim_read_sock(-1,NULL,0)==-1);
  assert(sim_write_sock(-1,NULL,0)==-1);
  assert(sim_parse_addr("23",NULL,0,NULL,NULL,0,NULL,NULL)==-1);
  assert(sim_parse_addr_ex("23",NULL,0,NULL,NULL,0,NULL,0,NULL)==-1);
  assert(sim_addr_acl_check(NULL,NULL)==-1);
  assert(sim_getnames_sock(-1,&a,&b)==-1 && a==NULL && b==NULL);
  assert(sim_err_sock(-1,"disabled")==INVALID_SOCKET);
  assert(sim_get_err_sock("disabled")!=NULL);
  sim_close_sock(-1);sim_cleanup_sock();
  puts("PASS R8 disabled socket ABI");
  return 0;
}
