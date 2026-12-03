#include "titan_ehabi_unwinder.h"
#include <string.h>
static int inside(uintptr_t lo,uintptr_t hi,uintptr_t p,size_t n){return hi>=lo&&p>=lo&&p<=hi&&n<=hi-p;}
static int adjust(TitanEhabiContext*c,uintptr_t n,int add){if(add){if(n>UINTPTR_MAX-c->vsp)return -1;c->vsp+=n;}else{if(n>c->vsp)return -1;c->vsp-=n;}return 0;}
static TitanEhabiUnwindResult pop(TitanEhabiContext*c,unsigned r,uintptr_t lo,uintptr_t hi){
 uint32_t v;if((c->vsp&3u)||!inside(lo,hi,c->vsp,4))return TITAN_EHABI_UNWIND_STACK_BOUNDS;
 memcpy(&v,(const void*)c->vsp,4);c->r[r]=v;if(adjust(c,4,1))return TITAN_EHABI_UNWIND_MALFORMED;return TITAN_EHABI_UNWIND_OK;
}
static TitanEhabiUnwindResult maskpop(TitanEhabiContext *c, uint16_t m,
                                             unsigned first, unsigned n,
                                             uintptr_t lo, uintptr_t hi) {
    for (unsigned b = 0; b < n; ++b) {
        if ((m & (uint16_t)(1u << b)) != 0u) {
            unsigned r = first + b;
            TitanEhabiUnwindResult result;
            if (r == 13u) return TITAN_EHABI_UNWIND_MALFORMED;
            result = pop(c, r, lo, hi);
            if (result != TITAN_EHABI_UNWIND_OK) return result;
        }
    }
    return TITAN_EHABI_UNWIND_OK;
}
TitanEhabiUnwindResult titan_ehabi_unwind_opcodes(const uint8_t*ops,size_t len,uintptr_t lo,uintptr_t hi,TitanEhabiContext*ctx){
 TitanEhabiContext t;size_t p=0;if(!ops||!ctx||!len||hi<=lo||(lo&3u)||(hi&3u))return TITAN_EHABI_UNWIND_BAD_ARGUMENT;
 t=*ctx;if(t.vsp<lo||t.vsp>hi||(t.vsp&3u))return TITAN_EHABI_UNWIND_STACK_BOUNDS;
 while(p<len){uint8_t op=ops[p++];
  if((op&0xc0u)==0x00u){if(adjust(&t,((uintptr_t)(op&63u)+1u)*4u,1))return TITAN_EHABI_UNWIND_STACK_BOUNDS;}
  else if((op&0xc0u)==0x40u){if(adjust(&t,((uintptr_t)(op&63u)+1u)*4u,0))return TITAN_EHABI_UNWIND_STACK_BOUNDS;}
  else if((op&0xf0u)==0x80u){uint16_t m;TitanEhabiUnwindResult x;if(p>=len)return TITAN_EHABI_UNWIND_MALFORMED;m=(uint16_t)(((op&15u)<<8)|ops[p++]);if(!m)return TITAN_EHABI_UNWIND_MALFORMED;x=maskpop(&t,m,4,12,lo,hi);if(x)return x;}
  else if((op&0xf0u)==0x90u){unsigned r=op&15u;if(r==13||r==15)return TITAN_EHABI_UNWIND_MALFORMED;t.vsp=t.r[r];if(t.vsp<lo||t.vsp>hi||(t.vsp&3u))return TITAN_EHABI_UNWIND_STACK_BOUNDS;}
  else if((op&0xf8u)==0xa0u||(op&0xf8u)==0xa8u){unsigned n=(op&7u)+1u;TitanEhabiUnwindResult x=maskpop(&t,(uint16_t)((1u<<n)-1u),4,n,lo,hi);if(x)return x;if((op&0xf8u)==0xa8u){x=pop(&t,14,lo,hi);if(x)return x;}}
  else if(op==0xb0u){if(!t.r[15])t.r[15]=t.r[14];if(!t.r[15])return TITAN_EHABI_UNWIND_MALFORMED;*ctx=t;return TITAN_EHABI_UNWIND_OK;}
  else if(op==0xb1u){uint8_t m;TitanEhabiUnwindResult x;if(p>=len)return TITAN_EHABI_UNWIND_MALFORMED;m=ops[p++];if(!m||(m&0xf0u))return TITAN_EHABI_UNWIND_MALFORMED;x=maskpop(&t,m,0,4,lo,hi);if(x)return x;}
  else if(op==0xb2u){uint32_t v=0;unsigned shift=0,n=0;uint8_t b;do{if(p>=len||n++==5)return TITAN_EHABI_UNWIND_MALFORMED;b=ops[p++];if(shift==28&&(b&0x70u))return TITAN_EHABI_UNWIND_MALFORMED;v|=(uint32_t)(b&127u)<<shift;shift+=7;}while(b&128u);if(v>(UINT32_MAX-0x204u)/4u||adjust(&t,0x204u+(uintptr_t)v*4u,1))return TITAN_EHABI_UNWIND_STACK_BOUNDS;}
  else return TITAN_EHABI_UNWIND_UNSUPPORTED;
  if(t.vsp<lo||t.vsp>hi)return TITAN_EHABI_UNWIND_STACK_BOUNDS;
 }
 return TITAN_EHABI_UNWIND_NO_FINISH;
}
TitanEhabiUnwindResult titan_ehabi_unwind_compact0(uint32_t d,uintptr_t lo,uintptr_t hi,TitanEhabiContext*c){
 uint8_t ops[3];if(!(d&0x80000000u)||((d>>24)&127u))return TITAN_EHABI_UNWIND_UNSUPPORTED;
 ops[0]=(uint8_t)(d>>16);ops[1]=(uint8_t)(d>>8);ops[2]=(uint8_t)d;return titan_ehabi_unwind_opcodes(ops,3,lo,hi,c);
}
