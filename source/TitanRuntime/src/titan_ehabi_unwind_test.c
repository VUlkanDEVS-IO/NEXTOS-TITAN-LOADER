#include "titan_ehabi_unwinder.h"
#include <stdio.h>
#include <string.h>
int main(void){
 uint32_t s[32]={0x44444444u,0x55555555u,10,20};TitanEhabiContext c,b;
 memset(&c,0,sizeof(c));c.vsp=(uintptr_t)s;c.r[14]=0x12345678u;
 if(titan_ehabi_unwind_compact0(0x80a1b000u,(uintptr_t)s,(uintptr_t)(s+32),&c))return 1;
 if(c.r[4]!=s[0]||c.r[5]!=s[1]||c.r[15]!=0x12345678u||c.vsp!=(uintptr_t)(s+2))return 2;
 {const uint8_t ops[]={0xb1,5,0xb0};memset(&c,0,sizeof(c));c.vsp=(uintptr_t)(s+2);c.r[14]=1;
 if(titan_ehabi_unwind_opcodes(ops,sizeof(ops),(uintptr_t)s,(uintptr_t)(s+32),&c))return 3;
 if(c.r[0]!=10||c.r[2]!=20)return 4;}
#if UINTPTR_MAX == UINT32_MAX
 {const uint8_t ops[]={0x91,0xb0};memset(&c,0,sizeof(c));c.vsp=(uintptr_t)s;c.r[1]=(uint32_t)(uintptr_t)(s+6);c.r[14]=0xabcdef01u;
 if(titan_ehabi_unwind_opcodes(ops,sizeof(ops),(uintptr_t)s,(uintptr_t)(s+32),&c))return 9;
 if(c.vsp!=(uintptr_t)(s+6)||c.r[15]!=0xabcdef01u)return 10;}
#else
 {const uint8_t ops[]={0x91,0xb0};memset(&c,0,sizeof(c));c.vsp=(uintptr_t)s;c.r[1]=(uint32_t)(uintptr_t)(s+6);c.r[14]=0xabcdef01u;b=c;
 if(titan_ehabi_unwind_opcodes(ops,sizeof(ops),(uintptr_t)s,(uintptr_t)(s+32),&c)!=TITAN_EHABI_UNWIND_STACK_BOUNDS)return 11;
 if(memcmp(&c,&b,sizeof(c)))return 12;}
#endif
 {const uint8_t bad[]={0xc0,0xb0};memset(&c,0,sizeof(c));c.vsp=(uintptr_t)s;c.r[14]=1;
 if(titan_ehabi_unwind_opcodes(bad,sizeof(bad),(uintptr_t)s,(uintptr_t)(s+32),&c)!=TITAN_EHABI_UNWIND_UNSUPPORTED)return 5;}
 {const uint8_t fail[]={0xa3,0xb0};memset(&c,0,sizeof(c));c.vsp=(uintptr_t)(s+31);c.r[14]=9;b=c;
 if(titan_ehabi_unwind_opcodes(fail,sizeof(fail),(uintptr_t)s,(uintptr_t)(s+32),&c)!=TITAN_EHABI_UNWIND_STACK_BOUNDS)return 6;
 if(memcmp(&c,&b,sizeof(c)))return 7;}
 if(titan_ehabi_unwind_compact0(0x8100b000u,(uintptr_t)s,(uintptr_t)(s+32),&c)!=TITAN_EHABI_UNWIND_UNSUPPORTED)return 8;
 puts("EHABI compact model-0 integer unwinder: PASS");return 0;
}
