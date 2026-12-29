/*
 * Emulator only (tools/qemu_boot.py), never on a phone: fills the clock tables as
 * the phone does at boot and points them at memory (seed 0: zeros, 1: ones,
 * else noise) instead of registers, to test insomniac_s8.ko.
 */
#include <linux/module.h>
#include <linux/kallsyms.h>
#include <linux/vmalloc.h>
#include "../../../drivers/soc/samsung/cal-if/cmucal.h"
static unsigned int seed; module_param(seed, uint, 0400);
static struct { unsigned long va, size; u8 *sh; } b[80]; static int nb;
static u32 x;
static void fill(u8 *p, size_t n) { u32 *q=(u32*)p; size_t i; x=seed; for(i=0;i<n/4;i++){ if(seed==0) q[i]=0; else if(seed==1) q[i]=~0; else { x=x*1664525u+1013904223u; q[i]=x>>3; } } }
static void fix(void __iomem **pp){ unsigned long p=(unsigned long)*pp; int i; for(i=0;i<nb;i++) if(p>=b[i].va&&p<b[i].va+b[i].size){ *pp=(void __iomem*)(b[i].sh+(p-b[i].va)); return; } }
static int __init fc_init(void){
 int (*ra)(void)=(void*)kallsyms_lookup_name("ra_init"); int i,t,n; static const unsigned int ty[]={PLL_TYPE,MUX_TYPE,DIV_TYPE,GATE_TYPE};
 ra(); n=cmucal_get_list_size(SFR_BLOCK_TYPE);
 for(i=0;i<n&&nb<80;i++){ struct sfr_block *s=cmucal_get_node(i|SFR_BLOCK_TYPE); if(!s||!s->va) continue; b[nb].va=(unsigned long)s->va; b[nb].size=s->size; b[nb].sh=vzalloc(s->size); fill(b[nb].sh,s->size); nb++; }
 for(t=0;t<4;t++){ n=cmucal_get_list_size(ty[t]); for(i=0;i<n;i++){ struct cmucal_clk *c=cmucal_get_node(ty[t]|i); if(!c) continue; fix(&c->offset); fix(&c->enable); fix(&c->status);} pr_info("T: fake type %d: %d nodes\n",t,n);} 
 pr_info("T: fakeclk blocks %d seed %u\n",nb,seed); return 0; }
module_init(fc_init); MODULE_LICENSE("GPL");
